#pragma once
#include "CoreMinimal.h"

// Pure rules kept separate from rendering and NPC movement.
enum class EShiftPhase : uint8 { Arriving, Routine, Shopping, Unloading, Checkout, Collecting, Departing, Resetting, Won };
enum class EShiftAnomaly : uint8 { None, Head, Hand, Product, CCTV, Light, Duplicate };

struct FShiftRules {
    static constexpr int32 TargetHours = 3;
    int32 Hour = 0;
    int32 Mistakes = 0;
    bool IsCorrect(bool bReject, EShiftAnomaly Anomaly) const {
        return bReject == (Anomaly != EShiftAnomaly::None);
    }
    bool Resolve(bool bReject, EShiftAnomaly Anomaly) {
        const bool bCorrect = IsCorrect(bReject, Anomaly);
        if (bCorrect) Hour = FMath::Min(Hour + 1, TargetHours);
        else { Hour = 0; ++Mistakes; }
        return bCorrect;
    }
    bool Won() const { return Hour >= TargetHours; }
};
