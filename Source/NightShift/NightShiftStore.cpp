#include "NightShiftMode.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextRenderActor.h"
#include "Components/TextRenderComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundWaveProcedural.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "TimerManager.h"

namespace {
const FVector EntranceCenter(-800,-330,0);
const FVector ClockCenter(-780,10,261);
const FLinearColor Cream(.64f,.60f,.51f);
const FLinearColor Dark(.055f,.065f,.067f);
const FLinearColor Steel(.30f,.32f,.31f);
const FLinearColor Red(.58f,.045f,.035f);
const FLinearColor White(.77f,.76f,.69f);
}
ATextRenderActor* ANightShiftMode::Sign(FVector P, FRotator R, const FString& S, float Size, FColor Color) {
    auto* A=GetWorld()->SpawnActor<ATextRenderActor>(P,R);
    if(A) {
        UTextRenderComponent* T=A->GetTextRender();
        T->SetText(FText::FromString(S));
        T->SetHorizontalAlignment(EHTA_Center);
        T->SetVerticalAlignment(EVRTA_TextCenter);
        T->SetWorldSize(Size);
        T->SetTextRenderColor(Color);
    }
    return A;
}
AStaticMeshActor* ANightShiftMode::Cylinder(FVector P,FVector S,FLinearColor C,bool Coll) {
    auto* A=Shape(P,S,C,Coll);
    if(A) {
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
        if(Mesh) {
            auto* Comp=A->GetStaticMeshComponent();
            // The basic engine shapes share a material slot. Retain the color MID.
            UMaterialInterface* M=Comp->GetMaterial(0);
            Comp->SetStaticMesh(Mesh);
            if(M) Comp->SetMaterial(0,M);
        }
    }
    return A;
}
void ANightShiftMode::BuildStore() {
    auto B=[this](FVector P,FVector S,FLinearColor C,bool Coll=true,bool Round=false) {
        auto* A=Shape(P,S,C,Coll,Round);
        if(A && !Coll && S.GetMax()<.7) A->GetStaticMeshComponent()->SetCastShadow(false);
        Fixtures.Add(A); return A;
    };
    auto Cy=[this](FVector P,FVector S,FLinearColor C,bool Coll=false) {
        auto* A=Cylinder(P,S,C,Coll);
        if(A && !Coll && S.GetMax()<.7) A->GetStaticMeshComponent()->SetCastShadow(false);
        Fixtures.Add(A); return A;
    };
    auto Lamp=[this](FVector P,float Intensity,float Radius,FLinearColor Color) {
        auto* L=GetWorld()->SpawnActor<APointLight>(P,FRotator::ZeroRotator);
        if(L) if(auto* C=L->FindComponentByClass<UPointLightComponent>()) {
            C->SetMobility(EComponentMobility::Movable); C->SetIntensity(Intensity);
            C->SetAttenuationRadius(Radius); C->SetLightColor(Color);
        }
        return L;
    };
    // Small independent American convenience store, dimensions in centimeters.
    B(FVector(0,0,-12),FVector(16,10,.24),FLinearColor(.34f,.34f,.30f));
    B(FVector(0,0,315),FVector(16,10,.2),Cream);
    B(FVector(0,500,150),FVector(16,.2,3),Cream);
    B(FVector(0,-500,150),FVector(16,.2,3),Cream);
    B(FVector(800,0,150),FVector(.2,10,3),Cream);
    for(int X=-750;X<=750;X+=100) for(int Y=-450;Y<=450;Y+=100) {
        const float Shade=((X+Y)/100)%2==0?.48f:.43f;
        B(FVector(X,Y,.6),FVector(.985,.985,.012),FLinearColor(Shade,Shade*.97f,Shade*.88f),false);
    }
    // Real storefront opening: door at y=-330, windows in the rest of the front.
    B(FVector(-800,0,278),FVector(.22,10,.45),Cream);
    B(FVector(-800,-475,128),FVector(.22,.5,2.55),Cream);
    B(FVector(-800,-188,128),FVector(.22,1.04,2.55),Cream);
    B(FVector(-800,180,25),FVector(.22,6.3,.5),Cream);
    B(FVector(-800,480,128),FVector(.22,.4,2.55),Cream);
    auto* Glass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineMaterials/DefaultTranslucentMaterial.DefaultTranslucentMaterial"));
    auto Pane=[&](FVector P,FVector S) {
        auto* A=B(P,S,White,true);
        if(A) {
            auto* C=A->GetStaticMeshComponent();
            if(Glass && (Glass->GetBlendMode()==BLEND_Translucent)) C->SetMaterial(0,Glass);
            else C->SetVisibility(false); // unobstructed view, physical glass even without a translucent engine asset
        }
        return A;
    };
    for(int I=0;I<4;++I) {
        const double Y=-60.0+I*150.0;
        Pane(FVector(-800,Y,151),FVector(.025,1.47,2.02));
        B(FVector(-791,Y-75,151),FVector(.09,.075,2.04),Steel);
        B(FVector(-791,Y,52),FVector(.09,1.5,.07),Steel);
        B(FVector(-791,Y,251),FVector(.09,1.5,.07),Steel);
    }
    B(FVector(-791,465,151),FVector(.09,.08,2.04),Steel);
    B(FVector(-790,-330,245),FVector(.22,2.05,.17),Steel);
    for(int Side : {-1,1}) {
        auto& Parts=Side<0?DoorLeft:DoorRight;
        const double Y=-330+Side*47.5;
        Parts.Add(Pane(FVector(-801,Y,117),FVector(.025,.94,2.22)));
        for(int Edge : {-1,1}) Parts.Add(B(FVector(-793,Y+Edge*45,117),FVector(.09,.045,2.24),Steel));
        for(int Z : {8,226}) Parts.Add(B(FVector(-793,Y,Z),FVector(.09,.95,.055),Steel));
        Parts.Add(B(FVector(-790,Y,108),FVector(.08,.95,.045),FLinearColor(.65f,.66f,.59f),false));
    }
    B(FVector(-665,-330,2),FVector(1.7,1.7,.025),Dark,false);
    Sign(FVector(-776,-330,260),FRotator(0,0,0),TEXT("EXIT"),14,FColor(30,130,65));
    Sign(FVector(-815,40,274),FRotator(0,180,0),TEXT("MILE 17  •  FOOD MART"),19,FColor(240,239,210));
    Sign(FVector(-776,350,216),FRotator(0,0,0),TEXT("OPEN 24 HOURS"),13,FColor(200,45,38));
    // Exterior: concrete forecourt, parking lines, road, wooded verge.
    B(FVector(-2850,0,-40),FVector(41,72,.42),FLinearColor(.025f,.045f,.025f));
    for(int Side : {-1,1}) {
        auto* Boundary=B(FVector(-790,Side*2050,150),FVector(.2,31,3),Dark);
        if(Boundary) Boundary->GetStaticMeshComponent()->SetVisibility(false);
    }
    B(FVector(-1550,0,-14),FVector(15,26,.26),FLinearColor(.22f,.22f,.20f));
    B(FVector(-980,0,-4),FVector(3.5,10,.08),FLinearColor(.37f,.36f,.33f));
    B(FVector(-2650,0,-17),FVector(7,70,.30),FLinearColor(.045f,.05f,.052f));
    for(int Y=-3300;Y<=3300;Y+=300) {
        B(FVector(-2658,Y,-1),FVector(.09,1.75,.012),FLinearColor(.75f,.49f,.07f),false);
        B(FVector(-2642,Y,-1),FVector(.09,1.75,.012),FLinearColor(.75f,.49f,.07f),false);
    }
    for(int X : {-2320,-2980}) B(FVector(X,0,-1),FVector(.07,70,.012),White,false);
    for(int Y=-850;Y<=850;Y+=285) {
        B(FVector(-1450,Y,1),FVector(4.3,.08,.012),White,false);
        B(FVector(-1660,Y+125,4),FVector(.17,1.9,.09),Steel,true);
    }
    B(FVector(-4000,0,-27),FVector(20,80,.42),FLinearColor(.025f,.045f,.025f));
    FRandomStream Decor(1709);
    for(int I=0;I<36;++I) {
        const double X=-3250-Decor.FRandRange(0,1250);
        const double Y=-3400+I*195+Decor.FRandRange(-60,60);
        const double H=Decor.FRandRange(300,600);
        Cy(FVector(X,Y,H*.35),FVector(.26,.26,H*.7/100),FLinearColor(.095f,.065f,.043f),true);
        B(FVector(X,Y,H*.75),FVector(2.1,2.3,H*.66/100),FLinearColor(.028f,.055f,.032f),false,true);
        B(FVector(X+45,Y-25,H),FVector(1.8,1.9,H*.43/100),FLinearColor(.022f,.041f,.025f),false,true);
    }
    for(int Y : {-960,970}) {
        Cy(FVector(-1950,Y,280),FVector(.12,.12,5.6),Steel,true);
        B(FVector(-1880,Y,555),FVector(1.5,.12,.1),Steel);
        B(FVector(-1810,Y,548),FVector(.55,.35,.13),White,false);
        Lamp(FVector(-1810,Y,530),17000,1050,FLinearColor(.94f,.79f,.54f));
    }
    Lamp(FVector(-925,-330,270),3000,380,FLinearColor(.94f,.90f,.77f));
    // Hide the edges of the finite exterior behind a low, invisible collision boundary.
    for(const FVector P : {FVector(-4850,0,150),FVector(-2500,-3500,150),FVector(-2500,3500,150)}) {
        auto* A=B(P,P.X<-4800?FVector(.2,70,3):FVector(48,.2,3),Dark);
        if(A) A->GetStaticMeshComponent()->SetVisibility(false);
    }
    // Gondola shelves: cream shelving, price strips, recognizable original brand names.
    struct FPack { const TCHAR* Name; FLinearColor Color; float W,H; bool Round; };
    const FPack Packs[]={
        {TEXT("RIDGE CHIPS"),FLinearColor(.75f,.26f,.04f),23,32,false},
        {TEXT("CORN CRUNCH"),FLinearColor(.76f,.62f,.10f),23,30,false},
        {TEXT("TRAIL MIX"),FLinearColor(.20f,.38f,.16f),17,23,false},
        {TEXT("OAT BITES"),FLinearColor(.46f,.19f,.09f),19,19,false},
        {TEXT("CEREAL"),FLinearColor(.69f,.12f,.09f),23,35,false},
        {TEXT("MAC & CHEESE"),FLinearColor(.12f,.31f,.68f),22,25,false},
        {TEXT("TOMATO SOUP"),FLinearColor(.64f,.08f,.055f),15,17,true},
        {TEXT("NOODLES"),FLinearColor(.77f,.58f,.12f),17,16,true},
        {TEXT("SODA"),FLinearColor(.60f,.07f,.06f),12,20,true},
        {TEXT("WATER"),FLinearColor(.16f,.48f,.65f),12,29,true},
        {TEXT("LEMON FIZZ"),FLinearColor(.20f,.55f,.13f),12,20,true},
        {TEXT("COLD BREW"),FLinearColor(.28f,.16f,.09f),14,24,true},
        {TEXT("DISH SOAP"),FLinearColor(.13f,.48f,.36f),14,30,true},
        {TEXT("TISSUES"),FLinearColor(.59f,.70f,.68f),24,21,false},
        {TEXT("COOKIES"),FLinearColor(.36f,.22f,.11f),22,18,false},
        {TEXT("CRACKERS"),FLinearColor(.68f,.44f,.14f),19,25,false}
    };
    auto Pack=[&](const FPack& P,FVector Base,int Side,bool Label) {
        const FVector Center=Base+FVector(0,0,P.H*.5);
        const FVector Scale(P.W/100.0, P.W/100.0, P.H/100.0);
        if(P.Round) Cy(Center,Scale,P.Color); else B(Center,Scale,P.Color,false);
        // Paper labels and cap/seal band, visible from the aisle.
        const double FaceY=Base.Y+Side*(P.W*.5+.7);
        B(FVector(Base.X,FaceY,Base.Z+P.H*.54),FVector(P.W*.008,.009,P.H*.0038),White,false);
        if(P.Round) Cy(Base+FVector(0,0,P.H+.9),FVector(P.W*.0092,P.W*.0092,.018),Steel);
        if(Label) Sign(FVector(Base.X,FaceY+Side*.7,Base.Z+P.H*.54),FRotator(0,Side*90,0),P.Name,2.6f,FColor(36,38,34));
    };
    for(int Aisle=0;Aisle<2;++Aisle) {
        const int Y=Aisle==0?185:375;
        B(FVector(-145,Y,89),FVector(5.5,.07,1.78),Steel);
        for(int X : {-425,135}) {
            B(FVector(X,Y,90),FVector(.10,.74,1.8),Cream);
            B(FVector(X,Y,177),FVector(.12,.78,.08),Steel,false);
        }
        for(int Level=0;Level<4;++Level) {
            const int Z=18+Level*48;
            B(FVector(-145,Y,Z),FVector(5.6,.76,.045),Cream);
            for(int Side : {-1,1}) {
                B(FVector(-145,Y+Side*38,Z+2),FVector(5.6,.022,.055),Steel,false);
                for(int Group=0;Group<7;++Group) {
                    const int Index=(Aisle*8+Level*2+Group/2+(Side>0?1:0))%16;
                    const FPack& P=Packs[Index];
                    for(int J=0;J<3;++J) {
                        Pack(P,FVector(-400+Group*77+J*24,Y+Side*22,Z+3),Side,J==1);
                    }
                    if(Level==2) Sign(FVector(-377+Group*77,Y+Side*40,Z+1),FRotator(0,Side*90,0),TEXT("$2.49"),3.2f,FColor(230,230,215));
                }
            }
        }
        Sign(FVector(-145,Y-40,191),FRotator(0,-90,0),Aisle==0?TEXT("SNACKS  /  PANTRY"):TEXT("HOUSEHOLD  /  GROCERY"),9,FColor(235,232,218));
    }
    // Open-front refrigerated cases with shelves, rows of cans and bottles.
    for(int I=0;I<6;++I) {
        const int X=-560+I*180;
        B(FVector(X,-485,108),FVector(1.64,.18,2.16),Dark);
        B(FVector(X,-445,12),FVector(1.66,.86,.24),Steel);
        B(FVector(X,-445,211),FVector(1.66,.86,.12),Steel);
        for(int Side : {-1,1}) B(FVector(X+Side*83,-445,111),FVector(.09,.86,2.02),Steel);
        for(int L=0;L<4;++L) {
            const int Z=29+L*44;
            B(FVector(X,-445,Z),FVector(1.55,.76,.035),White);
            for(int J=0;J<9;++J) Pack(Packs[8+(I+L)%4],FVector(X-68+J*17,-423,Z+2),1,J%3==1);
        }
        Sign(FVector(X,-397,209),FRotator(0,90,0),I<3?TEXT("COLD DRINKS"):TEXT("ICE COLD"),9,FColor(220,230,222));
        Lamp(FVector(X,-402,180),360,180,FLinearColor(.82f,.92f,1.f));
    }
    // Checkout: laminate counter, scanner window, card terminal, candy rack and notices.
    B(FVector(375,-100,52),FVector(.95,2.5,1.04),FLinearColor(.46f,.37f,.24f));
    B(FVector(375,-100,108),FVector(1.05,2.6,.10),FLinearColor(.27f,.28f,.26f));
    B(FVector(375,-100,105),FVector(1.07,2.61,.045),Steel,false);
    B(FVector(375,-154,115),FVector(.47,.43,.045),Dark,false);
    B(FVector(375,-154,118),FVector(.37,.33,.014),FLinearColor(.12f,.18f,.17f),false);
    B(FVector(391,-205,127),FVector(.42,.42,.3),Dark);
    B(FVector(391,-205,144),FVector(.34,.32,.045),FLinearColor(.22f,.45f,.34f),false);
    for(int J=0;J<3;++J) for(int K=0;K<3;++K)
        B(FVector(394+J*7,-218+K*8,148),FVector(.045,.045,.02),White,false);
    B(FVector(424,0,116),FVector(.24,.24,.055),Steel,false);
    Cy(FVector(424,0,122),FVector(.17,.17,.08),Red);
    Sign(FVector(427,0,138),FRotator(0,0,0),TEXT("ALARM"),5,FColor(210,55,45));
    for(int J=0;J<6;++J) B(FVector(348,-216+J*8,113),FVector(.12,.055,.035),Packs[J].Color,false);
    Sign(FVector(792,-100,220),FRotator(0,180,0),TEXT("THANK YOU FOR SHOPPING"),15,FColor(64,67,61));
    Sign(FVector(792,95,165),FRotator(0,180,0),TEXT("NO CASH BACK  /  ID REQUIRED"),9,FColor(65,65,58));
    // Analog clock facing the cashier, plus a small physical hour readout.
    B(ClockCenter+FVector(-8,0,-8),FVector(.09,.83,.85),Cream);
    auto* Rim=Cy(ClockCenter,FVector(.62,.62,.08),Dark);
    if(Rim) Rim->SetActorRotation(FRotator(90,0,0));
    auto* Face=Cy(ClockCenter+FVector(5,0,0),FVector(.55,.55,.035),White);
    if(Face) Face->SetActorRotation(FRotator(90,0,0));
    for(int I=0;I<12;++I) {
        const double A=I*PI/6.0;
        const FVector Dir(0,-FMath::Sin(A),FMath::Cos(A));
        auto* Mark=B(ClockCenter+FVector(8,0,0)+Dir*24,FVector(.018,.021,.055),Dark,false);
        if(Mark) Mark->SetActorRotation(FQuat::FindBetweenNormals(FVector::UpVector,Dir));
    }
    ClockHourHand=B(ClockCenter+FVector(10,0,7),FVector(.025,.028,.14),Dark,false);
    B(ClockCenter+FVector(11,0,10),FVector(.025,.016,.20),Dark,false);
    ClockTime=Sign(ClockCenter+FVector(10,0,-40),FRotator(0,0,0),TEXT("00:00"),8,FColor(52,54,49));
    UpdateClock();
    // Diffuse, evenly spaced overhead fixtures; deliberately no horror colors.
    for(int X : {-585,-190,205,600}) for(int Y : {-225,225}) {
        B(FVector(X,Y,299),FVector(2.5,.38,.085),Steel,false);
        B(FVector(X,Y-8,292),FVector(2.35,.10,.045),White,false);
        B(FVector(X,Y+8,292),FVector(2.35,.10,.045),White,false);
        Lamp(FVector(X,Y,258),4600,580,FLinearColor(.94f,.97f,.91f));
    }
    CheckoutLight=Lamp(FVector(320,-100,245),2200,400,FLinearColor(.97f,.96f,.88f));
    SecurityCamera=GetWorld()->SpawnActor<ACameraActor>(FVector(690,-340,282),FRotator(-14,174,0));
    if(SecurityCamera) SecurityCamera->GetCameraComponent()->SetFieldOfView(94);
}
void ANightShiftMode::UpdateClock() {
    if(DisplayedHour==Rules.Hour) return;
    DisplayedHour=Rules.Hour;
    const double A=(Rules.Hour%12)*PI/6.0;
    const FVector Dir(0,-FMath::Sin(A),FMath::Cos(A));
    if(ClockHourHand) {
        ClockHourHand->SetActorLocation(ClockCenter+FVector(10,0,0)+Dir*7);
        ClockHourHand->SetActorRotation(FQuat::FindBetweenNormals(FVector::UpVector,Dir));
    }
    if(ClockTime) ClockTime->GetTextRender()->SetText(FText::FromString(FString::Printf(TEXT("%02d:00"),Rules.Hour)));
}
void ANightShiftMode::UpdateStore(float DT) {
    const bool bCustomer=!CustomerParts.IsEmpty() && FVector::Dist2D(CustomerPos,EntranceCenter)<220.f;
    bool bPlayer=false;
    if(auto* PC=GetWorld()->GetFirstPlayerController()) if(APawn* P=PC->GetPawn())
        bPlayer=FVector::Dist2D(P->GetActorLocation(),EntranceCenter)<185.f;
    const float Previous=DoorOpen;
    DoorOpen=FMath::FInterpConstantTo(DoorOpen,(bCustomer||bPlayer)?1.f:0.f,DT,2.5f);
    const double Delta=(DoorOpen-Previous)*105.0;
    if(!FMath::IsNearlyZero(Delta)) {
        for(const auto& P:DoorLeft) if(IsValid(P.Get())) P->AddActorWorldOffset(FVector(0,-Delta,0));
        for(const auto& P:DoorRight) if(IsValid(P.Get())) P->AddActorWorldOffset(FVector(0,Delta,0));
    }
    UpdateClock();
}
void ANightShiftMode::PlayEntryChime() {
    // Original synthesized two-tone doorbell. No external files or license needed.
    constexpr int Rate=24000;
    constexpr float Seconds=1.05f;
    TArray<int16> PCM;
    PCM.SetNumUninitialized(FMath::RoundToInt(Rate*Seconds));
    for(int I=0;I<PCM.Num();++I) {
        const double T=static_cast<double>(I)/Rate;
        double V=0.0;
        for(int N=0;N<2;++N) {
            const double Local=T-N*.27;
            if(Local<0.0) continue;
            const double F=N==0?740.0:554.0;
            const double Envelope=FMath::Min(Local/.009,1.0)*FMath::Exp(-Local*7.0);
            V+=Envelope*(FMath::Sin(2.0*PI*F*Local)+.22*FMath::Sin(2.0*PI*F*2.01*Local));
        }
        PCM[I]=static_cast<int16>(FMath::Clamp(V*.26,-1.0,1.0)*32767.0);
    }
    EntryChime=NewObject<USoundWaveProcedural>(this);
    EntryChime->SetSampleRate(Rate);
    EntryChime->NumChannels=1;
    EntryChime->Duration=Seconds;
    EntryChime->bLooping=false;
    EntryChime->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*sizeof(int16));
    // Play at a restrained volume; no jump scare.
    if(UAudioComponent* Audio=UGameplayStatics::SpawnSoundAtLocation(this,EntryChime,EntranceCenter+FVector(0,0,240),FRotator::ZeroRotator,.65f)) {
        const TWeakObjectPtr<UAudioComponent> WeakAudio(Audio);
        FTimerHandle StopHandle;
        GetWorldTimerManager().SetTimer(StopHandle,FTimerDelegate::CreateLambda([WeakAudio]() {
            if(UAudioComponent* Active=WeakAudio.Get()) Active->Stop();
        }),Seconds+.12f,false);
    }
}
