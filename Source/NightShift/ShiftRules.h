#pragma once
#include "CoreMinimal.h"

// Pure rules kept separate from rendering and NPC movement.
enum class EShiftPhase : uint8 { Arriving, Routine, Shopping, Unloading, Checkout, Collecting, Departing, Resetting, Won };
enum class EShiftAnomaly : uint8 { None, Head, Hand, Product, CCTV, Light, Duplicate };

struct FShiftRules {
    static constexpr int32 TargetHours = 3;
    // Scene variation is independent of anomaly classification and scoring.
    static int32 CustomerProfile(int32 Round) { return Round==0?2:Round==1?3:0; }
    static bool RushSkipsPayment(int32 Visit) { return Visit>0 && Visit%3==0; }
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
