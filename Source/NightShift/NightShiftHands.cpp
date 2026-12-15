#include "NightShiftMode.h"
#include "NightShiftHuman.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace {
using namespace NightEncounter;
const FLinearColor Bakelite(.038f,.032f,.029f),Trim(.31f,.29f,.22f),Gold(.61f,.39f,.13f);
struct FRing { FVector Center; double Width; double Depth; };
struct FSurface {
    TArray<FVector> P,N;
    TArray<int32> I;
    void Sweep(const TArray<FRing>& Rings,FVector Side,int Sides=12) {
        for(int J=0;J<Rings.Num();++J) {
            const FRing& Ring=Rings[J];
            const FVector Along=(Rings[FMath::Min(J+1,Rings.Num()-1)].Center-Rings[FMath::Max(J-1,0)].Center).GetSafeNormal();
            Side=(Side-Along*(Along|Side)).GetSafeNormal();
            if(Side.IsNearlyZero()) Side=(Along^FVector::UpVector).GetSafeNormal();
            const FVector Across=Along^Side;
            const int Base=P.Num();
            for(int K=0;K<Sides;++K) {
                const double A=2.*PI*K/Sides;
                const FVector U=Side*FMath::Cos(A), V=Across*FMath::Sin(A);
                P.Add(Ring.Center+U*Ring.Width+V*Ring.Depth);
                N.Add((U/Ring.Width+V/Ring.Depth).GetSafeNormal());
                if(J>0) {
                    const int H=Base+K, Next=Base+(K+1)%Sides;
                    I.Append({H-Sides,H,Next,H-Sides,Next,Next-Sides});
                }
            }
        }
    }
    void Show(UProceduralMeshComponent* Mesh,int Slot,FLinearColor Color) {
        if(I.IsEmpty()) { Mesh->ClearMeshSection(Slot);return; }
        if(auto* Section=Mesh->GetProcMeshSection(Slot); Section && Section->ProcVertexBuffer.Num()==P.Num())
            Mesh->UpdateMeshSection_LinearColor(Slot,P,N,{},{},{});
        else Mesh->CreateMeshSection_LinearColor(Slot,P,I,N,{},{},{},false);
        auto* Mat=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Slot));
        if(!Mat) Mat=Mesh->CreateDynamicMaterialInstance(Slot,LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
        if(Mat) Mat->SetVectorParameterValue(TEXT("Color"),Color);
    }
};
}

void ANightShiftMode::BuildIncidentProps() {
    using namespace NightEncounter;
    auto Block=[&](FVector Point,FVector Size,FLinearColor Tint) {return Shape(Point,Size*.01,Tint,false);};
    auto* Stand=Block(PhoneBase+FVector(0,0,2.1),{27,30,4.2},Bakelite);
    Block(PhoneBase+FVector(0,0,4.4),{26,29,.8},Trim);
    Block(PhoneBase+FVector(1,0,5),{22,27,1},Bakelite);
    for(int R=0;R<4;++R) for(int C=0;C<3;++C) {
        const FVector Button=PhoneBase+FVector(-1.+R*3.1,-4.+C*4,5.9);
        Block(Button,{2.48,3.35,.96},R==3 && C==2?FLinearColor(.51f,.043f,.022f):FLinearColor(.67f,.63f,.52f));
        const FString Label=R==3?(C==0?TEXT("*"):C==1?TEXT("0"):TEXT("#")):FString::FromInt(1+R*3+C);
        Sign(Button+FVector(0,0,.54),FRotator(90,0,0),Label,1.8f,FColor(20,18,16));
    }
    Block(PhoneBase+FVector(3,10,5.8),{11,3.6,.6},Trim);
    Sign(PhoneBase+FVector(3,10,6.17),FRotator(90,0,0),TEXT("LINE 1"),1.5,FColor(18,18,16));
    const FVector Cradle=PhoneBase+FVector(-8,0,10);
    Receiver=Block(Cradle,{4.6,22,3.6},Bakelite);
    auto Child=[](AStaticMeshActor* Parent,AStaticMeshActor* Part) {
        Part->AttachToActor(Parent,FAttachmentTransformRules::KeepWorldTransform);
    };
    for(int Side:{-1,1}) {
        const FVector End=Cradle+FVector(0,Side*10.4,-.5);
        Child(Receiver,Shape(End,{.079,.088,.071},Bakelite,false,true));
        Child(Receiver,Cylinder(End-FVector(0,0,2.45),{.076,.076,.022},Bakelite));
        Child(Receiver,Cylinder(End-FVector(0,0,3.65),{.063,.063,.003},Trim));
        Block(End+FVector(0,0,-4),{8,8,2},Bakelite);
    }
    auto Surface=[&]() {
        auto* Mesh=NewObject<UProceduralMeshComponent>(Stand);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        Mesh->RegisterComponent();
        Mesh->SetWorldTransform(FTransform::Identity);
        return Mesh;
    };
    ActionArm=Surface(); Cord=Surface();
    ActionArm->SetCastShadow(true);
    ActionArm->SetHiddenInSceneCapture(true);
    SetReceiver(Cradle,FRotator::ZeroRotator);
    Block(Lock-FVector(5,0,0),{8,12,25},Bakelite);
    Block(Lock-FVector(.95,0,0),{.5,10,23},Trim);
    Cylinder(Lock,{.073,.073,.028},Gold)->SetActorRotation(FRotator(90,0,0));
    Block(Lock+FVector(1.42,0,0),{.21,.93,4.1},Bakelite);
    LockIndicator=Block(Lock+FVector(0,0,8),{2.2,4.6,2.2},FLinearColor(.05f,.82f,.24f));
    LockIndicator->SetActorHiddenInGame(true);
    Sign(Lock+FVector(1,0,-8),FRotator::ZeroRotator,TEXT("LOCK"),2.4f,FColor(17,19,19));
    DoorKey=Block(Lock,{9,.68,1.6},Gold);
    Child(DoorKey,Block(Lock+FVector(6.5,0,0),{4,.91,4.1},Gold));
    for(int I=0;I<3;++I) Child(DoorKey,Block(Lock+FVector(-3.+1.8*I,0,-.96),{.87,.65,.73},Gold));
    DoorKey->SetActorHiddenInGame(true);
    DoorKey->SetActorLocation({0,0,-500});
}

