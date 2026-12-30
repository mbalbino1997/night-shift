#include "NightShiftHuman.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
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
