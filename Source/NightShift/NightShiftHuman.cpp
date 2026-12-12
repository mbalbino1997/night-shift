#include "NightShiftHuman.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"
#include "Math/RotationMatrix.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"

ANightShiftHuman::ANightShiftHuman() {
    Body=CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("HumanBody"));
    SetRootComponent(Body);
    RawVisual=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("OriginalSourceVisual"));
    RawVisual->SetupAttachment(Body);
    RawVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    RawVisual->SetVisibility(false);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetCastShadow(true);
    PrimaryActorTick.bCanEverTick=false;
}
int32 ANightShiftHuman::Find(const FString& Suffix) const {
    if(!Model) return INDEX_NONE;
    const auto& Ref=Model->GetRefSkeleton();
    for(int32 I=0;I<Ref.GetNum();++I) {
        FString Name=Ref.GetBoneName(I).ToString().ToLower();
        Name.ReplaceInline(TEXT("_"),TEXT(""));
        Name.ReplaceInline(TEXT(" "),TEXT(""));
        Name.ReplaceInline(TEXT("-"),TEXT(""));
        if(Name.EndsWith(Suffix)) return I;
    }
    return INDEX_NONE;
}
void ANightShiftHuman::Rebuild() {
    for(int32 I=0;I<Local.Num();++I)
        Component[I]=Parents[I]==INDEX_NONE?Local[I]:Local[I]*Component[Parents[I]];
}
bool ANightShiftHuman::Init(int32 Profile) {
    const FString Name=FString::Printf(TEXT("SK_Customer_%d"),Profile);
    const FString Path=FString::Printf(TEXT("/Game/GeneratedCustomers/%s.%s"),*Name,*Name);
    if(Profile==2 && FPaths::FileExists(FPaths::ProjectSavedDir()/TEXT("elegant-v6-ready.txt"))) {
        Model=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/GeneratedCustomers/ElegantV6/SK_ElegantV6.SK_ElegantV6"));
        if(Model) UE_LOG(LogTemp,Display,TEXT("Elegant V6: using independently imported mesh and exact atlases"));
    }
    if(!Model && Profile==2) { UE_LOG(LogTemp,Error,TEXT("Elegant V6 missing: build setup must complete before play")); return false; }
    if(!Model) Model=LoadObject<USkeletalMesh>(nullptr,*Path);
    if(!Model) return false;
    const auto& Ref=Model->GetRefSkeleton();
    Rest=Ref.GetRefBonePose();
    if(Rest.IsEmpty()) return false;
    Parents.SetNum(Rest.Num()); Component.SetNum(Rest.Num());
    for(int32 I=0;I<Rest.Num();++I) Parents[I]=Ref.GetParentIndex(I);
    CustomerProfile=Profile;
    Head=Find(TEXT("head"));
    Neck=Find(TEXT("neck"));
    FaceRandom.Initialize(913+Profile*71);
    BlinkStart=FaceRandom.FRandRange(1.7f,3.8f);
    Spine=Find(TEXT("spine1")); if(Spine==INDEX_NONE) Spine=Find(TEXT("spine"));
    Pelvis=Find(TEXT("pelvis"));
    for(int32 S=0;S<2;++S) {
        const FString Side=S==0?TEXT("l"):TEXT("r");
        Arm[S]=Find(Side+TEXT("upperarm"));
        Elbow[S]=Find(Side+TEXT("forearm"));
        Hand[S]=Find(Side+TEXT("hand"));
        Finger[S]=Find(Side+TEXT("finger1")); if(Finger[S]==INDEX_NONE) Finger[S]=Find(Side+TEXT("finger0"));
        Thumb[S]=Find(Side+TEXT("finger0"));
        UpperLid[S]=FindFaceBone(S,{TEXT("eyeblinktop"),TEXT("upperlid"),TEXT("eyelidupper"),TEXT("eyelidtop"),TEXT("upper eyelid")});
        LowerLid[S]=FindFaceBone(S,{TEXT("eyeblinkbottom"),TEXT("lowerlid"),TEXT("eyelidlower"),TEXT("eyelidbottom"),TEXT("lower eyelid")});
        Brow[S]=FindFaceBone(S,{TEXT("eyebrowmiddle"),TEXT("eyebrow"),TEXT("browmiddle"),TEXT("eyebrowinner")});
        Eye[S]=FindFaceBone(S,{TEXT("eye"),TEXT("eyeball")});
        Cheek[S]=FindFaceBone(S,{TEXT("cheek")});
        MouthCorner[S]=FindFaceBone(S,{TEXT("mouthcorner"),TEXT("lipcorner"),TEXT("mouthside")});
        Thigh[S]=Find(Side+TEXT("thigh"));
        Knee[S]=Find(Side+TEXT("calf"));
        Foot[S]=Find(Side+TEXT("foot"));
        if(Arm[S]==INDEX_NONE || Elbow[S]==INDEX_NONE || Hand[S]==INDEX_NONE ||
           Thigh[S]==INDEX_NONE || Knee[S]==INDEX_NONE || Foot[S]==INDEX_NONE) {
            UE_LOG(LogTemp,Warning,TEXT("NightShift: unsupported skeleton for %s"),*Path);
            return false;
        }
    }
    if(Head==INDEX_NONE) return false;
    Local=Rest; Rebuild(); RestComponent=Component;
    const auto Bounds=Model->GetBounds();
    const double Height=Bounds.BoxExtent.Z*2.0;
    if(Height<1.0 || Height>10000.0) return false;
    const double Heights[]={181,168,177,163,169,174};
    Scale=Heights[FMath::Clamp(Profile,0,5)]/Height;
    FloorOffset=(Bounds.BoxExtent.Z-Bounds.Origin.Z)*Scale;
    Right=(Component[Arm[1]].GetLocation()-Component[Arm[0]].GetLocation()).GetSafeNormal2D();
    if(Right.IsNearlyZero()) Right=FVector::RightVector;
    Forward=FVector::CrossProduct(Right,FVector::UpVector).GetSafeNormal();
    ForwardYaw=Forward.Rotation().Yaw;
    for(int32 S=0;S<2;++S) {
        const FTransform W=RestComponent[Hand[S]];
        const FVector Origin=W.GetLocation();
        FVector Along=Component.IsValidIndex(Finger[S])?(RestComponent[Finger[S]].GetLocation()-Origin).GetSafeNormal():(Origin-RestComponent[Elbow[S]].GetLocation()).GetSafeNormal();
        if(Profile==2) {
            FVector Knuckles=FVector::ZeroVector; int32 Count=0;
            const FString Side=S==0?TEXT("l"):TEXT("r");
            for(int32 D=1;D<5;++D) {
                const int32 B=Find(Side+TEXT("finger")+FString::FromInt(D));
                if(RestComponent.IsValidIndex(B)){Knuckles+=RestComponent[B].GetLocation();++Count;}
            }
            if(Count==4) Along=(Knuckles/4.0-Origin).GetSafeNormal();
        }
        if(Along.IsNearlyZero()) Along=Right*(S==0?-1.0:1.0);
        // Rocketbox's reference T-pose has palms facing down. Derive a
        // local hand basis from the actual finger direction, not world axes.
        FVector Normal=(-FVector::UpVector+Along*Along.Z).GetSafeNormal();
        if(Profile==2 && Component.IsValidIndex(Thumb[S])) {
            const FVector ThumbDir=(RestComponent[Thumb[S]].GetLocation()-Origin).GetSafeNormal();
            const FVector Anatomical=FVector::CrossProduct(Along,ThumbDir).GetSafeNormal()*(S==1?1.0:-1.0);
            if(!Anatomical.IsNearlyZero()) Normal=Anatomical;
        }
        if(Normal.IsNearlyZero()) Normal=Forward;
        RestFingerAxis[S]=W.GetRotation().UnrotateVector(Along);
        RestPalmNormal[S]=W.GetRotation().UnrotateVector(Normal);
    }
    // Calibrate closure from the actual reference lid positions; the
    // official Rocketbox rig uses translational facial bones.
    for(int32 S=0;S<2;++S) {
        if(!Component.IsValidIndex(UpperLid[S]) || !Component.IsValidIndex(LowerLid[S])) continue;
        const FVector Upper=RestComponent[UpperLid[S]].GetLocation();
        const FVector Lower=RestComponent[LowerLid[S]].GetLocation();
        const FVector Gap=Lower-Upper;
        const FVector Vertical=FVector::UpVector*FVector::DotProduct(Gap,FVector::UpVector);
        if(Vertical.Size()*Scale>.15 && Vertical.Size()*Scale<4.0) {
            LidUpperDelta[S]=Vertical*.91;
            LidLowerDelta[S]=-Vertical*.09;
        } else if(Component.IsValidIndex(Eye[S]) && Component.IsValidIndex(Cheek[S])) {
            const double D=FVector::Distance(RestComponent[Eye[S]].GetLocation(),RestComponent[Cheek[S]].GetLocation());
            LidUpperDelta[S]=-FVector::UpVector*D*.40;
            LidLowerDelta[S]=FVector::UpVector*D*.04;
        }
    }
    if(Profile==2) {
        // Calibrate each eyelid independently. Use the actual lid joint's
        // down-facing local axis, rather than assuming equal world-space travel.
        for(int32 S=0;S<2;++S) {
            if(!Component.IsValidIndex(UpperLid[S])) continue;
            const FTransform U=RestComponent[UpperLid[S]];
            const FVector Up=FVector::UpVector;
            FVector Axis=U.GetRotation().RotateVector(FVector::ForwardVector);
            if(FVector::DotProduct(Axis,Up)>0) Axis=-Axis;
            if(FVector::DotProduct(Axis,-Up)<.75) Axis=-Up;
            double Distance=1.1/Scale;
            if(Component.IsValidIndex(LowerLid[S])) {
                const double Gap=FVector::DotProduct(U.GetLocation()-RestComponent[LowerLid[S]].GetLocation(),Up);
                if(Gap*Scale>.2 && Gap*Scale<3.0) Distance=Gap*1.03;
            }
            if(Component.IsValidIndex(Eye[S]) && Component.IsValidIndex(Cheek[S])) {
                const double CheekGap=FVector::Distance(RestComponent[Eye[S]].GetLocation(),RestComponent[Cheek[S]].GetLocation());
                Distance=FMath::Max(Distance,CheekGap*.39);
            }
            Distance=FMath::Clamp(Distance,.65/Scale,2.1/Scale);
            LidUpperDelta[S]=Axis*Distance;
            LidLowerDelta[S]=Up*(Distance*.10);
            UE_LOG(LogTemp,Display,TEXT("Elegant eyelid %d: upper %d lower %d travel %.2f cm"),S,UpperLid[S],LowerLid[S],Distance*Scale);
        }
    }
    CalibrateDigits();
    // The Blender FBX roundtrip can change local joint bases. Old sampled
    // rotations from the unclean skeleton must not be blindly applied.
    const bool bWalkReady=LoadMotion(Profile,TEXT("walk"),WalkClip);
    const bool bIdleReady=LoadMotion(Profile,TEXT("idle"),IdleClip);
    if(Profile==2 && (!bWalkReady || !bIdleReady)) UE_LOG(LogTemp,Warning,TEXT("Elegant customer: native locomotion incomplete (walk=%d idle=%d); procedural fallback active"),bWalkReady,bIdleReady);
    Body->SetSkinnedAssetAndUpdate(Model.Get(),true);
    Body->SetForcedLOD(1);
    if(Body->BoneSpaceTransforms.Num()!=Rest.Num()) return false;
    Body->SetRelativeScale3D(FVector(Scale));
    if(Profile==2) {
        if(!InitRawSource()) return false;
        FindSourceTips();
        CalibratePhoneContact();
        UpdateRawSource(true);
    }
    UE_LOG(LogTemp,Display,TEXT("NightShift: loaded skinned human %s (%d bones), eyelid indices L=%d/%d R=%d/%d"),*Path,Rest.Num(),UpperLid[0],LowerLid[0],UpperLid[1],LowerLid[1]);
    if(UpperLid[0]==INDEX_NONE || UpperLid[1]==INDEX_NONE) {
        UE_LOG(LogTemp,Warning,TEXT("NightShift: incomplete bilateral eyelid rig; no-blink anomaly unavailable."));
        for(int I=0;I<Ref.GetNum();++I) {
            const FString Bone=Ref.GetBoneName(I).ToString();
            if(Bone.Contains(TEXT("eye"))||Bone.Contains(TEXT("lid"))||Bone.Contains(TEXT("blink")))
                UE_LOG(LogTemp,Display,TEXT("NightShift: face bone %s"),*Bone);
        }
    }
    return true;
}
void ANightShiftHuman::Aim(int32 Bone,int32 Child,FVector Target) {
    const FVector Origin=Component[Bone].GetLocation();
    const FVector From=(Component[Child].GetLocation()-Origin).GetSafeNormal();
    const FVector To=(Target-Origin).GetSafeNormal();
    if(From.IsNearlyZero() || To.IsNearlyZero()) return;
    FTransform T=Component[Bone];
    T.SetRotation((FQuat::FindBetweenNormals(From,To)*T.GetRotation()).GetNormalized());
    Local[Bone]=Parents[Bone]==INDEX_NONE?T:T.GetRelativeTransform(Component[Parents[Bone]]);
    Rebuild();
}
void ANightShiftHuman::Solve(int32 A,int32 B,int32 C,FVector Target,FVector Pole) {
    const FVector Root=Component[A].GetLocation();
    const double L1=FVector::Distance(Root,Component[B].GetLocation());
    const double L2=FVector::Distance(Component[B].GetLocation(),Component[C].GetLocation());
    if(L1<.01 || L2<.01) return;
    const FVector D=(Target-Root).GetSafeNormal();
    if(D.IsNearlyZero()) return;
    const double Dist=FMath::Clamp(FVector::Distance(Root,Target),FMath::Abs(L1-L2)+.001,L1+L2-.001);
    const double Along=(L1*L1+Dist*Dist-L2*L2)/(2.0*Dist);
    const double Bend=FMath::Sqrt(FMath::Max(0.0,L1*L1-Along*Along));
    FVector Plane=(Pole-D*FVector::DotProduct(Pole,D)).GetSafeNormal();
    if(Plane.IsNearlyZero()) Plane=FVector::CrossProduct(D,Right).GetSafeNormal();
    Aim(A,B,Root+D*Along+Plane*Bend);
    Aim(B,C,Root+D*Dist);
}
void ANightShiftHuman::Pose(FVector Ground,float Yaw,float Cycle,bool Walking,bool Reaching,
    FVector ReachWorld,bool Holding,bool HeadAnomaly,bool HandAnomaly,float IdleTime) {
    if(!Model || Body->BoneSpaceTransforms.Num()!=Rest.Num()) return;
    const double Bob=Walking?FMath::Abs(FMath::Sin(Cycle))*1.6:0.0;
    SetActorLocationAndRotation(Ground+FVector(0,0,FloorOffset+Bob),FRotator(0,Yaw-ForwardYaw,0));
    Local=Rest; Rebuild();
    auto Cm=[this](double V){return V/Scale;};
    for(int32 S=0;S<2;++S) {
        const double Side=S==0?-1.0:1.0;
        const double Step=Walking?FMath::Sin(Cycle+S*PI):0.0;
        const double Lift=Walking?FMath::Max(0.0,FMath::Cos(Cycle+S*PI))*6.0:0.0;
        const FVector FootTarget=RestComponent[Foot[S]].GetLocation()+Forward*Cm(Step*19.0)+FVector(0,0,Cm(Lift-Bob));
        Solve(Thigh[S],Knee[S],Foot[S],FootTarget,Forward);
        const FVector Shoulder=Component[Arm[S]].GetLocation();
        FVector Wrist=Shoulder+Right*Cm(Side*5.0)+Forward*Cm(-Step*17.0+3.0)-FVector(0,0,Cm(48.0));
        if(S==0 && Holding) Wrist=Shoulder+Forward*Cm(28.0)+Right*Cm(10.0)-FVector(0,0,Cm(25.0));
        if(S==1 && Reaching) Wrist=GetActorTransform().InverseTransformPosition(ReachWorld);
        Solve(Arm[S],Elbow[S],Hand[S],Wrist,-Forward-FVector::UpVector*.5+Right*Side*.3);
    }
    if(Head!=INDEX_NONE) {
        if(HeadAnomaly) Local[Head].SetScale3D(Local[Head].GetScale3D()*FVector(1.0,1.0,1.35));
        else if(!Walking && !Reaching) {
            const FQuat Subtle(FVector::UpVector,FMath::Sin(IdleTime*.7)*.035);
            Local[Head].SetRotation((Subtle*Local[Head].GetRotation()).GetNormalized());
        }
    }
    if(HandAnomaly) Local[Hand[1]].SetScale3D(Local[Hand[1]].GetScale3D()*1.55);
    if(bRawSourceReady) { UpdateRawSource(); return; }
    Body->BoneSpaceTransforms=Local;
    Body->MarkRefreshTransformDirty();
    Body->RefreshBoneTransforms(nullptr);
    Body->MarkRenderDynamicDataDirty();
}