void ANightShiftMode::SetReceiver(FVector Center,FRotator Angle) {
    Receiver->SetActorLocationAndRotation(Center,Angle);
    const FVector A=PhoneBase+FVector(8.,-14.,3.);
    const FVector B=Center+Angle.RotateVector({0,-13,0});
    const FVector Axis=(B-A).GetSafeNormal();
    const FVector Across=(Axis^FVector::UpVector).GetSafeNormal();
    TArray<FRing> Rings;
    for(int J=0;J<=144;++J) {
        const double U=J/144., S=FMath::Sin(PI*U), Twist=U*32*PI;
        FVector P=FMath::Lerp(A,B,U)+FVector(6,-6,-FMath::Min(17.,.18*(B-A).Size()))*S;
        P+=.79*(Across*FMath::Cos(Twist)+(Across^Axis)*FMath::Sin(Twist));
        Rings.Add({P,.275,.275});
    }
    FSurface Cable;
    Cable.Sweep(Rings,Axis,6);
    Cable.Show(Cord,0,Bakelite);
}

// Skin the right sleeve and hand from the original rig in wrist space. The
// receiver and key drive the wrist, so the fingers stay with the prop as it turns.
void ANightShiftHuman::DrawClerkArm(UProceduralMeshComponent* Mesh,FVector Start,FVector Wrist,FRotator Facing,float Grip,bool Key) {
    if(!bRawSourceReady) return;
    for(const auto& Chain:Digits[1]) for(int B:Chain) if(!Rest.IsValidIndex(B)) return;
    const FVector Origin=RestComponent[Hand[1]].GetLocation();
    auto Base=[&](int D){return RestComponent[Digits[1][D][0]].GetLocation()-Origin;};
    const FVector X=(Base(1)+Base(2)+Base(3)+Base(4)).GetSafeNormal();
    const FVector Across=Base(4)-Base(1);
    const FVector Side=(Across-X*(X|Across)).GetSafeNormal();
    const FVector NormalAxis=X^Side;
    const FVector Z=(NormalAxis|Base(0))>0?-NormalAxis:NormalAxis;
    auto Project=[&](FVector V){return FVector(V|X,V|Side,V|Z);};
    Local=Rest;
    for(int D=0;D<5;++D) for(int J=0;J<3;++J) {
        const int B=Digits[1][D][J];
        const auto Axis=[&](FVector V){return RestComponent[B].GetRotation().UnrotateVector(V);};
        const double Wrap[]={.67+.025*D,1.04,.59};
        const double Pinch[]={.23,.99,.61};
        const double Oppose[]={.72,.35,.08};
        const double Curl=(Key && D==1?Pinch[J]:Wrap[J])*Grip+.052;
        const FQuat Bend=D==0?
            FQuat(Axis(X^Side),(J==1?.48:.03)*Grip)*FQuat(Axis(Side^Z),Oppose[J]*Grip):
            FQuat(Axis(X^Side),Key && D==1 && J==0?.33:0.)*FQuat(Axis(Z^X),Curl);
        Local[B].SetRotation(Rest[B].GetRotation()*Bend);
    }
    Rebuild();
    for(int B=0;B<SourceDeltas.Num();++B) SourceDeltas[B]=RestComponent[B].Inverse()*Component[B];
    const FQuat Pose=Facing.Quaternion();
    const FQuat Sleeve=FQuat::FindBetweenNormals(Facing.Vector(),(Wrist-Start).GetSafeNormal())*Pose;
    const auto& BodyPart=SourceSections[0];
    TArray<FVector> P,N;
    TArray<FVector2D> UV;
    TArray<int32> Indices;
    for(int I=0;I<BodyPart.Indices.Num();I+=3) {
        bool Include=true;
        for(int J=0;J<3;++J) {
            const int Corner=BodyPart.Indices[I+J];
            const FVector V=Project(SourceVertices[BodyPart.CornerVertices[Corner]].RestPosition-Origin);
            if(BodyPart.UVs[Corner].Y<.84 || V.X<-2 || FMath::Abs(V.Y)>8 || FMath::Abs(V.Z)>8) { Include=false; break; }
        }
        if(!Include) continue;
        for(int J=0;J<3;++J) {
            const int Corner=BodyPart.Indices[I+J];
            const auto& V=SourceVertices[BodyPart.CornerVertices[Corner]];
            FVector Point=FVector::ZeroVector, Normal=FVector::ZeroVector;
            for(const auto& W:V.Weights) {
                Point+=SourceDeltas[W.Bone].TransformPosition(V.RestPosition)*W.Weight;
                Normal+=SourceDeltas[W.Bone].TransformVectorNoScale(BodyPart.RestNormals[Corner])*W.Weight;
            }
            const FVector C=Project(Point-Origin);
            // The skin at the wrist follows the cuff, even during pronation.
            const FQuat Frame=FQuat::Slerp(Sleeve,Pose,FMath::SmoothStep(.1,5.7,C.X));
            Indices.Add(P.Num());
            P.Add(Wrist+Frame.RotateVector(C));
            N.Add(Frame.RotateVector(Project(Normal)).GetSafeNormal());
            UV.Add(BodyPart.UVs[Corner]);
        }
    }
    if(!Mesh->GetNumSections()) {
        Mesh->SetMaterial(0,RawVisual->GetMaterial(0));
        Mesh->CreateMeshSection_LinearColor(0,P,Indices,N,UV,{},{},{},{},{},false,false);
    } else Mesh->UpdateMeshSection_LinearColor(0,P,N,UV,{},{},{},{},{},false);
    // The hand ends at the skin seam in the E6 atlas. Fit a work jacket
    // around that seam instead of stretching the business suit to the camera.
    const FVector Along=(Wrist-Start).GetSafeNormal();
    const auto SideAxis=Sleeve.GetRightVector();
    const auto Cuff=[&](double D){return Wrist-Along*D;};
    FSurface Knit,TrimBand,Cloth;
    TArray<FRing> Rings;
    Rings.Add({Cuff(-.63),2.74,1.8});
    Rings.Add({Cuff(-.48),3.84,2.78});
    for(int R=0;R<16;++R) {
        double Edge=.055*(R%2)+R*.014;
        Rings.Add({Cuff(.24*R),3.86+Edge,2.83+Edge});
    }
    Knit.Sweep(Rings,SideAxis,28);
    Knit.Show(Mesh,1,FLinearColor(.025f,.055f,.05f));
    TrimBand.Sweep({{Cuff(.72),4,2.98},{Cuff(.95),4,2.98},{Cuff(1.04),3.9,2.88}},SideAxis,28);
    TrimBand.Show(Mesh,2,FLinearColor(.49f,.31f,.104f));
    Cloth.Sweep({{Cuff(3.2),3.97,3.02},{Cuff(3.61),4.47,3.62},
        {Cuff(4.4),4.83,3.98},{Cuff(5.3),4.69,3.86},{Cuff(6.6),4.84,4.14},
        {Cuff(8.7),5.18,4.47},{Cuff(9.1),5.07,4.33},{Cuff(10.3),5.3,4.42},
        {Cuff(14),5.45,4.85},{Cuff(21),5.97,5.37},{Cuff(33),6.4,6.1},{Start-Along*11,7,6.5}},SideAxis,24);
    // Offset the folds around the sleeve. Vary the normal along the fabric
    // so the ridges catch light as the wrist turns.
    for(int K=24;K<Cloth.P.Num()-24;++K) {
        const double A=2.*PI*(K%24)/24.;
        const double Fold=FMath::Sin(2*A+K/24)*.27+.11*FMath::Sin(5*A);
        Cloth.P[K]+=Along*Fold+Cloth.N[K]*(.19*FMath::Cos(6*A+.4*(K/24)));
    }
    for(int K=24;K<Cloth.P.Num()-24;++K) {
        const FVector Longitudinal=(Cloth.P[K+24]-Cloth.P[K-24]).GetSafeNormal();
        const FVector Circumference=Cloth.P[K+(K%24==23?-23:1)]-Cloth.P[K-(K%24==0?-23:1)];
        Cloth.N[K]=(Circumference^Longitudinal).GetSafeNormal();
    }
    Cloth.Show(Mesh,3,FLinearColor(.032f,.101f,.081f));
}

