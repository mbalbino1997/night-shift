#include "NightShiftMode.h"
#include "NightShiftHuman.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace {
constexpr int SidePixels=272;
constexpr double HalfSide=SidePixels*.5;
const FVector FridgeLight(-.44,.58,0);
const FVector TillLight(-.91,.03,0);

// Draw the union of tapered soft shadows, so joints don't darken twice.
struct FSilhouette {
    FColor* Mask;
    float Opacity;
    void Stroke(FVector2D A,FVector2D B,double WidthA,double WidthB,double Blur) {
        const double Margin=FMath::Max(WidthA,WidthB)+Blur;
        const int X0=FMath::Max(0,FMath::FloorToInt(FMath::Min(A.X,B.X)-Margin));
        const int X1=FMath::Min(SidePixels-1,FMath::CeilToInt(FMath::Max(A.X,B.X)+Margin));
        const int Y0=FMath::Max(0,FMath::FloorToInt(FMath::Min(A.Y,B.Y)-Margin));
        const int Y1=FMath::Min(SidePixels-1,FMath::CeilToInt(FMath::Max(A.Y,B.Y)+Margin));
        const FVector2D V=B-A;
        const double Inv=1./FMath::Max(.0001,V.SizeSquared());
        for(int Y=Y0;Y<=Y1;++Y) for(int X=X0;X<=X1;++X) {
            const FVector2D P=FVector2D(X,Y)-A;
            const double T=FMath::Clamp((P|V)*Inv,0.,1.);
            const double D=(P-V*T).Size()-FMath::Lerp(WidthA,WidthB,T);
            uint8& Alpha=Mask[Y*SidePixels+X].A;
            Alpha=FMath::Max(Alpha,static_cast<uint8>(255*Opacity*(1-FMath::SmoothStep(-Blur,Blur,D))));
        }
    }
};
}

void ANightShiftHuman::DrawShadow(UTexture2D* Map,FVector Origin,FVector Direction,float Opacity) const {
    // The projected pose follows the real foot, elbow and head joints of the walking rig.
    auto Point=[&](int32 Joint) {
        const FVector P=GetActorTransform().TransformPosition(Component[Joint].GetLocation())-Origin;
        return FVector2D(HalfSide+P.X+P.Z*Direction.X,HalfSide+P.Y+P.Z*Direction.Y);
    };
    FColor* Data=new FColor[SidePixels*SidePixels];
    FMemory::Memzero(Data,SidePixels*SidePixels*sizeof(FColor));
    FSilhouette Ink{Data,Opacity};
    const FVector2D Hips=Point(Pelvis);
    const FVector2D Shoulders=(Point(Arm[0])+Point(Arm[1]))*.5;
    const FVector2D Skull=Point(Head);
    Ink.Stroke(Hips,Shoulders,15,19,6);
    Ink.Stroke(Skull,Skull+FVector2D(Direction.X,Direction.Y)*9,11.5,10,5.5);
    Ink.Stroke(Shoulders,Skull,9,7,5);
    for(int S=0;S<2;++S) {
        Ink.Stroke(Point(Arm[S]),Point(Elbow[S]),7.5,5.6,4.7);
        Ink.Stroke(Point(Elbow[S]),Point(Hand[S]),6,4,4);
        Ink.Stroke(Point(Hand[S]),Point(Hand[S])+FVector2D(Direction.X,Direction.Y)*-8,4,3.8,3.5);
        Ink.Stroke(Point(Thigh[S]),Point(Knee[S]),9.6,6.6,4.2);
        Ink.Stroke(Point(Knee[S]),Point(Foot[S]),6.7,4.4,3);
        if(Component.IsValidIndex(Toe[S])) Ink.Stroke(Point(Foot[S]),Point(Toe[S]),5,4.4,2);
    }
    static FUpdateTextureRegion2D Region(0,0,0,0,SidePixels,SidePixels);
    Map->UpdateTextureRegions(0,1,&Region,SidePixels*sizeof(FColor),sizeof(FColor),reinterpret_cast<uint8*>(Data),
        [](uint8* Bytes,const FUpdateTextureRegion2D*){delete[] reinterpret_cast<FColor*>(Bytes);});
}

