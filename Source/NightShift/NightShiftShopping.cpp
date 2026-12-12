#include "NightShiftMode.h"
#include "NightShiftProduct.h"
#include "NightShiftHuman.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

namespace {
const FVector CheckoutSpot(275,-45,0);
const int Baskets[6][3]={{22,0,3},{4,14,2},{16,8,7},{20,18,3},{6,10,25},{12,5,24}};
FVector Rotated(float Yaw,FVector V) { return FRotator(0,Yaw,0).RotateVector(V); }
}
ANightShiftProduct* ANightShiftMode::AddStock(int32 Type,FVector Base,float Yaw,FVector Stand,bool bPickable) {
    auto* A=GetWorld()->SpawnActor<ANightShiftProduct>(Base,FRotator(0,Yaw,0));
    if(A) { A->Init(Type,Base,Yaw,Stand,bPickable); Stock.Add(A); }
    return A;
}
void ANightShiftMode::ResetStock() {
    for(const auto& P:Products) if(IsValid(P.Get())) P->Restore();
    Products.Reset();
    // Also recover items reserved by an interrupted reaching animation.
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
            if(IsValid(P.Get()) && P->bPickable && P->Type==Wanted && !ShoppingList.Contains(J)) { Pick=J; break; }
        }
        if(Pick==INDEX_NONE) for(int32 J=0;J<Stock.Num();++J)
            if(IsValid(Stock[J].Get()) && Stock[J]->bPickable && !ShoppingList.Contains(J)) { Pick=J; break; }
        if(Pick!=INDEX_NONE) ShoppingList.Add(Pick);
    }
    Required=ShoppingList.Num();
}
FVector ANightShiftMode::CarryPosition(int32 Index) const {
    // Products sit visibly across the left forearm, held against the chest.
    const FVector Slots[]={FVector(22,11,101),FVector(35,26,99),FVector(23,30,116)};
    return CustomerPos+Rotated(CustomerYaw,Slots[FMath::Clamp(Index,0,2)]);
}
void ANightShiftMode::TickShopping(float DT) {
    if(!ShoppingList.IsValidIndex(ShoppingIndex)) {
        bReaching=false;
        SetCustomerPosition(FMath::VInterpConstantTo(CustomerPos,CheckoutSpot,DT,140.f));
        if(FVector::DistSquared2D(CustomerPos,CheckoutSpot)<4) {
            CustomerYaw=0; Phase=EShiftPhase::Unloading; GestureTime=0; PlaceIndex=0;
            Status=TEXT("The customer is placing their groceries on the counter.");
        }
        return;
    }
    ANightShiftProduct* P=Stock[ShoppingList[ShoppingIndex]].Get();
    if(!IsValid(P)) { ++ShoppingIndex; return; }
    if(!bReaching) {
        SetCustomerPosition(FMath::VInterpConstantTo(CustomerPos,P->StandingSpot,DT,140.f));
        if(FVector::DistSquared2D(CustomerPos,P->StandingSpot)<4) {
            CustomerYaw=(P->GetActorLocation()-CustomerPos).Rotation().Yaw;
            bReaching=true; GestureTime=0;
            Status=TEXT("The customer is choosing an item.");
        }
        return;
    }
    GestureTime+=DT;
    const FVector ShelfGrip=P->ShelfTransform.GetLocation()+FVector(0,0,ANightShiftProduct::Definition(P->Type).Height*.48);
    const FVector Rest=CustomerPos+Rotated(CustomerYaw,FVector(15,-22,93));
    const FVector Carry=CarryPosition(Products.Num());
    if(GestureTime<.55f) {
        RightHandTarget=FMath::Lerp(Rest,ShelfGrip,FMath::SmoothStep(0.f,.55f,GestureTime));
    } else {
        const float A=FMath::SmoothStep(.55f,1.15f,GestureTime);
        RightHandTarget=FMath::Lerp(ShelfGrip,Carry+FVector(0,0,ANightShiftProduct::Definition(P->Type).Height*.48),A);
        P->SetActorLocation(RightHandTarget-FVector(0,0,ANightShiftProduct::Definition(P->Type).Height*.48));
        P->bTaken=true;
        if(GestureTime>=1.15f) {
            Products.Add(P); ++ShoppingIndex; bReaching=false; GestureTime=0;
        }
    }
}
void ANightShiftMode::TickUnloading(float DT) {
    if(!Products.IsValidIndex(PlaceIndex)) {
        bReaching=false; Phase=EShiftPhase::Checkout; PhaseTime=0; EnterCheckout(); return;
    }
    auto* P=Products[PlaceIndex].Get();
    if(!IsValid(P)) { ++PlaceIndex; return; }
    bReaching=true; CustomerYaw=0; GestureTime+=DT;
    const double H=ANightShiftProduct::Definition(P->Type).Height*.48;
    const FVector Start=CarryPosition(PlaceIndex);
    const FVector End(345,-42+PlaceIndex*28,113);
    const FVector Rest=CustomerPos+FVector(15,-22,93);
    const float Transfer=FMath::SmoothStep(.28f,.98f,GestureTime);
    const FVector Lift=FMath::Lerp(Start,End,Transfer)+FVector(0,0,FMath::Sin(Transfer*PI)*14);
    if(GestureTime<.28f) {
        P->SetActorLocationAndRotation(Start,FRotator(0,0,0));
        RightHandTarget=FMath::Lerp(Rest,Start+FVector(0,0,H),FMath::SmoothStep(0.f,.28f,GestureTime));
    } else if(GestureTime<.98f) {
        P->SetActorLocationAndRotation(Lift,FRotator(0,0,0));
        RightHandTarget=Lift+FVector(0,0,H);
    } else {
        P->SetActorLocationAndRotation(End,FRotator(0,0,0));
        RightHandTarget=FMath::Lerp(End+FVector(0,0,H),Rest,FMath::SmoothStep(.98f,1.28f,GestureTime));
        if(GestureTime>=1.28f) {
            if(PlaceIndex==0 && Anomaly==EShiftAnomaly::Product) P->MarkAnomaly(true);
            ++PlaceIndex; GestureTime=0; bReaching=false;
        }
    }
}
void ANightShiftMode::PoseCustomer(float DT,bool bWalking) {
    if(CustomerParts.Num()<11) return;
    if(bWalking) WalkCycle+=DT*9.f;
    HumanIdleTime+=DT;
    if(Human) Human->Pose(CustomerPos,CustomerYaw,WalkCycle,bWalking,bReaching,RightHandTarget,
        Products.Num()>PlaceIndex && (Phase==EShiftPhase::Shopping || Phase==EShiftPhase::Unloading),
        Anomaly==EShiftAnomaly::Head,Anomaly==EShiftAnomaly::Hand,HumanIdleTime);
    const float Swing=bWalking?FMath::Sin(WalkCycle)*18.f:0.f;
    const double Bob=bWalking?FMath::Abs(FMath::Sin(WalkCycle))*2.0:0.0;
    auto Local=[&](FVector V){return CustomerPos+Rotated(CustomerYaw,V)+FVector(0,0,Bob);};
    auto Part=[&](int32 I,FVector P,FRotator R) {
        if(IsValid(CustomerParts[I].Get())) CustomerParts[I]->SetActorLocationAndRotation(P,R);
    };
    auto Segment=[&](int32 I,FVector A,FVector B,double Width) {
        if(!IsValid(CustomerParts[I].Get())) return;
        const FVector Delta=B-A;
        CustomerParts[I]->SetActorLocationAndRotation((A+B)*.5,FQuat::FindBetweenNormals(FVector::UpVector,Delta.GetSafeNormal()));
        CustomerParts[I]->SetActorScale3D(FVector(Width,Width,Delta.Size()/100.0));
    };
    Part(0,Local(FVector(0,0,113)),FRotator(0,CustomerYaw,0));
    Part(1,Local(FVector(0,0,164)),FRotator(0,CustomerYaw,0));
    Part(10,Local(FVector(0,0,145)),FRotator(0,CustomerYaw,0));
    for(int Side:{-1,1}) {
        const int Upper=Side<0?2:3, Hand=Side<0?4:5, Fore=Side<0?8:9, Leg=Side<0?6:7;
        const FVector Shoulder=Local(FVector(0,Side*21,135));
        FVector Wrist=Local(FVector(Side*Swing,Side*23,76));
        const bool Holding=Side>0 && Products.Num()>PlaceIndex && (Phase==EShiftPhase::Shopping || Phase==EShiftPhase::Unloading);
        if(Holding) Wrist=Local(FVector(32,9,105));
        if(Side<0 && bReaching) Wrist=RightHandTarget;
        const FVector Mid=(Shoulder+Wrist)*.5+Rotated(CustomerYaw,FVector(-7,Side*7,0));
        Segment(Upper,Shoulder,Mid,.13);
        Segment(Fore,Mid,Wrist,.105);
        Part(Hand,Wrist,FRotator(0,CustomerYaw,0));
        Segment(Leg,Local(FVector(0,Side*11,80)),Local(FVector(-Side*Swing,Side*11,3)),.18);
    }
    for(int32 I=0;I<Products.Num();++I) {
        if(!IsValid(Products[I].Get())) continue;
        if(Phase==EShiftPhase::Shopping || (Phase==EShiftPhase::Unloading && I>PlaceIndex))
            Products[I]->SetActorLocationAndRotation(CarryPosition(I),FRotator(0,CustomerYaw,0));
    }
}
