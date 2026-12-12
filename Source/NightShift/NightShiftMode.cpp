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
const FLinearColor Coats[]={FLinearColor(.22,.32,.5),FLinearColor(.5,.2,.3),FLinearColor(.12,.12,.16),FLinearColor(.3,.48,.26),FLinearColor(.56,.36,.15),FLinearColor(.32,.33,.36)};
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
    const FLinearColor Wall(.29,.32,.34), Floor(.17,.18,.19), Metal(.12,.14,.15);
    Box(FVector(0,0,-12),FVector(16,10,.24),Floor);
    Box(FVector(0,0,315),FVector(16,10,.2),Wall);
    Box(FVector(0,500,150),FVector(16,.2,3),Wall);
    Box(FVector(0,-500,150),FVector(16,.2,3),Wall);
    Box(FVector(800,0,150),FVector(.2,10,3),Wall);
    Box(FVector(-800,100,150),FVector(.2,8,3),Wall);
    Box(FVector(-800,-360,150),FVector(.1,2.7,3),FLinearColor(.025,.055,.07));
    for(int32 X=-700;X<=700;X+=100) for(int32 Y=-400;Y<=400;Y+=100)
        Box(FVector(X,Y,.5),FVector(.96,.96,.01),((X+Y)/100)%2?FLinearColor(.25,.26,.27):Floor,false);
    // Keep an unobstructed route from entrance to shelves and checkout.
    for(float Y:{250.f,390.f}) {
        for(int32 Level=0;Level<4;++Level) {
            Box(FVector(-140,Y,20+Level*48),FVector(5.4,.85,.08),Metal);
            if(Level<3) for(int32 I=0;I<11;++I) {
                const FLinearColor C=(I%3==0)?FLinearColor(.54,.18,.09):(I%3==1?FLinearColor(.13,.38,.55):FLinearColor(.62,.54,.27));
                Box(FVector(-380+I*46,Y,43+Level*48),FVector(.28,.42,.36),C,false);
            }
        }
        Box(FVector(-415,Y,90),FVector(.09,.9,1.8),Metal);
        Box(FVector(135,Y,90),FVector(.09,.9,1.8),Metal);
    }
    for(int32 I=0;I<6;++I) {
        Box(FVector(-560+I*180,-455,105),FVector(1.65,.7,2.1),FLinearColor(.15,.23,.27));
        Box(FVector(-560+I*180,-415,110),FVector(1.42,.06,1.8),FLinearColor(.24,.34,.38),false);
    }
    Box(FVector(375,-100,52),FVector(.95,2.5,1.04),FLinearColor(.32,.23,.15));
    Box(FVector(375,-100,108),FVector(1.05,2.6,.12),Metal);
    Box(FVector(391,-185,125),FVector(.45,.5,.25),FLinearColor(.09,.1,.11));
    Box(FVector(391,-185,140),FVector(.4,.42,.07),FLinearColor(.12,.5,.24));
    Box(FVector(424,0,119),FVector(.19,.19,.12),FLinearColor(.8,.025,.02),false,true);
    for(float X:{-550.f,0.f,550.f}) for(float Y:{-250.f,250.f}) {
        Box(FVector(X,Y,297),FVector(2.4,.24,.1),FLinearColor(.8,.85,.78),false);
        auto* L=GetWorld()->SpawnActor<APointLight>(FVector(X,Y,272),FRotator::ZeroRotator);
        if(L) { auto* C=L->GetPointLightComponent(); C->SetMobility(EComponentMobility::Movable); C->SetIntensity(5500); C->SetAttenuationRadius(650); C->SetLightColor(FLinearColor(.78,.87,1)); }
    }
    CheckoutLight=GetWorld()->SpawnActor<APointLight>(FVector(320,-100,260),FRotator::ZeroRotator);
    if(CheckoutLight) { CheckoutLight->GetPointLightComponent()->SetMobility(EComponentMobility::Movable); CheckoutLight->GetPointLightComponent()->SetIntensity(2600); CheckoutLight->GetPointLightComponent()->SetAttenuationRadius(450); }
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
        if(auto* P=PC->GetPawn()) { P->SetActorLocation(PlayerStart); P->SetActorRotation(FRotator(0,180,0)); }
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
    if(CheckoutLight) CheckoutLight->GetPointLightComponent()->SetLightColor(FLinearColor::White);
}
void ANightShiftMode::SpawnCustomer() {
    ClearCustomer();
    Profile=Rules.Hour%6;
    Required=2+(Profile%2); Scanned=0; PhaseTime=0;
    Anomaly=SelectAnomaly();
    CustomerPos=Entrance;
    const auto Coat=Coats[Profile];
    CustomerParts.Add(Shape(Entrance+FVector(0,0,108),FVector(.39,.50,.65),Coat,false));
    CustomerParts.Add(Shape(Entrance+FVector(0,0,166),FVector(.30,.27,Anomaly==EShiftAnomaly::Head?.68:.31),FLinearColor(.62,.40,.29),false,true));
    CustomerParts.Add(Shape(Entrance+FVector(0,-20,102),FVector(.17,.16,.66),Coat,false));
    CustomerParts.Add(Shape(Entrance+FVector(0,20,102),FVector(.17,.16,.66),Coat,false));
    CustomerParts.Add(Shape(Entrance+FVector(0,-20,62),FVector(.16,.15,Anomaly==EShiftAnomaly::Hand?.65:.17),FLinearColor(.62,.40,.29),false));
    CustomerParts.Add(Shape(Entrance+FVector(0,20,62),FVector(.16,.15,.17),FLinearColor(.62,.40,.29),false));
    CustomerParts.Add(Shape(Entrance+FVector(0,-12,37),FVector(.19,.18,.74),FLinearColor(.085,.09,.11),false));
    CustomerParts.Add(Shape(Entrance+FVector(0,12,37),FVector(.19,.18,.74),FLinearColor(.085,.09,.11),false));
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
        Products.Add(Shape(FVector(346,-35+I*29,130),FVector(.23,.24,Bad?.75:.27),Bad?FLinearColor(.72,.04,.04):FLinearColor(.16,.56,.25),false));
    }
    if(Anomaly==EShiftAnomaly::Light && CheckoutLight) CheckoutLight->GetPointLightComponent()->SetLightColor(FLinearColor(1,.03,.03));
    if(Anomaly==EShiftAnomaly::Duplicate || Anomaly==EShiftAnomaly::CCTV) {
        Duplicate=Shape(FVector(-680,-330,90),FVector(.40,.50,1.8),FLinearColor(.12,.13,.14),false);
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