void ANightShiftHuman::BecomeShadow() {
    Body->SetHiddenInSceneCapture(true);
    Body->SetCastShadow(false);
    Body->SetScalarParameterValueOnMaterials(TEXT("ShadowForm"),1.f);
    SetActorHiddenInGame(true);
}

void ANightShiftMode::PrepareShadow() {
    if(!Human) return;
    if(!FloorShade) {
        FloorShade=NewObject<UProceduralMeshComponent>(ClockHourHand);
        FloorShade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        FloorShade->SetCastShadow(false);
        FloorShade->SetHiddenInSceneCapture(true);
        FloorShade->SetVisibility(false);
        FloorShade->RegisterComponent();
        const double D=HalfSide;
        const TArray<FVector> P={{-D,-D,0},{D,-D,0},{D,D,0},{-D,D,0}};
        const TArray<FVector2D> UV={{0,0},{1,0},{1,1},{0,1}};
        FloorShade->CreateMeshSection_LinearColor(0,P,{0,2,1,0,3,2},{},UV,{},{},false);
        ShadeMap=UTexture2D::CreateTransient(SidePixels,SidePixels,PF_B8G8R8A8);
        ShadeMap->SRGB=false;
        ShadeMap->UpdateResource();
        auto* Material=FloorShade->CreateDynamicMaterialInstance(0,LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent")));
        Material->SetTextureParameterValue(TEXT("SlateUI"),ShadeMap);
        Material->SetVectorParameterValue(TEXT("TintColorAndOpacity"),FLinearColor::White);
        for(auto& Camera:Cameras) Camera->GetCaptureComponent2D()->HideComponent(FloorShade);
    }
    ShadowBody=GetWorld()->SpawnActor<ANightShiftHuman>(CustomerPos,FRotator::ZeroRotator);
    if(!ShadowBody || !ShadowBody->Init(0)) {
        if(ShadowBody) ShadowBody->Destroy();
        ShadowBody=nullptr;
        return;
    }
    ShadowBody->BecomeShadow();
    ShadowScale=ShadowBody->GetActorScale3D();
    ShadeFrame=0;
}

void ANightShiftMode::TickShadow(float DT) {
    using namespace NightShadow;
    if(Phase==EShiftPhase::Shopping && Clue(ShoppingIndex,bReaching,GestureTime,bRevealed)) {
        bRevealed=true;
        ShadeTime=0;
    }
    const bool ClueActive=ShadeTime>=0 && ShadeTime<Duration;
    const bool Paid=bTakingGoods && (Phase==EShiftPhase::Collecting || Phase==EShiftPhase::Departing);
    const bool Following=!bTakingGoods && Phase==EShiftPhase::Departing;
    const bool Rising=Incident==EIncident::ShadowRise && Elapsed<2.86f;
    if(!ClueActive && !Paid && !Following && !Rising && Incident!=EIncident::SawIt) {
        FloorShade->SetVisibility(false);
        return;
    }
    const float T=ShadeTime;
    if(ClueActive) ShadeTime+=DT; // Looking at the monitors never pauses or replays the clue.
    if(bCCTV) {
        FloorShade->SetVisibility(false);
        return;
    }
    ShadeFrame-=DT;
    if(ShadeFrame>0 && FloorShade->IsVisible()) return;
    const float Step=FMath::Min(1.f/45.f-ShadeFrame,.1f);
    ShadeFrame=1.f/45.f;
    const FVector Light=ClueActive?FridgeLight:TillLight;
    const float Stride=ClueActive?Stray(T):0;
    const FVector Base=ClueActive || Following?CustomerPos:ShadowAnchor;
    const FVector Foot=Base+FVector(119,6,0)*Stride;
    const FVector Origin=Foot+Light*87+FVector(0,0,1.55);
    float Alpha=.48f;
    ANightShiftHuman* Source=Human;
    if(ClueActive || Paid || Rising) {
        const float Walking=ClueActive?FMath::SmoothStep(0.f,.2f,T)*(1-FMath::SmoothStep(.65f,.91f,T)):0;
        const float Face=ClueActive?FMath::Lerp(-90.f,0.f,FMath::SmoothStep(0.f,.39f,T))+
            25*FMath::SmoothStep(.62f,.97f,T)-115*FMath::SmoothStep(1.05f,Duration,T):0;
        const float Cycle=ClueActive?2*PI*FMath::SmoothStep(.09f,.84f,T):0;
        ShadowBody->PoseHands(Foot,Face,Cycle,Walking>0,false,{},false,{},false,HumanIdleTime,0,Walking,
            true,ClueActive?FVector(525,-100,160):GazeTarget,false,Step,false,!ClueActive);
        Source=ShadowBody;
        if(ClueActive) Alpha=.415f*FMath::SmoothStep(0.f,.22f,T)*(1-FMath::SmoothStep(1.26f,Duration,T));
        else if(Rising) Alpha=.69f*(1-FMath::SmoothStep(2.16f,2.86f,Elapsed));
        else Alpha=.61f*(Phase==EShiftPhase::Collecting?FMath::SmoothStep(0.f,.44f,PhaseTime):1.f);
    } else if(Following) Alpha*=FMath::SmoothStep(-733.f,-562.f,float(Foot.X));
    else Alpha*=FMath::SmoothStep(0.f,.35f,Elapsed);
    FloorShade->SetWorldLocation(Origin);
    Source->DrawShadow(ShadeMap,Origin,Light,Alpha);
    FloorShade->SetVisibility(Alpha>.005f);
}

void ANightShiftMode::RaiseShadow(float DT) {
    using namespace NightShadow;
    auto Ease=[this](float A,float B){return FMath::SmoothStep(A,B,Elapsed);};
    const float Look=Ease(.26f,1.59f);
    const float Rise=Ease(2.09f,3.54f);
    const float Pounce=Ease(Shout+.54f,Hit);
    const FVector At=ShadowAnchor;
    const FVector Eye=FMath::Lerp(ViewOrigin,At+FVector(99,-22,184),Look)+FVector(5*Pounce,20*Rise,-10*Rise);
    const FVector Target=At+FVector(-85+85*Rise,0,6+180*Rise-12*Pounce);
    FRotator Aim=(Target-Eye).Rotation();
    Aim.Roll=FMath::Sin(Elapsed*20)*Pounce*4;
    ActionView->SetActorLocationAndRotation(Eye,FQuat::Slerp(ViewAngle.Quaternion(),Aim.Quaternion(),Look));
    ActionView->GetCameraComponent()->SetFieldOfView(83-17*Look+11*Pounce);
    SetShopLights(1-.48f*Ease(.5f,3.5f));
    if(!ShadowBody || Elapsed<2.09f) return;
    const FVector Foot=At+FVector(58*Pounce,0,1.35);
    const float Reach=Ease(2.55f,3.64f);
    ShadowBody->SetActorHiddenInGame(false);
    ShadowBody->SetDread(Rise,0,0,.39f*Rise-.62f*Pounce);
    ShadowBody->PoseHands(Foot,0,0,false,true,Foot+FVector(69*Reach,-39+17*Pounce,85+65*Reach),
        true,Foot+FVector(72*Reach,32-15*Pounce,87+77*Reach),false,HumanIdleTime,0,0,true,Eye,false,DT,false,false);
    // Unfold the same rig around its heels, stretching the figure above human height.
    const FQuat Tilt(FVector::RightVector,-(1-Rise)*PI*.5);
    FTransform BodyPose=ShadowBody->GetActorTransform();
    BodyPose.SetRotation(Tilt*BodyPose.GetRotation());
    BodyPose.SetLocation(Foot+Tilt.RotateVector(BodyPose.GetLocation()-Foot));
    BodyPose.SetScale3D(ShadowScale*FVector(1.+.22*Rise,1.,.92+.25*Rise-.11*Pounce));
    ShadowBody->SetActorTransform(BodyPose);
}
