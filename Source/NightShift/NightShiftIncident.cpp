#include "NightShiftMode.h"
#include "NightShiftHuman.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ProceduralMeshComponent.h"
#include "StoreLayout.h"

using namespace NightEncounter;

FString ANightShiftMode::IncidentHint() const {
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC || !PC->GetPawn()) return {};
    const FVector P=PC->GetPawn()->GetActorLocation();
    auto Text=[this](const TCHAR* EN,const TCHAR* IT,const TCHAR* ES,const TCHAR* FR) {
        return FString(ShiftDialogue::FTextSet{EN,IT,ES,FR}.In(SubtitleLanguage));
    };
    if(Incident==EIncident::Ring)
        return FVector::Dist2D(P,PhoneBase)<180.?
            Text(TEXT("[E]   Answer the phone"),TEXT("[E]   Rispondi al telefono"),TEXT("[E]   Contestar"),TEXT("[E]   Décrocher")):
            Text(TEXT("The phone at the till is ringing"),TEXT("Il telefono alla cassa sta squillando"),TEXT("Suena el teléfono de la caja"),TEXT("Le téléphone sonne à la caisse"));
    if(Incident==EIncident::Deadline)
        return CanLock(P,Elapsed)?
            Text(TEXT("[E]   Turn the key"),TEXT("[E]   Gira la chiave"),TEXT("[E]   Girar la llave"),TEXT("[E]   Tourner la clé")):
            Text(TEXT("Get to the front door and lock it!"),TEXT("Corri all’ingresso e chiudi a chiave!"),TEXT("¡Corre a la entrada y cierra con llave!"),TEXT("Vite, ferme la porte à clé !"));
    if(Incident==EIncident::Safe)
        return Text(TEXT("Door locked"),TEXT("Ingresso chiuso a chiave"),TEXT("Puerta cerrada con llave"),TEXT("Entrée verrouillée"));
    return {};
}

void ANightShiftMode::SetShopLights(float Amount) {
    for(int32 I=0;I<ShopLights.Num();++I)
        if(auto* Light=ShopLights[I]->FindComponentByClass<UPointLightComponent>())
            Light->SetIntensity(Brightness[I]*Amount);
}

void ANightShiftMode::SetActionView(bool Enabled) {
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC || !PC->GetPawn() || Enabled==bHandsBusy) return;
    bHandsBusy=Enabled;
    if(Enabled) {
        PC->GetPlayerViewPoint(ViewOrigin,ViewAngle);
        if(!ActionView) ActionView=GetWorld()->SpawnActor<ACameraActor>();
        ActionView->GetCameraComponent()->SetFieldOfView(83.f);
        ActionView->SetActorLocationAndRotation(ViewOrigin,ViewAngle);
        PC->SetViewTarget(ActionView);
        if(auto* Body=Cast<ACharacter>(PC->GetPawn())) Body->GetCharacterMovement()->StopMovementImmediately();
    } else PC->SetViewTarget(PC->GetPawn());
    PC->SetIgnoreMoveInput(Enabled);
    PC->SetIgnoreLookInput(Enabled);
}

void ANightShiftMode::ChangeIncident(EIncident Next) {
    if(IsValid(IncidentAudio.Get())) IncidentAudio->DestroyComponent();
    IncidentAudio=nullptr;
    Incident=Next;
    Waypoint=0;
    Elapsed=SoundDelay=0;
    if(Next!=EIncident::Aisle && bCCTV) ToggleCCTV();
    if(Next==EIncident::Call || Next==EIncident::TurnKey || Next==EIncident::Pull)
        SetActionView(Next!=EIncident::Call || !bOnSpeaker);
    if(Next==EIncident::TurnKey) {
        bDoorLocked=true;
        DoorKey->SetActorHiddenInGame(false);
    }
    if(Next==EIncident::Rush) {
        ClearRoute();
        MoveSpeed=0;
        ChaseGoal=FVector::ZeroVector;
    }
    if(Next==EIncident::Blackout) {
        SetShopLights(0);
        SetActionView(true);
        ActionArm->SetVisibility(false);
    }
    if(Next==EIncident::Pull || Next==EIncident::Rush || Next==EIncident::Blackout)
        PlayIncidentSound(Next);
}

