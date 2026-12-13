#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "NightShiftPawn.generated.h"

class UCameraComponent;
UCLASS()
class NIGHTSHIFT_API ANightShiftPawn : public ACharacter {
    GENERATED_BODY()
public:
    ANightShiftPawn();
protected:
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
private:
    UPROPERTY() TObjectPtr<UCameraComponent> Eyes;
    void Forward(float V);
    void Right(float V);
    void Scan();
    void Serve();
    void Reject();
    void CCTV();
    void RestartShift();
    void MenuKey(FKey Key);
};
