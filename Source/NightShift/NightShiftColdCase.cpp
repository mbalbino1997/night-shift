#include "NightShiftMode.h"
#include "NightShiftHuman.h"
#include "NightShiftProduct.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

namespace {
using namespace NightSister;

void Shot(ACameraActor* Camera,FVector Eye,FQuat Facing,float Fov) {
    Camera->SetActorLocationAndRotation(Eye,Facing.GetNormalized());
    Camera->GetCameraComponent()->SetFieldOfView(Fov);
}
FQuat Aim(FVector Eye,FVector Subject) {
    return (Subject-Eye).Rotation().Quaternion();
}
FVector LowerEye(FVector Stand,float T) {
    const float Dip=FMath::SmoothStep(.04f,1.49f,T);
    return Stand+FVector(-2.2*FMath::Sin(PI*Dip),-27*Dip,160-63*Dip-2.1*FMath::Sin(PI*Dip));
}
// Advance to the shelf edge, pivot about the leading edge and tumble.
// The tilted carton is supported by its lowest corner on impact.
void Spill(ANightShiftProduct* Carton,float T,int Side) {
    if(T<0) return;
    const auto& Home=Carton->ShelfTransform;
    const double Advance=FMath::SmoothStep(0.f,.44f,T);
    const double Air=FMath::Clamp(double(T)-.44,0.,.39);
    const double Land=FMath::Max(0.,double(T)-.83);
    const double Tilt=.53*FMath::SmoothStep(.23f,.44f,T)+Air*3.1;
    const double Angle=Land>0 ? PI*.5+.165*FMath::Cos(36*Land)*FMath::Exp(-11*Land) : Tilt;
    const FQuat Rotation=FQuat(FVector::ForwardVector,-Angle)*Home.GetRotation();
    FVector Foot=Home.GetLocation();
    Foot.Y=FMath::Lerp(Foot.Y,-399.,Advance)+Air*63+3*(1-FMath::Exp(-12*Land));
    Foot.X+=Side*(Advance*3.5+Air*19.);
    const double Bottom=1.2+4.5*FMath::Sin(Angle)+FMath::Max(0.,-23*FMath::Cos(Angle));
    Foot.Z=FMath::Max(Bottom,Foot.Z+4.5*FMath::Sin(Angle)-490*Air*Air);
    Foot.Z+=2.6*FMath::Abs(FMath::Sin(Land*31))*FMath::Exp(-11*Land);
    Carton->SetActorLocationAndRotation(Foot,Rotation);
}
}

void ANightShiftMode::ResetSister() {
    if(IsValid(Captive.Get())) Captive->Destroy();
    Captive=nullptr;
    for(auto Item:Spilled) if(IsValid(Item.Get())) Item->Restore();
    Spilled.Reset();
    if(IsValid(GuideStep.Get())) GuideStep->DestroyComponent();
    GuideStep=nullptr;
    SisterScene={};
}

void ANightShiftMode::BeginSister() {
    ClearRoute();
    MoveSpeed=0;
    Phase=EShiftPhase::Incident;
    auto& S=SisterScene;
    S.Stand=FVector(S.Milk.X,-320,0);
    for(auto Item:Stock) {
        if(!Item || Item->bTaken || Item->Type!=16) continue;
        const FVector Delta=Item->ShelfTransform.GetLocation()-S.Milk;
        if(FMath::Abs(Delta.Z)<.5 && FMath::Abs(Delta.X)<20 && Delta.Y>-45)
            Spilled.Add(Item);
    }
    ChangeIncident(EIncident::Sister);
}