void ANightShiftMode::ResetIncident() {
    if(IsValid(IncidentAudio.Get())) IncidentAudio->DestroyComponent();
    IncidentAudio=nullptr;
    if(Incident==EIncident::None) return;
    SetActionView(false);
    SetShopLights(1);
    ActionArm->SetVisibility(false);
    DoorKey->SetActorHiddenInGame(true);
    DoorKey->SetActorLocation({0,0,-500});
    LockIndicator->SetActorHiddenInGame(true);
    SetReceiver(PhoneBase+FVector(-8,0,10),FRotator::ZeroRotator);
    bDoorLocked=bOnSpeaker=false;
    TVFrame=-1;
    Incident=EIncident::None;
    Elapsed=0;
}

void ANightShiftMode::UseIncident(APawn* Pawn) {
    if(!Pawn || bMenu || bReading || bCCTV) return;
    const auto Position=Pawn->GetActorLocation();
    if(Incident==EIncident::Ring && FVector::Dist2D(Position,PhoneBase)<180.) {
        bOnSpeaker=false;
        ChangeIncident(EIncident::Call);
    } else if(Incident==EIncident::Deadline && CanLock(Position,Elapsed)) {
        // Keep the capsule on the shop side when both panels slide shut.
        if(Position.X<-758) Pawn->SetActorLocation({-758,Position.Y,Position.Z});
        ChangeIncident(EIncident::TurnKey);
    }
}

