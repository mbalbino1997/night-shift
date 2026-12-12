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
    Spine=Find(TEXT("spine1")); if(Spine==INDEX_NONE) Spine=Find(TEXT("spine"));
    Pelvis=Find(TEXT("pelvis"));
    for(int32 S=0;S<2;++S) {
        const FString Side=S==0?TEXT("l"):TEXT("r");
        Arm[S]=Find(Side+TEXT("upperarm"));
        Elbow[S]=Find(Side+TEXT("forearm"));
        Hand[S]=Find(Side+TEXT("hand"));
        Finger[S]=Find(Side+TEXT("finger0")); if(Finger[S]==INDEX_NONE) Finger[S]=Find(Side+TEXT("finger1"));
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
    UE_LOG(LogTemp,Display,TEXT("NightShift: loaded skinned human %s (%d bones)"),*Path,Rest.Num());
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
    const double Bob=FMath::Abs(FMath::Sin(Cycle))*(Running?3.5:1.6)*Gait;
    SetActorLocationAndRotation(Ground+FVector(0,0,FloorOffset+Bob),FRotator(0,Yaw-ForwardYaw,0));
    Local=Rest; Rebuild();
    const bool Use[2]={UseLeft,UseRight};
    const FVector Targets[2]={LeftTarget,RightTarget};
    auto Cm=[this](double V){return V/Scale;};
    const FVector Target=GetActorTransform().InverseTransformPosition(UseRight?RightTarget:LeftTarget);
    const double Stride=Running?135.0:Profile==3?90.0:Profile==0?135.0:120.0;
    const double Stance=Running?.46:.60;
    // Transfer weight, rotate chest and tilt the upper body before solving arms.
    if(Pelvis!=INDEX_NONE && !Walking) {
        Local[Pelvis].AddToTranslation(FVector(0,0,Cm(Reaching?-2.4:-.5)));
        Rebuild();
    }
    if(Spine!=INDEX_NONE) {
        double Lean=(Running?.15:Profile==3?.07:.02)+.025*FMath::Sin(Cycle)*Gait+.012*FMath::Sin(IdleTime*1.7);
        double Twist=.075*FMath::Sin(Cycle)*Gait;
        if(Reaching) {
            const FVector Offset=Target-Component[Spine].GetLocation();
            Lean=FMath::Clamp(FVector::DotProduct(Offset,Forward)*Scale/190.0,.03,.24);
            Twist=FMath::Clamp(FVector::DotProduct(Offset,Right)*Scale/240.0,-.15,.15);
        }
        FTransform T=Component[Spine];
        const FQuat Q=FQuat(Right,Lean)*FQuat(FVector::UpVector,Twist);
        T.SetRotation((Q*T.GetRotation()).GetNormalized());
        Local[Spine]=Parents[Spine]==INDEX_NONE?T:T.GetRelativeTransform(Component[Parents[Spine]]);
        Rebuild();
    }
    for(int32 S=0;S<2;++S) {
        const double Side=S==0?-1.0:1.0;
        const double Phase=FMath::Fmod((static_cast<double>(Cycle)+S*PI)/(2.0*PI),1.0);
        const double Swing=FMath::Clamp((Phase-Stance)/(1.0-Stance),0.0,1.0);
        const double Travel=Phase<Stance?Stride*(Stance*.5-Phase):Stride*Stance*(FMath::SmoothStep(0.0,1.0,Swing)-.5);
        const double Step=FMath::Sin(Cycle+S*PI)*Gait;
        double Lift=FMath::Sin(Swing*PI)*(Running?15.0:Profile==3?4.0:7.0)*Gait;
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
        if(Use[S]) Wrist=GetActorTransform().InverseTransformPosition(Targets[S])-Forward*Cm(3);
        Solve(Arm[S],Elbow[S],Hand[S],Wrist,-Forward-FVector::UpVector*.5+Right*Side*.3);
        // Rotate the palm toward the item, not along the original T-pose.
        if(Use[S] && Component.IsValidIndex(Finger[S])) {
            Aim(Hand[S],Finger[S],Component[Hand[S]].GetLocation()+Forward*Cm(12)-FVector(0,0,Cm(2)));
        }
        // Curl articulated digits toward the palm when holding items.
        if(Use[S]) {
            const auto& Ref=Model->GetRefSkeleton();
            for(int32 I=0;I<Local.Num();++I) {
                int32 Parent=Parents[I];
                if(Parent==INDEX_NONE || Parent==Hand[S]) continue;
                int32 Ancestor=Parent;
                while(Ancestor!=INDEX_NONE && Ancestor!=Hand[S]) Ancestor=Parents[Ancestor];
                if(Ancestor!=Hand[S]) continue;
                const FString Bone=Ref.GetBoneName(I).ToString().ToLower();
                if(!Bone.Contains(TEXT("finger")) && !Bone.Contains(TEXT("thumb"))) continue;
                if(Bone.Contains(TEXT("nub")) || Bone.Contains(TEXT("end"))) continue;
                const FVector Axis=Local[I].GetRotation().UnrotateVector(FVector::UpVector);
                const double Curl=CheckingPhone?.10:.24;
                Local[I].SetRotation((Local[I].GetRotation()*FQuat(Axis,Side*Curl)).GetNormalized());
            }
            Rebuild();
        }
    }
    if(Head!=INDEX_NONE) {
        double Look=Profile==0?.07*FMath::Sin(IdleTime*.8):Profile==1?.18*FMath::Sin(IdleTime*.7):.035*FMath::Sin(IdleTime*.5);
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
    Body->BoneSpaceTransforms=Local;
    Body->RefreshBoneTransforms(nullptr);
    Body->MarkRenderDynamicDataDirty();
}
