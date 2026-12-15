#include "NightShiftMode.h"
#include "NightShiftHuman.h"
#include "Components/PrimitiveComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Components/SceneCaptureComponent2D.h"

UTextureRenderTarget2D* ANightShiftMode::Monitor(int32 Index) const {
    return Feeds.IsValidIndex(Index)?Feeds[Index].Get():nullptr;
}

void ANightShiftMode::InstallCameras() {
    struct FMount { FVector Corner,Look; float Field; };
    const FMount Mounts[]={
        {{-749,-380,275},{-370,-130,52},96},
        {NightEncounter::Lens,{-185,236,76},82},
        {{745,442,275},{290,-55,125},34},
        {{737,-381,275},{250,-198,76},86}
    };
    for(const auto& Mount:Mounts) {
        const FRotator Angle=(Mount.Look-Mount.Corner).Rotation();
        const FVector Axis=Angle.Vector();
        const FLinearColor Iron(.055f,.061f,.063f),Ivory(.62f,.60f,.51f);
        Cylinder(Mount.Corner+FVector(0,0,16),FVector(.032,.032,.27),Iron);
        Cylinder(Mount.Corner+FVector(0,0,28),FVector(.153,.153,.032),Ivory);
        if(auto* Housing=Shape(Mount.Corner,FVector(.251,.138,.119),Ivory,false)) Housing->SetActorRotation(Angle);
        if(auto* Hood=Shape(Mount.Corner+Axis*13,FVector(.049,.119,.098),Iron,false)) Hood->SetActorRotation(Angle);
        if(auto* Lens=Cylinder(Mount.Corner+Axis*16,FVector(.077,.077,.034),FLinearColor(.009f,.018f,.027f)))
            Lens->SetActorRotation(FQuat::FindBetweenNormals(FVector::UpVector,Axis));
        Shape(Mount.Corner+Angle.RotateVector({15.7,4.7,3.8}),FVector(.012),FLinearColor(1.f,.02f,.01f),false,true);
        auto* Camera=GetWorld()->SpawnActor<ASceneCapture2D>(Mount.Corner+Axis*19,Angle);
        if(!Camera) continue;
        auto* Source=Camera->GetCaptureComponent2D();
        Source->bCaptureEveryFrame=false;
        Source->bCaptureOnMovement=false;
        Source->bAlwaysPersistRenderingState=true;
        Source->FOVAngle=Mount.Field;
        if(Cameras.Num()==2) CheckoutAngle=Angle;
        Source->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
        Source->ShowFlags.SetMotionBlur(false);
        Source->ShowFlags.SetBloom(false);
        Source->ShowFlags.SetDynamicShadows(false);
        Source->PostProcessSettings.bOverride_ColorSaturation=true;
        Source->PostProcessSettings.ColorSaturation=FVector4(1,1,1,.48);
        auto* Texture=NewObject<UTextureRenderTarget2D>(this);
        Texture->ClearColor=FLinearColor::Black;
        Texture->InitCustomFormat(704,396,PF_B8G8R8A8,false);
        Source->TextureTarget=Texture;
        Cameras.Add(Camera);
        Feeds.Add(Texture);
    }
}

void ANightShiftMode::TickCameras(float DT) {
    VideoDelay-=DT;
    if(VideoDelay>0) return;
    if(Incident==EIncident::Feed && Elapsed>=NightFeed::Solo) {
        Cameras[2]->GetCaptureComponent2D()->CaptureScene();
        return;
    }
    VideoDelay=1.f/12.f;
    for(auto& Camera:Cameras) Camera->GetCaptureComponent2D()->CaptureScene();
}

// Keep the room live. Only the waiting customer and his wristwatch have a
// separate pose in the four captures, independent of the monitor being open.
namespace {
void CaptureVisibility(AActor* Actor,bool CaptureOnly,bool HideInCapture) {
    if(!Actor) return;
    TInlineComponentArray<UPrimitiveComponent*> Parts(Actor);
    for(auto* Part:Parts) {
        Part->SetVisibleInSceneCaptureOnly(CaptureOnly);
        Part->SetHiddenInSceneCapture(HideInCapture);
        if(CaptureOnly) Part->SetCastShadow(false);
    }
}
}

void ANightShiftMode::BeginStillCapture() {
    if(!Human || StillCustomer) return;
    StillSpot=CustomerPos;
    StillCustomer=GetWorld()->SpawnActor<ANightShiftHuman>(CustomerPos,FRotator::ZeroRotator);
    if(!StillCustomer || !StillCustomer->Init(Profile)) {
        EndStillCapture();
        UE_LOG(LogTemp,Error,TEXT("Could not prepare the checkout CCTV pose"));
        return;
    }
    // Sample one relaxed pose looking straight across the counter, never at the player.
    StillCustomer->PoseHands(CustomerPos,0,0,false,false,{},false,{},false,0,Profile,0,
        true,CustomerPos+FVector(250,0,164),false,.25f,false,false);
    CreateWatch(StillWatch,StillWatchFace);
    FitWatch(StillCustomer,StillWatch,StillWatchFace);
    CaptureVisibility(StillCustomer,true,false);
    CaptureVisibility(StillWatch,true,false);
    CaptureVisibility(StillWatchFace,true,false);
    CaptureVisibility(Human,false,true);
    CaptureVisibility(PersonalWatch,false,true);
    CaptureVisibility(PersonalWatchFace,false,true);
    VideoDelay=0;
}

