#include "NightShiftMode.h"
#include "NightShiftPawn.h"
#include "NightShiftHUD.h"
#include "NightShiftProduct.h"
#include "NightShiftHuman.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"

namespace {
const FVector Entrance(-1140,-330,0);
const FVector DoorInside(-560,-330,0);
const FVector ShelfStop(-250,85,0);
const FVector Till(245,-100,0);
const FVector PlayerStart(525,-100,100);
const TCHAR* Names[]={TEXT("Hurried customer"),TEXT("Young customer"),TEXT("Businessman"),TEXT("Elderly woman"),TEXT("Morning regular"),TEXT("Night worker")};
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
void ANightShiftMode::StartPlay() {
    Super::StartPlay();
    Random.GenerateNewSeed();
    if(FParse::Param(FCommandLine::Get(),TEXT("ShelfHand"))) {
        ShiftSetup.First=1;
        ShiftSetup.Versions[1]=EVisit::Sister;
    }
    // Let Unreal prepare the new face material during the menu and first visit.
    LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/GeneratedCustomers/SK_Customer_3.SK_Customer_3"));
    LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/GeneratedCustomers/SK_Customer_0.SK_Customer_0"));
    BuildStore();
    PlaceNote();
    BuildIncidentProps();
    if(auto* PC=GetWorld()->GetFirstPlayerController()) {
        if(!PC->GetPawn()) {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            if(auto* NewPawn=GetWorld()->SpawnActor<ANightShiftPawn>(PlayerStart,FRotator(0,180,0),Params)) PC->Possess(NewPawn);
        }
        OpenSetup();
    }
}

void ANightShiftMode::OpenSetup() {
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC || !PC->GetPawn()) return;
    ResetIncident();
    if(bCCTV) ToggleCCTV();
    ClearCustomer();
    Rules=FShiftRules{};
    Phase=EShiftPhase::Arriving;
    RewindTime=-1;
    UpdateClock();
    CCTVUses=ScanUses=0;
    CCTVSeconds=0;
    PC->GetPawn()->SetActorLocation(PlayerStart,false,nullptr,ETeleportType::TeleportPhysics);
    PC->GetPawn()->SetActorRotation(FRotator(0,180,0));
    PC->SetControlRotation(FRotator(0,180,0));
    PC->ResetIgnoreMoveInput();
    PC->ResetIgnoreLookInput();
    PC->SetIgnoreMoveInput(true);
    PC->SetIgnoreLookInput(true);
    PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
    PC->bShowMouseCursor=true;
    PC->bEnableClickEvents=true;
    bMenu=true;
    bReading=false;
    bStartingShift=true;
    MenuView=GetWorld()->SpawnActor<ACameraActor>(FVector(209,-88,157),FRotator(-5,196,0));
    if(MenuView) {
        MenuView->GetCameraComponent()->SetFieldOfView(71);
        MenuView->GetCameraComponent()->bConstrainAspectRatio=true;
        // The soft fill belongs to the menu camera and disappears with it.
        auto* Fill=NewObject<UPointLightComponent>(MenuView);
        Fill->SetMobility(EComponentMobility::Movable);
        Fill->SetCastShadows(false);
        Fill->SetIntensity(510.f);
        Fill->SetSourceRadius(42.f);
        Fill->SetAttenuationRadius(265.f);
        Fill->SetWorldLocation(FVector(201,-100,197));
        Fill->RegisterComponent();
        PC->SetViewTarget(MenuView);
    }
    PreviewFirst();
}

void ANightShiftMode::PreviewFirst() {
    if(PreviewCustomer) PreviewCustomer->Destroy();
    PreviewCustomer=GetWorld()->SpawnActor<ANightShiftHuman>();
    PreviewTime=0;
    if(PreviewCustomer && !PreviewCustomer->Init(FShiftRules::CustomerProfile(ShiftSetup.First))) {
        PreviewCustomer->Destroy();
        PreviewCustomer=nullptr;
    }
    PosePreview(.15f);
}

void ANightShiftMode::PosePreview(float DT) {
    if(!PreviewCustomer || !MenuView) return;
    PreviewTime+=DT;
    const int32 Model=FShiftRules::CustomerProfile(ShiftSetup.First);
    PreviewCustomer->PoseHands(FVector(103,-165,0),31,0,false,false,{},false,{},false,
        PreviewTime,Model,0,true,MenuView->GetActorLocation(),false,DT,false,false);
}

