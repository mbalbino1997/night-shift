#include "NightShiftHuman.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

void ANightShiftHuman::AddWeddingBand(UPoseableMeshComponent* Wearer) {
    const int32 FingerBone=Digits[1][3][0],Next=Digits[1][3][1];
    if(!Rest.IsValidIndex(FingerBone) || !Rest.IsValidIndex(Next)) return;
    auto* Band=NewObject<UStaticMeshComponent>(this);
    Band->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
    Band->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Band->SetCastShadow(false);
    Band->SetupAttachment(Wearer,Model->GetRefSkeleton().GetBoneName(FingerBone));
    const FVector Along=Rest[Next].GetLocation();
    Band->SetRelativeLocationAndRotation(Along*.52,FQuat::FindBetweenNormals(FVector::UpVector,Along.GetSafeNormal()));
    Band->SetRelativeScale3D(FVector(.021,.021,.005)/Scale);
    Band->RegisterComponent();
    auto* Gold=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if(auto* Mat=Band->CreateDynamicMaterialInstance(0,Gold))
        Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor(.85f,.48f,.12f));
}

void ANightShiftHuman::OfferMilk(FVector Base,float Reach,float Grip) {
    if(Reach<=0) {
        if(ShelfArm) ShelfArm->SetVisibility(false,true);
        return;
    }
    const int32 Shoulder=Arm[1], Forearm=Elbow[1], Wrist=Hand[1];
    if(!ShelfArm) {
        ShelfArm=NewObject<UPoseableMeshComponent>(this);
        ShelfArm->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        ShelfArm->SetSkinnedAssetAndUpdate(Model.Get(),true);
        ShelfArm->SetForcedLOD(1);
        ShelfArm->RegisterComponent();
        // Keep only the right arm branch at its original scale. The rest of
        // the skeleton folds into the far end of the sleeve behind the case.
        auto& Bones=ShelfArm->BoneSpaceTransforms;
        const auto& Ref=Model->GetRefSkeleton();
        for(int32 I=0;I<Bones.Num();++I) {
            if(I==Shoulder || Ref.BoneIsChildOf(I,Shoulder)) continue;
            Bones[I]=FTransform::Identity;
        }
        Bones[0].SetScale3D(FVector(.0001));
        // Continue the sleeve through the back panel, even at full extension.
        const FVector Upper=RestComponent[Forearm].GetLocation()-RestComponent[Shoulder].GetLocation();
        const FVector Lower=RestComponent[Wrist].GetLocation()-RestComponent[Forearm].GetLocation();
        const FQuat Align=FQuat::FindBetweenNormals(Upper.GetSafeNormal(),Lower.GetSafeNormal());
        const FQuat UpperPose=Align*RestComponent[Shoulder].GetRotation();
        Bones[Shoulder]=FTransform(UpperPose,FVector::ZeroVector,FVector(10000.));
        Bones[Forearm].SetRotation(UpperPose.Inverse()*RestComponent[Forearm].GetRotation());
        Bones[Forearm].SetTranslation(UpperPose.UnrotateVector(Lower.GetSafeNormal()*(49./Scale)));
        AddWeddingBand(ShelfArm);
    }
    auto& Bones=ShelfArm->BoneSpaceTransforms;
    const auto& HandRest=RestComponent[Wrist];
    const FQuat Bind=FRotationMatrix::MakeFromXZ(HandRest.GetRotation().RotateVector(RestFingerAxis[1]),
        HandRest.GetRotation().RotateVector(RestPalmNormal[1])).ToQuat();
    const FQuat Palm=FRotationMatrix::MakeFromXZ(FVector(.10,1,-.12-.14*Grip),-FVector::UpVector).ToQuat();
    const FQuat Pose=Palm*Bind.Inverse();
    const FVector Sleeve=HandRest.GetLocation()-RestComponent[Forearm].GetLocation();
    const FVector Axis=Pose.RotateVector(Sleeve).GetSafeNormal();
    const FQuat ArmPose=FQuat::FindBetweenNormals(Axis,FVector(.12,1.,-.08).GetSafeNormal())*Pose;
    const FVector Joint=Base+FVector(-1.6,-10.4-70.*(1.-Reach),27.25+3.*(1.-Grip));
    ShelfArm->SetWorldTransform(FTransform(ArmPose,Joint-ArmPose.RotateVector(Sleeve+Sleeve.GetSafeNormal()*(49./Scale))*Scale,FVector(Scale)));
    Bones[Wrist].SetRotation(RestComponent[Parents[Wrist]].GetRotation().Inverse()*ArmPose.Inverse()*Pose*HandRest.GetRotation());
    for(int D=0;D<5;++D) for(int J=0;J<3;++J) {
        const int32 Bone=Digits[1][D][J];
        const FVector AxisLocal=DigitFlexAxis[1][D][J];
        if(!Rest.IsValidIndex(Bone) || AxisLocal.IsNearlyZero()) continue;
        const double Curl=D==0?.32:J==0?.29:J==1?.69:.38;
        Bones[Bone].SetRotation(Rest[Bone].GetRotation()*FQuat(AxisLocal,Curl*(.28+.72*Grip)));
    }
    ShelfArm->MarkRefreshTransformDirty();
    ShelfArm->RefreshBoneTransforms(nullptr);
    ShelfArm->MarkRenderDynamicDataDirty();
}

