#include "NightShiftHuman.h"
#include "ShiftRules.h"
#include "StoreLayout.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"
#include "Math/RotationMatrix.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace {
const FVector PhoneOffset(4.4425,3.9145,3.4208);
const FQuat PhoneMount=FRotationMatrix::MakeFromZY(FVector::RightVector,-FVector::UpVector).ToQuat()*
    FQuat::MakeFromRotationVector(FVector(-.2892,.3341,-.4845));
}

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
    if(!Model || !Model->GetSkeleton()) return false;
    const auto& Ref=Model->GetRefSkeleton();
    Rest=Ref.GetRefBonePose();
    if(Rest.IsEmpty()) return false;
    Parents.SetNum(Rest.Num()); Component.SetNum(Rest.Num());
    for(int32 I=0;I<Rest.Num();++I) Parents[I]=Ref.GetParentIndex(I);
    CustomerProfile=Profile;
    Head=Find(TEXT("head"));
    Jaw=Find(TEXT("mjaw"));
    LowerLip=Find(TEXT("mbottomlip"));
    UpperLip=Find(TEXT("mupperlip"));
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
        Toe[S]=Find(Side+TEXT("toe0"));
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
        {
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
        if(Component.IsValidIndex(Thumb[S])) {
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
    if(Profile==3) { FitGlasses(); AddWeddingBand(Body); }
    if(Profile==2) {
        if(!InitRawSource()) return false;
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
void ANightShiftHuman::FitGlasses() {
    if(!RestComponent.IsValidIndex(Eye[0]) || !RestComponent.IsValidIndex(Eye[1])) return;
    Glasses=NewObject<UProceduralMeshComponent>(this);
    Glasses->SetupAttachment(Body,Model->GetRefSkeleton().GetBoneName(Head));
    Glasses->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Glasses->RegisterComponent();
    const FVector Mid=(RestComponent[Eye[0]].GetLocation()+RestComponent[Eye[1]].GetLocation())*.5;
    const FTransform Anchor(FRotationMatrix::MakeFromXZ(Forward,FVector::UpVector).ToQuat(),Mid,FVector(1./Scale));
    Glasses->SetRelativeTransform(Anchor.GetRelativeTransform(RestComponent[Head]));
    TArray<FVector> Points,Normals;
    TArray<int32> Indices;
    auto Wire=[&](const TArray<FVector>& Curve,double Radius) {
        constexpr int32 Sides=8;
        for(int32 Ring=0;Ring<Curve.Num();++Ring) {
            const FVector Along=(Curve[FMath::Min(Curve.Num()-1,Ring+1)]-Curve[FMath::Max(0,Ring-1)]).GetSafeNormal();
            const FVector Across=FVector::CrossProduct(Along,FMath::Abs(Along.X)>.9?FVector::UpVector:FVector::ForwardVector).GetSafeNormal();
            const FVector Axis=FVector::CrossProduct(Along,Across);
            const int32 Base=Points.Num();
            for(int32 Slice=0;Slice<Sides;++Slice) {
                const double Angle=2*PI*Slice/Sides;
                const FVector Normal=Across*FMath::Cos(Angle)+Axis*FMath::Sin(Angle);
                Normals.Add(Normal);
                Points.Add(Curve[Ring]+Normal*Radius);
                if(Ring) {
                    const int32 Here=Base+Slice, Next=Base+(Slice+1)%Sides;
                    Indices.Append({Here-Sides,Here,Next,Here-Sides,Next,Next-Sides});
                }
            }
        }
    };
    for(int32 Side:{-1,1}) {
        TArray<FVector> Rim;
        for(int32 Step=0;Step<=36;++Step) {
            const double Angle=2*PI*Step/36;
            Rim.Add({2.27-.24*FMath::Cos(Angle),Side*(3.52+2.67*FMath::Cos(Angle)),-.52+1.94*FMath::Sin(Angle)});
        }
        Wire(Rim,.105);
        Wire({{2.03,Side*6.18,-.52},{1.82,Side*6.86,-.38},{-4.9,Side*7.52,.23},{-7.9,Side*7.45,-1.45}},.125);
    }
    Wire({{2.51,-.89,-.29},{2.63,-.52,.02},{2.67,0,.12},{2.63,.52,.02},{2.51,.89,-.29}},.116);
    Glasses->CreateMeshSection_LinearColor(0,Points,Indices,Normals,{},{},{},false);
    auto* BaseMat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if(auto* Brass=Glasses->CreateDynamicMaterialInstance(0,BaseMat))
        Brass->SetVectorParameterValue(TEXT("Color"),FLinearColor(.32f,.16f,.055f));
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
    {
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
    const bool NativeWalk=WalkClip.Ready();
    const double Bob=FMath::Square(FMath::Sin(Cycle))*(Running?3.5:NativeWalk?0.0:Profile==3?1.2:2.1)*Gait;
    ReachBlend=FMath::FInterpTo(ReachBlend,Reaching?1.f:0.f,DeltaTime,7.f);
    Local=Rest;
    const bool NativeIdle=IdleClip.Ready();
    const bool Elegant=Profile==2;
    if(NativeIdle) SampleMotion(IdleClip,FMath::Fmod(static_cast<double>(IdleTime)*.15,1.0),1.0);
    const bool ShortSteps=Profile==3 && !Running;
    if(ShortSteps) {
        RegularGait.Update(Ground,Yaw,DeltaTime);
        if(NativeWalk) SampleMotion(WalkClip,RegularGait.MotionPhase,Gait*.64);
    } else if(NativeWalk) SampleMotion(WalkClip,Cycle/(2.0*PI),Gait);
    Rebuild();
    const bool Use[2]={UseLeft,UseRight};
    const FVector Targets[2]={LeftTarget,RightTarget};
    auto Cm=[this](double V){return V/Scale;};
    const double Stride=Running?135.0:Profile==0?122.0:110.0;
    const double BaseStance=Running?.46:.60;
    const FTransform Plant[2]={Component[Foot[0]],Component[Foot[1]]};
    const double Pulse=FShiftRules::BreathingPhase(IdleTime,Profile);
    const double Breath=(.71*FMath::Sin(Pulse)+.13*FMath::Sin(Pulse*2-.5))*(1-.45*Gait);
    const bool Nervous=Anxious && WaitingAtTill;
    const double Tension=Anxious && !Running?1.-.75*ReachBlend:0.;
    const double Check=ShoulderCheck;
    // Transfer weight, rotate chest and tilt the upper body before solving arms.
    if(Pelvis!=INDEX_NONE) {
        FTransform Hip=Component[Pelvis];
        const double Sway=ShortSteps?RegularGait.WeightShift:NativeWalk?1.15*FMath::Sin(Cycle-.95)*Gait:-1.45*FMath::Sin(Cycle)*Gait;
        const double Dip=ShortSteps?Gait*(3.25-RegularGait.Lowering):0.;
        Hip.AddToTranslation(Right*Cm(Sway)+FVector(0,0,Cm(-.4-Dip)));
        Local[Pelvis]=Parents[Pelvis]==INDEX_NONE?Hip:Hip.GetRelativeTransform(Component[Parents[Pelvis]]);
        Rebuild();
    }
    double GroundOffset=FloorOffset+Bob;
    if(NativeWalk && !Running && !SoleVertices.IsEmpty()) {
        double Lowest=TNumericLimits<double>::Max();
        for(int32 Index:SoleVertices) {
            const auto& Vertex=SourceVertices[Index];
            double Height=0;
            for(const auto& Influence:Vertex.Weights) {
                const int32 Bone=Influence.Bone;
                const FVector Point=RestComponent[Bone].InverseTransformPosition(Vertex.RestPosition);
                Height+=Component[Bone].TransformPosition(Point).Z*Influence.Weight;
            }
            Lowest=FMath::Min(Lowest,Height);
        }
        GroundOffset+=FMath::Clamp(-Lowest*Scale-FloorOffset,-7.0,7.0);
    }
    SetActorLocationAndRotation(Ground+FVector(0,0,GroundOffset),FRotator(0,Yaw-ForwardYaw,0));
    if((VaultLoad>0 || VaultAir>0) && Pelvis!=INDEX_NONE) {
        FTransform Hip=Component[Pelvis];
        Hip.AddToTranslation((-Forward*4.-FVector::UpVector*13.)*Cm(VaultLoad));
        const double Pitch=1.30*FMath::SmoothStep(0.f,.87f,VaultAir);
        Hip.SetRotation((FQuat(Right,Pitch)*Hip.GetRotation()).GetNormalized());
        Local[Pelvis]=Parents[Pelvis]==INDEX_NONE?Hip:Hip.GetRelativeTransform(Component[Parents[Pelvis]]);
        Rebuild();
        for(int S=0;S<2;++S) {
            if(VaultAir<=0) {
                Solve(Thigh[S],Knee[S],Foot[S],Plant[S].GetLocation(),Forward+Right*(S?.15:-.15));
            } else {
                // Fold both legs behind the hips to clear the counter.
                FTransform Shin=Component[Knee[S]];
                const double Fold=FMath::SmoothStep(0.f,.57f,VaultAir)*(S?.97:1.26);
                Shin.SetRotation((FQuat(Right,Fold)*Shin.GetRotation()).GetNormalized());
                Local[Knee[S]]=Shin.GetRelativeTransform(Component[Parents[Knee[S]]]);
                Rebuild();
            }
        }
    }
    if(Extension>0 && Pelvis!=INDEX_NONE) {
        const double Sign=GripSide==0?-1.:1.;
        OffsetBone(Pelvis,Forward*Cm(3.1*Extension-5*Crouch)+Right*Cm(2*Sign*Extension)-FVector::UpVector*Cm(2.2*Extension+16*Crouch));
        if(!ShortSteps) for(int32 Leg=0;Leg<2;++Leg) {
            Solve(Thigh[Leg],Knee[Leg],Foot[Leg],Plant[Leg].GetLocation(),Forward+Right*(Leg==0?-.16:.16));
            FTransform Shoe=Component[Foot[Leg]];
            Shoe.SetRotation(Plant[Leg].GetRotation());
            Local[Foot[Leg]]=Shoe.GetRelativeTransform(Component[Parents[Foot[Leg]]]);
            Rebuild();
        }
    }
    if(ShortSteps) PlantRegularFeet(Yaw);
    if(Spine!=INDEX_NONE) {
        double Lean=(Running?.17:Profile==3?.10:Profile==0?.095:.0)+.007*FMath::Sin(IdleTime*1.7);
        if(WaitingAtTill) {
            if(Profile==0) Lean+=.032+Stress*.042+.028*Breath-.066*FMath::Abs(Check);
            if(Profile==3) Lean+=.022*FMath::Sin(TillTime*1.6);
        }
        double Twist=NativeWalk?0.0:(Profile==2?.045:Profile==3?.055:.10)*FMath::Sin(Cycle)*Gait;
        Twist+=.64*Check;
        Lean+=Tension*(.052+.035*Breath+.108*Pleading-.056*FMath::Abs(Check));
        Lean+=.16*Extension+.23*Crouch+.011*Breath;
        Lean+=.31*VaultLoad;
        if(CheckingPhone) Lean+=.06*ReachBlend;
        Twist+=(GripSide==0?1.:-1.)*(.105*Extension+.09*Crouch);
        FTransform T=Component[Spine];
        T.AddToTranslation((FVector::UpVector*(.92*Breath)+Forward*(1.9*Pleading))*Cm(Tension));
        if(Nervous) T.AddToTranslation(Right*Cm(2.4*Check+1.6*FMath::Sin(TillTime*2.7))+
            FVector::UpVector*Cm(.64*Breath+1.1));
        T.AddToTranslation(FVector::UpVector*Cm(.48*Breath)+Forward*Cm(.24*Breath));
        const FQuat Q=FQuat(Right,Lean)*FQuat(FVector::UpVector,Twist);
        T.SetRotation((Q*T.GetRotation()).GetNormalized());
        Local[Spine]=Parents[Spine]==INDEX_NONE?T:T.GetRelativeTransform(Component[Parents[Spine]]);
        Rebuild();
    }
    for(int32 S=0;S<2;++S) {
        const double Side=S==0?-1.0:1.0;
        const double Stance=BaseStance;
        const double Offset=S*PI;
        const double Phase=FMath::Fmod((static_cast<double>(Cycle)+Offset)/(2.0*PI),1.0);
        const double Swing=FMath::Clamp((Phase-Stance)/(1.0-Stance),0.0,1.0);
        const double StepLength=Stride;
        const double Travel=Phase<Stance?StepLength*(Stance*.5-Phase):StepLength*Stance*(FMath::SmoothStep(0.0,1.0,Swing)-.5);
        const double Step=FMath::Clamp(Travel/(StepLength*Stance*.5),-1.0,1.0)*Gait;
        double Lift=FMath::Sin(Swing*PI)*(Running?15.0:Profile==2?5.0:8.0)*Gait;
        const FVector FootTarget=RestComponent[Foot[S]].GetLocation()+Forward*Cm(Travel*Gait)+FVector(0,0,Cm(Lift-Bob));
        if(!ShortSteps && (!NativeWalk || Running) && Extension<=0) {
        Solve(Thigh[S],Knee[S],Foot[S],FootTarget,Forward);
        // Keep the shoe oriented to the floor during stance; lift the toe in swing.
        FTransform FootPose=Component[Foot[S]];
        FootPose.SetRotation((FQuat(Right,-.12*FMath::Sin(Swing*PI)*Gait)*RestComponent[Foot[S]].GetRotation()).GetNormalized());
        Local[Foot[S]]=FootPose.GetRelativeTransform(Component[Parents[Foot[S]]]);
        Rebuild();
        }
        // Use the source locomotion/idle arm tracks as-is unless this
        // hand actually has to interact with a prop.
        if(Tension>0) {
            // Raise the shoulders before IK so the wrists stay on their props.
            OffsetBone(Arm[S],FVector::UpVector*Cm(Tension*(1.7+.86*Breath+.73*Pleading+Side*.45*Check)));
        }
        if(Running && Profile==0 && !Use[S]) {
            const FVector Shoulder=Component[Arm[S]].GetLocation();
            const double Pump=FMath::Sin(Cycle+S*PI);
            const FVector Target=Shoulder+Cm(1.)*(Forward*(13+25*Pump)+Right*(Side*10)-FVector::UpVector*(30-12*Pump));
            Solve(Arm[S],Elbow[S],Hand[S],Target,-Forward-FVector::UpVector*.75+Right*Side*.2);
            continue;
        }
        if(Anxious && !Use[S] && !Running && Gait>.01f && HandBlend[S]<.025f) {
            const FVector Shoulder=Component[Arm[S]].GetLocation();
            const double SwingArm=FMath::Sin(Cycle+S*PI);
            const FVector Target=Shoulder+Cm(1.)*(Forward*(12+21*SwingArm)+Right*Side*6-FVector::UpVector*(43-8*SwingArm));
            Solve(Arm[S],Elbow[S],Hand[S],FMath::Lerp(Component[Hand[S]].GetLocation(),Target,double(Gait)),
                -Forward-FVector::UpVector+Right*Side*.35);
            continue;
        }
        if(!Use[S] && HandBlend[S]<.025f && ((NativeWalk && Gait>.05f)||NativeIdle)) continue;
        HandBlend[S]=FMath::FInterpTo(HandBlend[S],Use[S]?1.f:0.f,DeltaTime,10.f);
        const bool Phone=Elegant && CheckingPhone && S==1;
        const double Blend=HandBlend[S];
        const FVector Native=Component[Hand[S]].GetLocation();
        const FVector Pole=Phone?(Right*.26-FVector::UpVector-Forward*.25):
            (-FVector::UpVector*.93+Right*Side*.46-Forward*.42);
        const FVector ScreenBack=(Forward*.82+Right*.16-FVector::UpVector*.55).GetSafeNormal();
        const FQuat Reading=FRotationMatrix::MakeFromYZ(ScreenBack,FVector::UpVector).ToQuat()*PhoneMount.Inverse();
        if(Use[S]) {
            const FVector Target=GetActorTransform().InverseTransformPosition(Targets[S]);
            if(Phone) {
                const double Length=FVector::Distance(PalmWorld(S),WristWorld(S));
                const FVector Wanted=Target-Reading.RotateVector(PhoneOffset+FVector(Length,0,0))/Scale;
                if(HandGoal[S].IsNearlyZero() || Blend<.1) HandGoal[S]=Native;
                HandGoal[S]=FMath::VInterpTo(HandGoal[S],Wanted,DeltaTime,18.f);
            } else {
                const FVector LocalPalm=Component[Hand[S]].GetRotation().UnrotateVector(
                    GetActorTransform().InverseTransformPosition(PalmWorld(S))-Native);
                const FQuat Source=FRotationMatrix::MakeFromXZ(RestFingerAxis[S],RestPalmNormal[S]).ToQuat();
                const FVector Inward=-Right*Side;
                FVector Along=Forward;
                for(int32 Pass=0;Pass<3;++Pass) {
                    const FQuat Grip=FRotationMatrix::MakeFromXZ(Along,Inward).ToQuat()*Source.Inverse();
                    HandGoal[S]=Target-Grip.RotateVector(LocalPalm);
                    Solve(Arm[S],Elbow[S],Hand[S],HandGoal[S],Pole);
                    const FVector Fore=(Component[Hand[S]].GetLocation()-Component[Elbow[S]].GetLocation()).GetSafeNormal();
                    Along=(Fore*.78+Forward*.22).GetSafeNormal();
                }
            }
        }
        Solve(Arm[S],Elbow[S],Hand[S],FMath::Lerp(Native,HandGoal[S],Blend),Pole);
        const FVector Fore=(Component[Hand[S]].GetLocation()-Component[Elbow[S]].GetLocation()).GetSafeNormal();
        const FVector Fingers=(Fore*.78+Forward*.22).GetSafeNormal();
        OrientHand(S,Phone?Reading.GetAxisX():Fingers,Phone?Reading.GetAxisZ():-Right*Side,Blend);
        if(Phone) {
            PosePhoneGrip(FMath::SmoothStep(0.f,.90f,HandBlend[S]),IdleTime);
            continue;
        }
        const double Grip=Nervous?.53-.4*Pleading:Profile==0 && Fixation>0?.18:VaultLoad>0 || VaultAir>0?.16+.45*VaultAir*VaultAir:GripSide==S?GripAmount:1.;
        for(int32 Digit=0;Digit<5;++Digit) for(int32 Joint=0;Joint<3;++Joint) {
            const int32 Bone=Digits[S][Digit][Joint];
            const FVector Axis=DigitFlexAxis[S][Digit][Joint];
            if(!Local.IsValidIndex(Bone) || Axis.IsNearlyZero()) continue;
            const double Angle=Digit==0?(Joint==0?.41:.26):(Joint==0?.37:Joint==1?.88:.51);
            const FQuat Closed=Rest[Bone].GetRotation()*FQuat(Axis,Angle*(.12+.88*Grip));
            Local[Bone].SetRotation(FQuat::Slerp(Local[Bone].GetRotation(),Closed,Blend).GetNormalized());
        }
        Rebuild();
    }
    if(Head!=INDEX_NONE) {
        double Look=Profile==0?.28*FMath::Sin(IdleTime*1.25)+.09*FMath::Sin(IdleTime*2.7):Profile==3?.07*FMath::Sin(IdleTime*.65):.025*FMath::Sin(IdleTime*.5);
        double Tilt=Reaching?.11:Profile==2?.075:0.0;
        if(LookAt) {
            const FVector Focus=CheckingPhone?PhoneFrame().GetLocation():LookTarget;
            const FVector D=(GetActorTransform().InverseTransformPosition(Focus)-Component[Head].GetLocation()).GetSafeNormal();
            Look=FMath::Clamp(FMath::Atan2(FVector::DotProduct(D,Right),FVector::DotProduct(D,Forward)),Profile==2?-.32:-.85,Profile==2?.32:.85);
            Tilt=FMath::Clamp(-FMath::Asin(FMath::Clamp(D.Z,-1.0,1.0)),Profile==2?-.20:-.65,CheckingPhone?.46:Profile==2?.34:.65);
        }
        if(Anxious && (Nervous || Check!=0.)) {
            Look=FMath::Lerp(Look,Check<0?-.98:.87,FMath::Min(1.,1.32*FMath::Abs(Check)));
            Tilt-=.055+.065*FMath::Abs(Check);
        }
        if(WaitingAtTill && Profile==2) Tilt+=.075*FMath::Sin(FMath::Clamp(TillTime*4.5f,0.f,PI));
        if(!Elegant) Tilt-=.35*Crouch+.08*Extension;
        Tilt+=Anxious?(.066*Pleading-.075*Tension):Speaking*.025;
        SmoothedLook=FMath::FInterpTo(SmoothedLook,static_cast<float>(Look),DeltaTime,Nervous?10.f:5.f);
        SmoothedTilt=FMath::FInterpTo(SmoothedTilt,static_cast<float>(Tilt),DeltaTime,5.f);
        const double Cock=Profile==3?.082*FMath::Sin(IdleTime*.97)+.045:-.065*Check+.032*Pleading;
        const FQuat Q=FQuat(FVector::UpVector,SmoothedLook)*FQuat(Forward,Cock);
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
        if(Reversal>0) {
            // Prescribe the turn axis. Interpolating directly to a half-turn can
            // flip directions as breathing moves the target past 180 degrees.
            const FQuat Twist(FVector::UpVector,PI*Reversal);
            const FQuat Baseline=FQuat::Slerp(T.GetRotation(),RestComponent[Head].GetRotation(),Reversal);
            T.SetRotation((Twist*FQuat(Forward,HeadRoll)*Baseline).GetNormalized());
            if(Component.IsValidIndex(Neck)) {
                FTransform N=Component[Neck];
                N.SetRotation(FQuat(FVector::UpVector,1.05*Reversal)*N.GetRotation());
                Local[Neck]=N.GetRelativeTransform(Component[Parents[Neck]]);
                Rebuild();
            }
        } else if(Fixation>0 && LookAt) {
            const FVector Direction=(GetActorTransform().InverseTransformPosition(LookTarget)-T.GetLocation()).GetSafeNormal();
            const FQuat Face=FRotationMatrix::MakeFromXZ(Direction,FVector::UpVector).ToQuat()*
                FRotationMatrix::MakeFromXZ(Forward,FVector::UpVector).ToQuat().Inverse();
            const FQuat Horror=FQuat(Direction,HeadRoll)*Face*RestComponent[Head].GetRotation();
            T.SetRotation(FQuat::Slerp(T.GetRotation(),Horror,Fixation).GetNormalized());
        }
        Local[Head]=Parents[Head]==INDEX_NONE?T:T.GetRelativeTransform(Component[Parents[Head]]);
    }
    Rebuild();
    PoseFace(IdleTime,Profile,CheckingPhone,WaitingAtTill);
    if(Reversal>0 || TurnHair) FollowReversedHead();
    if(bRawSourceReady) { UpdateRawSource(); return; }
    Body->BoneSpaceTransforms=Local;
    Body->MarkRefreshTransformDirty();
    Body->RefreshBoneTransforms(nullptr);
    Body->MarkRenderDynamicDataDirty();
}

void ANightShiftHuman::PlantRegularFeet(float Yaw) {
    // Measure the ankle height on the actual mesh and solve both legs from
    // the same pelvis position, including when she bends to pick up milk.
    FVector Target[2];
    double Drop=0.;
    for(int32 S=0;S<2;++S) {
        const auto& Step=RegularGait.Feet[S];
        const FVector Axis=FRotator(0,Step.Heading,0).Vector();
        const double Floor=FMath::Max3(StoreLayout::FloorHeight(Step.Point-Axis*5.5),
                                     StoreLayout::FloorHeight(Step.Point),
                                     StoreLayout::FloorHeight(Step.Point+Axis*12.));
        const double Ankle=RestComponent[Foot[S]].GetLocation().Z*Scale+FloorOffset;
        Target[S]=GetActorTransform().InverseTransformPosition(Step.Point+FVector(0,0,Ankle+Floor));
        const FVector Hip=Component[Thigh[S]].GetLocation();
        const FVector Joint=Component[Knee[S]].GetLocation();
        const double Length=FVector::Dist(Hip,Joint)+FVector::Dist(Joint,Component[Foot[S]].GetLocation())-.28/Scale;
        const double Vertical=FMath::Sqrt(FMath::Max(0.,Length*Length-FVector::DistSquared2D(Hip,Target[S])));
        Drop=FMath::Max(Drop,Hip.Z-Target[S].Z-Vertical);
    }
    if(Drop>0) OffsetBone(Pelvis,-FVector::UpVector*Drop);
    for(int32 S=0;S<2;++S) {
        const auto& Step=RegularGait.Feet[S];
        const double Side=S==0?-1.:1.;
        const double Turn=FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(double(Yaw),Step.Heading));
        const FQuat Alignment(FVector::UpVector,Turn-Side*.12);
        Solve(Thigh[S],Knee[S],Foot[S],Target[S],FQuat(FVector::UpVector,Turn*.45).RotateVector(Forward+Right*(Side*.09)));
        FTransform Shoe=Component[Foot[S]];
        Shoe.SetRotation((Alignment*FQuat(Right,Step.Pitch)*RestComponent[Foot[S]].GetRotation()).GetNormalized());
        Local[Foot[S]]=Shoe.GetRelativeTransform(Component[Parents[Foot[S]]]);
        if(Local.IsValidIndex(Toe[S])) Local[Toe[S]]=Rest[Toe[S]];
        Rebuild();
    }
}

void ANightShiftHuman::OffsetBone(int32 Bone,FVector Delta) {
    if(!Component.IsValidIndex(Bone)) return;
    FTransform T=Component[Bone];
    T.AddToTranslation(Delta);
    Local[Bone]=Parents[Bone]==INDEX_NONE?T:T.GetRelativeTransform(Component[Parents[Bone]]);
    Rebuild();
}
void ANightShiftHuman::SetBlackTears(float Amount) {
    if(Amount==TearAmount) return;
    TearAmount=Amount;
    Body->SetScalarParameterValueOnMaterials(TEXT("BlackTears"),Amount);
}
void ANightShiftHuman::PoseFace(float Time,int32 Profile,bool CheckingPhone,bool WaitingAtTill) {
    if(Head==INDEX_NONE) return;
    const float DT=FMath::Clamp(Time-LastFaceTime,0.f,.1f);
    LastFaceTime=Time;
    if(Profile==2) {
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
    const float Blink=bBlinkSuppressed||Fixation>.5f||TearAmount>0||!Bilateral||Elapsed<0.f||Elapsed>BlinkDuration?0.f:
        FMath::SmoothStep(0.f,BlinkDuration*.32f,Elapsed)*(1.f-FMath::SmoothStep(BlinkDuration*.52f,BlinkDuration,Elapsed));
    RawBlink=Blink;
    const float Squint=FMath::Max(0.f,FMath::Sin(Time*1.14f+Profile));
    RawSmile=CheckingPhone?.01f:WaitingAtTill?.14f+.065f*Squint:.035f+.045f*Speaking;
    Concentration=FMath::FInterpTo(Concentration,CheckingPhone?.6f:.26f*Extension,DT,5.f);
    Surprise=(.05f+.21f*Speaking)*(.7f+.3f*Squint);
    Lips=Speaking*(.15f+.13f*FMath::Sin(Time*13.4f));
    if(bRawSourceReady) RawBlink+=.06f*(1.f-Blink)*Squint;
    RawBlink*=1.f-Fixation;
    const FQuat HeadDelta=(Component[Head].GetRotation()*RestComponent[Head].GetRotation().Inverse()).GetNormalized();
    const FVector Up=HeadDelta.RotateVector(FVector::UpVector);
    const double Fear=Anxious?(WaitingAtTill?.92+.22*Stress:.7)+.21*Pleading:0.;
    if((Profile==0 || Profile==3) && Fixation>0 && Gape>0) {
        OffsetBone(Jaw,-Up*(3.28*Gape/Scale));
        OffsetBone(LowerLip,-Up*(1.15*Gape/Scale));
        OffsetBone(UpperLip,Up*(.32*Gape/Scale));
    }
    if(Fear>0) {
        const double Open=Fear*(.31+.115*FMath::Sin(FShiftRules::BreathingPhase(Time,Profile)));
        OffsetBone(Jaw,-Up*(Open/Scale));
        OffsetBone(LowerLip,-Up*(.6*Open/Scale));
    }
    if(!bRawSourceReady && Speaking>0.f) {
        OffsetBone(Jaw,-Up*((Anxious?.74:.42)*Speaking/Scale));
        OffsetBone(LowerLip,-Up*((Anxious?.37:.25)*Speaking/Scale));
        OffsetBone(UpperLip,Up*(.095*Speaking/Scale));
    }
    for(int32 S=0;S<2;++S) {
        const bool ValidBoth=!LidUpperDelta[0].IsNearlyZero() && !LidUpperDelta[1].IsNearlyZero();
        if(ValidBoth && !bRawSourceReady) {
            OffsetBone(UpperLid[S],HeadDelta.RotateVector(LidUpperDelta[S])*(Blink-.105*Fear*(1-Blink)));
            OffsetBone(LowerLid[S],HeadDelta.RotateVector(LidLowerDelta[S])*Blink);
        }
        const double Expression=CheckingPhone?-.12:Profile==0?(WaitingAtTill?.16:.085):Profile==3?.09:Profile==2?(WaitingAtTill?.075:.03):.035;
        OffsetBone(Brow[S],Up*((Expression+.018*FMath::Sin(Time*1.1+S*.8)+Speaking*(Profile==3?.14:.05)+.17*Fear+.12*Pleading)/Scale));
        const double Mouth=Profile==2?(WaitingAtTill?.085:.012):Profile==3?(WaitingAtTill?.07:.025):-.035;
        if(!bRawSourceReady) {
            const double Smile=Profile==3?.12*Squint*(1-Fixation)+.09*Speaking+1.06*Grin:-.16*Fear+.02*Squint;
            const FVector Sideways=HeadDelta.RotateVector(Right)*(S==0?-.63:.63)*(Grin+Gape);
            OffsetBone(MouthCorner[S],(Up*(Mouth+Smile+.02*FMath::Sin(Time*.9+S))+Sideways)/Scale);
            OffsetBone(Cheek[S],Up*((.45*Smile+.05*Speaking)/Scale));
        }
        if(Component.IsValidIndex(Eye[S])) {
            FTransform E=Component[Eye[S]];
            const double Dart=Profile==0?.045*FMath::Sin(Time*2.3)+ShoulderCheck*.115:
                .015*FMath::Sin(Time*1.1);
            const double ReadPitch=CheckingPhone?FMath::Clamp((SmoothedTilt-.10f)*.7f,0.f,.24f):0.0;
            const FQuat Q=FQuat(HeadDelta.RotateVector(Right),ReadPitch)*FQuat(Up,Dart);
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


FTransform ANightShiftHuman::PhoneFrame() const {
    const FTransform Grip=GripFrame(1);
    const FVector Long=Grip.GetUnitAxis(EAxis::X);
    const FVector Normal=Grip.GetUnitAxis(EAxis::Z);
    if(CustomerProfile==2) {
        return FTransform(Grip.GetRotation()*PhoneMount,Grip.TransformPosition(PhoneOffset));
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
        if(J<2 && RestComponent.IsValidIndex(Child)) Along=RestComponent[Child].GetLocation()-RestComponent[I].GetLocation();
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

void ANightShiftHuman::CalibratePhoneContact() {
    const double Angles[5][4]={
        {.5767,-.3500,-.3000,-.3135},
        {.5116, .1399, .4532,-.2079},
        {.2990, .7784, .4897, .0318},
        {.3072, .7116, .5163, .1499},
        {.3616,1.2383, .5884,-.0932}
    };
    const FQuat Wrist=RestComponent[Hand[1]].GetRotation();
    const FVector Palm=Wrist.RotateVector(RestPalmNormal[1]);
    const FVector Along=Wrist.RotateVector(RestFingerAxis[1]);
    for(int32 Digit=0;Digit<5;++Digit) for(int32 Joint=0;Joint<3;++Joint) {
        const int32 Bone=Digits[1][Digit][Joint];
        if(!Rest.IsValidIndex(Bone)||DigitFlexAxis[1][Digit][Joint].IsNearlyZero()) return;
        FQuat Turn(DigitFlexAxis[1][Digit][Joint],Angles[Digit][Joint]);
        if(Joint==0) {
            const FQuat Basis=RestComponent[Bone].GetRotation();
            Turn=FQuat(Basis.UnrotateVector(Palm),Angles[Digit][3])*Turn;
            if(Digit==0) Turn=FQuat(Basis.UnrotateVector(Along),-.0451)*Turn;
        }
        PhoneJointPose[Digit][Joint]=(Rest[Bone].GetRotation()*Turn).GetNormalized();
    }
    bPhoneContactReady=true;
}
void ANightShiftHuman::PosePhoneGrip(float Weight,float Time) {
    const double Flex[5][3]={{.46,.42,.23},{.72,.92,.44},{.84,1.02,.52},{.91,1.08,.57},{.97,1.12,.60}};
    for(int32 D=0;D<5;++D)for(int32 J=0;J<3;++J) {
        const int32 I=Digits[1][D][J];
        const FVector Axis=DigitFlexAxis[1][D][J];
        if(!Local.IsValidIndex(I)||Axis.IsNearlyZero())continue;
        const double Motion=D==0&&J==1?.018*FMath::Sin(Time*4.2):0.0;
        FQuat Closed=bPhoneContactReady?PhoneJointPose[D][J]:(Rest[I].GetRotation()*FQuat(Axis,Flex[D][J])).GetNormalized();
        Closed=(Closed*FQuat(Axis,Motion)).GetNormalized();
        Local[I].SetRotation(FQuat::Slerp(Rest[I].GetRotation(),Closed,Weight).GetNormalized());
    }
    Rebuild();
}

FVector ANightShiftHuman::HeadWorld() const {
    return GetActorTransform().TransformPosition(Component[Head].GetLocation());
}

void ANightShiftHuman::SetPossession(float Amount) {
    Body->SetScalarParameterValueOnMaterials(TEXT("Possession"),Amount);
}
