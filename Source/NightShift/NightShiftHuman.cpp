#include "NightShiftHuman.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"

ANightShiftHuman::ANightShiftHuman() {
    Body=CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("HumanBody"));
    SetRootComponent(Body);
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
    Model=LoadObject<USkeletalMesh>(nullptr,*Path);
    if(!Model) return false;
    const auto& Ref=Model->GetRefSkeleton();
    Rest=Ref.GetRefBonePose();
    if(Rest.IsEmpty()) return false;
    Parents.SetNum(Rest.Num()); Component.SetNum(Rest.Num());
    for(int32 I=0;I<Rest.Num();++I) Parents[I]=Ref.GetParentIndex(I);
    Head=Find(TEXT("head"));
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
        UpperLid[S]=Find(Side+TEXT("eyeblinktop"));
        if(UpperLid[S]==INDEX_NONE) UpperLid[S]=Find(Side+TEXT("upperlid"));
        LowerLid[S]=Find(Side+TEXT("eyeblinkbottom"));
        if(LowerLid[S]==INDEX_NONE) LowerLid[S]=Find(Side+TEXT("lowerlid"));
        Brow[S]=Find(Side+TEXT("eyebrow"));
        if(Brow[S]==INDEX_NONE) Brow[S]=Find(Side+TEXT("eyebrowmiddle"));
        Eye[S]=Find(Side+TEXT("eye"));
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
    Body->SetSkinnedAssetAndUpdate(Model.Get(),true);
    if(Body->BoneSpaceTransforms.Num()!=Rest.Num()) return false;
    Body->SetRelativeScale3D(FVector(Scale));
    UE_LOG(LogTemp,Display,TEXT("NightShift: loaded skinned human %s (%d bones), eyelid indices L=%d/%d R=%d/%d"),*Path,Rest.Num(),UpperLid[0],LowerLid[0],UpperLid[1],LowerLid[1]);
    if(UpperLid[0]==INDEX_NONE || UpperLid[1]==INDEX_NONE) UE_LOG(LogTemp,Warning,TEXT("NightShift: avatar lacks recognized facial eyelid bones; visual blinking needs facial rig asset."));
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
    Body->BoneSpaceTransforms=Local;
    Body->RefreshBoneTransforms(nullptr);
    Body->MarkRenderDynamicDataDirty();
}

