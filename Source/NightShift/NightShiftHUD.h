#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "NightShiftHUD.generated.h"
UCLASS()
class NIGHTSHIFT_API ANightShiftHUD : public AHUD {
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    virtual void NotifyHitBoxClick(FName BoxName) override;
    virtual void NotifyHitBoxBeginCursorOver(FName BoxName) override { Hover=BoxName; }
    virtual void NotifyHitBoxEndCursorOver(FName BoxName) override { if(Hover==BoxName) Hover=NAME_None; }
private:
    FName Hover;
};
