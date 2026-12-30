#include "NightShiftMode.h"
#include "NightShiftProduct.h"
#include "NightShiftHuman.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace {
const FVector CheckoutSpot(284,-55,0);
int32 WantedItem(int32 Profile,int32 Index) {
    return Profile==2?22:Profile==3?16:Index==0?14:24;
}
FVector Rotated(float Yaw,FVector V) { return FRotator(0,Yaw,0).RotateVector(V); }
int32 HandFor(int32 Item){return Item==0?1:0;}
FVector CounterSlot(int32 I){return FVector(332,I==0?-35:-75,113);}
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
        const int Wanted=WantedItem(Profile,I);
        int32 Pick=INDEX_NONE;
        for(int32 J=0;J<Stock.Num();++J) {
            const auto& P=Stock[J];
            if(IsValid(P.Get()) && P->bPickable && P->Type==Wanted && !ShoppingList.Contains(J)) {
                const double Height=Wanted==16 || Wanted==24?82.:128.;
                if(Pick==INDEX_NONE || FMath::Abs(P->GripPoint().Z-Height)<FMath::Abs(Stock[Pick]->GripPoint().Z-Height)) Pick=J;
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
    const double Swing=FMath::Sin(WalkCycle)*GaitBlend*Side;
    const double Tuck=(bReaching && HandFor(Index)!=ActiveHand)?Crouch:0.;
    if(Profile==0 && Phase==EShiftPhase::Departing)
        return CustomerPos+Rotated(VisualYaw,FVector(24+Swing*6.,Side*(21.+1.8*Swing),107+Swing*5.));
    return CustomerPos+Rotated(VisualYaw,FVector(30+Swing*2.7-10*Tuck,Side*(24+Swing*.8+6*Tuck),(Profile==3?99:106)+Swing*1.25-17*Tuck));
}
void ANightShiftMode::TickShopping(float DT) {
    if(!ShoppingList.IsValidIndex(ShoppingIndex)) {
        bReaching=false; bGripActive=false;
        WalkAislesTo(CheckoutSpot,DT,Profile==3?68.f:Profile==0?193.f:102.f);
        if(FVector::DistSquared2D(CustomerPos,CheckoutSpot)<4) {
            CustomerYaw=0;
            if(FMath::Abs(FMath::UnwindDegrees(VisualYaw))>3.f) return;
            Phase=EShiftPhase::Unloading; GestureTime=0; PlaceIndex=0;
            Say(Profile==2?ECustomerLine::Receipt:Profile==3?ECustomerLine::Cat:ECustomerLine::Followed);
            Status=TEXT("The customer is placing their groceries on the counter.");
        }
        return;
    }
    ANightShiftProduct* P=Stock[ShoppingList[ShoppingIndex]].Get();
    if(!IsValid(P)) { ++ShoppingIndex; return; }
    const FVector Base=P->ShelfTransform.GetLocation();
    const float Face=FMath::UnwindDegrees(P->ShelfTransform.Rotator().Yaw+180.f);
    const double Side=HandFor(ShoppingIndex)==1?1.:-1.;
    const double ReachDistance=Profile==3?47.5:51.;
    const FVector Stand=Base*FVector(1,1,0)-Rotated(Face,FVector(ReachDistance,Side*19,0));
    if(!bReaching) {
        if(!WalkAislesTo(Stand,DT,Profile==3?68.f:Profile==0?193.f:102.f)) return;
        CustomerYaw=Face;
        bLookAtTarget=true;
        GazeTarget=P->GripPoint();
        if(FMath::Abs(FMath::FindDeltaAngleDegrees(VisualYaw,Face))>3.f) return;
        ActiveHand=HandFor(ShoppingIndex);
        GestureTime=Grasp=Extension=Crouch=ReachCorrection=0;
        bReaching=true;
        bGripActive=false;
        RightHandTarget=CarryPosition(ShoppingIndex);
        if(ShoppingIndex==0 && Line==ECustomerLine::None)
            Say(Profile==2?ECustomerLine::Coffee:Profile==3?ECustomerLine::Milk:ECustomerLine::Snack);
        return;
    }
    const float Tempo=Profile==0?1.25f:Profile==3?.79f:1.f;
    const float Contact=1.48f;
    const float Lift=1.72f;
    const FVector Offset=GripOffset(P,ShoppingIndex,Face);
    const bool Sister=Human && Anomaly==EShiftAnomaly::Sister && P->Type==16;
    const FVector Rest=CarryPosition(ShoppingIndex);

    const float Previous=GestureTime;
    GestureTime+=DT*Tempo;
    if(Previous<Contact && GestureTime>=Contact) GestureTime=Contact;
    const FVector Offered=Sister?Base+NightSister::Offer(GestureTime):Base;
    if(Sister) {
        if(!bGripActive) P->SetActorLocation(Offered);
        if(Previous<2.14f) Human->OfferMilk(Offered,NightSister::Reach(GestureTime),NightSister::Grip(GestureTime));
    }
    const FVector Goal=Offered+Offset;
    const FVector Approach=Base+Offset+Rotated(Face,FVector(-16,Side*2,2));
    const float Reach=FMath::SmoothStep(.25f,1.22f,GestureTime);
    const float Close=FMath::SmoothStep(1.05f,Contact,GestureTime);
    const float Raise=FMath::SmoothStep(Lift,Lift+.27f,GestureTime);
    const float Pull=FMath::SmoothStep(Lift+.14f,Lift+.72f,GestureTime);
    const float Return=FMath::SmoothStep(Lift+.51f,Lift+1.25f,GestureTime);
    Extension=FMath::SmoothStep(.12f,1.26f,GestureTime)*(1-FMath::SmoothStep(Lift+.26f,Lift+1.19f,GestureTime));
    Crouch=Extension*FMath::Clamp(float((118.-Goal.Z)/38.),0.f,1.f);
    Grasp=FMath::SmoothStep(Contact,Contact+.20f,GestureTime);
    RightHandTarget=FMath::Lerp(FMath::Lerp(Rest,Approach,Reach),Goal,Close);
    if(GestureTime>Contact && !bGripActive) {
        if(Human && FVector::Dist(Human->PalmWorld(ActiveHand),Goal)>.75) {
            GestureTime=Contact;
            Grasp=0;
            ReachCorrection=FMath::Min(ReachCorrection+DT*12.f,7.f);
            return;
        }
        if(GestureTime>=Lift) {
            bGripActive=true;
            P->bTaken=true;
        }
    }
    if(bGripActive) {
        const FVector Retreat=Goal+Rotated(Face,FVector(-19*Pull,0,6*Raise));
        RightHandTarget=FMath::Lerp(Retreat,Rest,Return);
        GazeTarget=RightHandTarget-Offset+FVector(0,0,Offset.Z);
    }
    if(GestureTime>=Lift+1.26f) {
        Products.Add(P);
        ++ShoppingIndex;
        bReaching=bGripActive=bLookAtTarget=false;
        GestureTime=Grasp=Extension=Crouch=ReachCorrection=0;
    }
}

void ANightShiftMode::TickUnloading(float DT) { TickTransfer(DT,false); }
void ANightShiftMode::TickCollecting(float DT) { TickTransfer(DT,true); }

void ANightShiftMode::TickTransfer(float DT,bool Collect) {
    if(!Products.IsValidIndex(PlaceIndex)) {
        bReaching=bGripActive=bLookAtTarget=false;
        PhaseTime=0;
        Phase=Collect?EShiftPhase::Departing:EShiftPhase::Checkout;
        if(!Collect) EnterCheckout();
        return;
    }
    auto* Item=Products[PlaceIndex].Get();
    if(!IsValid(Item)) { ++PlaceIndex; return; }
    ActiveHand=HandFor(PlaceIndex);
    bReaching=true;
    CustomerYaw=0;
    GestureTime+=DT*(Profile==3?.87f:1.f);
    const FVector Rest=CarryPosition(PlaceIndex);
    const FVector End=CounterSlot(PlaceIndex)+GripOffset(Item,PlaceIndex,0.f);
    const float Out=FMath::SmoothStep(.04f,.93f,GestureTime);
    const float Back=FMath::SmoothStep(1.18f,2.f,GestureTime);
    Extension=Out*(1-Back);
    Grasp=FMath::SmoothStep(.94f,1.16f,GestureTime);
    if(!Collect) Grasp=1-Grasp;
    bGripActive=Collect?GestureTime>=1.18f:GestureTime<.94f;
    RightHandTarget=TransferArc(Rest,End,Extension);
    if(!bGripActive) {
        // Clear the side of the package before the empty hand crosses its rim.
        const double Side=ActiveHand==1?1.:-1.;
        const double Clearance=FMath::SmoothStep(0.,.26,1.-Extension)*FMath::SmoothStep(0.,.56,double(Extension));
        RightHandTarget+=FVector(-4.,Side*10.,-5.)*Clearance;
    }
    if(!Collect && !bGripActive) Item->SetActorLocationAndRotation(CounterSlot(PlaceIndex),FRotator(0,180,0));
    if(GestureTime>=2.f) {
        ++PlaceIndex;
        GestureTime=Extension=Grasp=0;
        bGripActive=bReaching=false;
    }
}

void ANightShiftMode::UpdateHeldProducts() {
    auto Hold=[&](ANightShiftProduct* Item,int32 Index) {
        if(!IsValid(Item)) return;
        const int32 Side=HandFor(Index);
        const bool Active=bReaching && ActiveHand==Side;
        const FVector Desired=Active?RightHandTarget:CarryPosition(Index);
        const FVector Palm=Human?Human->PalmWorld(Side):Desired;
        const float Anchor=Active?(Phase==EShiftPhase::Shopping?1.f-FMath::SmoothStep(1.72f,2.1f,GestureTime):FMath::SmoothStep(.7f,.99f,Extension)):0.f;
        const FVector Base=FMath::Lerp(Palm,Desired,Anchor)-GripOffset(Item,Index,VisualYaw);
        Item->SetActorLocationAndRotation(Base,FRotator(0,VisualYaw+180,0));
    };
    for(int32 Index=0;Index<Products.Num();++Index) {
        const bool Held=Phase==EShiftPhase::Shopping ||
            (Phase==EShiftPhase::Unloading && (Index>PlaceIndex || (Index==PlaceIndex && bGripActive))) ||
            (Phase==EShiftPhase::Collecting && (Index<PlaceIndex || (Index==PlaceIndex && bGripActive))) ||
            ((Phase==EShiftPhase::Departing || Incident==EIncident::Sister || NightSister::Guided(Incident)) && bTakingGoods);
        if(Held) Hold(Products[Index].Get(),Index);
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
    const bool Fleeing=Profile==0 && Phase==EShiftPhase::Departing;
    if(Distance>0.01) WalkCycle=FMath::Fmod(WalkCycle+static_cast<float>(Distance/(Profile==3?2*FRegularGait::StepLength:Fleeing?223.0:Profile==0?122.0:110.0)*2.0*PI),2.f*PI);
    VisualYaw=FMath::FixedTurn(VisualYaw,CustomerYaw,DT*((Incident==EIncident::Rush || Fleeing)?480.f:Profile==0?260.f:Profile==3?96.f:150.f));
    HumanIdleTime+=DT;
    auto Holding=[&](int32 I) {
        return Products.IsValidIndex(I) && (Phase==EShiftPhase::Shopping ||
            (Phase==EShiftPhase::Unloading && I>=PlaceIndex) ||
            (Phase==EShiftPhase::Collecting && I<PlaceIndex) ||
            ((Phase==EShiftPhase::Departing || Incident==EIncident::Sister || NightSister::Guided(Incident)) && bTakingGoods));
    };
    FVector Targets[2]={CarryPosition(1),CarryPosition(0)};
    bool Used[2]={Holding(1),Holding(0)};
    if(bReaching){Targets[ActiveHand]=RightHandTarget; Used[ActiveHand]=true;}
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
        }
    }
    if(Human) {
        Human->SetGrasp(Extension,Crouch,bReaching?ActiveHand:INDEX_NONE,Grasp);
        Human->SetExpression(ShiftDialogue::FromCase(Line)?0.f:Speech,IsCheckout()?PhaseTime:0,IsCheckout()?Complaints/3.f:0.f);
        FVector Stance=CustomerPos+Rotated(VisualYaw,FVector(ReachCorrection*Extension,0,0));
        if(Incident==EIncident::Ambush) {
            // The displacement occurs in darkness. Keep the screaming face
            // framed from the actual eye bones as the player recoils.
            VisualYaw=0;
            Stance=SisterScene.Stand+FVector(-43,0,9);
            Used[0]=Used[1]=false;
        }
        if(Incident==EIncident::Lunge) {
            const float FlightProgress=NightEncounter::Flight(Elapsed);
            const float Load=FMath::SmoothStep(0.f,.17f,Elapsed)*(1-FMath::SmoothStep(.17f,NightEncounter::Takeoff,Elapsed));
            Human->SetVault(Load,FlightProgress);
            // Launch from the planted feet. Translate the pose without advancing the walk cycle.
            Stance+=FVector(125*FlightProgress,0,42*FlightProgress+118*FlightProgress*(1-FlightProgress));
            const float Reach=FMath::SmoothStep(.13f,.64f,Elapsed);
            for(int Side=0;Side<2;++Side) {
                Used[Side]=true;
                Targets[Side]=Stance+FVector(12+84*Reach,(Side?1:-1)*(29+16*Reach-24*FlightProgress*FlightProgress),
                    99+49*Reach-32*FlightProgress+(Side?4:-4));
            }
        } else Human->SetVault(0,0);
        if(Profile==0) {
            // His voice moves the jaw per syllable. Broader gestures follow
            // phrases, so a consonant never jerks the head or shoulders.
            const float Accent=Line==ECustomerLine::None?0.f:NightPanic::Plea(LineTime,LineDuration);
            float Glance=0;
            if(Phase==EShiftPhase::Arriving) Glance=NightPanic::EntryCheck(CustomerPos.X);
            else if(Phase==EShiftPhase::Shopping && !bReaching && !bLookAtTarget)
                Glance=NightPanic::AisleCheck(PhaseTime)*GaitBlend;
            else if(IsCheckout()) Glance=NightPanic::TillCheck(PhaseTime)*(1.f-.92f*Accent);
            Human->SetAnxiety(Glance,Accent);
            if(IsCheckout()) {
                const float Beat=FMath::Fmod(PhaseTime,7.4f);
                const float Reach=NightPanic::Beat(Beat,.19f,.81f,1.67f,2.4f);
                const float Insist=NightPanic::Beat(Beat,4.05f,4.52f,5.33f,5.94f);
                const int Lead=Line==ECustomerLine::Pay?0:1;
                for(int Side=0;Side<2;++Side) {
                    Used[Side]=true;
                    const float Lift=FMath::Max(Side?Reach:Insist,Accent*(Side==Lead?1.f:.58f));
                    Targets[Side]=Stance+FVector(15+16*Lift+6*Accent,(Side?1.:-1.)*(24.-5*Lift+4*Accent),
                        97+31*Lift+9*Accent+1.6*FMath::Sin(HumanIdleTime*3.5+Side));
                }
            }
        }
        const bool Sprint=Incident==EIncident::Rush || (Fleeing && Speed>115.f);
        Human->PoseHands(Stance,VisualYaw,WalkCycle,GaitBlend>.02f,Used[0],Targets[0],Used[1],Targets[1],bReaching,HumanIdleTime,Profile,GaitBlend,bLookAtTarget,GazeTarget,Sprint,DT,(Profile==2 && Phase==EShiftPhase::Routine && RoutineStep==5),IsCheckout());
    }
    if(Human && Incident==EIncident::Ambush) {
        const double Impact=FMath::SmoothStep(0.f,.26f,Elapsed);
        const double Recoil=FMath::SmoothStep(.18f,.59f,Elapsed);
        const FVector Center=SisterScene.Stand+FVector(-51.+21.*Impact+7.*Recoil,0,155.-5.*Recoil);
        Human->AddActorWorldOffset(Center-Human->HeadWorld());
    }
    if(Human) { UpdateHeldProducts(); UpdatePhone(); FitWatch(Human,PersonalWatch,PersonalWatchFace); return; }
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

void ANightShiftMode::CreateWatch(TObjectPtr<AStaticMeshActor>& Watch,TObjectPtr<AStaticMeshActor>& Face) {
    Watch=Cylinder(CustomerPos,FVector(.048,.048,.018),Profile==2?FLinearColor(.29f,.27f,.22f):FLinearColor(.035f,.037f,.04f),false);
    Face=Cylinder(CustomerPos,FVector(.035,.035,.005),Profile==2?FLinearColor(.10f,.12f,.13f):FLinearColor(.075f,.13f,.12f),false);
}

void ANightShiftMode::FitWatch(ANightShiftHuman* Wearer,AStaticMeshActor* Watch,AStaticMeshActor* Face) {
    if(!Watch) return;
    const FTransform Grip=Wearer->GripFrame(0);
    const FVector Long=Grip.GetUnitAxis(EAxis::X);
    const FVector Dorsal=-Grip.GetUnitAxis(EAxis::Z);
    const FVector P=Wearer->WristWorld(0)-Long*1.6+Dorsal*2.7;
    const FQuat Rotation=FQuat::FindBetweenNormals(FVector::UpVector,Dorsal);
    Watch->SetActorLocationAndRotation(P,Rotation);
    if(Face) Face->SetActorLocationAndRotation(P+Dorsal*1.05,Rotation);
}