FVector ANightShiftHuman::PalmWorld(int32 Side) const {
    const int32 S=FMath::Clamp(Side,0,1);
    if(!Component.IsValidIndex(Hand[S])) return GetActorLocation();
    const FVector Wrist=Component[Hand[S]].GetLocation();
    FVector Palm=Wrist;
    if(CustomerProfile==2) {
        FVector Knuckles=FVector::ZeroVector; int32 Count=0;
        for(int32 D=1;D<5;++D) if(Component.IsValidIndex(Digits[S][D][0])) { Knuckles+=Component[Digits[S][D][0]].GetLocation(); ++Count; }
        if(Count>=3) return GetActorTransform().TransformPosition(FMath::Lerp(Wrist,Knuckles/static_cast<double>(Count),.58));
    }
    if(Component.IsValidIndex(Finger[S])) Palm=FMath::Lerp(Wrist,Component[Finger[S]].GetLocation(),.65);
    else if(Component.IsValidIndex(Elbow[S])) Palm+= (Wrist-Component[Elbow[S]].GetLocation()).GetSafeNormal()*(4.0/Scale);
    return GetActorTransform().TransformPosition(Palm);
}
void ANightShiftHuman::PoseHands(FVector Ground,float Yaw,float Cycle,bool Walking,bool UseLeft,FVector LeftTarget,bool UseRight,FVector RightTarget,bool Reaching,float IdleTime,int32 Profile,float Gait,bool LookAt,FVector LookTarget,bool Running,float DeltaTime,bool CheckingPhone,bool WaitingAtTill) {
    if(!Model || Body->BoneSpaceTransforms.Num()!=Rest.Num()) return;
    const double Bob=FMath::Abs(FMath::Sin(Cycle))*(Running?3.5:Profile==2?.85:Profile==3?1.2:2.1)*Gait;
    ReachBlend=FMath::FInterpTo(ReachBlend,Reaching?1.f:0.f,DeltaTime,7.f);
    SetActorLocationAndRotation(Ground+FVector(0,0,FloorOffset+Bob),FRotator(0,Yaw-ForwardYaw,0));
    Local=Rest;
    const bool NativeWalk=WalkClip.Ready();
    const bool NativeIdle=IdleClip.Ready();
    const bool Elegant=Profile==2;
    if(NativeIdle) SampleMotion(IdleClip,FMath::Fmod(static_cast<double>(IdleTime)*.15,1.0),1.0);
    if(NativeWalk) SampleMotion(WalkClip,Cycle/(2.0*PI),Gait);
    if(NativeWalk && Profile==3 && Gait>.02f) {
        // Keep the natural captured stride, with a modest asymmetric hip/leg accent.
        const int32 I=Thigh[1];
        Local[I].SetRotation(FQuat::Slerp(Local[I].GetRotation(),Rest[I].GetRotation(),.12*Gait).GetNormalized());
    }
    Rebuild();
    const bool Use[2]={UseLeft,UseRight};
    const FVector Targets[2]={LeftTarget,RightTarget};
    auto Cm=[this](double V){return V/Scale;};
    const FVector Target=GetActorTransform().InverseTransformPosition(UseRight?RightTarget:LeftTarget);
    const double Stride=Running?135.0:Profile==3?74.0:Profile==0?122.0:110.0;
    const double BaseStance=Running?.46:Profile==3?.68:.60;
    // Transfer weight, rotate chest and tilt the upper body before solving arms.
    if(Pelvis!=INDEX_NONE) {
        FTransform Hip=Component[Pelvis];
        const double Sway=(Profile==3?2.0:Profile==0?1.8:.65)*FMath::Sin(Cycle)*Gait;
        const double Limp=Profile==3?-.9*FMath::Max(0.0,FMath::Sin(Cycle))*Gait:0.0;
        Hip.AddToTranslation(Right*Cm(Sway)+FVector(0,0,Cm(-.4-1.6*ReachBlend+Limp)));
        Local[Pelvis]=Parents[Pelvis]==INDEX_NONE?Hip:Hip.GetRelativeTransform(Component[Parents[Pelvis]]);
        Rebuild();
    }
    if(Spine!=INDEX_NONE) {
        double Lean=(Running?.17:Profile==3?.10:Profile==0?.095:.0)+(Profile==2?.012:.035)*FMath::Sin(Cycle)*Gait+.007*FMath::Sin(IdleTime*1.7);
        double Twist=(Profile==2?.045:Profile==3?.055:.10)*FMath::Sin(Cycle)*Gait;
        if(ReachBlend>.01f && (UseLeft || UseRight)) {
            const FVector Offset=Target-Component[Spine].GetLocation();
            Lean=FMath::Lerp(Lean,FMath::Clamp(FVector::DotProduct(Offset,Forward)*Scale/240.0,.025,CheckingPhone?.06:.17),static_cast<double>(ReachBlend));
            Twist=FMath::Lerp(Twist,FMath::Clamp(FVector::DotProduct(Offset,Right)*Scale/300.0,-.10,.10),static_cast<double>(ReachBlend));
        }
        FTransform T=Component[Spine];
        const FQuat Q=FQuat(Right,Lean)*FQuat(FVector::UpVector,Twist);
        T.SetRotation((Q*T.GetRotation()).GetNormalized());
        Local[Spine]=Parents[Spine]==INDEX_NONE?T:T.GetRelativeTransform(Component[Parents[Spine]]);
        Rebuild();
    }
    for(int32 S=0;S<2;++S) {
        const double Side=S==0?-1.0:1.0;
        const double Stance=Profile==3?(S==0?.73:.62):BaseStance;
        const double Offset=Profile==3 && S==1?.44*2.0*PI:S*PI;
        const double Phase=FMath::Fmod((static_cast<double>(Cycle)+Offset)/(2.0*PI),1.0);
        const double Swing=FMath::Clamp((Phase-Stance)/(1.0-Stance),0.0,1.0);
        const double StepLength=Stride*(Profile==3 && S==1?.72:1.0);
        const double Travel=Phase<Stance?StepLength*(Stance*.5-Phase):StepLength*Stance*(FMath::SmoothStep(0.0,1.0,Swing)-.5);
        const double Step=FMath::Sin(Cycle+S*PI)*Gait;
        double Lift=FMath::Sin(Swing*PI)*(Running?15.0:Profile==3?(S==1?2.3:4.5):Profile==2?5.0:8.0)*Gait;
        if(WaitingAtTill && Profile==0 && S==1) Lift+=FMath::Max(0.0,FMath::Sin(IdleTime*8.0))*1.6;
        const FVector FootTarget=RestComponent[Foot[S]].GetLocation()+Forward*Cm(Travel*Gait)+FVector(0,0,Cm(Lift-Bob));
        if(!NativeWalk || Running) {
        Solve(Thigh[S],Knee[S],Foot[S],FootTarget,Forward);
        // Keep the shoe oriented to the floor during stance; lift the toe in swing.
        FTransform FootPose=Component[Foot[S]];
        FootPose.SetRotation((FQuat(Right,-.12*FMath::Sin(Swing*PI)*Gait)*RestComponent[Foot[S]].GetRotation()).GetNormalized());
        Local[Foot[S]]=FootPose.GetRelativeTransform(Component[Parents[Foot[S]]]);
        Rebuild();
        }
        const FVector Shoulder=Component[Arm[S]].GetLocation();
        // Use the source locomotion/idle arm tracks as-is unless this
        // hand actually has to interact with a prop.
        if(!Use[S] && HandBlend[S]<.025f && ((NativeWalk && Gait>.05f)||NativeIdle)) continue;
        const double UpperLen=FVector::Distance(Shoulder,Component[Elbow[S]].GetLocation());
        const double ForeLen=FVector::Distance(Component[Elbow[S]].GetLocation(),Component[Hand[S]].GetLocation());
        const double ArmLen=UpperLen+ForeLen;
        // Near-extended relaxed arm. The old fixed 48cm target folded
        // long avatar arms sharply outward at the elbows.
        const double SwingAngle=-Step*(Running?.45:Profile==2?.25:Profile==3?.12:.29);
        const FVector Hang=(Forward*FMath::Sin(SwingAngle)-FVector::UpVector*FMath::Cos(SwingAngle)+Right*Side*.025).GetSafeNormal();
        FVector Wrist=Shoulder+Hang*(ArmLen*.985);
        // Keep each arm on its own side. Smooth targets, not the skeleton's
        // limb lengths. Avoid crossing the sternum or hyperextending elbows.
        HandBlend[S]=FMath::FInterpTo(HandBlend[S],Use[S]?1.f:0.f,DeltaTime,10.f);
        const bool TransversePhone=Elegant && CheckingPhone && S==1;
        const FVector PhoneNormal=(-Forward*.88+FVector::UpVector*.48).GetSafeNormal();
        const FVector PhoneUp=(FVector::UpVector*.88+Forward*.48).GetSafeNormal();
        const FVector PhoneFinger=FVector::CrossProduct(-PhoneNormal,PhoneUp).GetSafeNormal();
        if(Use[S]) {
            const FVector FingerDir=TransversePhone?PhoneFinger:(CheckingPhone && S==1)?(FVector::UpVector*.45+Forward*.89).GetSafeNormal():(-FVector::UpVector*.8+Forward*.6).GetSafeNormal();
            FVector Wanted=GetActorTransform().InverseTransformPosition(Targets[S])-FingerDir*Cm(TransversePhone?5.2:3.0);
            const FVector Chest=Spine!=INDEX_NONE?Component[Spine].GetLocation():Shoulder-Right*Cm(Side*17);
            const double Lateral=FVector::DotProduct(Wanted-Chest,Right)*Side;
            if(Lateral<Cm(8.0)) Wanted+=Right*Side*(Cm(8.0)-Lateral);
            const double Ahead=FVector::DotProduct(Wanted-Shoulder,Forward);
            if(Ahead<Cm(-7)) Wanted+=Forward*(Cm(-7)-Ahead);
            if(HandBlend[S]<.1f || HandGoal[S].IsNearlyZero()) HandGoal[S]=Wrist;
            HandGoal[S]=FMath::VInterpTo(HandGoal[S],Wanted,DeltaTime,18.f);
        }
        if(NativeWalk||NativeIdle) Wrist=Component[Hand[S]].GetLocation();
        Wrist=FMath::Lerp(Wrist,HandGoal[S],static_cast<double>(HandBlend[S]));
        const FVector Pole=TransversePhone?(Right*.80-FVector::UpVector*.65+Forward*.20):CheckingPhone&&Use[S]?(-Forward*.36-FVector::UpVector*.94+Right*Side*.10):(-Forward*.92+Right*Side*.13-FVector::UpVector*.15);
        Solve(Arm[S],Elbow[S],Hand[S],Wrist,Pole);
        const FVector FingerDir=TransversePhone?PhoneFinger:Use[S]&&CheckingPhone?(FVector::UpVector*.45+Forward*.89).GetSafeNormal():
            (-FVector::UpVector*.92+Forward*(Use[S]?.35:.08)).GetSafeNormal();
        const FVector Normal=TransversePhone?PhoneNormal:Use[S]&&CheckingPhone?(-Forward*.45+FVector::UpVector*.89).GetSafeNormal():-Right*Side;
        // A prop pose must not twist the wrist independently of the forearm.
        OrientHand(S,FingerDir,Normal,(Elegant && CheckingPhone && S==1)?1.0:Use[S]?.92:.80);
        if(Elegant && Use[S]) {
            if(CheckingPhone && S==1) PosePhoneGrip(HandBlend[S],IdleTime);
            else CurlBusinessHand(S,false,HandBlend[S],IdleTime);
            continue;
        }
        // Only articulate recognized finger chains; small local curl, with
        // the thumb making tiny scrolling motions on the phone.
        if(Use[S]) {
            const auto& Ref=Model->GetRefSkeleton();
            for(int32 I=0;I<Local.Num();++I) {
                int32 Ancestor=Parents[I];
                while(Ancestor!=INDEX_NONE && Ancestor!=Hand[S]) Ancestor=Parents[Ancestor];
                if(Ancestor!=Hand[S]) continue;
                FString Name=Ref.GetBoneName(I).ToString().ToLower();
                if(!Name.Contains(TEXT("finger")) && !Name.Contains(TEXT("thumb"))) continue;
                if(Name.Contains(TEXT("nub")) || Name.Contains(TEXT("end"))) continue;
                const bool IsThumb=Name.Contains(TEXT("finger0"))||Name.Contains(TEXT("thumb"));
                const FVector Along=Component[I].GetRotation().RotateVector(FVector::ForwardVector);
                const FVector PalmNormal=Component[Hand[S]].GetRotation().RotateVector(RestPalmNormal[S]);
                FVector Axis=FVector::CrossProduct(Along,PalmNormal).GetSafeNormal();
                if(Axis.IsNearlyZero()) continue;
                Axis=Component[I].GetRotation().UnrotateVector(Axis);
                const double Curl=CheckingPhone?(IsThumb?.08+.055*FMath::Sin(IdleTime*7.0):.08):.13;
                Local[I].SetRotation((Rest[I].GetRotation()*FQuat(Axis,Curl*HandBlend[S])).GetNormalized());
            }
            Rebuild();
        }
    }
    if(Head!=INDEX_NONE) {
        double Look=Profile==0?.28*FMath::Sin(IdleTime*1.25)+.09*FMath::Sin(IdleTime*2.7):Profile==3?.07*FMath::Sin(IdleTime*.65):.025*FMath::Sin(IdleTime*.5);
        double Tilt=Reaching?.11:Profile==2?.075:0.0;
        if(LookAt) {
            const FVector D=(GetActorTransform().InverseTransformPosition(LookTarget)-Component[Head].GetLocation()).GetSafeNormal();
            Look=FMath::Clamp(FMath::Atan2(FVector::DotProduct(D,Right),FVector::DotProduct(D,Forward)),Profile==2?-.32:-.85,Profile==2?.32:.85);
            Tilt=FMath::Clamp(-FMath::Asin(FMath::Clamp(D.Z,-1.0,1.0)),Profile==2?-.20:-.65,Profile==2?.34:.65);
        }
        SmoothedLook=FMath::FInterpTo(SmoothedLook,static_cast<float>(Look),DeltaTime,5.f);
        SmoothedTilt=FMath::FInterpTo(SmoothedTilt,static_cast<float>(Tilt),DeltaTime,5.f);
        const FQuat Q(FVector::UpVector,SmoothedLook);
        // Keep a level gaze when walking, and lower the chin to inspect objects.
        // Use the reference orientation for this profile instead of adding
        // pitch to a potentially upward-looking imported motion clip.
        FTransform T=Component[Head];
        if(Elegant && Component.IsValidIndex(Neck)) {
            const FQuat NeckBase=RestComponent[Neck].GetRotation();
            const FQuat NeckCurrent=Component[Neck].GetRotation();
            const FQuat NeckDelta=(NeckCurrent*NeckBase.Inverse()).GetNormalized();
            const FQuat Reference=RestComponent[Head].GetRotation();
            const FQuat Base=FQuat::Slerp(Reference,(NeckDelta*Reference).GetNormalized(),.25);
            T.SetRotation((FQuat(Right,SmoothedTilt)*Q*Base).GetNormalized());
        } else T.SetRotation((FQuat(Right,SmoothedTilt)*Q*T.GetRotation()).GetNormalized());
        Local[Head]=Parents[Head]==INDEX_NONE?T:T.GetRelativeTransform(Component[Parents[Head]]);
    }
    Rebuild();
    PoseFace(IdleTime,Profile,CheckingPhone,WaitingAtTill);
    if(bRawSourceReady) { UpdateRawSource(); return; }
    Body->BoneSpaceTransforms=Local;
    Body->MarkRefreshTransformDirty();
    Body->RefreshBoneTransforms(nullptr);
    Body->MarkRenderDynamicDataDirty();
}