void ANightShiftMode::RevealCaptive(float Time,FVector Eye) {
    const FVector Milk=SisterScene.Milk;
    if(!Captive) {
        Captive=GetWorld()->SpawnActor<ANightShiftHuman>();
        if(!Captive || !Captive->Init(3)) {
            if(Captive) Captive->Destroy();
            Captive=nullptr;
            return;
        }
        auto* Bounce=NewObject<UPointLightComponent>(Captive);
        Bounce->SetMobility(EComponentMobility::Movable);
        Bounce->SetCastShadows(false);
        Bounce->SetIntensity(0.f);
        Bounce->SetLightColor(FLinearColor(.71f,.86f,1.f));
        Bounce->SetAttenuationRadius(88);
        Bounce->SetSourceRadius(15);
        Bounce->SetWorldLocation(Milk+FVector(-12,23,30));
        Bounce->RegisterComponent();
    }
    if(auto* Bounce=Captive->FindComponentByClass<UPointLightComponent>())
        Bounce->SetIntensity(85.f*FMath::SmoothStep(.48f,1.36f,Time));
    for(auto Item:Spilled) {
        const double X=Item->ShelfTransform.GetLocation().X-Milk.X;
        const int Side=X<-1?-1:X>1?1:0;
        Spill(Item,Time-(Side<0?.12f:Side>0?.46f:.29f),Side);
    }
    Captive->PoseCaptive(Milk+FVector(0,-17,21),Milk,Eye,Time,ShiftDialogue::FromCase(Line)?Speech:0.f);
}

