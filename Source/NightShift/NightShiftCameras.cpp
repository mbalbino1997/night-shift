#include "NightShiftMode.h"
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
        {{745,442,275},{304,-21,68},76},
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
    VideoDelay=1.f/12.f;
    for(auto& Camera:Cameras) Camera->GetCaptureComponent2D()->CaptureScene();
}
