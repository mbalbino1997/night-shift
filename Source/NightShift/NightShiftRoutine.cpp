#include "NightShiftMode.h"
#include "NightShiftHuman.h"
#include "Engine/StaticMeshActor.h"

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
bool ANightShiftMode::WalkAislesTo(FVector Target,float DT,float Speed) {
    // All selectable shelves face the central aisle. Use y=0 as the
    // unobstructed corridor between their standing positions and checkout.
    if(!bRouteActive || !RouteGoal.Equals(Target,1.0)) {
        Route.Reset(); RouteGoal=Target; bRouteActive=true;
        const FVector A(CustomerPos.X,0,0),B(Target.X,0,0);
        if(FMath::IsNearlyEqual(CustomerPos.X,Target.X,1.0) || FMath::IsNearlyEqual(CustomerPos.Y,Target.Y,1.0) || FVector::Dist2D(CustomerPos,Target)<75) Route.Add(Target);
        else {
            if(FVector::Dist2D(CustomerPos,A)>3) Route.Add(A);
            if(FVector::Dist2D(A,B)>3) Route.Add(B);
            if(FVector::Dist2D(B,Target)>3) Route.Add(Target);
        }
    }
    if(Route.IsEmpty()) { CustomerPos=Target; ClearRoute(); return true; }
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
        if(RoutineStep<5){if(WalkTo(Stops[RoutineStep],DT,102.f))Advance();return;}
        if(RoutineStep==5) {
            CustomerYaw=0; RoutineTime+=DT;
            const float T=RoutineTime;
            const float Raise=FMath::SmoothStep(0.f,.75f,T)*(1.f-FMath::SmoothStep(4.5f,5.25f,T));
            bPhoneVisible=T>.15f && T<5.12f;
            bReaching=true; ActiveHand=1;
            RightHandTarget=CustomerPos+Rot(CustomerYaw,FMath::Lerp(FVector(5,25,85),FVector(29,20,128),Raise));
            // One-handed use: left arm remains relaxed. Right thumb scrolls.
            bLookAtTarget=true; GazeTarget=RightHandTarget+FVector(0,0,4);
            Status=TEXT("The customer is checking his phone.");
            if(T>=5.3f){bPhoneVisible=false;bReaching=false;Advance();}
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
    const FRotator R(0,VisualYaw-90,-18);
    const FVector Center=Palm+R.RotateVector(FVector(0,0,3.2));
    Phone->SetActorLocationAndRotation(Center,R);
    if(PhoneScreen)PhoneScreen->SetActorLocationAndRotation(Center+R.RotateVector(FVector(0,-.7,0)),R);
    if(PhoneScroll)PhoneScroll->SetActorLocationAndRotation(Center+R.RotateVector(FVector(0,-.95,3.4-FMath::Fmod(RoutineTime*3.1f,6.8f))),R);
}
