#include "NightShiftMode.h"
#include "NightShiftHuman.h"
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
    const float Uneven=Profile==0 && Speed<250.f?1.f+.095f*FMath::Sin(HumanIdleTime*3.1f)+.04f*FMath::Sin(HumanIdleTime*5.2f):1.f;
    const float Desired=FMath::Min(Speed*Uneven,static_cast<float>(FMath::Sqrt(2.0*260.0*Distance)));
    MoveSpeed=FMath::FInterpConstantTo(MoveSpeed,Desired,DT,250.f);
    const double Step=FMath::Min(Distance,static_cast<double>(MoveSpeed)*DT);
    if(Step>=Distance-1.0) { SetCustomerPosition(Target); MoveSpeed=0; return true; }
    SetCustomerPosition(CustomerPos+Offset.GetSafeNormal2D()*Step);
    return false;
}
namespace {
// Customer-radius expanded footprint of the actual store furniture.
// Keep the checkout side accessible, including the last refrigerator at X=340.
struct FObstacle { double X0,X1,Y0,Y1; };
const FObstacle Obstacles[]={
    {289,461,-264,64},    // checkout, top overhang and personal clearance
    {-463,174,113,257},   // central gondola
    {-463,174,303,447},   // second gondola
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
}
bool ANightShiftMode::WalkAislesTo(FVector Target,float DT,float Speed) {
    if(!bRouteActive || !RouteGoal.Equals(Target,1.0)) {
        Route.Reset(); RouteGoal=Target; bRouteActive=true;
        // Visibility graph, shortest path between clearance-expanded corners.
        TArray<FVector> Nodes={CustomerPos,Target};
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
            UE_LOG(LogTemp,Warning,TEXT("NightShift: no safe route from %s to %s"),*CustomerPos.ToString(),*Target.ToString());
            MoveSpeed=0; return false;
        }
        for(int32 N=1;N!=0 && N!=INDEX_NONE;N=Prev[N]) Route.Insert(Nodes[N],0);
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
        const FVector Stops[]={FVector(-535,45,0),FVector(-535,275,0),FVector(222,275,0),FVector(222,35,0),FVector(-175,35,0)};
        if(RoutineStep<5){if(WalkAislesTo(Stops[RoutineStep],DT,102.f))Advance();return;}
        if(RoutineStep==5) {
            CustomerYaw=0; RoutineTime+=DT;
            const float T=RoutineTime;
            const float Raise=FMath::SmoothStep(.25f,1.25f,T)*(1.f-FMath::SmoothStep(5.3f,6.3f,T));
            bPhoneVisible=T>.35f && T<6.12f;
            bReaching=true; ActiveHand=1;
            RightHandTarget=CustomerPos+Rot(CustomerYaw,FMath::Lerp(FVector(6,23,92),FVector(36,17,119),Raise));
            // One-handed use: left arm remains relaxed. Right thumb scrolls.
            bLookAtTarget=true; GazeTarget=RightHandTarget+FVector(0,0,4);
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
            Face(FVector(-780,10,261));
            Status=TEXT("The customer is looking at the wall clock.");
            Pause(4.5f);return;
        }
        Shop();return;
    }
    // Hurried regular: never browses. A brief impatient glance, then straight to stock.
    if(RoutineStep==0){
        if(WalkTo(FVector(-465,-115,0),DT,182.f))Advance();return;
    }
    Shop();
}
void ANightShiftMode::UpdatePhone(){
    if(!Phone)return;
    for(AStaticMeshActor* P:{Phone.Get(),PhoneScreen.Get(),PhoneScroll.Get()})if(P)P->SetActorHiddenInGame(!bPhoneVisible);
    if(!bPhoneVisible)return;
    const FVector Palm=Human?Human->PalmWorld(1):RightHandTarget;
    // X is the phone's width, Y its thickness, Z its length. Align the
    // physical prop to the solved hand, with the screen facing the customer.
    const FTransform Grip=Human?Human->GripFrame(1):FTransform(FRotator(0,VisualYaw,0),Palm);
    const FVector Long=Grip.GetUnitAxis(EAxis::X);
    const FVector Normal=Grip.GetUnitAxis(EAxis::Z);
    const FRotator R=FRotationMatrix::MakeFromZY(Long,-Normal).Rotator();
    const FVector Center=Palm+Normal*1.75+Long*.8;
    Phone->SetActorLocationAndRotation(Center,R);
    if(PhoneScreen)PhoneScreen->SetActorLocationAndRotation(Center+R.RotateVector(FVector(0,-.53,0)),R);
    if(PhoneScroll)PhoneScroll->SetActorLocationAndRotation(Center+R.RotateVector(FVector(0,-.75,3.4-FMath::Fmod(RoutineTime*2.7f,6.8f))),R);
}