void ANightShiftHuman::OffsetBone(int32 Bone,FVector Delta) {
    if(!Component.IsValidIndex(Bone)) return;
    FTransform T=Component[Bone];
    T.AddToTranslation(Delta);
    Local[Bone]=Parents[Bone]==INDEX_NONE?T:T.GetRelativeTransform(Component[Parents[Bone]]);
    Rebuild();
}
void ANightShiftHuman::PoseFace(float Time,int32 Profile,bool CheckingPhone,bool WaitingAtTill) {
    if(Head==INDEX_NONE) return;
    if(Profile==2) {
        const float DT=FMath::Clamp(Time-LastFaceTime,0.f,.1f);
        LastFaceTime=Time;
        // Maintain one blink clock across walking, browsing, phone and checkout.
        // Advance the active blink by time so a late frame cannot skip it.
        if(BlinkAge<0.f && Time>=BlinkStart) { BlinkAge=0.f; BlinkDuration=FaceRandom.FRandRange(.19f,.26f); }
        else if(BlinkAge>=0.f) {
            BlinkAge+=DT;
            if(BlinkAge>BlinkDuration) { BlinkAge=-1.f; BlinkStart=Time+FaceRandom.FRandRange(1.7f,4.0f); }
        }
    } else if(Time>BlinkStart+BlinkDuration) {
        BlinkStart=Time+FaceRandom.FRandRange(Profile==0?1.8f:2.5f,Profile==3?5.2f:4.8f);
        BlinkDuration=FaceRandom.FRandRange(.20f,.28f);
    }
    const float Elapsed=Profile==2?BlinkAge:Time-BlinkStart;
    const bool Bilateral=bRawSourceReady||(UpperLid[0]!=INDEX_NONE && UpperLid[1]!=INDEX_NONE && UpperLid[0]!=UpperLid[1]);
    const float Blink=bBlinkSuppressed||!Bilateral||Elapsed<0.f||Elapsed>BlinkDuration?0.f:
        FMath::SmoothStep(0.f,BlinkDuration*.32f,Elapsed)*(1.f-FMath::SmoothStep(BlinkDuration*.52f,BlinkDuration,Elapsed));
    RawBlink=Blink;
    RawSmile=WaitingAtTill?.10f:0.f;
    const FQuat HeadDelta=(Component[Head].GetRotation()*RestComponent[Head].GetRotation().Inverse()).GetNormalized();
    const FVector Up=HeadDelta.RotateVector(FVector::UpVector);
    for(int32 S=0;S<2;++S) {
        const bool ValidBoth=!LidUpperDelta[0].IsNearlyZero() && !LidUpperDelta[1].IsNearlyZero();
        if(ValidBoth && !bRawSourceReady) {
            OffsetBone(UpperLid[S],HeadDelta.RotateVector(LidUpperDelta[S])*Blink);
            OffsetBone(LowerLid[S],HeadDelta.RotateVector(LidLowerDelta[S])*Blink);
        }
        const double Expression=CheckingPhone?-.12:Profile==0?(WaitingAtTill?.16:.085):Profile==3?.09:Profile==2?(WaitingAtTill?.075:.03):.035;
        OffsetBone(Brow[S],Up*((Expression+.018*FMath::Sin(Time*1.1+S*.8))/Scale));
        const double Mouth=Profile==2?(WaitingAtTill?.085:.012):Profile==3?(WaitingAtTill?.07:.025):-.035;
        if(!bRawSourceReady) OffsetBone(MouthCorner[S],Up*((Mouth+.012*FMath::Sin(Time*.9))/Scale));
        if(Component.IsValidIndex(Eye[S])) {
            FTransform E=Component[Eye[S]];
            const double Dart=Profile==0?.045*FMath::Sin(Time*2.3):.015*FMath::Sin(Time*1.1);
            const FQuat Q(Up,Dart);
            E.SetRotation((Q*E.GetRotation()).GetNormalized());
            Local[Eye[S]]=Parents[Eye[S]]==INDEX_NONE?E:E.GetRelativeTransform(Component[Parents[Eye[S]]]);
            Rebuild();
        }
    }
}

