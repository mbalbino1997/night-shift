#pragma once
#include "CoreMinimal.h"

// The older regular takes short, alternating steps. Store contacts in world
// space so turning the torso or easing the walking speed cannot drag a shoe.
struct FRegularGait {
    struct FFoot {
        FVector Point=FVector::ZeroVector;
        double Heading=0;
        double Pitch=0;
    };
    FFoot Feet[2];
    double WeightShift=0, Lowering=0, MotionPhase=0;
    static constexpr double StepLength=37.0;

    void Update(FVector Ground,double Heading,double Dt) {
        auto Home=[&](int32 Side,double Angle) {
            return Ground+FRotator(0,Angle,0).RotateVector({-2.5,Side==0?-8.5:8.5,0});
        };
        if(!Started || FVector::Dist2D(Ground,Previous)>60) {
            *this=FRegularGait{};
            Started=true;
            Previous=Ground;
            LastHeading=Heading;
            for(int32 S=0;S<2;++S) Feet[S]={Home(S,Heading),Heading};
        }
        const FVector Delta=Ground-Previous;
        const double Turn=FMath::FindDeltaAngleDegrees(LastHeading,Heading);
        Previous=Ground;
        LastHeading=Heading;
        if(Dt<=0.) return;
        const double Distance=Delta.Size2D();
        const bool Moving=Distance>.001 || FMath::Abs(Turn)>.01;
        if(!Active) {
            if(!Moving) {
                // A short final step brings the trailing foot under the hips.
                const auto Error=[&](int32 S) {
                    return FVector::Dist2D(Feet[S].Point,Home(S,Heading))+
                           .2*FMath::Abs(FMath::FindDeltaAngleDegrees(Feet[S].Heading,Heading));
                };
                if(FMath::Max(Error(0),Error(1))<9.) {
                    Progress=0;
                    WeightShift=Lowering=0;
                    return;
                }
                Swing=Error(0)>Error(1)?0:1;
            }
            Start=Feet[Swing];
            Landing=Start;
            Active=true;
        }
        const double Rate=FMath::Max(Distance/StepLength,FMath::Abs(Turn)/38.);
        Progress=FMath::Min(1.35,Progress+FMath::Max(Rate,Dt*(Moving?1.55:3.1)));
        const double T=FMath::Min(1.,Progress/.80);
        if(Progress<.64 || Landing.Point==Start.Point) {
            // Predict the next support point. On a bend, take smaller steps
            // and turn the lifted shoe with the upcoming change of direction.
            const double Lead=FMath::Max(0.,.80-Progress);
            const double RatePerFrame=FMath::Max(Rate,Dt*1.55);
            const double Yaw=Heading+Turn*(Lead+.24)/RatePerFrame;
            Landing={Home(Swing,Yaw)+Delta*((Lead+.60)/RatePerFrame),Yaw};
        }
        const double Blend=FMath::SmoothStep(0.,1.,T);
        const double Size=FMath::Clamp(FVector::Dist2D(Start.Point,Landing.Point)/68.,.32,1.);
        const double Arc=FMath::Square(FMath::Sin(PI*T));
        auto& Shoe=Feet[Swing];
        Shoe.Point=FMath::Lerp(Start.Point,Landing.Point,Blend);
        Shoe.Heading=Start.Heading+FMath::FindDeltaAngleDegrees(Start.Heading,Landing.Heading)*Blend;
        // The heel rises first. Level the sole over the supporting leg, then
        // touch down heel first and allow a short double-support interval.
        Shoe.Pitch=Size*(.24*FMath::Square(FMath::Sin(PI*FMath::Min(T/.62,1.)))-
                         .105*FMath::Square(FMath::Sin(PI*FMath::Max((T-.5)*2.,0.))));
        Shoe.Point.Z+=Arc*(1.9+Size*2.7)+FMath::Max(12.*Shoe.Pitch,-5.5*Shoe.Pitch);
        WeightShift=(Swing==0?1.:-1.)*1.85*FMath::Sin(Progress*PI);
        Lowering=1.65*FMath::Square(FMath::Sin(Progress*PI));
        MotionPhase=.61+(Swing+Progress)*.5;
        if(Progress>=1.) {
            Feet[Swing]=Landing;
            Swing=1-Swing;
            Progress-=1.;
            Active=false;
        }
    }
private:
    FVector Previous=FVector::ZeroVector;
    FFoot Start,Landing;
    double Progress=0,LastHeading=0;
    int32 Swing=0;
    bool Started=false,Active=false;
};