// The prisoner's eyes stay just behind the front row. Solve the wrists
// against the metal lip so her breathing never makes the fingers skate.
void ANightShiftHuman::PoseCaptive(FVector Face,FVector Shelf,FVector EyePos,float Time,float Speech) {
    Local=Rest;
    Rebuild();
    const float Lift=FMath::SmoothStep(.32f,1.55f,Time);
    const double Inhale=FMath::Sin(4.4*Time)*.44+FMath::Sin(7*Time)*.14;
    const float Flinch=FMath::SmoothStep(2.84f,3.16f,Time)*(1-FMath::SmoothStep(3.21f,4.04f,Time));
    const FVector Origin=Face+FVector(.62*FMath::Sin(1.7*Time)-1.9*Flinch,-28.*(1-Lift)+Inhale-2.2*Flinch,
                                     -12.*(1-Lift)+.6*Inhale-.94*Flinch);
    const FQuat Standing=FRotator(0,90-ForwardYaw,0).Quaternion();
    const FQuat Facing=Standing*FQuat(Right,.85);
    const FVector Anchor=Component.IsValidIndex(Eye[0]) && Component.IsValidIndex(Eye[1])?
        (Component[Eye[0]].GetLocation()+Component[Eye[1]].GetLocation())*.5:Component[Head].GetLocation();
    SetActorLocationAndRotation(Origin-Facing.RotateVector(Anchor)*Scale,Facing);
    const FVector Dir=Facing.UnrotateVector((EyePos-Origin+FVector(-24.*Flinch,0,6.*Flinch)).GetSafeNormal());
    const FQuat Look=FRotationMatrix::MakeFromXZ(Dir,Facing.UnrotateVector(FVector::UpVector)).ToQuat()*
        FRotationMatrix::MakeFromXZ(Forward,FVector::UpVector).ToQuat().Inverse();
    FTransform H=Component[Head];
    H.SetRotation((FQuat(Dir,.08*FMath::Sin(Time*2.7))*Look*H.GetRotation()).GetNormalized());
    Local[Head]=H.GetRelativeTransform(Component[Parents[Head]]);
    Rebuild();
    for(int S=0;S<2;++S) {
        const double Side=S==0?1.:-1.;
        const float Reach=FMath::SmoothStep(.62f+.17f*S,1.52f+.17f*S,Time);
        const FVector Wrist=Shelf+FVector(Side*17,1.-47.*(1.-Reach),5.5+3.1*FMath::Sin(PI*Reach));
        Solve(Arm[S],Elbow[S],Hand[S],GetActorTransform().InverseTransformPosition(Wrist),Facing.UnrotateVector(FVector(Side*.9,-.6,.18)));
        OrientHand(S,Facing.UnrotateVector(FVector(0,1,-.07)),Facing.UnrotateVector(-FVector::UpVector),1.);
        for(int D=0;D<5;++D) for(int J=0;J<3;++J) {
            const int Bone=Digits[S][D][J];
            if(!Rest.IsValidIndex(Bone) || DigitFlexAxis[S][D][J].IsNearlyZero()) continue;
            const double Curl=D==0?.21:J==0?.26:J==1?.91:.43;
            const double Close=.2+.8*FMath::SmoothStep(.78f,1.f,Reach)+.055*FMath::Sin(Time*4+D*.48);
            Local[Bone].SetRotation(Rest[Bone].GetRotation()*FQuat(DigitFlexAxis[S][D][J],Curl*Close));
        }
    }
    Rebuild();
    SetExpression(Speech,0,0);
    SetAnxiety(0,.82f+Flinch*.5f);
    SetDread(0,0,-.45f,0);
    PoseFace(Time,3,false,false);
    Body->BoneSpaceTransforms=Local;
    Body->MarkRefreshTransformDirty();
    Body->RefreshBoneTransforms(nullptr);
    Body->MarkRenderDynamicDataDirty();
}

// Both the opaque nape and the masked strands are weighted to the shoulders.
// Render the two F018 head sections in skull space during the half turn,
// preserving the facial bones without rotating the coat or the arms.
void ANightShiftHuman::FollowReversedHead() {
    if(Reversal<=0) {
        if(TurnHair) {
            TurnHair->DestroyComponent();
            TurnHair=nullptr;
            Body->ShowAllMaterialSections(0);
        }
        return;
    }
    if(!TurnHair) {
        TurnHair=NewObject<UPoseableMeshComponent>(this);
        TurnHair->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        TurnHair->SetSkinnedAssetAndUpdate(Model.Get(),true);
        TurnHair->SetForcedLOD(1);
        TurnHair->RegisterComponent();
        const auto& Sections=Model->GetResourceForRendering()->LODRenderData[0].RenderSections;
        for(int I=0;I<Sections.Num();++I) {
            const int Slot=Sections[I].MaterialIndex;
            const bool HeadSection=Slot==1 || Slot==2;
            TurnHair->ShowMaterialSection(Slot,I,HeadSection,0);
            if(HeadSection) Body->ShowMaterialSection(Slot,I,false,0);
        }
    }
    const FTransform Delta=RestComponent[Head].Inverse()*Component[Head];
    TurnHair->SetWorldTransform(Delta*GetActorTransform());
    auto& Bones=TurnHair->BoneSpaceTransforms;
    const auto& Ref=Model->GetRefSkeleton();
    for(int I=Head+1;I<Bones.Num();++I)
        if(Ref.BoneIsChildOf(I,Head)) Bones[I]=Local[I];
    TurnHair->MarkRefreshTransformDirty();
    TurnHair->RefreshBoneTransforms(nullptr);
    TurnHair->MarkRenderDynamicDataDirty();
}