void ANightShiftHuman::OrientHand(int32 S,FVector FingerDirection,FVector PalmNormal,double Weight) {
    if(CustomerProfile==2) {
        const FVector Fore=(Component[Hand[S]].GetLocation()-Component[Elbow[S]].GetLocation()).GetSafeNormal();
        const FVector Desired=FingerDirection.GetSafeNormal();
        if(!Fore.IsNearlyZero() && !Desired.IsNearlyZero()) {
            const double Angle=FMath::Acos(FMath::Clamp(FVector::DotProduct(Fore,Desired),-1.0,1.0));
            constexpr double MaxWrist=.82;
            if(Angle>MaxWrist) {
                const FQuat Swing=FQuat::FindBetweenNormals(Fore,Desired);
                FingerDirection=FQuat::Slerp(FQuat::Identity,Swing,MaxWrist/Angle).RotateVector(Fore);
            }
        }
        PalmNormal=(PalmNormal-FingerDirection*FVector::DotProduct(PalmNormal,FingerDirection)).GetSafeNormal();
        if(PalmNormal.IsNearlyZero()) PalmNormal=-Right*(S==0?-1.0:1.0);
    }
    const FQuat Source=FRotationMatrix::MakeFromXZ(RestFingerAxis[S],RestPalmNormal[S]).ToQuat();
    const FQuat Dest=FRotationMatrix::MakeFromXZ(FingerDirection,PalmNormal).ToQuat();
    FTransform W=Component[Hand[S]];
    W.SetRotation(FQuat::Slerp(W.GetRotation(),(Dest*Source.Inverse()).GetNormalized(),Weight).GetNormalized());
    Local[Hand[S]]=W.GetRelativeTransform(Component[Parents[Hand[S]]]);
    Rebuild();
}
FTransform ANightShiftHuman::GripFrame(int32 Side) const {
    const int32 S=FMath::Clamp(Side,0,1);
    if(!Component.IsValidIndex(Hand[S])) return GetActorTransform();
    const FQuat Q=Component[Hand[S]].GetRotation();
    const FQuat LocalFrame=FRotationMatrix::MakeFromXZ(Q.RotateVector(RestFingerAxis[S]),Q.RotateVector(RestPalmNormal[S])).ToQuat();
    return FTransform(GetActorQuat()*LocalFrame,PalmWorld(S));
}