void ANightShiftMode::TickSister(float DT,APawn* Player) {
    using namespace NightSister;
    auto& S=SisterScene;
    const float T=Elapsed;
    auto Crossed=[&](float Time){ return T>=Time && T-DT<Time; };
    const FVector Target=S.Milk+FVector(0,-17,18);
    const FVector AtDoor=Door+FVector(0,0,144);
    // Her walk continues while the player makes up their mind.
    bLookAtTarget=false;
    if(!S.AtDoor) S.AtDoor=WalkAislesTo(Door,DT,Incident==EIncident::Captive?91.f:79.f);
    if(S.AtDoor) CustomerYaw=180;
    if(Incident==EIncident::Sister) {
        if(Crossed(Knock)) PlayIncidentSound(EIncident::Sister);
        if(Crossed(Help)) Say(ECustomerLine::HelpMe);
        const FVector P=Player->GetActorLocation();
        if(!bHandsBusy && !TakeControl(T,FVector::Dist2D(P,S.Milk),P)) return;
        if(!bHandsBusy) S.ControlAt=T;
        SetActionView(true);
        if(T<Help) {
            // Let the player hear the knocks and turn back from the exit.
            const float Ease=FMath::SmoothStep(0.f,1.35f,T-S.ControlAt);
            const FQuat Return=Aim(ViewOrigin,Target);
            Shot(ActionView,ViewOrigin,FQuat::Slerp(ViewAngle.Quaternion(),Return,Ease*.72f),83);
            return;
        }
        ViewAngle=ActionView->GetActorRotation();
        if(!PlanPath(ViewOrigin,S.Stand,S.Path)) {
            UE_LOG(LogTemp,Error,TEXT("No walkable path to the milk case"));
            ChangeIncident(EIncident::Blackout);
            return;
        }
        for(int I=1;I<S.Path.Num();++I) S.Distance+=FVector::Dist2D(S.Path[I-1],S.Path[I]);
        ChangeIncident(EIncident::Guide);
        return;
    }
    if(Incident==EIncident::Guide) {
        const double Remaining=FMath::Max(0.,S.Distance-S.Travel);
        const double Speed=FMath::Min(174.,FMath::Sqrt(2.*265.*Remaining))*FMath::SmoothStep(.2f,.94f,T);
        S.Travel=FMath::Min(S.Distance,S.Travel+Speed*DT);
        const double Radius=FMath::Min3(32.,S.Travel,S.Distance-S.Travel);
        auto Sample=[&](double Offset){return Along(S.Path,S.Travel+Offset);};
        // A short symmetric filter rounds the corners, preserving both endpoints.
        FVector Eye=(Sample(-Radius)+2*Sample(0)+Sample(Radius))*.25;
        const double Lift=Speed/174.;
        const double PhaseStep=S.Travel/69.;
        if(PhaseStep>S.Step+.58) { ++S.Step; SisterStep(float(Lift)); }
        const FVector Axis=(Sample(40)-Eye).GetSafeNormal2D();
        Eye+=FVector(-Axis.Y,Axis.X,0)*(.95*Lift*FMath::Sin(PI*PhaseStep));
        Eye.Z=FMath::Lerp(ViewOrigin.Z,160.,double(FMath::SmoothStep(0.f,1.f,T)))+.84*Lift*FMath::Sin(2*PI*PhaseStep);
        const double Close=1-FMath::SmoothStep(12.,195.,Remaining);
        const FVector Look=FMath::Lerp(Sample(173)+FVector(0,0,139),Target,Close);
        const FQuat Desired=Aim(Eye,Look);
        const FQuat Track=FQuat::Slerp(ActionView->GetActorQuat(),Desired,1.-FMath::Exp(-6.*DT));
        const FQuat Rotation=FQuat::Slerp(ViewAngle.Quaternion(),Track,FMath::SmoothStep(0.f,.62f,T));
        Shot(ActionView,Eye,Rotation,83);
        if(S.Distance-S.Travel<.01 && T>1.18f && Rotation.AngularDistance(Desired)<.014 && Line==ECustomerLine::None) {
            ChangeIncident(EIncident::Captive);
        }
        return;
    }
    if(Incident==EIncident::Captive) {
        const FVector Eye=LowerEye(S.Stand,T);
        const float Focus=FMath::SmoothStep(.26f,1.86f,T);
        Shot(ActionView,Eye,Aim(Eye,Target),83-23*Focus);
        // The case goes dark as the clerk bends down. Bring the face into
        // the light progressively as the cartons slide towards the lip.
        SetShopLights(1-FMath::SmoothStep(.24f,.68f,T)+.65f*FMath::SmoothStep(.86f,2.2f,T));
        if(T>=.72f) {
            if(Crossed(.72f)) PlayIncidentSound(EIncident::Captive);
            RevealCaptive(T-.72f,Eye);
        }
        if(Crossed(Warning)) Say(ECustomerLine::NotMe);
        if(Crossed(LastWords)) Say(ECustomerLine::DontTurn);
        if(T>6.58f && Line==ECustomerLine::None && S.AtDoor) {
            ChangeIncident(EIncident::TurnBack);
            PlayEntryChime();
        }
        return;
    }
    if(Incident==EIncident::TurnBack) {
        const float StandUp=FMath::SmoothStep(.47f,1.99f,T);
        const float Turn=FMath::SmoothStep(1.02f,2.83f,T);
        const FVector Eye=FMath::Lerp(LowerEye(S.Stand,2),S.Stand+FVector(0,0,160),StandUp);
        const FQuat Facing=FQuat::Slerp(Aim(Eye,Target),Aim(Eye,AtDoor),Turn);
        const float Focus=FMath::SmoothStep(2.13f,4.35f,T);
        Shot(ActionView,Eye,Facing,60+17*StandUp-48*Focus);
        if(T<2.8f) RevealCaptive(5.86f+T,Eye);
        const float Neck=Twist(T);
        if(Human) {
            Human->ReverseHead(Neck);
            Human->SetDread(Neck,.12f*Neck,.82f*Neck,-.14f*Neck);
        }
        SetShopLights((.65f+.35f*FMath::SmoothStep(.5f,2.7f,T))*(1-Fade(T)));
        if(T>=Reveal) {
            ChangeIncident(EIncident::Ambush);
            SetShopLights(1);
            if(Human) Human->ReverseHead(0);
            for(auto Item:Products) if(Item) Item->SetActorHiddenInGame(true);
            bTakingGoods=false;
            GazeTarget=S.Stand+FVector(0,0,160);
            bLookAtTarget=true;
            if(Human) Human->SetDread(1,.73f,.4f,-.21f);
            Shot(ActionView,GazeTarget,FRotator(0,180,0).Quaternion(),69);
            PlayIncidentSound(Incident);
        }
        return;
    }
    if(Incident==EIncident::Ambush) {
        const double Impact=FMath::SmoothStep(.01f,.26f,T);
        const double Recoil=FMath::SmoothStep(.18f,.59f,T);
        const FVector Eye=S.Stand+FVector(10*Recoil,0,160-4*Recoil);
        Shot(ActionView,Eye,FRotator(-3*Recoil,180,4*Recoil).Quaternion(),69+8*Recoil);
        GazeTarget=Eye;
        bLookAtTarget=true;
        if(Human) Human->SetDread(1,.73f+.62f*Impact,.4f,-.21f+.32f*Impact);
        if(T>=.96f) ChangeIncident(EIncident::Blackout);
    }
}
