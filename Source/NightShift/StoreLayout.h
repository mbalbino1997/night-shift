#pragma once
#include "CoreMinimal.h"

namespace StoreLayout {
inline constexpr int32 ColdTypes[6][4]={
    {12,13,14,25},{15,15,26,26},{16,16,17,17},{18,18,19,19},{20,21,23,19},{27,22,22,17}
};
inline constexpr int32 ColdSlots(int32 Case,int32 Level) {
    const int32 Type=ColdTypes[Case][Level];
    return Type==21?6:Type==20||Type==16||Type==18?8:12;
}
inline constexpr int32 FrontRack=122;
inline constexpr int32 RearRack=315;
inline constexpr int32 MiddleLane=(FrontRack+RearRack)/2;
inline constexpr int32 RackClearance=72;
inline constexpr double DoorPlane=-817.0;
inline const FVector EntranceCenter(DoorPlane,-330,0);

// Walkable surfaces along the customer path, including the raised door
// track and ribbed entrance mat. Heights are measured in centimetres.
inline double FloorHeight(const FVector& Point) {
    if(FMath::Abs(Point.Y-EntranceCenter.Y)<96.5 && FMath::Abs(Point.X-DoorPlane)<=10.5) return 2.3;
    if(FMath::Abs(Point.Y-EntranceCenter.Y)<82. && FMath::Abs(Point.X+702.)<=85.) return 2.55;
    return Point.X<-800.?0.:1.2;
}

inline float DoorAperture(float Travel) {
    return FMath::SmoothStep(0.f,1.f,Travel);
}

inline float RadioGain(const FVector& Position,float Travel) {
    if(Position.X>=DoorPlane && FMath::Abs(Position.Y)<500.0 && Position.X<800.0) return 1.f;
    const double Distance=FVector::Dist2D(Position,EntranceCenter);
    const double Threshold=FMath::SmoothStep(DoorPlane-85.0,DoorPlane,Position.X);
    const double Leakage=DoorAperture(Travel)*(1.0-FMath::SmoothStep(30.0,540.0,Distance));
    return static_cast<float>(Leakage*FMath::Lerp(.58,1.0,Threshold));
}
}