int32 ANightShiftHuman::FindFaceBone(int32 S,const TArray<FString>& Aliases) const {
    if(!Model) return INDEX_NONE;
    const auto& Ref=Model->GetRefSkeleton();
    auto Norm=[](FString N){N.ToLowerInline();N.ReplaceInline(TEXT("_"),TEXT(""));N.ReplaceInline(TEXT(" "),TEXT(""));N.ReplaceInline(TEXT("-"),TEXT(""));return N;};
    const FString Side=S==0?TEXT("l"):TEXT("r");
    const FString Long=S==0?TEXT("left"):TEXT("right");
    for(const FString& Raw:Aliases) {
        const FString Alias=Norm(Raw);
        for(int32 I=0;I<Ref.GetNum();++I) {
            const FString Name=Norm(Ref.GetBoneName(I).ToString());
            if(Name.Contains(TEXT("nub"))||Name.Contains(TEXT("end"))) continue;
            if(Name.EndsWith(Side+Alias)||Name.EndsWith(Long+Alias)||Name.EndsWith(Alias+Side)||Name.EndsWith(Alias+Long)) return I;
        }
    }
    return INDEX_NONE;
}

FVector ANightShiftHuman::WristWorld(int32 Side) const {
    const int32 S=FMath::Clamp(Side,0,1);
    return Component.IsValidIndex(Hand[S])?GetActorTransform().TransformPosition(Component[Hand[S]].GetLocation()):GetActorLocation();
}