FVector ANightShiftHuman::PalmWorld(int32 Side) const {
    const int32 S=FMath::Clamp(Side,0,1);
    if(!Component.IsValidIndex(Hand[S])) return GetActorLocation();
    const FVector Wrist=Component[Hand[S]].GetLocation();
    FVector Palm=Wrist;
    if(Component.IsValidIndex(Finger[S])) Palm=FMath::Lerp(Wrist,Component[Finger[S]].GetLocation(),.65);
    else if(Component.IsValidIndex(Elbow[S])) Palm+= (Wrist-Component[Elbow[S]].GetLocation()).GetSafeNormal()*(4.0/Scale);
    return GetActorTransform().TransformPosition(Palm);
}
void ANightShiftHuman::PoseHands(FVector Ground,float Yaw,float Cycle,bool Walking,bool UseLeft,FVector LeftTarget,bool UseRight,FVector RightTarget,bool Reaching,float IdleTime,int32 Profile,float Gait,bool LookAt,FVector LookTarget,bool Running,float DeltaTime,bool CheckingPhone,bool WaitingAtTill) {
    if(!Model || Body->BoneSpaceTransforms.Num()!=Rest.Num()) return;
    const double Bob=FMath::Abs(FMath::Sin(Cycle))*(Running?3.5:Profile==2?.85:Profile==3?1.2:2.1)*Gait;
    ReachBlend=FMath::FInterpTo(ReachBlend,Reaching?1.f:0.f,DeltaTime,7.f);
    SetActorLocationAndRotation(Ground+FVector(0,0,FloorOffset+Bob),FRotator(0,Yaw-ForwardYaw,0));
    Local=Rest; Rebuild();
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
        Solve(Thigh[S],Knee[S],Foot[S],FootTarget,Forward);
        // Keep the shoe oriented to the floor during stance; lift the toe in swing.
        FTransform FootPose=Component[Foot[S]];
        FootPose.SetRotation((FQuat(Right,-.12*FMath::Sin(Swing*PI)*Gait)*RestComponent[Foot[S]].GetRotation()).GetNormalized());
        Local[Foot[S]]=FootPose.GetRelativeTransform(Component[Parents[Foot[S]]]);
        Rebuild();
        const FVector Shoulder=Component[Arm[S]].GetLocation();
        FVector Wrist=Shoulder+Right*Cm(Side*5.0)+Forward*Cm(-Step*(Running?25.0:17.0)+3.0)-FVector(0,0,Cm(48.0));
        // Keep each arm on its own side. Smooth targets, not the skeleton's
        // limb lengths. Avoid crossing the sternum or hyperextending elbows.
        HandBlend[S]=FMath::FInterpTo(HandBlend[S],Use[S]?1.f:0.f,DeltaTime,10.f);
        if(Use[S]) {
            FVector Wanted=GetActorTransform().InverseTransformPosition(Targets[S])-Forward*Cm(3);
            const FVector Chest=Spine!=INDEX_NONE?Component[Spine].GetLocation():Shoulder-Right*Cm(Side*17);
            const double Lateral=FVector::DotProduct(Wanted-Chest,Right)*Side;
            if(Lateral<Cm(5.5)) Wanted+=Right*Side*(Cm(5.5)-Lateral);
            const double Ahead=FVector::DotProduct(Wanted-Shoulder,Forward);
            if(Ahead<Cm(-7)) Wanted+=Forward*(Cm(-7)-Ahead);
            if(HandBlend[S]<.1f || HandGoal[S].IsNearlyZero()) HandGoal[S]=Wrist;
            HandGoal[S]=FMath::VInterpTo(HandGoal[S],Wanted,DeltaTime,18.f);
        }
        Wrist=FMath::Lerp(Wrist,HandGoal[S],static_cast<double>(HandBlend[S]));
        const FVector Pole=Right*Side*.85-FVector::UpVector*.65-Forward*.18;
        Solve(Arm[S],Elbow[S],Hand[S],Wrist,Pole);
        // Limit wrist orientation to a small correction instead of rotating
        // it 180 degrees toward an arbitrary axis.
        if(Use[S] && Component.IsValidIndex(Finger[S])) {
            const FVector Origin=Component[Hand[S]].GetLocation();
            const FVector Old=(Component[Finger[S]].GetLocation()-Origin).GetSafeNormal();
            const FVector Desired=(Forward*.85-FVector::UpVector*(CheckingPhone?.15:.40)).GetSafeNormal();
            if(!Old.IsNearlyZero()) {
                FQuat Q=FQuat::FindBetweenNormals(Old,Desired);
                Q=FQuat::Slerp(FQuat::Identity,Q,.35).GetNormalized();
                FTransform T=Component[Hand[S]];
                T.SetRotation((Q*T.GetRotation()).GetNormalized());
                Local[Hand[S]]=T.GetRelativeTransform(Component[Parents[Hand[S]]]);
                Rebuild();
            }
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
                const FVector Axis=Rest[I].GetRotation().UnrotateVector(FVector::UpVector);
                const double Curl=CheckingPhone?(IsThumb?.08+.055*FMath::Sin(IdleTime*7.0):.08):.13;
                Local[I].SetRotation((Rest[I].GetRotation()*FQuat(Axis,Side*Curl*HandBlend[S])).GetNormalized());
            }
            Rebuild();
        }
    }
    if(Head!=INDEX_NONE) {
        double Look=Profile==0?.28*FMath::Sin(IdleTime*1.25)+.09*FMath::Sin(IdleTime*2.7):Profile==3?.07*FMath::Sin(IdleTime*.65):.025*FMath::Sin(IdleTime*.5);
        double Tilt=Reaching?.11:0.0;
        if(LookAt) {
            const FVector D=(GetActorTransform().InverseTransformPosition(LookTarget)-Component[Head].GetLocation()).GetSafeNormal();
            Look=FMath::Clamp(FMath::Atan2(FVector::DotProduct(D,Right),FVector::DotProduct(D,Forward)),-.85,.85);
            Tilt=FMath::Clamp(-FMath::Asin(FMath::Clamp(D.Z,-1.0,1.0)),-.65,.65);
        }
        SmoothedLook=FMath::FInterpTo(SmoothedLook,static_cast<float>(Look),DeltaTime,5.f);
        SmoothedTilt=FMath::FInterpTo(SmoothedTilt,static_cast<float>(Tilt),DeltaTime,5.f);
        const FQuat Q(FVector::UpVector,SmoothedLook);
        FTransform T=Component[Head];
        T.SetRotation((FQuat(Right,SmoothedTilt)*Q*T.GetRotation()).GetNormalized());
        Local[Head]=Parents[Head]==INDEX_NONE?T:T.GetRelativeTransform(Component[Parents[Head]]);
    }
    Rebuild();
    PoseFace(IdleTime,Profile,CheckingPhone,WaitingAtTill);
    Body->BoneSpaceTransforms=Local;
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
    if(Time>BlinkStart+BlinkDuration) {
        BlinkStart=Time+FaceRandom.FRandRange(Profile==0?1.8f:2.5f,Profile==3?5.2f:4.8f);
        BlinkDuration=FaceRandom.FRandRange(.16f,.24f);
    }
    const float Elapsed=Time-BlinkStart;
    const float Blink=bBlinkSuppressed||Elapsed<0.f||Elapsed>BlinkDuration?0.f:
        (Elapsed<BlinkDuration*.42f?FMath::SmoothStep(0.f,BlinkDuration*.42f,Elapsed):
         1.f-FMath::SmoothStep(BlinkDuration*.42f,BlinkDuration,Elapsed));
    const FQuat HeadDelta=(Component[Head].GetRotation()*RestComponent[Head].GetRotation().Inverse()).GetNormalized();
    const FVector Up=HeadDelta.RotateVector(FVector::UpVector);
    for(int32 S=0;S<2;++S) {
        double Gap=0.75/Scale;
        if(Component.IsValidIndex(UpperLid[S]) && Component.IsValidIndex(LowerLid[S])) {
            const double Measured=FMath::Abs(FVector::DotProduct(RestComponent[UpperLid[S]].GetLocation()-RestComponent[LowerLid[S]].GetLocation(),FVector::UpVector));
            Gap=FMath::Clamp(Measured,.35/Scale,1.35/Scale);
        }
        OffsetBone(UpperLid[S],-Up*(Gap*.80*Blink));
        OffsetBone(LowerLid[S],Up*(Gap*.20*Blink));
        const double Expression=CheckingPhone?-.055:Profile==0?(WaitingAtTill?.10:.055):Profile==3?.065:.02;
        OffsetBone(Brow[S],Up*((Expression+.018*FMath::Sin(Time*1.1+S*.8))/Scale));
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
