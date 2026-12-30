#include "NightShiftMode.h"
#include "NightShiftHuman.h"
#include "StoreLayout.h"
#include "Engine/StaticMeshActor.h"
#include "Math/RotationMatrix.h"

namespace {
FVector Rot(float Yaw,FVector P){return FRotator(0,Yaw,0).RotateVector(P);}
}
void ANightShiftMode::ClearRoute(){ Route.Reset(); bRouteActive=false; }
bool ANightShiftMode::WalkTo(FVector Target,float DT,float Speed) {
    const FVector Offset=Target-CustomerPos;
    const double Distance=Offset.Size2D();
    if(Distance<1.5) { CustomerPos=Target; MoveSpeed=0; return true; }
    // Accelerate and brake, rather than snapping to a constant walk speed.
    const bool Hurried=Profile==0 && Speed<250.f;
    const float Uneven=Hurried?1.f+.065f*FMath::Sin(HumanIdleTime*2.35f):1.f;
    CustomerYaw=Offset.Rotation().Yaw;
    const float Turn=FMath::Abs(FMath::FindDeltaAngleDegrees(VisualYaw,CustomerYaw));
    const float Facing=1.f-FMath::SmoothStep(20.f,85.f,Turn);
    const float Acceleration=Incident==EIncident::Rush?1250.f:Speed>=390.f?890.f:Hurried?385.f:250.f;
    const float Desired=FMath::Min(Speed*Uneven*Facing,static_cast<float>(FMath::Sqrt(2.0*Acceleration*Distance)));
    MoveSpeed=FMath::FInterpConstantTo(MoveSpeed,Desired,DT,Acceleration);
    const double Step=FMath::Min(Distance,static_cast<double>(MoveSpeed)*DT);
    if(Step>=Distance-1.0) { SetCustomerPosition(Target); MoveSpeed=0; return true; }
    SetCustomerPosition(CustomerPos+Offset.GetSafeNormal2D()*Step);
    return false;
}
namespace {
// Customer-radius expanded footprint of the actual store furniture.
// Keep the checkout side accessible, including the last refrigerator at X=340.
struct FObstacle { double X0,X1,Y0,Y1; };
constexpr FObstacle RackBounds(double Center) {
    return {-463,174,Center-StoreLayout::RackClearance,Center+StoreLayout::RackClearance};
}
const FObstacle Obstacles[]={
    {289,461,-264,64},    // checkout, top overhang and personal clearance
    RackBounds(StoreLayout::FrontRack),
    RackBounds(StoreLayout::RearRack),
    {677,799,-161,292}    // back counter
};
bool SegmentClear(FVector A,FVector B) {
    for(const auto& O:Obstacles) {
        double Near=0,Far=1;
        auto Clip=[&](double P,double D,double Lo,double Hi) {
            if(FMath::Abs(D)<1.e-6) return P>=Lo && P<=Hi;
            double T0=(Lo-P)/D,T1=(Hi-P)/D;
            if(T0>T1) Swap(T0,T1);
            Near=FMath::Max(Near,T0); Far=FMath::Min(Far,T1);
            return Near<=Far;
        };
        if(Clip(A.X,B.X-A.X,O.X0,O.X1) && Clip(A.Y,B.Y-A.Y,O.Y0,O.Y1)) return false;
    }
    return true;
}
bool FindRoute(FVector Start,FVector Target,TArray<FVector>& Route) {
    // Visibility graph, shortest path between clearance-expanded corners.
    TArray<FVector> Nodes={Start,Target};
    for(const auto& O:Obstacles) {
        Nodes.Add(FVector(O.X0-4,O.Y0-4,0)); Nodes.Add(FVector(O.X0-4,O.Y1+4,0));
        Nodes.Add(FVector(O.X1+4,O.Y0-4,0)); Nodes.Add(FVector(O.X1+4,O.Y1+4,0));
    }
    TArray<double> Cost; Cost.Init(1.e20,Nodes.Num());
    TArray<int32> Prev; Prev.Init(INDEX_NONE,Nodes.Num());
    TArray<bool> Done; Done.Init(false,Nodes.Num()); Cost[0]=0;
    for(int32 Iter=0;Iter<Nodes.Num();++Iter) {
        int32 U=INDEX_NONE;
        for(int32 I=0;I<Nodes.Num();++I) if(!Done[I] && (U==INDEX_NONE || Cost[I]<Cost[U])) U=I;
        if(U==INDEX_NONE || Cost[U]>=1.e19 || U==1) break;
        Done[U]=true;
        for(int32 V=0;V<Nodes.Num();++V) {
            if(V==U || Done[V] || !SegmentClear(Nodes[U],Nodes[V])) continue;
            const double C=Cost[U]+FVector::Dist2D(Nodes[U],Nodes[V]);
            if(C<Cost[V]){Cost[V]=C;Prev[V]=U;}
        }
    }
    if(Prev[1]==INDEX_NONE) {
        UE_LOG(LogTemp,Warning,TEXT("NightShift: no safe route from %s to %s"),*Start.ToString(),*Target.ToString());
        return false;
    }
    for(int32 N=1;N!=0 && N!=INDEX_NONE;N=Prev[N]) Route.Insert(Nodes[N],0);
    return true;
}
}