bool ANightShiftHuman::LoadMotion(int32 Profile,const TCHAR* Kind,FMotionClip& Out) {
    Out=FMotionClip{};
    const FString Path=FPaths::ProjectSavedDir()/(Profile==2?TEXT("ElegantMotionV6"):TEXT("MotionClips"))/FString::Printf(TEXT("%d_%s.txt"),Profile,Kind);
    TArray<FString> Lines;
    if(!FFileHelper::LoadFileToStringArray(Lines,*Path)||Lines.Num()<3) return false;
    const int32 Count=FCString::Atoi(*Lines[0]);
    if(Count<2||Count>240||Lines.Num()!=Count+2) return false;
    TArray<FString> Names; Lines[1].ParseIntoArray(Names,TEXT("|"),true);
    if(Names.Num()<14||Names.Num()>100) return false;
    for(const FString& Name:Names) {
        const int32 I=Model->GetRefSkeleton().FindBoneIndex(FName(*Name));
        if(I==INDEX_NONE) return false;
        Out.Bones.Add(I);
    }
    for(int32 F=0;F<Count;++F) {
        TArray<FString> Values; Lines[F+2].ParseIntoArray(Values,TEXT(","),true);
        if(Values.Num()!=Names.Num()*4){Out=FMotionClip{};return false;}
        for(int32 B=0;B<Names.Num();++B) {
            FQuat Q(FCString::Atod(*Values[B*4]),FCString::Atod(*Values[B*4+1]),FCString::Atod(*Values[B*4+2]),FCString::Atod(*Values[B*4+3]));
            if(Q.ContainsNaN()||Q.SizeSquared()<.1){Out=FMotionClip{};return false;}
            Out.Rotations.Add(Q.GetNormalized());
        }
    }
    Out.Frames=Count;
    UE_LOG(LogTemp,Display,TEXT("NightShift: native %s motion ready for customer %d"),Kind,Profile);
    return Out.Ready();
}
void ANightShiftHuman::SampleMotion(const FMotionClip& Clip,double Phase,double Weight) {
    if(!Clip.Ready()||Weight<=0) return;
    const double P=(Phase-static_cast<double>(FMath::FloorToInt(Phase)))*Clip.Frames;
    const int32 A=FMath::FloorToInt(P), B=(A+1)%Clip.Frames;
    for(int32 J=0;J<Clip.Bones.Num();++J) {
        const int32 I=Clip.Bones[J];
        if(!Local.IsValidIndex(I)) continue;
        const FQuat Q=FQuat::Slerp(Clip.Rotations[A*Clip.Bones.Num()+J],Clip.Rotations[B*Clip.Bones.Num()+J],P-A);
        Local[I].SetRotation(FQuat::Slerp(Local[I].GetRotation(),Q,FMath::Clamp(Weight,0.0,1.0)).GetNormalized());
    }
}