EShiftAnomaly ANightShiftMode::SelectAnomaly() {
    const EVisit Choice=ShiftSetup.Versions[ShiftSetup.RowFor(Rules.Hour)];
    if(!NightEncounter::IsThreat(Choice,Profile,Choice==EVisit::Random && Random.FRand()<.5f))
        return EShiftAnomaly::None;
    if(Profile==3 && (Choice==EVisit::Sister || (Choice==EVisit::Random && Random.RandRange(0,1))))
        return EShiftAnomaly::Sister;
    return Profile==3?EShiftAnomaly::Rewind:Profile==0?EShiftAnomaly::CCTV:EShiftAnomaly::Watcher;
}
void ANightShiftMode::ClearCustomer() {
    ResetSister();
    EndStillCapture();
    StopVoice();
    Complaints=0;
    bFarewell=false;
    for(const auto& A:CustomerParts) if(IsValid(A.Get())) A->Destroy();
    if(IsValid(Human.Get())) Human->Destroy();
    Human=nullptr;
    if(IsValid(DuplicateHuman.Get())) DuplicateHuman->Destroy();
    DuplicateHuman=nullptr;
    if(IsValid(Phone.Get())) Phone->Destroy();
    if(IsValid(PhoneScreen.Get())) PhoneScreen->Destroy();
    if(IsValid(PhoneScroll.Get())) PhoneScroll->Destroy();
    Phone=nullptr; PhoneScreen=nullptr; PhoneScroll=nullptr;
    if(IsValid(PersonalWatch.Get())) PersonalWatch->Destroy();
    if(IsValid(PersonalWatchFace.Get())) PersonalWatchFace->Destroy();
    PersonalWatch=nullptr; PersonalWatchFace=nullptr;
    ClearRoute();
    ResetStock();
    CustomerParts.Reset(); Products.Reset();
    if(IsValid(Duplicate.Get())) Duplicate->Destroy();
    Duplicate=nullptr;
    if(CheckoutLight) { if(auto* C=CheckoutLight->FindComponentByClass<UPointLightComponent>()) C->SetLightColor(FLinearColor(.97f,.96f,.88f)); }
}
void ANightShiftMode::SpawnCustomer() {
    ClearCustomer();
    if(Rules.Hour==0) RewindTime=-1;
    UpdateClock();
    if(Rules.Won()) {
        Phase=EShiftPhase::Won;
        Status=TEXT("06:00. You survived. Press T to play again.");
        return;
    }
    Profile=FShiftRules::CustomerProfile(ShiftSetup.RowFor(Rules.Hour));
    Required=FShiftRules::BasketSize(Profile); Scanned=0; PhaseTime=0; bPassedEntrance=false; bLeavingStore=false;
    Grasp=Extension=Crouch=0;
    Anomaly=SelectAnomaly();
    bRevealed=false;
    PlanShopping();
    ShoppingIndex=0; PlaceIndex=0; GestureTime=0.f; WalkCycle=0.f; CustomerYaw=0.f; bReaching=false; bGripActive=false; ActiveHand=1; ReachCorrection=0.f;
    CustomerPos=Entrance;
    LastPoseLocation=Entrance; VisualYaw=0; MoveSpeed=0; GaitBlend=0;
    RoutineStep=0; RoutineTime=0; bPhoneVisible=false; bLookAtTarget=false;
    bTakingGoods=false;
    if(Profile==2) {
        Phone=Shape(Entrance,FVector(.061,.007,.123),FLinearColor(.025f,.028f,.03f),false);
        PhoneScreen=Shape(Entrance,FVector(.054,.002,.114),FLinearColor(.28f,.42f,.52f),false);
        PhoneScroll=Shape(Entrance,FVector(.042,.001,.017),FLinearColor(.74f,.79f,.81f),false);
        if(Phone) Phone->SetActorHiddenInGame(true);
        if(PhoneScreen) PhoneScreen->SetActorHiddenInGame(true);
        if(PhoneScroll) PhoneScroll->SetActorHiddenInGame(true);
    }
    const auto Coat=Coats[Profile];
    CustomerParts.Add(Shape(Entrance+FVector(0,0,108),FVector(.39f,.50f,.65f),Coat,false));
    CustomerParts.Add(Shape(Entrance+FVector(0,0,166),FVector(.30f,.27f,Anomaly==EShiftAnomaly::Head?.68f:.31f),FLinearColor(.62f,.40f,.29f),false,true));
    CustomerParts.Add(Shape(Entrance+FVector(0,-20,102),FVector(.17f,.16f,.66f),Coat,false));
    CustomerParts.Add(Shape(Entrance+FVector(0,20,102),FVector(.17f,.16f,.66f),Coat,false));
    CustomerParts.Add(Shape(Entrance+FVector(0,-20,62),FVector(.16f,.15f,Anomaly==EShiftAnomaly::Hand?.65f:.17f),FLinearColor(.62f,.40f,.29f),false));
    CustomerParts.Add(Shape(Entrance+FVector(0,20,62),FVector(.16f,.15f,.17f),FLinearColor(.62f,.40f,.29f),false));
    CustomerParts.Add(Shape(Entrance+FVector(0,-12,37),FVector(.19f,.18f,.74f),FLinearColor(.085f,.09f,.11f),false));
    CustomerParts.Add(Shape(Entrance+FVector(0,12,37),FVector(.19f,.18f,.74f),FLinearColor(.085f,.09f,.11f),false));
    CustomerParts.Add(Shape(Entrance,FVector(.15f,.15f,.30f),Coat,false)); // right forearm
    CustomerParts.Add(Shape(Entrance,FVector(.15f,.15f,.30f),Coat,false)); // left forearm
    CustomerParts.Add(Shape(Entrance+FVector(0,0,145),FVector(.16f,.16f,.20f),FLinearColor(.62f,.40f,.29f),false));
    HumanIdleTime=0;
    Human=GetWorld()->SpawnActor<ANightShiftHuman>(Entrance,FRotator::ZeroRotator);
    if(Human && Human->Init(Profile)) {
        for(const auto& Part:CustomerParts) if(IsValid(Part.Get())) {
            Part->SetActorHiddenInGame(true);
            Part->GetStaticMeshComponent()->SetCastShadow(false);
            Part->GetStaticMeshComponent()->SetVisibility(false,true);
        }
    } else {
        if(Human) Human->Destroy();
        Human=nullptr;
        if(Profile==2) {
            ClearCustomer(); Phase=EShiftPhase::Won;
            Status=TEXT("Elegant V6 load failed. Check asset report; no old avatar fallback.");
            UE_LOG(LogTemp,Error,TEXT("NightShift: required clean businessman failed to initialize")); return;
        }
        UE_LOG(LogTemp,Warning,TEXT("NightShift: customer asset unavailable; using existing prototype body."));
    }
    // Never ask the player to spot an invisible hand on an incomplete install.
    if(Anomaly==EShiftAnomaly::Sister && (!Human || ShoppingList.IsEmpty() || Stock[ShoppingList[0]]->Type!=16)) {
        UE_LOG(LogTemp,Warning,TEXT("Missing sister rig or milk, using the ordinary visit."));
        Anomaly=EShiftAnomaly::None;
    }
    if(Human && (Profile==2 || Profile==0)) CreateWatch(PersonalWatch,PersonalWatchFace);
    Phase=EShiftPhase::Arriving;
    PoseCustomer(0.f,false); Status=TEXT("A customer is approaching the store.");
}
void ANightShiftMode::SetCustomerPosition(FVector Pos) {
    const FVector Offset=Pos-CustomerPos;
    if(Offset.SizeSquared2D()>0.01) CustomerYaw=Offset.Rotation().Yaw;
    CustomerPos=Pos;
}
void ANightShiftMode::MoveCustomer(FVector Target,float DT,EShiftPhase Next) {
    SetCustomerPosition(FMath::VInterpConstantTo(CustomerPos,Target,DT,210.f));
    if(FVector::DistSquared(CustomerPos,Target)<4.f) { Phase=Next; PhaseTime=0; if(Next==EShiftPhase::Checkout) EnterCheckout(); }
}
void ANightShiftMode::EnterCheckout() {
    Status=TEXT("Scan the items, then serve the customer.");
    if(Anomaly==EShiftAnomaly::Light && CheckoutLight) { if(auto* C=CheckoutLight->FindComponentByClass<UPointLightComponent>()) C->SetLightColor(FLinearColor(1,.03f,.03f)); }
    if(FShiftRules::StillOnCamera(Profile,Phase,Anomaly)) BeginStillCapture();
    if(Anomaly==EShiftAnomaly::Duplicate) {
        Duplicate=Shape(FVector(-680,-330,90),FVector(.40f,.50f,1.8f),FLinearColor(.12f,.13f,.14f),false);
        DuplicateHuman=GetWorld()->SpawnActor<ANightShiftHuman>(FVector(-680,-330,0),FRotator::ZeroRotator);
        if(DuplicateHuman && DuplicateHuman->Init(Profile)) {
            if(Duplicate) Duplicate->SetActorHiddenInGame(true);
            DuplicateHuman->Pose(FVector(-680,-330,0),0,0,false,false,FVector::ZeroVector,false,false,false,0);
        } else {
            if(DuplicateHuman) DuplicateHuman->Destroy();
            DuplicateHuman=nullptr;
        }
    }
}
void ANightShiftMode::Tick(float DT) {
    Super::Tick(DT);
    if(bMenu) { PosePreview(DT); return; }
    if(bReading) return;
    PhaseTime+=DT; if(bCCTV) CCTVSeconds+=DT;
    TickDialogue(DT);
    TickBreathing();
    UpdateStore(DT);
    TickTelevision(DT);
    TickNightMusic();
    const FVector PreviousPosition=CustomerPos;
    if(Incident!=EIncident::None) TickIncident(DT);
    // If the player opens CCTV immediately the real runner still finishes his exit.
    if(Incident==EIncident::None || Incident==EIncident::Feed) switch(Phase) {
    case EShiftPhase::Arriving:
        if(!bPassedEntrance) {
            const double OldX=CustomerPos.X;
            WalkTo(DoorInside,DT,Profile==3?68.f:Profile==0?211.f:102.f);
            if(OldX < -800.0 && CustomerPos.X >= -800.0) {
                PlayEntryChime();
                if(Profile==0) Say(ECustomerLine::Entry);
            }
            if(FVector::DistSquared(CustomerPos,DoorInside)<4.f) bPassedEntrance=true;
        } else { Phase=EShiftPhase::Routine; PhaseTime=0; ClearRoute(); }
        break;
    case EShiftPhase::Routine: TickRoutine(DT);
        break;
    case EShiftPhase::Shopping: TickShopping(DT); break;
    case EShiftPhase::Unloading: TickUnloading(DT); break;
    case EShiftPhase::Collecting: TickCollecting(DT); break;
    case EShiftPhase::Departing:
        if(Anomaly==EShiftAnomaly::Sister && bTakingGoods) {
            BeginSister();
            break;
        }
        if(!bLeavingStore) {
            WalkAislesTo(DoorInside,DT,Profile==3?68.f:Profile==0?399.f:102.f);
            if(FVector::DistSquared(CustomerPos,DoorInside)<4.f) { bLeavingStore=true; ClearRoute(); }
            break;
        }
        WalkTo(Entrance,DT,Profile==3?68.f:Profile==0?415.f:102.f);
        if(Anomaly==EShiftAnomaly::Sister && !bRevealed && CustomerPos.X<-811) {
            bRevealed=true;
            Say(ECustomerLine::QuietThanks);
        }
        if(FVector::DistSquared(CustomerPos,Entrance)<4.f) {
            if(Profile==0 && !bCorrect) {
                if(Human) Human->SetActorHiddenInGame(true);
                if(PersonalWatch) PersonalWatch->SetActorHiddenInGame(true);
                if(PersonalWatchFace) PersonalWatchFace->SetActorHiddenInGame(true);
                if(Anomaly==EShiftAnomaly::CCTV) {
                    Phase=EShiftPhase::WaitingForMonitor;
                } else {
                    Phase=EShiftPhase::Incident;
                    ChangeIncident(EIncident::Ring);
                }
                break;
            }
            // Refused customers leave their groceries behind until the loop resets.
            if(!bTakingGoods && !bCorrect) { Phase=EShiftPhase::Resetting; PhaseTime=0; Status=TEXT("The refused customer left. The shift will restart."); break; }
            SpawnCustomer();
        } break;
    case EShiftPhase::Resetting: if(PhaseTime>2.2f) SpawnCustomer(); break;
    default: break;
    }
    if(!CustomerParts.IsEmpty() && !(Profile==0 && (Phase==EShiftPhase::WaitingForMonitor || Phase==EShiftPhase::Incident))) PoseCustomer(DT,FVector::DistSquared2D(PreviousPosition,CustomerPos)>0.01);
    if(bCCTV) TickCameras(DT);
}
bool ANightShiftMode::AtCounter(APawn* P) const {
    return P && !bCCTV && FVector::Dist2D(P->GetActorLocation(),PlayerStart)<245.f;
}
void ANightShiftMode::Scan(APawn* P) {
    if(Incident!=EIncident::None) { UseIncident(P); return; }
    if(bMenu || bReading || Phase!=EShiftPhase::Checkout || !AtCounter(P)) return;
    if(Scanned<Required) { ++Scanned; ++ScanUses; Status=TEXT("Product scanned. Scan remaining items."); }
}
void ANightShiftMode::Decide(APawn* P,bool bReject) {
    if(bMenu || bReading || Phase!=EShiftPhase::Checkout || !AtCounter(P)) return;
    if(!bReject && Scanned<Required) { Status=TEXT("Scan all products before accepting payment."); return; }
    if(Anomaly==EShiftAnomaly::Sister)
        SisterScene.Milk=Stock[ShoppingList[0]]->ShelfTransform.GetLocation();
    if(Anomaly==EShiftAnomaly::Sister && !bReject) {
        Say(ECustomerLine::MilkThanks);
        bCorrect=bFarewell=false;
        bTakingGoods=true;
        Phase=EShiftPhase::Collecting;
        PhaseTime=GestureTime=0;
        PlaceIndex=0;
        return;
    }
    if(Anomaly==EShiftAnomaly::Watcher || Anomaly==EShiftAnomaly::Rewind || Anomaly==EShiftAnomaly::Sister) {
        StopVoice();
        Phase=EShiftPhase::Incident;
        PhaseTime=0;
        bTakingGoods=bFarewell=false;
        ClearRoute();
        if(Profile==3)
            ChangeIncident(bReject?EIncident::QuietSmile:EIncident::LastTick);
        else ChangeIncident(bReject?EIncident::Grin:EIncident::Interference);
        return;
    }
    if(Profile==0 && !Rules.IsCorrect(bReject,Anomaly)) {
        // Both wrong calls leave the basket untouched. Resolve only after the
        // phone conversation or when the player opens the monitor.
        StopVoice();
        bCorrect=bTakingGoods=bFarewell=bLookAtTarget=bReaching=bGripActive=false;
        Phase=EShiftPhase::Departing;
        PhaseTime=0;
        ClearRoute();
        return;
    }
    EndStillCapture();
    bCorrect=Rules.Resolve(bReject,Anomaly);
    UpdateClock();
    PhaseTime=0;
    bLookAtTarget=false;
    bTakingGoods=!bReject;
    bFarewell=!bReject && !Complaints;
    if(!bFarewell) StopVoice();
    bReaching=false; bGripActive=false; GestureTime=0; PlaceIndex=0;
    if(bTakingGoods) { Status=TEXT("The customer collects their groceries."); Phase=EShiftPhase::Collecting; }
    else { Status=TEXT("Customer refused. Groceries remain on the counter."); Phase=EShiftPhase::Departing; }
}
void ANightShiftMode::ToggleCCTV() {
    if(bMenu || bReading || Incident==EIncident::Feed || (Incident!=EIncident::None && Incident!=EIncident::Aisle && !bCCTV)) return;
    if(auto* PC=GetWorld()->GetFirstPlayerController()) {
        if(Feeds.Num()!=4 || !PC->GetPawn()) return;
        bCCTV=!bCCTV;
        PC->SetIgnoreMoveInput(bCCTV);
        PC->SetIgnoreLookInput(bCCTV);
        if(bCCTV) {
            ++CCTVUses;
            VideoDelay=0;
            if(FShiftRules::MonitorTrap(Phase,Anomaly,bCorrect)) ChangeIncident(EIncident::Feed);
        }
    }
}
void ANightShiftMode::RestartShift() {
    if(bMenu || bReading) return;
    ResetIncident();
    if(bCCTV) ToggleCCTV();
    Rules=FShiftRules{}; UpdateClock(); CCTVUses=0; ScanUses=0; CCTVSeconds=0; SpawnCustomer();
}
FString ANightShiftMode::GetStatus() const { return Status; }
FString ANightShiftMode::GetCustomerLabel() const { return Names[Profile]; }
