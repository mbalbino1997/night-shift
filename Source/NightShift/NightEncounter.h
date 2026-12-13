#pragma once
#include "CoreMinimal.h"

enum class EVisit : uint8 { Strange, Random, Ordinary };
enum class EIncident : uint8 {
    None, Aisle, Stare, Pull, Grin, Exit, Window, Ring, Call, Deadline,
    TurnKey, Safe, Rush, Blackout
};

namespace NightEncounter {
    inline const FVector TV(723,-239,110);
    inline const FVector PhoneBase(407,-105,113);
    inline const FVector Lock(-776,-227,129);
    inline const FVector Window(-856,350,0);
    inline const FVector Outside(-912,-330,0);
    inline const FVector Inside(-560,-330,0);
    inline const FVector Lens(-747,443,275);
    constexpr float Seconds=10.f;
    inline bool CanLock(const FVector& Player,float Elapsed) {
        return Elapsed<Seconds && Player.X>-795 && FVector::Dist2D(Player,Lock)<161.;
    }
    inline bool IsThreat(EVisit Visit,int32 Profile,bool Draw) {
        return Profile==2 && (Visit==EVisit::Strange || (Visit==EVisit::Random && Draw));
    }
    inline float Reveal(float Time) {
        return FMath::SmoothStep(0.f,.18f,Time)*(1.f-FMath::SmoothStep(1.18f,1.42f,Time));
    }
    constexpr float RefusalStare=1.6f;
    constexpr float RefusalTurn=RefusalStare+.65f+1.35f;
    inline float RefusalReveal(float Time) {
        return FMath::SmoothStep(RefusalStare,RefusalStare+.65f,Time);
    }
}
