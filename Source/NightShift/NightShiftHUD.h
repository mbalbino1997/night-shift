#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "NightShiftHUD.generated.h"
UCLASS()
class NIGHTSHIFT_API ANightShiftHUD : public AHUD {
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
