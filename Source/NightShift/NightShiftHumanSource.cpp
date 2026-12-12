#include "NightShiftHuman.h"
#include "ProceduralMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

namespace {
FString NormalizeBone(FString S) {
    S.ToLowerInline(); S.ReplaceInline(TEXT("_"),TEXT("")); S.ReplaceInline(TEXT(" "),TEXT("")); S.ReplaceInline(TEXT("-"),TEXT(""));
    return S;
}
}
bool ANightShiftHuman::InitRawSource() {
    TArray<uint8> Bytes;
    if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectSavedDir()/TEXT("ElegantRaw/elegant-source.bin")))) return false;
    FMemoryReader R(Bytes);
    ANSICHAR Magic[8]; R.Serialize(Magic,8);
    if(FMemory::Memcmp(Magic,"NSRAW006",8)!=0) return false;
    uint32 NV=0,NB=0,NC=0; R<<NV<<NB<<NC;
    if(NV!=3925||NB!=80||NC!=22305) return false;
    auto ReadVector=[&]() {float X=0,Y=0,Z=0;R<<X<<Y<<Z;return FVector(X,Y,Z);};
    TArray<int32> BoneMap;
    TArray<FVector> SourceBind;
    BoneMap.Reserve(NB); SourceBind.Reserve(NB);
    int32 SourcePelvis=INDEX_NONE,SourceLArm=INDEX_NONE,SourceRArm=INDEX_NONE,SourceHead=INDEX_NONE;
    for(uint32 I=0;I<NB;++I) {
        uint32 L=0;R<<L;if(L==0||L>128||R.Tell()+L>R.TotalSize())return false;
        ANSICHAR Buffer[129]={};R.Serialize(Buffer,L);
        FString Name=UTF8_TO_TCHAR(Buffer);
        const FString Key=NormalizeBone(Name);
        int32 B=INDEX_NONE;
        const auto& Ref=Model->GetRefSkeleton();
        for(int32 K=0;K<Ref.GetNum();++K) {
            if(NormalizeBone(Ref.GetBoneName(K).ToString())==Key){B=K;break;}
        }
        if(B==INDEX_NONE) B=Find(Key);
        if(B==INDEX_NONE && Key.StartsWith(TEXT("bip01"))) B=Find(Key.Mid(5));
        if(BoneMap.Contains(B)) { UE_LOG(LogTemp,Error,TEXT("Elegant E6 duplicate mapped bone %s"),*Name); return false; }
        if(B==INDEX_NONE){UE_LOG(LogTemp,Error,TEXT("Elegant E6 missing weighted bone %s"),*Name);return false;}
        if(Key.EndsWith(TEXT("pelvis")))SourcePelvis=I;
        if(Key.EndsWith(TEXT("lupperarm")))SourceLArm=I;
        if(Key.EndsWith(TEXT("rupperarm")))SourceRArm=I;
        if(Key.EndsWith(TEXT("head")))SourceHead=I;
        BoneMap.Add(B);SourceBind.Add(ReadVector());
    }
    if(SourcePelvis==INDEX_NONE||SourceLArm==INDEX_NONE||SourceRArm==INDEX_NONE||SourceHead==INDEX_NONE)return false;
    const double Ratio=FVector::Distance(RestComponent[BoneMap[SourceLArm]].GetLocation(),RestComponent[BoneMap[SourceRArm]].GetLocation())/
        FVector::Distance(SourceBind[SourceLArm],SourceBind[SourceRArm]);
    if(!FMath::IsFinite(Ratio)||Ratio<=0.0||Ratio>100.0)return false;
    // Select the source forward sign by measured bind-pose error, not
    // a guessed importer convention. Both fits use all weighted joints.
    auto Fit=[&](FVector Fwd) {
        auto A=[&](FVector P){return -Right*P.X-Fwd*P.Y+FVector::UpVector*P.Z;};
        const FVector O=RestComponent[BoneMap[SourcePelvis]].GetLocation()-A(SourceBind[SourcePelvis])*Ratio;
        double E=0;
        for(int32 I=0;I<BoneMap.Num();++I) E+=FVector::DistSquared(O+A(SourceBind[I])*Ratio,RestComponent[BoneMap[I]].GetLocation());
        return E;
    };
    if(Fit(-Forward)<Fit(Forward)) Forward=-Forward;
    ForwardYaw=Forward.Rotation().Yaw;
    auto Axis=[&](FVector P){return -Right*P.X-Forward*P.Y+FVector::UpVector*P.Z;};
    const FVector Offset=RestComponent[BoneMap[SourcePelvis]].GetLocation()-Axis(SourceBind[SourcePelvis])*Ratio;
    auto Point=[&](FVector P){return Offset+Axis(P)*Ratio;};
    // Original control-vertex bounds, independent of imported mesh bounds.
    Scale=177.0/(180.6453037*Ratio);
    FloorOffset=-Point(FVector(0,0,-.09261512756)).Z*Scale;
    Body->SetRelativeScale3D(FVector(Scale));
    const bool bFlipWinding=FVector::DotProduct(FVector::CrossProduct(Axis(FVector::ForwardVector),Axis(FVector::RightVector)),Axis(FVector::UpVector))<0.0;
    const double HeadError=FVector::Distance(Point(SourceBind[SourceHead]),RestComponent[BoneMap[SourceHead]].GetLocation())*Scale;
    double ErrorSquared=0;int32 Anchors=0;
    for(int32 I=0;I<BoneMap.Num();++I) {
        const double E=FVector::Distance(Point(SourceBind[I]),RestComponent[BoneMap[I]].GetLocation())*Scale;
        ErrorSquared+=E*E;++Anchors;
    }
    const double RMS=FMath::Sqrt(ErrorSquared/Anchors);
    UE_LOG(LogTemp,Display,TEXT("Elegant E6: raw source alignment ratio %.4f, head error %.3f cm, rig RMS %.3f cm"),Ratio,HeadError,RMS);
    if(HeadError>3.0||RMS>4.0){UE_LOG(LogTemp,Error,TEXT("Elegant E6 bind pose mismatch; refusing distorted source mesh"));return false;}
    SourceVertices.SetNum(NV);SourcePosed.SetNum(NV);
    SourceDeltas.SetNum(RestComponent.Num());
    for(uint32 I=0;I<NV;++I) {
        auto& V=SourceVertices[I];V.RestPosition=Point(ReadVector());
        for(int J=0;J<4;++J)V.Morph[J]=Axis(ReadVector())*Ratio;
        uint32 N=0;R<<N;if(N==0||N>16)return false;
        double Sum=0;V.Weights.Reserve(N);
        for(uint32 J=0;J<N;++J) {
            uint32 B=0;float W=0;R<<B<<W;
            if(B>=NB||!FMath::IsFinite(W)||W<=0.f)return false;
            V.Weights.Add({BoneMap[B],W});Sum+=W;
        }
        if(FMath::Abs(Sum-1.0)>.001)return false;
    }
    for(uint32 I=0;I<NC;++I) {
        uint32 M=0,V=0;float U=0,T=0;R<<M<<V<<U<<T;
        const FVector N=Axis(ReadVector()).GetSafeNormal();
        if(M>=3||V>=NV||!FMath::IsFinite(U)||!FMath::IsFinite(T)||U<0||U>1||T<0||T>1)return false;
        auto& S=SourceSections[M];S.CornerVertices.Add(V);S.UVs.Add(FVector2D(U,T));S.RestNormals.Add(N);
    }
    if(R.IsError()||R.Tell()!=R.TotalSize())return false;
    const int32 Counts[3]={4122*3,2928*3,385*3};
    const TCHAR* Parts[3]={TEXT("body"),TEXT("head"),TEXT("opacity")};
    for(int32 M=0;M<3;++M) {
        auto& S=SourceSections[M];
        if(S.CornerVertices.Num()!=Counts[M])return false;
        S.Positions.SetNum(Counts[M]);S.Normals.SetNum(Counts[M]);
        S.Indices.Reserve(Counts[M]);
        for(int32 I=0;I<Counts[M];I+=3){S.Indices.Add(I);S.Indices.Add(I+(bFlipWinding?2:1));S.Indices.Add(I+(bFlipWinding?1:2));}
        const FString MatPath=FString::Printf(TEXT("/Game/GeneratedCustomers/ElegantV6/M_Source_%s.M_Source_%s"),Parts[M],Parts[M]);
        auto* Mat=LoadObject<UMaterialInterface>(nullptr,*MatPath);
        if(!Mat)return false;
        RawVisual->SetMaterial(M,Mat);
    }
    // Only the original source sections are rendered; the imported FBX is
    // retained as a hidden rig. No imported UVs/material slots can leak in.
    Body->SetVisibility(false,false);Body->SetHiddenInGame(true,false);Body->SetCastShadow(false);
    RawVisual->SetVisibility(true,false);RawVisual->SetHiddenInGame(false,false);RawVisual->SetCastShadow(true);
    bRawSourceReady=true;
    UE_LOG(LogTemp,Display,TEXT("Elegant E6: raw original mesh active, 7435 triangles, 3 verified source materials"));
    return true;
}
void ANightShiftHuman::FindSourceTips() {
    for(int32 D=0;D<5;++D) {
        const int32 I=Digits[1][D][2],P=Digits[1][D][1];
        if(!RestComponent.IsValidIndex(I)||!RestComponent.IsValidIndex(P))continue;
        const FVector Origin=RestComponent[I].GetLocation();
        const FVector Along=(Origin-RestComponent[P].GetLocation()).GetSafeNormal();
        double Max=-1.e20;
        TArray<FVector> Candidates;
        for(const auto& V:SourceVertices) {
            float Influence=0;
            for(const auto& W:V.Weights)if(W.Bone==I)Influence+=W.Weight;
            if(Influence<.5f)continue;
            Candidates.Add(V.RestPosition);Max=FMath::Max(Max,FVector::DotProduct(V.RestPosition-Origin,Along));
        }
        FVector Center=FVector::ZeroVector;int32 Count=0;
        for(const FVector& V:Candidates)if(FVector::DotProduct(V-Origin,Along)>Max-.5/Scale){Center+=V;++Count;}
        if(Count>0){SourceTip[D]=RestComponent[I].InverseTransformPosition(Center/Count);bSourceTip[D]=true;}
    }
}
void ANightShiftHuman::UpdateRawSource(bool Create) {
    if(!bRawSourceReady)return;
    for(int32 B=0;B<SourceDeltas.Num();++B)SourceDeltas[B]=RestComponent[B].Inverse()*Component[B];
    for(int32 I=0;I<SourceVertices.Num();++I) {
        const auto& V=SourceVertices[I];
        const FVector RestP=V.RestPosition+(V.Morph[0]+V.Morph[1])*RawBlink+(V.Morph[2]+V.Morph[3])*RawSmile;
        FVector P=FVector::ZeroVector;
        for(const auto& W:V.Weights)P+=SourceDeltas[W.Bone].TransformPosition(RestP)*W.Weight;
        SourcePosed[I]=P;
    }
    const TArray<FLinearColor> Colors;
    const TArray<FProcMeshTangent> Tangents;
    const TArray<FVector2D> EmptyUV;
    const TCHAR* Parts[3]={TEXT("body"),TEXT("head"),TEXT("opacity")};
    for(int32 M=0;M<3;++M) {
        auto& S=SourceSections[M];
        for(int32 I=0;I<S.CornerVertices.Num();++I) {
            const int32 V=S.CornerVertices[I]; S.Positions[I]=SourcePosed[V];
            FVector N=FVector::ZeroVector;
            for(const auto& W:SourceVertices[V].Weights)N+=SourceDeltas[W.Bone].TransformVectorNoScale(S.RestNormals[I])*W.Weight;
            S.Normals[I]=N.GetSafeNormal();
        }
        if(Create) {
            RawVisual->CreateMeshSection_LinearColor(M,S.Positions,S.Indices,S.Normals,S.UVs,EmptyUV,EmptyUV,EmptyUV,Colors,Tangents,false,false);
            const FString Path=FString::Printf(TEXT("/Game/GeneratedCustomers/ElegantV6/M_Source_%s.M_Source_%s"),Parts[M],Parts[M]);
            RawVisual->SetMaterial(M,LoadObject<UMaterialInterface>(nullptr,*Path));
        } else RawVisual->UpdateMeshSection_LinearColor(M,S.Positions,S.Normals,S.UVs,EmptyUV,EmptyUV,EmptyUV,Colors,Tangents,false);
    }
}
