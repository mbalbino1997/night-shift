#pragma once
#include "CoreMinimal.h"

enum class EVisit : uint8 { Strange, Random, Ordinary };
enum class EIncident : uint8 {
    None, Aisle, Interference, Lunge, Grin, Exit, Window, Ring, Call, Deadline,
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
    constexpr float LookAtTV=.55f, ScreenInView=1.28f, SignalCut=2.54f, BackAtTill=3.12f;
    constexpr float ScreamAt=BackAtTill+.58f;
    constexpr float Takeoff=.29f, Impact=.78f, FatalCut=Impact+.16f;
    inline float Flight(float Time) {
        return FMath::Clamp((Time-Takeoff)/(Impact-Takeoff),0.f,1.f);
    }
    inline bool HasSnow(EIncident Scene) {
        return Scene==EIncident::Interference || Scene==EIncident::Lunge;
    }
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