void ANightShiftMode::TickIncident(float DT) {
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC || !PC->GetPawn()) return;
    APawn* Player=PC->GetPawn();
    FVector Eye; FRotator Rotation;
    PC->GetPlayerViewPoint(Eye,Rotation);
    const FVector Position=Player->GetActorLocation();
    Elapsed+=DT;
    SoundDelay-=DT;
    GazeTarget=Eye;
    bLookAtTarget=true;
    auto Face=[&](float Weight,float Open,float Smile,float Twist) {
        if(Human) Human->SetDread(Weight,Open,Smile,Twist);
    };
    auto Dim=[&]() {
        // Irregular brownouts with long gaps between them.
        const float Time=FMath::Fmod(Elapsed,3.8f);
        const float Drop=FMath::SmoothStep(.2f,.31f,Time)*(1-FMath::SmoothStep(.54f,.80f,Time))
            +FMath::SmoothStep(1.43f,1.56f,Time)*(1-FMath::SmoothStep(2.08f,2.4f,Time));
        SetShopLights(.75f-.69f*Drop);
    };
    switch(Incident) {
    case EIncident::Aisle: {
        GazeTarget=Lens;
        const float A=Reveal(Elapsed);
        Face(A,A,0,.49f*A);
        if(Elapsed>=1.42f) {
            Face(0,0,0,0);
            bLookAtTarget=false;
            Incident=EIncident::None;
        }
        break;
    }
    case EIncident::Stare: {
        Face(1,0,0,.06f);
        Dim();
        if(SoundDelay<=0) {PlayIncidentSound(Incident); SoundDelay=2.45f;}
        // Let the player turn freely. Slowly draw their gaze to the sound
        // after a few seconds so looking away cannot freeze the encounter.
        const FVector ToTV=(TV-Eye).GetSafeNormal();
        if(Elapsed>4.5f) PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(),ToTV.Rotation(),DT,2.6f));
        if((Elapsed>1.05f && FVector::DotProduct(Rotation.Vector(),ToTV)>.88) || Elapsed>7.f)
            ChangeIncident(EIncident::Pull);
        break;
    }
    case EIncident::Pull:
        AnimateIncident();
        if(Elapsed>=2.12f) ChangeIncident(EIncident::Blackout);
        break;
    case EIncident::Grin: {
        if(Elapsed>=RefusalStare && Elapsed-DT<RefusalStare) PlayIncidentSound(Incident);
        const float A=RefusalReveal(Elapsed);
        const float Jaw=FMath::SmoothStep(.32f,1.f,A);
        // The grin opens into a scream. Keep this pose on the actor until despawn.
        Face(1,Jaw,A*(1.f-.68f*Jaw),-.28f*A);
        if(Elapsed>=RefusalTurn) ChangeIncident(EIncident::Exit);
        break;
    }
    case EIncident::Exit: {
        bLookAtTarget=false;
        if(Waypoint==0) {
            if(WalkAislesTo(Inside,DT,115.f)) ++Waypoint;
        } else if(WalkTo(Waypoint==1?Outside:NightEncounter::Window,DT,127.f) && ++Waypoint==3)
            ChangeIncident(EIncident::Window);
        break;
    }
    case EIncident::Window:
    case EIncident::Ring:
    case EIncident::Call:
    case EIncident::Deadline:
    case EIncident::TurnKey:
        CustomerYaw=(Position-CustomerPos).Rotation().Yaw;
        if(Incident==EIncident::Window && Elapsed>2.4f) ChangeIncident(EIncident::Ring);
        if(Incident==EIncident::Ring) {
            if(SoundDelay<=0) {PlayIncidentSound(Incident);SoundDelay=2.3f;}
            if(Elapsed>=10.f) { bOnSpeaker=true;ChangeIncident(EIncident::Call); }
        } else if(Incident==EIncident::Call) {
            if(Elapsed>=.85f && SoundDelay<=0) {PlayIncidentSound(Incident);SoundDelay=60.f;}
            if(!bOnSpeaker) AnimateIncident();
            if(Elapsed>=1.64f+CallDuration) {
                SetActionView(false);
                SetReceiver(PhoneBase+FVector(-8,0,10),FRotator::ZeroRotator);
                ActionArm->SetVisibility(false);
                ChangeIncident(EIncident::Deadline);
            }
        } else if(Incident==EIncident::Deadline && Elapsed>=Seconds) ChangeIncident(EIncident::Rush);
        else if(Incident==EIncident::TurnKey) {
            AnimateIncident();
            if(Elapsed>.72f && SoundDelay<=0) {
                PlayIncidentSound(Incident);
                LockIndicator->SetActorHiddenInGame(false);
                SoundDelay=10.f;
            }
            if(Elapsed>=1.35f && DoorOpen<=.001f) {
                SetActionView(false);
                ActionArm->SetVisibility(false);
                DoorKey->SetActorHiddenInGame(true);
                DoorKey->SetActorLocation({0,0,-500});
                ChangeIncident(EIncident::Safe);
            }
        }
        break;
    case EIncident::Safe:
        if(Elapsed<1.6f) break;
        bLookAtTarget=false;
        if(WalkTo({-1360,615,0},DT,235.f)) {
            Rules.Resolve(true,Anomaly);
            ResetIncident();
            UpdateClock();
            SpawnCustomer();
        }
        break;
    case EIncident::Rush: {
        // Keep him outside the glass until he reaches the actual opening.
        if(Waypoint<2) {
            if(WalkTo(Waypoint==0?Outside:FVector(-710,-330,0),DT,532.f)) ++Waypoint;
        } else {
            FVector Goal(Position.X,Position.Y,0);
            // The navigation margin around the till can contain the player.
            if(Goal.X>=289 && Goal.X<=461 && Goal.Y>=-264 && Goal.Y<=64)
                Goal.X=Goal.X>=375?469:281;
            if(FVector::Dist2D(ChaseGoal,Goal)>45. || !bRouteActive) ChaseGoal=Goal;
            if(Goal.X<-780) WalkTo(Goal,DT,560);
            else WalkAislesTo(ChaseGoal,DT,560);
        }
        if(FVector::Dist2D(CustomerPos,Position)<92. || Elapsed>12.f) ChangeIncident(EIncident::Blackout);
        break;
    }
    case EIncident::Blackout:
        if(Elapsed>2.15f) {
            Rules.Resolve(false,Anomaly);
            ResetIncident();
            Player->SetActorLocation({525,-100,100},false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(0,180,0));
            UpdateClock();
            SpawnCustomer();
        }
        break;
    default: break;
    }
}
