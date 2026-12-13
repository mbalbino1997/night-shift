#include "NightShiftMode.h"
#include "NightShiftProduct.h"
#include "NightShiftHuman.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace {
const FVector CheckoutSpot(274,-55,0);
const int Baskets[6][2]={{14,24},{4,14},{22,20},{16,7},{16,18},{12,5}};
FVector Rotated(float Yaw,FVector V) { return FRotator(0,Yaw,0).RotateVector(V); }
int32 HandFor(int32 Item){return Item==0?1:0;}
FVector CounterSlot(int32 I){return FVector(335,I==0?-32:-78,113);}
double GripHeight(ANightShiftProduct* P){return ANightShiftProduct::Definition(P->Type).Height*.48;}
// Place the palm on the side of the package, not through its center.
FVector GripOffset(ANightShiftProduct* P,int32 Item,float Yaw) {
    const auto& Def=ANightShiftProduct::Definition(P->Type);
    const double Sign=HandFor(Item)==1?1.0:-1.0;
    return Rotated(Yaw,FVector(0,Sign*FMath::Max(1.0,static_cast<double>(Def.Width)*.5+1.8),GripHeight(P)));
}
FVector TransferArc(FVector A,FVector B,float Alpha) {
    return FMath::Lerp(A,B,Alpha)+FVector(0,0,FMath::Sin(Alpha*PI)*18.0);
}
}
ANightShiftProduct* ANightShiftMode::AddStock(int32 Type,FVector Base,float Yaw,FVector Stand,bool bPickable) {
    auto* A=GetWorld()->SpawnActor<ANightShiftProduct>(Base,FRotator(0,Yaw,0));
    if(A) { A->Init(Type,Base,Yaw,Stand,bPickable); Stock.Add(A); }
    return A;
}
void ANightShiftMode::ResetStock() {
    for(const auto& P:Products) if(IsValid(P.Get())) P->Restore();
    Products.Reset();
    for(int32 I:ShoppingList) if(Stock.IsValidIndex(I) && IsValid(Stock[I].Get())) Stock[I]->Restore();
    ShoppingList.Reset();
}
void ANightShiftMode::PlanShopping() {
    ShoppingList.Reset();
    for(int32 I=0;I<Required;++I) {
        const int Wanted=Baskets[Profile][I];
        int32 Pick=INDEX_NONE;
        for(int32 J=0;J<Stock.Num();++J) {
            const auto& P=Stock[J];
            if(IsValid(P.Get()) && P->bPickable && P->Type==Wanted && !ShoppingList.Contains(J)) {
                if(Pick==INDEX_NONE || FMath::Abs(P->GripPoint().Z-112.0)<FMath::Abs(Stock[Pick]->GripPoint().Z-112.0)) Pick=J;
            }
        }
        if(Pick==INDEX_NONE) for(int32 J=0;J<Stock.Num();++J)
            if(IsValid(Stock[J].Get()) && Stock[J]->bPickable && !ShoppingList.Contains(J)) { Pick=J; break; }
        if(Pick!=INDEX_NONE) ShoppingList.Add(Pick);
    }
    Required=ShoppingList.Num();
}
FVector ANightShiftMode::CarryPosition(int32 Index) const {
    // Desired palm positions; actual visible groceries are driven by solved palm transforms.
    const double Side=HandFor(Index)==1?1.0:-1.0;
    return CustomerPos+Rotated(CustomerYaw,FVector(12,Side*24,91));
}
void ANightShiftMode::TickShopping(float DT) {
    if(!ShoppingList.IsValidIndex(ShoppingIndex)) {
        bReaching=false; bGripActive=false;
        WalkAislesTo(CheckoutSpot,DT,Profile==3?68.f:Profile==0?175.f:102.f);
        if(FVector::DistSquared2D(CustomerPos,CheckoutSpot)<4) {
            CustomerYaw=0; Phase=EShiftPhase::Unloading; GestureTime=0; PlaceIndex=0;
            Say(Profile==2?ECustomerLine::Receipt:Profile==3?ECustomerLine::Cat:ECustomerLine::Bus);
            Status=TEXT("The customer is placing their groceries on the counter.");
        }
        return;
    }
    ANightShiftProduct* P=Stock[ShoppingList[ShoppingIndex]].Get();
    if(!IsValid(P)) { ++ShoppingIndex; return; }
    if(!bReaching) {
        WalkAislesTo(P->StandingSpot,DT,Profile==3?68.f:Profile==0?175.f:102.f);
        if(FVector::DistSquared2D(CustomerPos,P->StandingSpot)<4) {
            CustomerYaw=(P->GetActorLocation()-CustomerPos).Rotation().Yaw;
            bReaching=true; GestureTime=0; bGripActive=false; ActiveHand=HandFor(ShoppingIndex);
            RightHandTarget=CarryPosition(ShoppingIndex);
            Status=TEXT("The customer is choosing an item.");
        }
        return;
    }
    GestureTime+=DT;
    // Fixed recognizable habits: trucker reaches promptly, student examines the
    // snack first, morning regular carefully pauses before picking up dairy.
    const float Pause=Profile==0?.12f:Profile==2?1.05f:1.20f;
    const float ReachEnd=Pause+(Profile==2?1.12f:.82f), Finish=ReachEnd+(Profile==2?1.10f:.90f);
    const FVector ShelfGrip=P->ShelfTransform.GetLocation()+GripOffset(P,ShoppingIndex,CustomerYaw);
    const FVector Rest=CarryPosition(ShoppingIndex);
    if(Profile==2){ bLookAtTarget=true; GazeTarget=P->GripPoint(); }
    const float ReachAlpha=FMath::SmoothStep(Pause,ReachEnd-.18f,GestureTime);
    RightHandTarget=GestureTime<Pause?Rest:FMath::Lerp(Rest,ShelfGrip,ReachAlpha);
    if(Profile==2 && GestureTime>=Pause && GestureTime<ReachEnd) RightHandTarget.Z+=FMath::Sin(ReachAlpha*PI)*5.0;
    if(GestureTime>=ReachEnd) {
        bGripActive=true; P->bTaken=true;
        const float Withdraw=FMath::SmoothStep(ReachEnd,Finish,GestureTime);
        RightHandTarget=FMath::Lerp(ShelfGrip,Rest,Withdraw);
        if(Profile==2) RightHandTarget.Z+=FMath::Sin(Withdraw*PI)*9.0;
        if(GestureTime>=Finish) {
            Products.Add(P); ++ShoppingIndex; bReaching=false; bGripActive=false; GestureTime=0; if(Profile==2)bLookAtTarget=false;
        }
    }
}
void ANightShiftMode::TickUnloading(float DT) {
    if(!Products.IsValidIndex(PlaceIndex)) {
        bReaching=false; bGripActive=false; Phase=EShiftPhase::Checkout; PhaseTime=0; EnterCheckout(); return;
    }
    auto* P=Products[PlaceIndex].Get();
    if(!IsValid(P)) { ++PlaceIndex; return; }
    bReaching=true; ActiveHand=HandFor(PlaceIndex); CustomerYaw=0; GestureTime+=DT;
    const FVector Rest=CarryPosition(PlaceIndex);
    const FVector End=CounterSlot(PlaceIndex)+GripOffset(P,PlaceIndex,0.f);
    const float A=FMath::SmoothStep(0.f,.88f,GestureTime);
    if(GestureTime<1.06f) {
        bGripActive=true;
        RightHandTarget=TransferArc(Rest,End,A);
    } else {
        bGripActive=false;
        P->SetActorLocationAndRotation(CounterSlot(PlaceIndex),FRotator(0,180,0));
        RightHandTarget=FMath::Lerp(End,Rest,FMath::SmoothStep(1.06f,1.43f,GestureTime));
        if(GestureTime>=1.43f){ ++PlaceIndex; GestureTime=0; bReaching=false; }
    }
}
void ANightShiftMode::TickCollecting(float DT) {
    if(!Products.IsValidIndex(PlaceIndex)) {
        bReaching=false; bGripActive=false; Phase=EShiftPhase::Departing;
        Status=TEXT("The customer is leaving with their purchases."); return;
    }
    auto* P=Products[PlaceIndex].Get();
    if(!IsValid(P)) { ++PlaceIndex; return; }
    ActiveHand=HandFor(PlaceIndex); bReaching=true; GestureTime+=DT;
    const FVector Rest=CarryPosition(PlaceIndex);
    const FVector From=CounterSlot(PlaceIndex)+GripOffset(P,PlaceIndex,0.f);
    if(GestureTime<.82f) {
        bGripActive=false;
        const float A=FMath::SmoothStep(0.f,.64f,GestureTime);
        RightHandTarget=FMath::Lerp(Rest,From,A)+FVector(0,0,FMath::Sin(A*PI)*18);
    } else {
        bGripActive=true;
        const float A=FMath::SmoothStep(.82f,1.55f,GestureTime);
        RightHandTarget=FMath::Lerp(From,Rest,A)+FVector(0,0,FMath::Sin(A*PI)*18);
        if(GestureTime>=1.55f){ ++PlaceIndex; GestureTime=0; bGripActive=false; bReaching=false; }
    }
}
void ANightShiftMode::UpdateHeldProducts() {
    auto Hold=[&](ANightShiftProduct* P,int32 I) {
        if(!IsValid(P)) return;
        const int32 Side=HandFor(I);
        FVector Palm=CarryPosition(I);
        if(bReaching && ActiveHand==Side) Palm=RightHandTarget;
        if(Human) Palm=Human->PalmWorld(Side);
        else if(CustomerParts.IsValidIndex(Side==1?5:4) && IsValid(CustomerParts[Side==1?5:4].Get()))
            Palm=CustomerParts[Side==1?5:4]->GetActorLocation();
        // Position the package beside the palm rather than through the fingers.
        FVector Base=Palm-GripOffset(P,I,VisualYaw);
        if(Phase==EShiftPhase::Unloading || Phase==EShiftPhase::Collecting)
            if(Base.X>322.0) Base.Z=FMath::Max(Base.Z,113.0);
        P->SetActorLocationAndRotation(Base,FRotator(0,VisualYaw+180,0));
    };
    for(int32 I=0;I<Products.Num();++I) {
        const bool Held=Phase==EShiftPhase::Shopping ||
            (Phase==EShiftPhase::Unloading && (I>PlaceIndex || (I==PlaceIndex && bGripActive))) ||
            (Phase==EShiftPhase::Collecting && (I<PlaceIndex || (I==PlaceIndex && bGripActive))) ||
            (Phase==EShiftPhase::Departing && bTakingGoods);
        if(Held) Hold(Products[I].Get(),I);
    }
    if(Phase==EShiftPhase::Shopping && bGripActive && ShoppingList.IsValidIndex(ShoppingIndex))
        Hold(Stock[ShoppingList[ShoppingIndex]].Get(),ShoppingIndex);
}
void ANightShiftMode::PoseCustomer(float DT,bool bWalking) {
    if(CustomerParts.Num()<11) return;
    const double Distance=FVector::Dist2D(CustomerPos,LastPoseLocation);
    LastPoseLocation=CustomerPos;
    const float Speed=DT>0?static_cast<float>(Distance/DT):0.f;
    GaitBlend=FMath::FInterpTo(GaitBlend,FMath::Clamp(Speed/(Profile==3?62.f:85.f),0.f,1.f),DT,6.f);
    if(Distance>0.01) WalkCycle=FMath::Fmod(WalkCycle+static_cast<float>(Distance/(Profile==3?74.0:Profile==0?122.0:110.0)*2.0*PI),2.f*PI);
    VisualYaw=FMath::FixedTurn(VisualYaw,CustomerYaw,DT*(Profile==0?260.f:150.f));
    HumanIdleTime+=DT;
    auto Holding=[&](int32 I) {
        return Products.IsValidIndex(I) && (Phase==EShiftPhase::Shopping ||
            (Phase==EShiftPhase::Unloading && I>=PlaceIndex) ||
            (Phase==EShiftPhase::Collecting && I<PlaceIndex) ||
            (Phase==EShiftPhase::Departing && bTakingGoods));
    };
    FVector Targets[2]={CarryPosition(1),CarryPosition(0)};
    bool Used[2]={Holding(1),Holding(0)};
    if(bReaching){Targets[ActiveHand]=RightHandTarget; Used[ActiveHand]=true;}
    if(Phase==EShiftPhase::Unloading || Phase==EShiftPhase::Collecting || Phase==EShiftPhase::Checkout) {
        for(int S=0;S<2;++S) if(Used[S] && Targets[S].X>310.0) Targets[S].Z=FMath::Max(Targets[S].Z,118.0);
    }
    if(IsCheckout() || Phase==EShiftPhase::Unloading || Phase==EShiftPhase::Collecting) {
        bLookAtTarget=true;
        GazeTarget=FVector(505,-55,163);
        auto* Player=GetWorld()->GetFirstPlayerController();
        if(Player && Player->GetPawn() && Player->GetPawn()->GetActorLocation().X>350)
            GazeTarget=Player->GetPawn()->GetPawnViewLocation();
        const float Loop=FMath::Fmod(PhaseTime,6.f);
        if(bReaching && Line==ECustomerLine::None) GazeTarget=CounterSlot(PlaceIndex);
        if(IsCheckout() && Line==ECustomerLine::None) {
            if(Profile==2 && Loop>2.6f && Loop<4.2f) GazeTarget=FVector(405,-146,144);
            if(Profile==3 && Loop>1.5f && Loop<4.1f) GazeTarget=FVector(388,14,144);
            if(Profile==0 && Loop>2.4f && Loop<3.8f) GazeTarget=FVector(302,-330,160);
        }
    }
    if(Human) {
        Human->SetExpression(Speech,IsCheckout()?PhaseTime:0,IsCheckout()?Complaints/3.f:0.f);
        Human->PoseHands(CustomerPos,VisualYaw,WalkCycle,GaitBlend>.02f,Used[0],Targets[0],Used[1],Targets[1],bReaching,HumanIdleTime,Profile,GaitBlend,bLookAtTarget,GazeTarget,false,DT,(Profile==2 && Phase==EShiftPhase::Routine && RoutineStep==5),IsCheckout());
    }
    if(Human) { UpdateHeldProducts(); UpdatePhone(); UpdateCustomerDetails(); return; }
    const float Swing=bWalking?FMath::Sin(WalkCycle)*18.f:0.f;
    const double Bob=bWalking?FMath::Abs(FMath::Sin(WalkCycle))*2.0:0.0;
    auto Local=[&](FVector V){return CustomerPos+Rotated(CustomerYaw,V)+FVector(0,0,Bob);};
    auto Part=[&](int32 I,FVector P,FRotator R) {if(IsValid(CustomerParts[I].Get())) CustomerParts[I]->SetActorLocationAndRotation(P,R);};
    auto Segment=[&](int32 I,FVector A,FVector B,double Width) {
        if(!IsValid(CustomerParts[I].Get())) return;
        const FVector Delta=B-A;
        CustomerParts[I]->SetActorLocationAndRotation((A+B)*.5,FQuat::FindBetweenNormals(FVector::UpVector,Delta.GetSafeNormal()));
        CustomerParts[I]->SetActorScale3D(FVector(Width,Width,Delta.Size()/100.0));
    };
    Part(0,Local(FVector(0,0,113)),FRotator(0,CustomerYaw,0));
    Part(1,Local(FVector(0,0,164)),FRotator(0,CustomerYaw,0));
    Part(10,Local(FVector(0,0,145)),FRotator(0,CustomerYaw,0));
    for(int S=0;S<2;++S) {
        const int Side=S==0?-1:1,Upper=S==0?2:3,Hand=S==0?4:5,Fore=S==0?8:9,Leg=S==0?6:7;
        const FVector Shoulder=Local(FVector(0,Side*21,135));
        const FVector Wrist=Used[S]?Targets[S]:Local(FVector(Side*Swing,Side*23,76));
        const FVector Mid=(Shoulder+Wrist)*.5+Rotated(CustomerYaw,FVector(-7,Side*7,0));
        Segment(Upper,Shoulder,Mid,.13); Segment(Fore,Mid,Wrist,.105);
        Part(Hand,Wrist,FRotator(0,CustomerYaw,0));
        Segment(Leg,Local(FVector(0,Side*11,80)),Local(FVector(-Side*Swing,Side*11,3)),.18);
    }
    UpdateHeldProducts();
    UpdatePhone();
}

void ANightShiftMode::UpdateCustomerDetails() {
    if(!Human || !PersonalWatch) return;
    const FTransform Grip=Human->GripFrame(0);
    const FVector Long=Grip.GetUnitAxis(EAxis::X);
    const FVector Dorsal=-Grip.GetUnitAxis(EAxis::Z);
    const FVector P=Human->WristWorld(0)-Long*1.6+Dorsal*2.7;
    const FQuat Rotation=FQuat::FindBetweenNormals(FVector::UpVector,Dorsal);
    PersonalWatch->SetActorLocationAndRotation(P,Rotation);
    if(PersonalWatchFace) PersonalWatchFace->SetActorLocationAndRotation(P+Dorsal*1.05,Rotation);
}
