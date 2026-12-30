#pragma once
#include "CoreMinimal.h"

// Pure rules kept separate from rendering and NPC movement.
enum class EShiftPhase : uint8 { Arriving, Routine, Shopping, Unloading, Checkout, Collecting, Departing, Resetting, Won, Incident, WaitingForMonitor };
enum class EShiftAnomaly : uint8 { None, Head, Hand, Product, CCTV, Light, Duplicate, Watcher, Rewind, Sister };

struct FShiftRules {
    static constexpr int32 TargetHours = 3;
    static int32 CustomerProfile(int32 Round) { return Round==0?2:Round==1?3:0; }
    static int32 BasketSize(int32 Profile) { return Profile==0?2:1; }
    static bool StillOnCamera(int32 Profile, EShiftPhase Phase, EShiftAnomaly Anomaly) {
        return Profile==0 && Phase==EShiftPhase::Checkout && Anomaly==EShiftAnomaly::CCTV;
    }
    static bool MonitorTrap(EShiftPhase Phase, EShiftAnomaly Anomaly,bool Correct) {
        return !Correct && Anomaly==EShiftAnomaly::CCTV &&
            (Phase==EShiftPhase::Departing || Phase==EShiftPhase::WaitingForMonitor);
    }
    static double BreathingPhase(float Time,int32 Profile) {
        return Time*(Profile==3?1.52:Profile==0?3.43:1.42)+.18*FMath::Sin(Time*.71);
    }
    static int32 Impatience(int32 Profile,EShiftPhase Phase,float Wait) {
        if(Profile!=0 || Phase!=EShiftPhase::Checkout) return 0;
        return Wait>=22.f?3:Wait>=13.f?2:Wait>=6.f?1:0;
    }
    int32 Hour = 0;
    int32 Mistakes = 0;
    bool IsCorrect(bool bReject, EShiftAnomaly Anomaly) const {
        return bReject == (Anomaly != EShiftAnomaly::None);
    }
    void Fail() { Hour=0; ++Mistakes; }
    bool Resolve(bool bReject, EShiftAnomaly Anomaly) {
        const bool bCorrect = IsCorrect(bReject, Anomaly);
        if (bCorrect) Hour = FMath::Min(Hour + 1, TargetHours);
        else Fail();
        return bCorrect;
    }
    bool Won() const { return Hour >= TargetHours; }
};
