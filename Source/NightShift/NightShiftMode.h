#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ShiftRules.h"
#include "NightShiftMode.generated.h"
class AStaticMeshActor;
class ACameraActor;
class APointLight;
class APawn;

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
    int32 GetHour() const { return Rules.Hour; }
    int32 GetMistakes() const { return Rules.Mistakes; }
    bool IsCCTV() const { return bCCTV; }
    FString GetStatus() const;
    FString GetCustomerLabel() const;
    int32 GetScanned() const { return Scanned; }
    int32 GetRequired() const { return Required; }
    bool IsCheckout() const { return Phase == EShiftPhase::Checkout; }
    bool IsWon() const { return Rules.Won(); }
private:
    FShiftRules Rules;
    EShiftPhase Phase = EShiftPhase::Arriving;
    EShiftAnomaly Anomaly = EShiftAnomaly::None;
    FRandomStream Random;
    bool bFirst = true;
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
    UPROPERTY() TArray<TObjectPtr<AStaticMeshActor>> Products;
    UPROPERTY() TArray<TObjectPtr<AStaticMeshActor>> Fixtures;
    UPROPERTY() TObjectPtr<AStaticMeshActor> Duplicate;
    UPROPERTY() TObjectPtr<ACameraActor> SecurityCamera;
    UPROPERTY() TObjectPtr<APointLight> CheckoutLight;
    void BuildStore();
    void SpawnCustomer();
    void ClearCustomer();
    void MoveCustomer(FVector Target, float DeltaSeconds, EShiftPhase Next);
    void SetCustomerPosition(FVector Pos);
    void EnterCheckout();
    bool AtCounter(APawn* Pawn) const;
    EShiftAnomaly SelectAnomaly();
    AStaticMeshActor* Shape(FVector Location, FVector Scale, FLinearColor Color, bool bCollision=true, bool bSphere=false);
};
