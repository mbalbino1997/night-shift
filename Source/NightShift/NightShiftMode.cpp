#include "NightShiftMode.h"
#include "NightShiftPawn.h"
#include "NightShiftHUD.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"

namespace {
const FVector Entrance(-680,-330,0);
const FVector ShelfStop(-250,120,0);
const FVector Till(245,-100,0);
const FVector PlayerStart(525,-100,100);
const TCHAR* Names[]={TEXT("Truck driver"),TEXT("Student"),TEXT("Office worker"),TEXT("Regular"),TEXT("Traveller"),TEXT("Night worker")};
const FLinearColor Coats[]={FLinearColor(.22f,.32f,.5f),FLinearColor(.5f,.2f,.3f),FLinearColor(.12f,.12f,.16f),FLinearColor(.3f,.48f,.26f),FLinearColor(.56f,.36f,.15f),FLinearColor(.32f,.33f,.36f)};
}
ANightShiftMode::ANightShiftMode() {
    DefaultPawnClass=ANightShiftPawn::StaticClass();
    HUDClass=ANightShiftHUD::StaticClass();
    PrimaryActorTick.bCanEverTick=true;
}
AStaticMeshActor* ANightShiftMode::Shape(FVector P,FVector S,FLinearColor Color,bool bCollision,bool bSphere) {
    auto* Actor=GetWorld()->SpawnActor<AStaticMeshActor>(P,FRotator::ZeroRotator);
    if(!Actor) return nullptr;
    auto* Mesh=Actor->GetStaticMeshComponent();
    Mesh->SetMobility(EComponentMobility::Movable);
    auto* Asset=LoadObject<UStaticMesh>(nullptr,bSphere?TEXT("/Engine/BasicShapes/Sphere.Sphere"):TEXT("/Engine/BasicShapes/Cube.Cube"));
    Mesh->SetStaticMesh(Asset);
    Actor->SetActorScale3D(S);
    Mesh->SetCollisionEnabled(bCollision?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
    if(bCollision) Mesh->SetCollisionProfileName(TEXT("BlockAll"));
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if(Base) { auto* Mat=Mesh->CreateDynamicMaterialInstance(0,Base); if(Mat) Mat->SetVectorParameterValue(TEXT("Color"),Color); }
    return Actor;
}
void ANightShiftMode::BuildStore() {
    auto Box=[this](FVector P,FVector S,FLinearColor C,bool Coll=true,bool Sphere=false){ Fixtures.Add(Shape(P,S,C,Coll,Sphere)); };
    const FLinearColor Wall(.29f,.32f,.34f), Floor(.17f,.18f,.19f), Metal(.12f,.14f,.15f);
    Box(FVector(0,0,-12),FVector(16,10,.24f),Floor);
    Box(FVector(0,0,315),FVector(16,10,.2f),Wall);
    Box(FVector(0,500,150),FVector(16,.2f,3),Wall);
    Box(FVector(0,-500,150),FVector(16,.2f,3),Wall);
    Box(FVector(800,0,150),FVector(.2f,10,3),Wall);
    Box(FVector(-800,100,150),FVector(.2f,8,3),Wall);
    Box(FVector(-800,-360,150),FVector(.1f,2.7f,3),FLinearColor(.025f,.055f,.07f));
    for(int32 X=-700;X<=700;X+=100) for(int32 Y=-400;Y<=400;Y+=100)
        Box(FVector(X,Y,.5f),FVector(.96f,.96f,.01f),((X+Y)/100)%2?FLinearColor(.25f,.26f,.27f):Floor,false);
    // Keep an unobstructed route from entrance to shelves and checkout.
    for(float Y:{250.f,390.f}) {
        for(int32 Level=0;Level<4;++Level) {
            Box(FVector(-140,Y,20+Level*48),FVector(5.4f,.85f,.08f),Metal);
            if(Level<3) for(int32 I=0;I<11;++I) {
                const FLinearColor C=(I%3==0)?FLinearColor(.54f,.18f,.09f):(I%3==1?FLinearColor(.13f,.38f,.55f):FLinearColor(.62f,.54f,.27f));
                Box(FVector(-380+I*46,Y,43+Level*48),FVector(.28f,.42f,.36f),C,false);
            }
        }
        Box(FVector(-415,Y,90),FVector(.09f,.9f,1.8f),Metal);
        Box(FVector(135,Y,90),FVector(.09f,.9f,1.8f),Metal);
    }
    for(int32 I=0;I<6;++I) {
        Box(FVector(-560+I*180,-455,105),FVector(1.65f,.7f,2.1f),FLinearColor(.15f,.23f,.27f));
        Box(FVector(-560+I*180,-415,110),FVector(1.42f,.06f,1.8f),FLinearColor(.24f,.34f,.38f),false);
    }
    Box(FVector(375,-100,52),FVector(.95f,2.5f,1.04f),FLinearColor(.32f,.23f,.15f));
    Box(FVector(375,-100,108),FVector(1.05f,2.6f,.12f),Metal);
    Box(FVector(391,-185,125),FVector(.45f,.5f,.25f),FLinearColor(.09f,.1f,.11f));
    Box(FVector(391,-185,140),FVector(.4f,.42f,.07f),FLinearColor(.12f,.5f,.24f));
    Box(FVector(424,0,119),FVector(.19f,.19f,.12f),FLinearColor(.8f,.025f,.02f),false,true);
    for(float X:{-550.f,0.f,550.f}) for(float Y:{-250.f,250.f}) {
        Box(FVector(X,Y,297),FVector(2.4f,.24f,.1f),FLinearColor(.8f,.85f,.78f),false);
        auto* L=GetWorld()->SpawnActor<APointLight>(FVector(X,Y,272),FRotator::ZeroRotator);
        if(L) { if(auto* C=L->FindComponentByClass<UPointLightComponent>()) { C->SetMobility(EComponentMobility::Movable); C->SetIntensity(5500); C->SetAttenuationRadius(650); C->SetLightColor(FLinearColor(.78f,.87f,1)); } }
    }
    CheckoutLight=GetWorld()->SpawnActor<APointLight>(FVector(320,-100,260),FRotator::ZeroRotator);
    if(CheckoutLight) { if(auto* C=CheckoutLight->FindComponentByClass<UPointLightComponent>()) { C->SetMobility(EComponentMobility::Movable); C->SetIntensity(2600); C->SetAttenuationRadius(450); } }
    SecurityCamera=GetWorld()->SpawnActor<ACameraActor>(FVector(690,-340,282),FRotator(-20,155,0));
    if(SecurityCamera) SecurityCamera->GetCameraComponent()->SetFieldOfView(85);
}
void ANightShiftMode::StartPlay() {
    Super::StartPlay();
    Random.GenerateNewSeed();
    BuildStore();
    if(auto* PC=GetWorld()->GetFirstPlayerController()) {
        if(!PC->GetPawn()) {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            if(auto* NewPawn=GetWorld()->SpawnActor<ANightShiftPawn>(PlayerStart,FRotator(0,180,0),Params)) PC->Possess(NewPawn);
        }
        if(APawn* P=PC->GetPawn()) { P->SetActorLocation(PlayerStart); P->SetActorRotation(FRotator(0,180,0)); }
        PC->SetControlRotation(FRotator(0,180,0));
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor=false;
    }
    SpawnCustomer();
}
EShiftAnomaly ANightShiftMode::SelectAnomaly() {
    if(bFirst) { bFirst=false; return EShiftAnomaly::None; }
    if(Random.FRand()<.43f) return EShiftAnomaly::None;
    // Adaptive weights are bounded; all evidence remains stable for each encounter.
    const float W[]={1.f,1.f,ScanUses>Rules.Mistakes+3?.8f:1.6f,CCTVUses>3?.8f:1.5f,1.f,1.f};
    float Total=0; for(float X:W) Total+=X;
    float Pick=Random.FRandRange(0,Total);
    for(int32 I=0;I<6;++I) { Pick-=W[I]; if(Pick<=0) return static_cast<EShiftAnomaly>(I+1); }
    return EShiftAnomaly::Duplicate;
}
void ANightShiftMode::ClearCustomer() {
    for(const auto& A:CustomerParts) if(IsValid(A.Get())) A->Destroy();
    for(const auto& A:Products) if(IsValid(A.Get())) A->Destroy();
    CustomerParts.Reset(); Products.Reset();
    if(IsValid(Duplicate.Get())) Duplicate->Destroy();
    Duplicate=nullptr;
    if(CheckoutLight) { if(auto* C=CheckoutLight->FindComponentByClass<UPointLightComponent>()) C->SetLightColor(FLinearColor::White); }
}
void ANightShiftMode::SpawnCustomer() {
    ClearCustomer();
    Profile=Rules.Hour%6;
    Required=2+(Profile%2); Scanned=0; PhaseTime=0;
    Anomaly=SelectAnomaly();
    CustomerPos=Entrance;
    const auto Coat=Coats[Profile];
    CustomerParts.Add(Shape(Entrance+FVector(0,0,108),FVector(.39f,.50f,.65f),Coat,false));
    CustomerParts.Add(Shape(Entrance+FVector(0,0,166),FVector(.30f,.27f,Anomaly==EShiftAnomaly::Head?.68f:.31f),FLinearColor(.62f,.40f,.29f),false,true));
    CustomerParts.Add(Shape(Entrance+FVector(0,-20,102),FVector(.17f,.16f,.66f),Coat,false));
    CustomerParts.Add(Shape(Entrance+FVector(0,20,102),FVector(.17f,.16f,.66f),Coat,false));
    CustomerParts.Add(Shape(Entrance+FVector(0,-20,62),FVector(.16f,.15f,Anomaly==EShiftAnomaly::Hand?.65f:.17f),FLinearColor(.62f,.40f,.29f),false));
    CustomerParts.Add(Shape(Entrance+FVector(0,20,62),FVector(.16f,.15f,.17f),FLinearColor(.62f,.40f,.29f),false));
    CustomerParts.Add(Shape(Entrance+FVector(0,-12,37),FVector(.19f,.18f,.74f),FLinearColor(.085f,.09f,.11f),false));
    CustomerParts.Add(Shape(Entrance+FVector(0,12,37),FVector(.19f,.18f,.74f),FLinearColor(.085f,.09f,.11f),false));
    Phase=EShiftPhase::Arriving; Status=TEXT("A customer is entering.");
}
void ANightShiftMode::SetCustomerPosition(FVector Pos) {
    const FVector Offset=Pos-CustomerPos;
    for(const auto& A:CustomerParts) if(IsValid(A.Get())) A->AddActorWorldOffset(Offset);
    CustomerPos=Pos;
}
void ANightShiftMode::MoveCustomer(FVector Target,float DT,EShiftPhase Next) {
    SetCustomerPosition(FMath::VInterpConstantTo(CustomerPos,Target,DT,210.f));
    if(FVector::DistSquared(CustomerPos,Target)<4.f) { Phase=Next; PhaseTime=0; if(Next==EShiftPhase::Checkout) EnterCheckout(); }
}
void ANightShiftMode::EnterCheckout() {
    Status=TEXT("Inspect the customer and products. Make a decision.");
    for(int32 I=0;I<Required;++I) {
        const bool Bad=(I==0 && Anomaly==EShiftAnomaly::Product);
        Products.Add(Shape(FVector(346,-35+I*29,130),FVector(.23f,.24f,Bad?.75f:.27f),Bad?FLinearColor(.72f,.04f,.04f):FLinearColor(.16f,.56f,.25f),false));
    }
    if(Anomaly==EShiftAnomaly::Light && CheckoutLight) { if(auto* C=CheckoutLight->FindComponentByClass<UPointLightComponent>()) C->SetLightColor(FLinearColor(1,.03f,.03f)); }
    if(Anomaly==EShiftAnomaly::Duplicate || Anomaly==EShiftAnomaly::CCTV) {
        Duplicate=Shape(FVector(-680,-330,90),FVector(.40f,.50f,1.8f),FLinearColor(.12f,.13f,.14f),false);
        if(Duplicate && Anomaly==EShiftAnomaly::CCTV) Duplicate->SetActorHiddenInGame(!bCCTV);
    }
}
void ANightShiftMode::Tick(float DT) {
    Super::Tick(DT); PhaseTime+=DT; if(bCCTV) CCTVSeconds+=DT;
    switch(Phase) {
    case EShiftPhase::Arriving: MoveCustomer(ShelfStop,DT,EShiftPhase::Shopping); break;
    case EShiftPhase::Shopping: if(PhaseTime>1.3f) MoveCustomer(Till,DT,EShiftPhase::Checkout); break;
    case EShiftPhase::Departing:
        SetCustomerPosition(FMath::VInterpConstantTo(CustomerPos,Entrance,DT,270.f));
        if(FVector::DistSquared(CustomerPos,Entrance)<4.f) {
            ClearCustomer();
            if(Rules.Won()) { Phase=EShiftPhase::Won; Status=TEXT("06:00. You survived. Press T to play again."); }
            else SpawnCustomer();
        } break;
    case EShiftPhase::Resetting: if(PhaseTime>2.2f) SpawnCustomer(); break;
    default: break;
    }
}
bool ANightShiftMode::AtCounter(APawn* P) const {
    return P && !bCCTV && FVector::Dist2D(P->GetActorLocation(),PlayerStart)<245.f;
}
void ANightShiftMode::Scan(APawn* P) {
    if(Phase!=EShiftPhase::Checkout || !AtCounter(P)) return;
    if(Scanned<Required) { ++Scanned; ++ScanUses; Status=TEXT("Product scanned. Inspect remaining evidence."); }
}
void ANightShiftMode::Decide(APawn* P,bool bReject) {
    if(Phase!=EShiftPhase::Checkout || !AtCounter(P)) return;
    if(!bReject && Scanned<Required) { Status=TEXT("Scan all products before accepting payment."); return; }
    bCorrect=Rules.Resolve(bReject,Anomaly);
    PhaseTime=0;
    if(bCorrect) { Status=bReject?TEXT("Correct. Customer rejected."):TEXT("Payment accepted."); Phase=EShiftPhase::Departing; }
    else { Status=TEXT("WRONG DECISION. The clock resets."); ClearCustomer(); Phase=EShiftPhase::Resetting; }
}
void ANightShiftMode::ToggleCCTV() {
    if(auto* PC=GetWorld()->GetFirstPlayerController()) {
        if(!SecurityCamera || !PC->GetPawn()) return;
        bCCTV=!bCCTV;
        if(bCCTV) { ++CCTVUses; PC->SetViewTarget(SecurityCamera); PC->SetIgnoreMoveInput(true); PC->SetIgnoreLookInput(true); }
        else { PC->SetViewTarget(PC->GetPawn()); PC->SetIgnoreMoveInput(false); PC->SetIgnoreLookInput(false); }
        if(Duplicate && Anomaly==EShiftAnomaly::CCTV) Duplicate->SetActorHiddenInGame(!bCCTV);
    }
}
void ANightShiftMode::RestartShift() {
    if(bCCTV) ToggleCCTV();
    Rules=FShiftRules{}; bFirst=true; CCTVUses=0; ScanUses=0; CCTVSeconds=0; SpawnCustomer();
}
FString ANightShiftMode::GetStatus() const { return Status; }
FString ANightShiftMode::GetCustomerLabel() const { return Names[Profile]; }