void ANightShiftMode::EndStillCapture() {
    if(!StillCustomer) return;
    CaptureVisibility(Human,false,false);
    CaptureVisibility(PersonalWatch,false,false);
    CaptureVisibility(PersonalWatchFace,false,false);
    StillCustomer->Destroy();
    if(StillWatch) StillWatch->Destroy();
    if(StillWatchFace) StillWatchFace->Destroy();
    StillCustomer=nullptr;
    StillWatch=nullptr;
    StillWatchFace=nullptr;
    VideoDelay=0;
}

void ANightShiftMode::ResetFeed() {
    if(Cameras.IsValidIndex(2)) {
        auto* Camera=Cameras[2]->GetCaptureComponent2D();
        Camera->FOVAngle=34;
        Camera->SetWorldRotation(CheckoutAngle);
    }
    EndStillCapture();
}

void ANightShiftMode::TickFeedAttack(float DT) {
    using namespace NightFeed;
    if(Elapsed-DT<Speak && Elapsed>=Speak) {
        PlayIncidentSound(EIncident::Feed);
    }
    if(Elapsed-DT<Shout && Elapsed>=Shout) {
        PlayIncidentSound(EIncident::Soul);
    }
    if(!StillCustomer || Cameras.Num()!=4) return;
    auto* Camera=Cameras[2]->GetCaptureComponent2D();
    const FVector Lens=Camera->GetComponentLocation();
    const FVector Direction=(Lens-StillSpot).GetSafeNormal2D();
    const FVector Right=FVector::UpVector^Direction;
    auto Ease=[this](float A,float B){return FMath::SmoothStep(A,B,Elapsed);};
    const float Turn=Ease(.46f,1.18f);
    const float Reveal=Ease(2.69f,3.8f);
    const float FlightTime=NightFeed::Flight(Elapsed);
    const float Load=Ease(3.43f,Launch)*(1-Ease(Launch,Launch+.15f));
    const float Throw=Ease(Launch-.13f,Launch+.43f);
    const float Yaw=Direction.Rotation().Yaw*Ease(.79f,3.43f);
    const float Talk=Ease(Speak,Speak+.12f)*(1-Ease(Speak+1.35f,Speak+1.68f));
    Camera->FOVAngle=34-8*Ease(Solo,Launch)+31*FlightTime;
    StillCustomer->SetPossession(Reveal);
    StillCustomer->SetExpression(Talk*(.41f+.37f*FMath::Sin(Elapsed*25)),0,0);
    StillCustomer->SetDread(Turn,Ease(Shout,Shout+.68f),.31f*Reveal,
        Turn*(.17f-.49f*Reveal+.51f*Throw));
    StillCustomer->SetVault(Load,.54f*Throw);
    auto Hand=[&](double Side) {
        return StillSpot+Direction*(8+92*Throw)+Right*(Side*(32-6*Throw))+
            FVector(0,0,85+55*Throw+Side*9*Throw);
    };
    StillCustomer->PoseHands(StillSpot,Yaw,0,false,Throw>0,Hand(-1),Throw>0,Hand(1),false,
        0,0,0,true,Lens,false,DT,false,false);
    if(FlightTime>0) {
        // Clear the counter on the way up. Keep the final head position relative
        // to the actual surveillance lens, even when the pose pitches forward.
        const FVector Head=StillCustomer->HeadWorld();
        const FVector End=Lens+CheckoutAngle.Vector()*51-FVector(0,0,8);
        const double U=FlightTime*(1.55-.55*FlightTime);
        const FVector Arc=FVector::UpVector*(4.*U*(1.-U)*45.);
        const FVector Offset=(End-Head)*U+Arc;
        StillCustomer->AddActorWorldOffset(Offset);
        const auto Aim=(Head+Offset+FVector(0,0,8)-Lens).Rotation();
        Camera->SetWorldRotation(FQuat::Slerp(CheckoutAngle.Quaternion(),Aim.Quaternion(),FMath::Min(1.,U*5.)));
        // A short-range illuminator belongs to the apparition and disappears with it.
        if(!StillCustomer->FindComponentByClass<UPointLightComponent>()) {
            auto* Light=NewObject<UPointLightComponent>(StillCustomer);
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetWorldLocation(Lens+Right*13+FVector(0,0,18));
            Light->SetCastShadows(false);
            Light->SetIntensity(240.f);
            Light->SetLightColor(FLinearColor(.73f,1.f,.82f));
            Light->SetSourceRadius(13.f);
            Light->SetAttenuationRadius(255.f);
            Light->RegisterComponent();
        }
    }
    FitWatch(StillCustomer,StillWatch,StillWatchFace);
}