bool NightSister::PlanPath(FVector Start,FVector End,TArray<FVector>& Path) {
    Start.Z=End.Z=0;
    Path.Reset();
    Path.Add(Start);
    // A player's capsule can brush the wider clearance margins at the ends of racks.
    FVector Safe=Start;
    for(const auto& O:Obstacles) {
        if(Safe.X<O.X0 || Safe.X>O.X1 || Safe.Y<O.Y0 || Safe.Y>O.Y1) continue;
        const double Near=FMath::Min(FMath::Min(Safe.X-O.X0,O.X1-Safe.X),FMath::Min(Safe.Y-O.Y0,O.Y1-Safe.Y));
        if(Near==Safe.X-O.X0) Safe.X=O.X0-4;
        else if(Near==O.X1-Safe.X) Safe.X=O.X1+4;
        else if(Near==Safe.Y-O.Y0) Safe.Y=O.Y0-4;
        else Safe.Y=O.Y1+4;
    }
    if(!Start.Equals(Safe)) Path.Add(Safe);
    TArray<FVector> Tail;
    if(!FindRoute(Safe,End,Tail)) return false;
    Path.Append(Tail);
    return true;
}

FVector NightSister::Along(const TArray<FVector>& Path,double Distance) {
    if(Path.IsEmpty()) return FVector::ZeroVector;
    for(int32 I=1;I<Path.Num();++I) {
        const double Length=FVector::Dist2D(Path[I],Path[I-1]);
        if(Length>.001 && Distance<=Length)
            return FMath::Lerp(Path[I-1],Path[I],FMath::Max(0.,Distance)/Length);
        Distance-=Length;
    }
    return Path.Last();
}
bool ANightShiftMode::WalkAislesTo(FVector Target,float DT,float Speed) {
    if(!bRouteActive || !RouteGoal.Equals(Target,1.0)) {
        Route.Reset(); RouteGoal=Target; bRouteActive=true;
        if(!FindRoute(CustomerPos,Target,Route)) { ClearRoute(); MoveSpeed=0; return false; }
    }
    if(Route.IsEmpty()) return CustomerPos.Equals(Target,2.0);
    const FVector Next=Route[0];
    if(WalkTo(Next,DT,Speed)) Route.RemoveAt(0);
    if(Route.IsEmpty()){ClearRoute();return true;}
    return false;
}
void ANightShiftMode::TickRoutine(float DT) {
    bLookAtTarget=false; bPhoneVisible=false; bReaching=false;
    auto Advance=[&](){++RoutineStep;RoutineTime=0;MoveSpeed=0;};
    auto Pause=[&](float Seconds){RoutineTime+=DT;if(RoutineTime>=Seconds)Advance();};
    auto Face=[&](FVector Point){CustomerYaw=(Point-CustomerPos).Rotation().Yaw;GazeTarget=Point;bLookAtTarget=true;};
    auto Shop=[&](){bLookAtTarget=false;bPhoneVisible=false;bReaching=false;ClearRoute();Phase=EShiftPhase::Shopping;PhaseTime=0;};
    if(Profile==2) {
        // The businessman makes one recognizable loop around the central gondola.
        const FVector Stops[]={FVector(-535,45,0),FVector(-535,StoreLayout::MiddleLane,0),FVector(222,StoreLayout::MiddleLane,0),FVector(222,12,0),FVector(-175,12,0)};
        if(RoutineStep==2 && Anomaly==EShiftAnomaly::Watcher && !bRevealed && CustomerPos.X>=-414) {
            bRevealed=true;
            MoveSpeed=0;
            ChangeIncident(EIncident::Aisle);
            return;
        }
        if(RoutineStep<5){if(WalkAislesTo(Stops[RoutineStep],DT,102.f))Advance();return;}
        if(RoutineStep==5) {
            CustomerYaw=0;
            if(FMath::Abs(FMath::FindDeltaAngleDegrees(VisualYaw,CustomerYaw))>12.f) return;
            if(RoutineTime<1.38f && RoutineTime+DT>=1.38f) Say(ECustomerLine::Meeting);
            RoutineTime+=DT;
            const float T=RoutineTime;
            const float Raise=FMath::SmoothStep(.25f,1.25f,T)*(1.f-FMath::SmoothStep(5.3f,6.3f,T));
            bPhoneVisible=T>.30f && T<6.22f;
            bReaching=T<6.25f; ActiveHand=1;
            RightHandTarget=CustomerPos+Rot(VisualYaw,FMath::Lerp(FVector(18,18,98),FVector(39,9,134),Raise));
            // One-handed use: left arm remains relaxed. Right thumb scrolls.
            bLookAtTarget=Raise>.22f; GazeTarget=RightHandTarget;
            Status=TEXT("The customer is checking his phone.");
            if(T>=6.4f){bPhoneVisible=false;bReaching=false;Advance();}
            return;
        }
        Shop(); return;
    }
    if(Profile==3) {
        // The older woman stops just inside, surveys the room, then studies the clock.
        if(RoutineStep==0){if(WalkTo(FVector(-575,-180,0),DT,68.f))Advance();return;}
        if(RoutineStep==1){
            CustomerYaw=0; RoutineTime+=DT;
            const double A=FMath::Sin(RoutineTime*1.35)*.95;
            GazeTarget=CustomerPos+FVector(FMath::Cos(A)*250,FMath::Sin(A)*250,150);
            bLookAtTarget=true; Status=TEXT("The customer looks around the store.");
            if(RoutineTime>3.1f)Advance();return;
        }
        if(RoutineStep==2){if(WalkTo(FVector(-545,10,0),DT,64.f))Advance();return;}
        if(RoutineStep==3){
            Face(NightClock::Center);
            if(RoutineTime==0) Say(ECustomerLine::Clock);
            Status=TEXT("The customer is looking at the wall clock.");
            if(Anomaly==EShiftAnomaly::Rewind) {
                if(RoutineTime+DT>=NightClock::Start && RewindTime<0) {
                    RewindHour=GetHour();
                    RewindTime=RoutineTime+DT-NightClock::Start;
                }
                if(Human) Human->SetBlackTears(NightClock::Tears(RewindTime));
                Pause(NightClock::LongStop);
            } else Pause(NightClock::NormalStop);
            return;
        }
        Shop();return;
    }
    // He checks behind him just inside the door on both visits.
    if(RoutineStep==0){
        if(WalkTo(FVector(-465,-115,0),DT,197.f))Advance();return;
    }
    if(RoutineStep==1) {
        Face(NightEncounter::Outside+FVector(0,0,165));
        Pause(.92f);
        return;
    }
    Shop();
}
void ANightShiftMode::UpdatePhone(){
    if(!Phone)return;
    for(AStaticMeshActor* P:{Phone.Get(),PhoneScreen.Get(),PhoneScroll.Get()})if(P)P->SetActorHiddenInGame(!bPhoneVisible);
    if(!bPhoneVisible)return;
    const FTransform Mount=Human?Human->PhoneFrame():FTransform(FRotator(0,VisualYaw-90,-55),RightHandTarget);
    const FRotator R=Mount.Rotator();
    const FVector Center=Mount.GetLocation();
    Phone->SetActorLocationAndRotation(Center,R);
    if(PhoneScreen)PhoneScreen->SetActorLocationAndRotation(Center+R.RotateVector(FVector(0,-.47,0)),R);
    if(PhoneScroll)PhoneScroll->SetActorLocationAndRotation(Center+R.RotateVector(FVector(0,-.58,2.4-FMath::Fmod(RoutineTime*2.7f,5.6f))),R);
}