void ANightShiftHuman::CurlBusinessHand(int32 S,bool Phone,float Weight,float Time) {
    // Use each phalanx's actual child direction and the hand's anatomical
    // palm normal. The old arbitrary local X curl caused bent/splayed fingers.
    const auto& Ref=Model->GetRefSkeleton();
    for(int32 I=0;I<Local.Num();++I) {
        int32 Ancestor=Parents[I];
        while(Ancestor!=INDEX_NONE && Ancestor!=Hand[S]) Ancestor=Parents[Ancestor];
        if(Ancestor!=Hand[S]) continue;
        const FString Name=Ref.GetBoneName(I).ToString().ToLower();
        if((!Name.Contains(TEXT("finger"))&&!Name.Contains(TEXT("thumb")))||Name.Contains(TEXT("nub"))||Name.Contains(TEXT("end"))) continue;
        int32 Child=INDEX_NONE;
        for(int32 J=I+1;J<Parents.Num();++J) if(Parents[J]==I){Child=J;break;}
        if(Child==INDEX_NONE)continue;
        const FVector Along=(Component[Child].GetLocation()-Component[I].GetLocation()).GetSafeNormal();
        const FVector Palm=Component[Hand[S]].GetRotation().RotateVector(RestPalmNormal[S]);
        const FVector Axis=FVector::CrossProduct(Along,Palm).GetSafeNormal();
        if(Axis.IsNearlyZero())continue;
        const bool ThumbBone=Name.Contains(TEXT("finger0"))||Name.Contains(TEXT("thumb"));
        // Curl the four fingers around the narrow edge; thumb remains opposed.
        const bool BaseJoint=Parents[I]==Hand[S];
        const double Angle=Phone?(ThumbBone?(BaseJoint?.38:.22+.12*FMath::Sin(Time*5.2)):(BaseJoint?.86:.72)):(ThumbBone?.20:.42);
        FTransform T=Component[I];
        T.SetRotation((FQuat(Axis,Angle*Weight)*T.GetRotation()).GetNormalized());
        Local[I]=T.GetRelativeTransform(Component[Parents[I]]);
        Rebuild();
    }
}

FTransform ANightShiftHuman::PhoneFrame() const {
    const FTransform Grip=GripFrame(1);
    const FVector Long=Grip.GetUnitAxis(EAxis::X);
    const FVector Normal=Grip.GetUnitAxis(EAxis::Z);
    const FVector Across=Grip.GetUnitAxis(EAxis::Y);
    // Verified against the original Business_Male_01 vertices and joints:
    // portrait length follows the knuckles, width follows the finger chain.
    if(CustomerProfile==2) {
        const FVector Center=Grip.GetLocation()-Across*1.0+Normal*1.9;
        return FTransform(FRotationMatrix::MakeFromZY(Across,-Normal).ToQuat(),Center);
    }
    const FVector Center=Grip.GetLocation()+Normal*1.35+Long*1.8;
    return FTransform(FRotationMatrix::MakeFromZY(Long,-Normal).ToQuat(),Center);
}

void ANightShiftHuman::CalibrateDigits() {
    // Official 3ds Max Biped names: R Finger0, R Finger01, R Finger02,
    // R Finger1, R Finger11, R Finger12, etc. Do not rely on arbitrary
    // descendants or local X directions to define a grip.
    for(int32 S=0;S<2;++S) for(int32 D=0;D<5;++D) for(int32 J=0;J<3;++J) {
        const FString Side=S==0?TEXT("l"):TEXT("r");
        const FString Suffix=Side+TEXT("finger")+FString::FromInt(D)+(J==0?FString():FString::FromInt(J));
        const int32 I=Find(Suffix);
        Digits[S][D][J]=I;
        DigitFlexAxis[S][D][J]=FVector::ZeroVector;
        if(!RestComponent.IsValidIndex(I)) continue;
        int32 Child=INDEX_NONE;
        for(int32 K=I+1;K<Parents.Num();++K) if(Parents[K]==I){Child=K;break;}
        FVector Along;
        if(RestComponent.IsValidIndex(Child)) Along=RestComponent[Child].GetLocation()-RestComponent[I].GetLocation();
        else if(Parents[I]!=INDEX_NONE) Along=RestComponent[I].GetLocation()-RestComponent[Parents[I]].GetLocation();
        Along=Along.GetSafeNormal();
        const FVector Palm=RestComponent[Hand[S]].GetRotation().RotateVector(RestPalmNormal[S]);
        const FVector Axis=FVector::CrossProduct(Along,Palm).GetSafeNormal();
        DigitFlexAxis[S][D][J]=RestComponent[I].GetRotation().UnrotateVector(Axis);
    }
    if(CustomerProfile==2) {
        int32 Found=0;
        for(int32 D=0;D<5;++D)for(int32 J=0;J<3;++J)if(Digits[1][D][J]!=INDEX_NONE)++Found;
        UE_LOG(LogTemp,Display,TEXT("Elegant V6: recognized %d/15 right finger joints"),Found);
    }
}

