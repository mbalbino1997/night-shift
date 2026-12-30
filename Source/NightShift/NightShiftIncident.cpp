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
        ActionView->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount=true;
        ActionView->GetCameraComponent()->PostProcessSettings.MotionBlurAmount=0;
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
    if(Next!=EIncident::Aisle && Next!=EIncident::Feed && bCCTV) ToggleCCTV();
    if(Next==EIncident::Blackout) ResetFeed();
    if(Next==EIncident::Call || Next==EIncident::TurnKey || Next==EIncident::Interference || Next==EIncident::LastTick)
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
    if(HasSnow(Next) || Next==EIncident::Rush || Next==EIncident::Blackout || Next==EIncident::LastTick)
        PlayIncidentSound(Next);
}

void ANightShiftMode::ResetIncident() {
    if(IsValid(IncidentAudio.Get())) IncidentAudio->DestroyComponent();
    IncidentAudio=nullptr;
    if(Incident==EIncident::None) return;
    if(Incident==EIncident::Feed) ResetFeed();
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
    const FVector TillEye=CustomerPos+FVector(213,0,163);
    const FVector FaceCenter=CustomerPos+FVector(0,0,158);
    switch(Incident) {
    case EIncident::Feed:
        if(Elapsed>=NightFeed::Cut) ChangeIncident(EIncident::Blackout);
        else TickFeedAttack(DT);
        break;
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
    case EIncident::Interference: {
        // A single continuous pan from the player's actual view and back to the customer.
        const float Turn=FMath::SmoothStep(LookAtTV,ScreenInView,Elapsed);
        const float Back=FMath::SmoothStep(SignalCut,BackAtTill,Elapsed);
        const FVector ScreenEye(577,-202,146);
        const FVector Camera=FMath::Lerp(FMath::Lerp(ViewOrigin,ScreenEye,Turn),TillEye,Back);
        const FRotator ScreenAngle=(TV-ScreenEye).Rotation();
        auto Pan=[](FRotator From,FRotator To,float Alpha) {
            return From+(To-From).GetNormalized()*Alpha;
        };
        FRotator Angle=Pan(Pan(ViewAngle,ScreenAngle,Turn),(FaceCenter-TillEye).Rotation(),Back);
        Angle.Roll+=2.4*FMath::Sin(PI*Turn)-3.*FMath::Sin(PI*Back);
        ActionView->SetActorLocationAndRotation(Camera,Angle);
        ActionView->GetCameraComponent()->SetFieldOfView(83-41*Turn+17*Back);
        GazeTarget=Camera;
        Face(1,0,0,0);
        if(Elapsed>=ScreamAt) ChangeIncident(EIncident::Lunge);
        break;
    }
    case EIncident::Lunge: {
        const float A=FMath::SmoothStep(0.f,.14f,Elapsed);
        const float FlightProgress=Flight(Elapsed);
        const float Hit=FMath::SmoothStep(Impact-.04f,Impact+.075f,Elapsed);
        const float Shake=Hit*FMath::Sin((Elapsed-Impact)*57);
        const FVector Camera=TillEye+FVector(7*Hit,1.4*Shake,-4*Hit);
        FRotator Angle=(FaceCenter-TillEye).Rotation();
        Angle.Pitch+=12*FMath::Sin(PI*FlightProgress)-4*Hit+2*Shake;
        Angle.Roll=2*FlightProgress-7*Hit+3*Shake;
        ActionView->SetActorLocationAndRotation(Camera,Angle);
        ActionView->GetCameraComponent()->SetFieldOfView(59+14*FlightProgress+5*Hit);
        GazeTarget=Camera;
        Face(1,A,0,A*(.30f-.42f*FlightProgress));
        if(Elapsed>=FatalCut) ChangeIncident(EIncident::Blackout);
        break;
    }
    case EIncident::Sister: {
        CustomerYaw=(Eye-CustomerPos).Rotation().Yaw;
        if(Elapsed>=1.55f && Elapsed-DT<1.55f) {
            Say(ECustomerLine::Sister);
        }
        Face(1,0,.33f*FMath::SmoothStep(1.4f,2.4f,Elapsed),-.12f);
        if(Elapsed>1.92f && Line==ECustomerLine::None) {
            ChangeIncident(EIncident::Footsteps);
            PlayIncidentSound(Incident);
        }
        break;
    }
    case EIncident::Footsteps: {
        const float Travel=FMath::Clamp(Elapsed/NightSister::Steps,0.f,1.f);
        const FVector Behind=Position-Rotation.Vector().GetSafeNormal2D()*22;
        const FVector Feet=FMath::Lerp(FVector(-180,12,0),FVector(Behind.X,Behind.Y,0),double(Travel*Travel));
        if(IsValid(IncidentAudio.Get())) IncidentAudio->SetWorldLocation(Feet);
        GazeTarget=Feet+FVector(0,0,151);
        SetShopLights(1-FMath::SmoothStep(.79f,1.f,Travel));
        if(Travel>=1.f) ChangeIncident(EIncident::Blackout);
        break;
    }
    case EIncident::QuietSmile: {
        const float Smile=NightClock::Smile(Elapsed);
        const float Stare=FMath::SmoothStep(0.f,.42f,Elapsed)*(1-FMath::SmoothStep(4.4f,5.f,Elapsed));
        Face(Stare,0,Smile,-.16f*Smile);
        if(Elapsed>=NightClock::Goodbye) {
            Face(0,0,0,0);
            bCorrect=Rules.Resolve(true,Anomaly);
            bLookAtTarget=false;
            PhaseTime=0;
            Phase=EShiftPhase::Departing;
            Incident=EIncident::None;
        }
        break;
    }
    case EIncident::LastTick: {
        const float Focus=FMath::SmoothStep(0.f,1.8f,Elapsed);
        const FVector End=CustomerPos+FVector(72,0,149);
        const FVector Camera=FMath::Lerp(ViewOrigin,End,Focus);
        const FQuat Look=(CustomerPos+FVector(0,0,149)-End).Rotation().Quaternion();
        ActionView->SetActorLocationAndRotation(Camera,FQuat::Slerp(ViewAngle.Quaternion(),Look,Focus));
        ActionView->GetCameraComponent()->SetFieldOfView(83-46*Focus);
        GazeTarget=Camera;
        Face(Focus,0,0,.26f*Focus);
        if(Human) Human->SetBlackTears(FMath::SmoothStep(.51f,1.94f,Elapsed));
        SetShopLights(1-.84f*FMath::SmoothStep(1.95f,2.4f,Elapsed));
        if(Elapsed>=2.4f) ChangeIncident(EIncident::Blackout);
        break;
    }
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
                if(Profile==0) {
                    Rules.Fail();
                    ResetIncident();
                    Player->SetActorLocation({525,-100,100},false,nullptr,ETeleportType::TeleportPhysics);
                    PC->SetControlRotation(FRotator(0,180,0));
                    SpawnCustomer();
                    return;
                }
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
            if(Elapsed>=1.65f && DoorOpen<=.001f) {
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
            Rules.Fail();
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
