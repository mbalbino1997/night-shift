#pragma once
#include "CoreMinimal.h"

enum class EVisit : uint8 { Strange, Random, Ordinary, Sister };

// Rows stay tied to people. The starting row rotates the order, never the clock.
struct FShiftSetup {
    static constexpr int32 Count=3;
    int32 First=0;
    EVisit Versions[Count]={EVisit::Ordinary,EVisit::Ordinary,EVisit::Strange};
    int32 RowFor(int32 Round) const { return (First+Round)%Count; }
    void Cycle(int32 Row) {
        auto& Value=Versions[Row];
        switch(Value) {
        case EVisit::Ordinary: Value=EVisit::Strange; break;
        case EVisit::Strange: Value=Row==1?EVisit::Sister:EVisit::Random; break;
        case EVisit::Sister: Value=EVisit::Random; break;
        case EVisit::Random: Value=EVisit::Ordinary; break;
        }
    }
};

enum class EIncident : uint8 {
    None, Aisle, Interference, Lunge, Grin, Exit, Window, Ring, Call, Deadline,
    TurnKey, Safe, Rush, Blackout, QuietSmile, LastTick, Feed, Soul, Sister, Guide, Captive, TurnBack, Ambush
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
        if(Visit==EVisit::Sister) return Profile==3;
        return (Profile==2 || Profile==3 || Profile==0) && (Visit==EVisit::Strange || (Visit==EVisit::Random && Draw));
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

namespace NightSister {
    // Times are on the milk pickup clip, running at 79 percent speed.
    inline float Reach(float T) {
        return FMath::SmoothStep(.54f,1.05f,T)*(1-FMath::SmoothStep(1.76f,2.14f,T));
    }
    inline float Grip(float T) {
        return FMath::SmoothStep(.87f,1.13f,T)*(1-FMath::SmoothStep(1.55f,1.80f,T));
    }
    inline FVector Offer(float T) {
        return FVector(0,11*FMath::SmoothStep(1.06f,1.48f,T),3*FMath::SmoothStep(.98f,1.33f,T));
    }
    constexpr float Knock=.7f, Help=2.04f, Free=5.f, Warning=2.24f, LastWords=4.4f;
    constexpr float TurnStart=3.12f, TurnEnd=5.56f, Darkness=6.16f, Reveal=Darkness+.5f;
    inline const FVector Door(-681,-330,0);
    inline bool Guided(EIncident Scene) {
        return Scene==EIncident::Guide || Scene==EIncident::Captive || Scene==EIncident::TurnBack || Scene==EIncident::Ambush;
    }
    inline bool TakeControl(float Time,double Distance,FVector Player) {
        const bool AtExit=Player.X<-715 && FMath::Abs(Player.Y-Door.Y)<123;
        return Time>=Help+Free || (Time>=Help && Distance<136.) || AtExit;
    }
    inline float Twist(float T) {
        return FMath::SmoothStep(TurnStart,TurnEnd,T);
    }
    inline float Fade(float T) {
        return FMath::SmoothStep(Darkness-.06f,Darkness,T)*(1-FMath::SmoothStep(Reveal,Reveal+.03f,T));
    }
    struct FScene {
        FVector Milk=FVector::ZeroVector,Stand=FVector::ZeroVector;
        TArray<FVector> Path;
        double Distance=0,Travel=0;
        float Step=0,ControlAt=0;
        bool AtDoor=false;
    };
    bool PlanPath(FVector Start,FVector End,TArray<FVector>& Path);
    FVector Along(const TArray<FVector>& Path,double Distance);
}

namespace NightClock {
    inline const FVector Center(-780,10,261);
    constexpr float NormalStop=4.5f, LongStop=7.f;
    constexpr float Start=3.95f, Duration=2.35f;
    constexpr float Goodbye=5.1f;
    inline float Tears(float Time) {
        return FMath::SmoothStep(0.f,1.52f,Time)*(1.f-FMath::SmoothStep(Duration-.28f,Duration,Time));
    }
    // The wall clock runs independently of the till and customer schedule.
    inline float WallMinutes(int Hour,float Time,int RewindHour) {
        if(Time<0 || Hour>=6) return Hour*60.f;
        const float Back=Time+44.f*FMath::SmoothStep(0.f,Duration,Time);
        return FMath::Fmod(1440.f+60.f*RewindHour-FMath::Fmod(Back,1440.f),1440.f);
    }
    inline float Smile(float Time) {
        return FMath::SmoothStep(2.45f,3.37f,Time)*(1.f-FMath::SmoothStep(4.17f,4.84f,Time));
    }
}

namespace NightFeed {
    constexpr float Speak=1.05f, Solo=2.54f, Shout=3.54f, Launch=3.98f, Hit=4.74f, Cut=5.07f;
    inline float Flight(float Seconds) {
        return FMath::Clamp((Seconds-Launch)/(Hit-Launch),0.f,1.f);
    }
}

// Body motion follows the visit and the cadence of a whole sentence.
// Only the live customer receives these cues. His CCTV double stays neutral.
namespace NightPanic {
    inline float Beat(float T,float Start,float Peak,float Release,float End) {
        return FMath::SmoothStep(Start,Peak,T)*(1.f-FMath::SmoothStep(Release,End,T));
    }
    inline float EntryCheck(double X) {
        return -Beat(static_cast<float>(X),-799,-722,-654,-568);
    }
    inline float AisleCheck(float Seconds) {
        const float T=FMath::Fmod(Seconds,7.85f);
        return .72f*Beat(T,.4f,.82f,1.12f,1.62f)-.86f*Beat(T,4.2f,4.63f,5.09f,5.66f);
    }
    inline float TillCheck(float Seconds) {
        const float T=FMath::Fmod(Seconds,9.85f);
        return -Beat(T,.42f,.76f,1.56f,2.04f)+.52f*Beat(T,3.12f,3.49f,3.8f,4.28f)
            -.86f*Beat(T,5.76f,6.11f,6.53f,7.f)-.47f*Beat(T,7.23f,7.51f,7.65f,8.05f);
    }
    inline float Plea(float Time,float Duration) {
        if(Duration<=0.f) return 0.f;
        const float T=Time/Duration;
        return .71f*Beat(T,0,.18f,.29f,.55f)+Beat(T,.39f,.64f,.78f,1.f);
    }
}