FVector ANightShiftHuman::DigitTipWorld(int32 D) const {
    const int32 I=Digits[1][D][2];
    if(!Component.IsValidIndex(I)) return GetActorLocation();
    if(bRawSourceReady && D>=0 && D<5 && bSourceTip[D]) return GetActorTransform().TransformPosition(Component[I].TransformPosition(SourceTip[D]));
    for(int32 J=I+1;J<Parents.Num();++J)
        if(Parents[J]==I) return GetActorTransform().TransformPosition(Component[J].GetLocation());
    const int32 P=Digits[1][D][1];
    if(!Component.IsValidIndex(P)) return GetActorTransform().TransformPosition(Component[I].GetLocation());
    // Distal phalanx has no end marker on some Biped meshes.
    const FVector Prev=RestComponent[I].GetLocation()-RestComponent[P].GetLocation();
    const FVector LocalDir=RestComponent[I].GetRotation().UnrotateVector(Prev*.65);
    return GetActorTransform().TransformPosition(Component[I].TransformPosition(LocalDir));
}
void ANightShiftHuman::CalibratePhoneContact() {
    bPhoneContactReady=false;
    for(int32 D=0;D<5;++D)for(int32 J=0;J<3;++J)
        if(!Rest.IsValidIndex(Digits[1][D][J])||DigitFlexAxis[1][D][J].IsNearlyZero()) {
            UE_LOG(LogTemp,Warning,TEXT("Elegant E5: phone contact solver unavailable, missing digit %d joint %d"),D,J);return;
        }
    Local=Rest; Rebuild();
    const FTransform Phone=PhoneFrame();
    const double Initial[5][3]={{.35,.35,.20},{.45,.65,.30},{.45,.65,.30},{.45,.65,.30},{.45,.65,.30}};
    double ErrorSum=0;
    for(int32 D=0;D<5;++D) {
        const int32 Base=Digits[1][D][0];
        const double BaseZ=Phone.InverseTransformPosition(GetActorTransform().TransformPosition(Component[Base].GetLocation())).Z;
        const double Height=FMath::Clamp(BaseZ-(D==0?.8:0.0),-5.3,5.3);
        // Opposed edges, at each finger's own height, on the screen side.
        const FVector Target(D==0?-2.25:3.20,D==0?-.63:-.48,Height);
        double A[4]={Initial[D][0],Initial[D][1],Initial[D][2],0.0};
        const FVector Palm=RestComponent[Hand[1]].GetRotation().RotateVector(RestPalmNormal[1]);
        const FVector SpreadAxis=RestComponent[Base].GetRotation().UnrotateVector(Palm);
        auto Apply=[&](){
            for(int32 J=0;J<3;++J) {
                const int32 I=Digits[1][D][J];
                FQuat Q=FQuat(DigitFlexAxis[1][D][J],A[J]);
                if(J==0) Q=FQuat(SpreadAxis,A[3])*Q;
                Local[I].SetRotation((Rest[I].GetRotation()*Q).GetNormalized());
            }
            Rebuild();
        };
        auto Score=[&](){
            Apply();
            const FVector Tip=Phone.InverseTransformPosition(DigitTipWorld(D));
            double Cost=FVector::DistSquared(Tip,Target);
            // Penalize joints or segment centers buried inside the phone.
            FVector P=Phone.InverseTransformPosition(GetActorTransform().TransformPosition(Component[Base].GetLocation()));
            for(int32 J=1;J<=3;++J) {
                const FVector Q=J==3?Tip:Phone.InverseTransformPosition(GetActorTransform().TransformPosition(Component[Digits[1][D][J]].GetLocation()));
                for(double T:{.25,.5,.75,1.0}) {
                    const FVector X=FMath::Lerp(P,Q,T);
                    const double Pen=FMath::Min3(3.35-FMath::Abs(X.X),.65-FMath::Abs(X.Y),6.4-FMath::Abs(X.Z));
                    if(Pen>0)Cost+=80.0*Pen*Pen;
                }
                P=Q;
            }
            return Cost+.25*A[3]*A[3];
        };
        double Best=Score();
        for(double Step:{.40,.20,.10,.045}) for(int32 Iter=0;Iter<3;++Iter) {
            for(int32 J=0;J<4;++J) {
                const double Old=A[J];
                double Choice=Old;
                for(double Sign:{-1.0,1.0}) {
                    A[J]=FMath::Clamp(Old+Sign*Step,J==3?-.40:-.15,J==3?.40:J==0?1.45:1.75);
                    const double Cost=Score();
                    if(Cost<Best){Best=Cost;Choice=A[J];}
                }
                A[J]=Choice;
            }
        }
        Apply();
        ErrorSum+=FVector::Dist(Phone.InverseTransformPosition(DigitTipWorld(D)),Target);
        for(int32 J=0;J<3;++J) PhoneJointPose[D][J]=Local[Digits[1][D][J]].GetRotation();
    }
    Local=Rest;Rebuild();
    bPhoneContactReady=true;
    UE_LOG(LogTemp,Display,TEXT("Elegant E6: calibrated 5 phone contacts, mean skin-tip target error %.2f cm"),ErrorSum/5.0);
}
void ANightShiftHuman::PosePhoneGrip(float Weight,float Time) {
    const double Flex[5][3]={{.46,.42,.23},{.72,.92,.44},{.84,1.02,.52},{.91,1.08,.57},{.97,1.12,.60}};
    for(int32 D=0;D<5;++D)for(int32 J=0;J<3;++J) {
        const int32 I=Digits[1][D][J];
        const FVector Axis=DigitFlexAxis[1][D][J];
        if(!Local.IsValidIndex(I)||Axis.IsNearlyZero())continue;
        const double Motion=D==0&&J==1?.035*FMath::Sin(Time*5.2):0.0;
        FQuat Closed=bPhoneContactReady?PhoneJointPose[D][J]:(Rest[I].GetRotation()*FQuat(Axis,Flex[D][J])).GetNormalized();
        Closed=(Closed*FQuat(Axis,Motion)).GetNormalized();
        Local[I].SetRotation(FQuat::Slerp(Rest[I].GetRotation(),Closed,Weight).GetNormalized());
    }
    Rebuild();
}
