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
    // Load both close-up materials at store startup, before the first call.
    ActionArm->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/GeneratedCustomers/ElegantV6/M_ClerkSkin.M_ClerkSkin")));
    ActionArm->SetMaterial(1,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/GeneratedCustomers/ElegantV6/M_ClerkSleeve.M_ClerkSleeve")));
    // In editor game mode the renderer may defer the shaders until the
    // first visible draw. Finish just these two while loading the store.
    for(int Slot=0;Slot<2;++Slot)
        if(auto* Material=ActionArm->GetMaterial(Slot)) Material->EnsureIsComplete();
    ActionArm->SetCastShadow(true);
    ActionArm->SetHiddenInSceneCapture(true);
    // Create the actual procedural sections below the floor while the menu
    // loads, so the first visible frame already has the correct vertex factory.
    DrawLimb({44,-30,-540},{0,0,-500},FRotator(0,180,0),0);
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

void ANightShiftMode::DrawLimb(FVector Start,FVector Wrist,FRotator Facing,float Grip) {
    if(!ClerkRig) {
        ClerkRig=GetWorld()->SpawnActor<ANightShiftHuman>();
        if(!ClerkRig) return;
        ClerkRig->SetActorHiddenInGame(true);
        if(!ClerkRig->Init(2)) return;
    }
    ActionArm->SetWorldLocation(FVector::ZeroVector);
    ActionArm->SetVisibility(true);
    ClerkRig->DrawClerkArm(ActionArm,Start,Wrist,Facing,Grip,Incident==EIncident::TurnKey);
}

void ANightShiftMode::AnimateIncident() {
    using namespace NightEncounter;
    // Keep the render proxy alive throughout the camera transition. Hiding
    // and recreating it on the first visible frame flashes the default shader.
    auto ParkArm=[&]() {
        ActionArm->SetWorldLocation(FVector(0,0,-600));
        ActionArm->SetVisibility(true);
    };
    auto Ease=[&](float A,float B){return FMath::SmoothStep(A,B,Elapsed);};
    auto View=[&](FVector End,FVector Aim,float W) {
        const auto Pos=FMath::Lerp(ViewOrigin,End,W);
        const auto Q=FQuat::Slerp(ViewAngle.Quaternion(),(Aim-End).Rotation().Quaternion(),W);
        ActionView->SetActorLocationAndRotation(Pos,Q);
    };
    if(Incident==EIncident::Call) {
        const float Finish=.85f+CallDuration;
        const float Focus=Ease(0,.27f)*(1-Ease(Finish+.53f,Finish+.79f));
        const float Grip=Ease(.26f,.49f)*(1-Ease(Finish+.35f,Finish+.53f));
        const float Lift=Ease(.48f,1.02f)*(1-Ease(Finish,Finish+.38f));
        const FVector Eye=PhoneBase+FVector(48,22,59);
        View(Eye,PhoneBase+FVector(-4,0,7+Lift*42),Focus);
        const FVector Center=PhoneBase+FMath::Lerp(FVector(-8,0,10),FVector(40,-8,56),Lift)+FVector(0,0,10*FMath::Sin(PI*Lift));
        const FRotator R(0,0,90*Lift);
        SetReceiver(Center,R);
        const float Reach=Ease(.12f,.43f)*(1-Ease(Finish+.41f,Finish+.71f));
        if(Reach<=.001f || Focus<.72f) { ParkArm(); return; }
        // Rotate the palm around the handle, then lift them as a unit.
        const FRotator Facing=(R.Quaternion()*FRotator(-10+15*Lift,174,0).Quaternion()).Rotator();
        const FVector Wrist=Center-Facing.RotateVector({6.91,0,-4.04})
            +FVector(49,-35,-16)*(1-Reach)+FVector(0,0,9*FMath::Sin(PI*Reach));
        DrawLimb(Eye+FVector(9,-53,-52+12*Lift),Wrist,Facing,Grip);
    } else if(Incident==EIncident::TurnKey) {
        const float Focus=Ease(0,.22f)*(1-Ease(1.16f,1.35f));
        const float Reach=Ease(.21f,.54f)*(1-Ease(.92f,1.16f));
        const float Turn=Ease(.54f,.84f);
        View(Lock+FVector(50,22,22),Lock,Focus);
        // Keep the arm out of the wide shot while the player's view turns
        // towards the lock, including when approaching from the side.
        DoorKey->SetActorHiddenInGame(Reach<=.001f);
        if(Reach<=.001f) { ParkArm(); return; }
        const FVector At=Lock+FVector(4,0,0)+FVector(32,-34,-32)*(1-Reach)+FVector(0,0,6*FMath::Sin(PI*Reach));
        DoorKey->SetActorLocationAndRotation(At,FRotator(0,0,90*Turn));
        const FRotator Q=(FRotator(0,0,90*Turn).Quaternion()*FRotator(-8,164,29).Quaternion()).Rotator();
        const FVector Wrist=At+FVector(6.5,0,0)-Q.RotateVector({9.92,-3.04,-4.32});
        DrawLimb(Lock+FVector(65,-39+7*Turn,-20),Wrist,Q,1.f);
    }
}