void ANightShiftMode::DrawLimb(FVector Start,FVector Palm,FRotator Facing,float Grip) {
    if(!ClerkRig) {
        ClerkRig=GetWorld()->SpawnActor<ANightShiftHuman>();
        if(!ClerkRig) return;
        ClerkRig->SetActorHiddenInGame(true);
        if(!ClerkRig->Init(2)) return;
    }
    ActionArm->SetVisibility(true);
    ClerkRig->DrawClerkArm(ActionArm,Start,Palm-Facing.Vector()*6.3,Facing,Grip,Incident==EIncident::TurnKey);
}

void ANightShiftMode::AnimateIncident() {
    using namespace NightEncounter;
    auto Ease=[&](float A,float B){return FMath::SmoothStep(A,B,Elapsed);};
    auto View=[&](FVector End,FVector Aim,float W) {
        const auto Pos=FMath::Lerp(ViewOrigin,End,W);
        const auto Q=FQuat::Slerp(ViewAngle.Quaternion(),(Aim-End).Rotation().Quaternion(),W);
        ActionView->SetActorLocationAndRotation(Pos,Q);
    };
    if(Incident==EIncident::Call) {
        const float Finish=.85f+CallDuration;
        const float Focus=Ease(0,.37f)*(1-Ease(Finish+.39f,Finish+.79f));
        const float Grip=Ease(.26f,.49f)*(1-Ease(Finish+.35f,Finish+.53f));
        const float Lift=Ease(.48f,1.02f)*(1-Ease(Finish,Finish+.38f));
        const FVector Eye=PhoneBase+FVector(48,22,59);
        View(Eye,PhoneBase+FVector(-4,0,7+Lift*42),Focus);
        const FVector Center=PhoneBase+FMath::Lerp(FVector(-8,0,10),FVector(40,-8,56),Lift)+FVector(0,0,10*FMath::Sin(PI*Lift));
        const FRotator R(0,0,90*Lift);
        SetReceiver(Center,R);
        const float Reach=Ease(.05f,.42f)*(1-Ease(Finish+.39f,Finish+.78f));
        const FVector Palm=Center+R.RotateVector({0,0,4.2})+FVector(45,-38,-19)*(1-Reach);
        DrawLimb(Eye+FVector(10,-54,-49),Palm,FRotator(-9*(1-Lift),180,-90*Lift),Grip);
    } else if(Incident==EIncident::TurnKey) {
        const float Focus=Ease(0,.33f)*(1-Ease(1.01f,1.35f));
        const float Reach=Ease(.12f,.54f)*(1-Ease(.94f,1.28f));
        const float Turn=Ease(.54f,.84f);
        View(Lock+FVector(54,18,26),Lock,Focus);
        const FVector At=Lock+FVector(4,0,0)+FVector(31,-29,-24)*(1-Reach);
        DoorKey->SetActorLocationAndRotation(At,FRotator(0,0,90*Turn));
        const FRotator Q(1,180,12-90*Turn);
        DrawLimb(Lock+FVector(64,-46,-22),At+Q.RotateVector({-10.7,0,4}),Q,.97f);
    }
}
