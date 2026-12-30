#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ShiftRules.h"
#include "ShiftDialogue.h"
#include "NightEncounter.h"
#include "NightShiftMode.generated.h"
class AStaticMeshActor;
class ACameraActor;
class ASceneCapture2D;
class UTextureRenderTarget2D;
class UTexture2D;
class APointLight;
class APawn;
class ATextRenderActor;
class USoundWaveProcedural;
class UAudioComponent;
class ANightShiftProduct;
class ANightShiftHuman;
class UProceduralMeshComponent;

UCLASS()
class NIGHTSHIFT_API ANightShiftMode : public AGameModeBase {
    GENERATED_BODY()
public:
    ANightShiftMode();
    virtual void StartPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void Scan(APawn* Pawn);
    void Decide(APawn* Pawn, bool bReject);
    void ToggleCCTV();
    void RestartShift();
    void MenuKey(FKey Key);
    bool InMenu() const { return bMenu; }
    bool IsReading() const { return bReading; }
    bool CanRead() const;
    int32 Language() const { return SubtitleLanguage; }
    FString Subtitle() const;
    EShiftPhase GetPhase() const { return Phase; }
    int32 GetHour() const { return Rules.Hour*2; }
    int32 GetMistakes() const { return Rules.Mistakes; }
    bool IsCCTV() const { return bCCTV; }
    UTextureRenderTarget2D* Monitor(int32 Index) const;
    FString GetStatus() const;
    FString GetCustomerLabel() const;
    int32 GetScanned() const { return Scanned; }
    int32 GetRequired() const { return Required; }
    bool IsCheckout() const { return Phase == EShiftPhase::Checkout; }
    bool IsWon() const { return Rules.Won(); }
    const FShiftSetup& Setup() const { return ShiftSetup; }
    EIncident IncidentState() const { return Incident; }
    float IncidentSeconds() const { return Elapsed; }
    FString IncidentHint() const;
private:
    NightSister::FScene SisterScene;
    UPROPERTY() TObjectPtr<ANightShiftHuman> Captive;
    UPROPERTY() TArray<TObjectPtr<ANightShiftProduct>> Spilled;
    void BeginSister();
    void TickSister(float DT,APawn* Player);
    void ResetSister();
    void RevealCaptive(float Time,FVector Eye);
    void SisterStep(float Strength);
    UPROPERTY() TObjectPtr<UAudioComponent> GuideStep;
    FShiftSetup ShiftSetup;
    UPROPERTY() TObjectPtr<ANightShiftHuman> PreviewCustomer;
    float PreviewTime=0;
    bool bStartingShift=false;
    void OpenSetup();
    void PreviewFirst();
    void PosePreview(float DT);
    EIncident Incident=EIncident::None;
    float Elapsed=0, SoundDelay=0, CallDuration=0;
    int32 Waypoint=0;
    bool bRevealed=false, bDoorLocked=false, bOnSpeaker=false;
    bool bHandsBusy=false;
    FVector ViewOrigin=FVector::ZeroVector, ChaseGoal=FVector::ZeroVector;
    FRotator ViewAngle=FRotator::ZeroRotator;
    UPROPERTY() TObjectPtr<ACameraActor> ActionView;
    UPROPERTY() TObjectPtr<UAudioComponent> IncidentAudio;
    UPROPERTY() TObjectPtr<AStaticMeshActor> Receiver;
    UPROPERTY() TObjectPtr<AStaticMeshActor> DoorKey;
    UPROPERTY() TObjectPtr<AStaticMeshActor> LockIndicator;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> ActionArm;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Cord;
    UPROPERTY() TArray<TObjectPtr<APointLight>> ShopLights;
    TArray<float> Brightness;
    void BuildIncidentProps();
    void ChangeIncident(EIncident Next);
    void TickIncident(float DT);
    void UseIncident(APawn* Pawn);
    void ResetIncident();
    void SetShopLights(float Amount);
    void SetActionView(bool Enabled);
    void AnimateIncident();
    void DrawLimb(FVector Start,FVector Wrist,FRotator Facing,float Grip);
    void SetReceiver(FVector Center,FRotator Angle);
    void PlayIncidentSound(EIncident Cue);
    UPROPERTY() TObjectPtr<ANightShiftHuman> StillCustomer;
    UPROPERTY() TObjectPtr<AStaticMeshActor> StillWatch;
    UPROPERTY() TObjectPtr<AStaticMeshActor> StillWatchFace;
    void BeginStillCapture();
    void TickFeedAttack(float DT);
    void ResetFeed();
    FRotator CheckoutAngle=FRotator::ZeroRotator;
    FVector StillSpot=FVector::ZeroVector;
    UPROPERTY() TObjectPtr<ANightShiftHuman> ClerkRig;
    void EndStillCapture();
    void CreateWatch(TObjectPtr<AStaticMeshActor>& Watch,TObjectPtr<AStaticMeshActor>& Face);
    void FitWatch(ANightShiftHuman* Wearer,AStaticMeshActor* Watch,AStaticMeshActor* Face);
    FShiftRules Rules;
    EShiftPhase Phase = EShiftPhase::Arriving;
    EShiftAnomaly Anomaly = EShiftAnomaly::None;
    FRandomStream Random;
    bool bCCTV = false;
    bool bCorrect = false;
    int32 Scanned = 0;
    int32 Required = 2;
    int32 Profile = 0;
    float PhaseTime = 0;
    float CCTVSeconds = 0;
    int32 CCTVUses = 0;
    int32 ScanUses = 0;
    FVector CustomerPos;
    FString Status;
    UPROPERTY() TArray<TObjectPtr<AStaticMeshActor>> CustomerParts;
    UPROPERTY() TObjectPtr<ANightShiftHuman> Human;
    UPROPERTY() TObjectPtr<ANightShiftHuman> DuplicateHuman;
    float HumanIdleTime=0.f;
    UPROPERTY() TArray<TObjectPtr<ANightShiftProduct>> Stock;
    UPROPERTY() TArray<TObjectPtr<ANightShiftProduct>> Products;
    TArray<int32> ShoppingList;
    int32 ShoppingIndex=0;
    int32 PlaceIndex=0;
    float GestureTime=0.f;
    float WalkCycle=0.f;
    float CustomerYaw=0.f;
    bool bReaching=false;
    bool bTakingGoods=false;
    bool bPhoneVisible=false;
    bool bLookAtTarget=false;
    FVector GazeTarget=FVector::ZeroVector;
    FVector LastPoseLocation=FVector::ZeroVector;
    float VisualYaw=0.f;
    float MoveSpeed=0.f;
    float GaitBlend=0.f;
    int32 RoutineStep=0;
    float RoutineTime=0.f;
    bool bMenu=true, bReading=false;
    int32 SubtitleLanguage=0;
    UPROPERTY() TObjectPtr<ACameraActor> MenuView;
    UPROPERTY() TObjectPtr<UAudioComponent> Voice;
    UPROPERTY() TObjectPtr<UAudioComponent> Breathing;
    UPROPERTY() TObjectPtr<USoundWaveProcedural> Air;
    TArray<int16> BreathNoise;
    void TickBreathing();
    TArray<uint8> Samples;
    ECustomerLine Line=ECustomerLine::None;
    TArray<uint8> LastTakes;
    int32 RecordingIndex=INDEX_NONE;
    float LineTime=0, LineDuration=0, VoiceGain=0, Speech=0, RadioMix=1;
    int32 Complaints=0;
    bool bFarewell=false;
    void Say(ECustomerLine Cue);
    void PlayRecording(const ShiftDialogue::FRecording& Recording);
    void StopVoice();
    void TickDialogue(float DT);
    void PlaceNote();
    TArray<FVector> Route;
    FVector RouteGoal=FVector::ZeroVector;
    bool bRouteActive=false;
    UPROPERTY() TObjectPtr<AStaticMeshActor> Phone;
    UPROPERTY() TObjectPtr<AStaticMeshActor> PhoneScreen;
    UPROPERTY() TObjectPtr<AStaticMeshActor> PhoneScroll;
    void TickRoutine(float DT);
    bool WalkTo(FVector Target,float DT,float Speed);
    bool WalkAislesTo(FVector Target,float DT,float Speed);
    void ClearRoute();
    void UpdatePhone();
    UPROPERTY() TObjectPtr<AStaticMeshActor> PersonalWatch;
    UPROPERTY() TObjectPtr<AStaticMeshActor> PersonalWatchFace;
    int32 ActiveHand=1;
    bool bGripActive=false;
    float Grasp=0, Extension=0, Crouch=0;
    void TickTransfer(float DT,bool Collect);
    float ReachCorrection=0;
    void TickCollecting(float DT);
    void UpdateHeldProducts();
    FVector RightHandTarget=FVector::ZeroVector;
    void PlanShopping();
    void TickShopping(float DT);
    void TickUnloading(float DT);
    void PoseCustomer(float DT, bool bWalking);
    FVector CarryPosition(int32 Index) const;
    void ResetStock();
    ANightShiftProduct* AddStock(int32 Type, FVector Base, float Yaw, FVector StandingSpot, bool bPickable);
    UPROPERTY() TArray<TObjectPtr<AStaticMeshActor>> Fixtures;
    UPROPERTY() TObjectPtr<AStaticMeshActor> Duplicate;
    UPROPERTY() TArray<TObjectPtr<ASceneCapture2D>> Cameras;
    UPROPERTY() TArray<TObjectPtr<UTextureRenderTarget2D>> Feeds;
    float VideoDelay=0;
    void InstallCameras();
    void TickCameras(float DT);
    UPROPERTY() TObjectPtr<UTexture2D> Screen;
    float ShowTime=0;
    int32 TVFrame=-1;
    void BuildTelevision();
    void TickTelevision(float DT);
    UPROPERTY() TObjectPtr<APointLight> CheckoutLight;
    UPROPERTY() TArray<TObjectPtr<AStaticMeshActor>> DoorLeft;
    UPROPERTY() TArray<TObjectPtr<AStaticMeshActor>> DoorRight;
    UPROPERTY() TObjectPtr<AStaticMeshActor> ClockHourHand;
    UPROPERTY() TObjectPtr<AStaticMeshActor> ClockMinuteHand;
    UPROPERTY() TObjectPtr<ATextRenderActor> ClockTime;
    UPROPERTY() TObjectPtr<USoundWaveProcedural> EntryChime;
    float DoorOpen = 0.f;
    float DoorHold = 0.f;
    int32 DisplayedMinute = -1;
    float RewindTime=-1;
    int32 RewindHour=0;
    bool bPassedEntrance = false;
    bool bLeavingStore = false;
    void BuildStore();
    void BuildStoreDetails();
    void BuildPlayground();
    void DecorFinish(AStaticMeshActor* Actor,const FString& Name);
    void UpdateStore(float DeltaSeconds);
    void PlayEntryChime();
    void StartNightMusic();
    void TickNightMusic();
    UPROPERTY() TObjectPtr<USoundWaveProcedural> NightMusic;
    UPROPERTY() TObjectPtr<UAudioComponent> NightMusicAudio;
    TArray<int16> NightMusicPCM;
    void UpdateClock();
    ATextRenderActor* Sign(FVector Position, FRotator Rotation, const FString& Text, float Size, FColor Color);
    AStaticMeshActor* Cylinder(FVector Position, FVector Scale, FLinearColor Color, bool bCollision=false);
    void SpawnCustomer();
    void ClearCustomer();
    void MoveCustomer(FVector Target, float DeltaSeconds, EShiftPhase Next);
    void SetCustomerPosition(FVector Pos);
    void EnterCheckout();
    bool AtCounter(APawn* Pawn) const;
    EShiftAnomaly SelectAnomaly();
    AStaticMeshActor* Shape(FVector Location, FVector Scale, FLinearColor Color, bool bCollision=true, bool bSphere=false);
};
