#include "NightShiftMode.h"
#include "NightShiftProduct.h"
#include "StoreLayout.h"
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
using StoreLayout::EntranceCenter;
const FVector& ClockCenter=NightClock::Center;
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
            C->SetSourceRadius(22.f); C->SetSoftSourceRadius(35.f);
            if(P.X>-800) { ShopLights.Add(L); Brightness.Add(Intensity); }
        }
        return L;
    };
    // Small independent American convenience store, dimensions in centimeters.
    B(FVector(0,0,-12),FVector(16,10,.24),FLinearColor(.34f,.34f,.30f));
    DecorFinish(B({0,0,315},{16,10,.2},Cream),TEXT("ceiling"));
    for(int Side:{-1,1}) {
        DecorFinish(B({0,Side*500.,150},{16,.2,3},Cream),TEXT("plaster"));
        DecorFinish(B({0,Side*488.,6},{15.8,.045,.12},Steel,false),TEXT("brushed"));
    }
    DecorFinish(B({800,0,150},{.2,10,3},Cream),TEXT("plaster"));
    DecorFinish(B({788,0,6},{.045,9.8,.12},Steel,false),TEXT("brushed"));
    // One continuous top surface keeps the floor height and removes 159 draw calls.
    DecorFinish(B({0,0,.6},{16,10,.012},Cream,false),TEXT("tile"));
    // Real storefront opening: door at y=-330, windows in the rest of the front.
    B(FVector(-800,0,278),FVector(.22,10,.45),Cream);
    B(FVector(-800,-462.5,128),FVector(.22,.75,2.55),Cream);
    B(FVector(-800,-185,128),FVector(.22,1.0,2.55),Cream);
    B(FVector(-800,180,25),FVector(.22,6.3,.5),Cream);
    B(FVector(-800,480,128),FVector(.22,.4,2.55),Cream);
    auto* Glass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/GeneratedDecor/M_glass.M_glass"));
    auto Pane=[&](FVector P,FVector S) {
        auto* A=B(P,S,White,true);
        if(A) {
            auto* C=A->GetStaticMeshComponent();
            C->SetCastShadow(false);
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
    const double Track=StoreLayout::DoorPlane;
    B(FVector(-800,-330,241),FVector(.25,1.9,.30),Dark);
    B(FVector(Track,-330,240),FVector(.19,3.8,.22),Steel);
    B(FVector(Track-10,-330,238),FVector(.018,3.76,.04),Dark,false);
    B(FVector(Track,-330,1),FVector(.21,1.93,.02),Steel,false);
    for(int Slot:{-5,0,5}) B(FVector(Track+Slot,-330,2.1),FVector(.016,1.9,.004),Dark,false);
    for(int Face:{-1,1}) {
        const double SensorX=Face<0?Track-11:-783;
        B(FVector(SensorX,-330,239),FVector(.11,.29,.098),Dark,false);
        B(FVector(SensorX+Face*5,-330,236),FVector(.047,.20,.044),FLinearColor(.011f,.023f,.031f),false,true);
        DecorFinish(B(FVector(SensorX+Face*6,-320,240),FVector(.01,.025,.014),White,false),TEXT("lamp"));
    }
    for(int Side : {-1,1}) {
        auto& Parts=Side<0?DoorLeft:DoorRight;
        const double Y=-330+Side*47.5;
        Parts.Add(Pane(FVector(Track,Y,117),FVector(.018,.89,2.18)));
        for(int Edge : {-1,1}) Parts.Add(B(FVector(Track,Y+Edge*44,116),FVector(.067,.062,2.24),Steel));
        for(int Height : {10,224}) Parts.Add(B(FVector(Track,Y,Height),FVector(.072,.95,.11),Steel));
        Parts.Add(B(FVector(Track,Y-Side*46.5,116),FVector(.08,.018,2.24),Dark,false));
        Parts.Add(B(FVector(Track,Y,108),FVector(.079,.95,.056),Steel,false));
        for(int Face:{-1,1}) {
            Parts.Add(B(FVector(Track+Face*4,Y,108),FVector(.006,.89,.021),White,false));
            Parts.Add(B(FVector(Track+Face*1.1,Y,143),FVector(.004,.88,.036),Red,false));
            Parts.Add(B(FVector(Track+Face*1.5,Y,143),FVector(.005,.235,.235),FLinearColor(.91f,.65f,.11f),false,true));
            for(int Tip:{-1,1}) {
                auto* Arrow=B(FVector(Track+Face*2,Y,143+Tip*2.35),FVector(.009,.10,.019),Dark,false);
                if(Arrow)Arrow->SetActorRotation(FRotator(0,0,Side*Tip*32));
                Parts.Add(Arrow);
            }
        }
        B(FVector(-787,-330+Side*97,115),FVector(.09,.068,2.30),Steel);
        B(FVector(-782,-330+Side*97,45),FVector(.024,.043,.089),Dark,false);
    }
    B(FVector(-702,-330,1.7),FVector(1.7,1.64,.011),Dark,false);
    for(int Rib=-78;Rib<=78;Rib+=6) B(FVector(-702+Rib,-330,2.35),FVector(.018,1.55,.004),FLinearColor(.094f,.11f,.105f),false);
    Sign(FVector(-776,-330,260),FRotator(0,0,0),TEXT("EXIT"),14,FColor(30,130,65));
    B(FVector(-815,40,281),FVector(.11,6.65,.53),Dark,false);
    for(int Band:{-1,1}) B(FVector(-823,40,281+Band*23),FVector(.04,6.64,.045),Red,false);
    Sign(FVector(-824,40,281),FRotator(0,180,0),TEXT("MILE 17  /  FOOD MART"),31,FColor(240,239,210));
    B(FVector(-858,0,323),FVector(1.37,10.36,.16),Steel,false);
    B(FVector(-926,0,319),FVector(.06,10.36,.15),Red,false);
    for(int Panel:{-326,3,342})
        DecorFinish(B(FVector(-884,Panel,312),FVector(.24,1.54,.06),White,false),TEXT("lamp"));
    // The opening-hours board is mounted to the window in BuildStoreDetails.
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
    BuildPlayground();
    FRandomStream Decor(1709);
    for(int I=0;I<36;++I) {
        const double X=-3250-Decor.FRandRange(0,1250);
        const double Y=-3400+I*195+Decor.FRandRange(-60,60);
        if(Y>-1120 && Y<580)continue;
        const double H=Decor.FRandRange(300,600);
        Cy(FVector(X,Y,H*.35),FVector(.26,.26,H*.7/100),FLinearColor(.095f,.065f,.043f),true);
        B(FVector(X,Y,H*.75),FVector(2.1,2.3,H*.66/100),FLinearColor(.028f,.055f,.032f),false,true);
        B(FVector(X+45,Y-25,H),FVector(1.8,1.9,H*.43/100),FLinearColor(.022f,.041f,.025f),false,true);
    }
    for(int Y : {-960,970}) {
        Cy(FVector(-1950,Y,280),FVector(.12,.12,5.6),Steel,true);
        B(FVector(-1880,Y,555),FVector(1.5,.12,.1),Steel);
        B(FVector(-1810,Y,548),FVector(.55,.35,.13),Steel,false);
        DecorFinish(B(FVector(-1810,Y,540),FVector(.49,.29,.03),White,false),TEXT("lamp"));
        Lamp(FVector(-1810,Y,530),17000,1050,FLinearColor(.94f,.79f,.54f));
    }
    Lamp(FVector(-925,-330,270),3000,380,FLinearColor(.94f,.90f,.77f));
    // Hide the edges of the finite exterior behind a low, invisible collision boundary.
    for(const FVector P : {FVector(-4850,0,150),FVector(-2500,-3500,150),FVector(-2500,3500,150)}) {
        auto* A=B(P,P.X<-4800?FVector(.2,70,3):FVector(48,.2,3),Dark);
        if(A) A->GetStaticMeshComponent()->SetVisibility(false);
    }
    // Gondola shelves: cream shelving, price strips, recognizable original brand names.
    // Real product proportions and original wraparound printed textures.
    const int ShelfTypes[2][4][7]={
        {{0,0,1,1,2,3,24},{4,4,5,5,6,11,24},{7,7,8,8,9,9,10},{0,1,2,3,4,5,11}},
        {{6,6,7,7,8,9,10},{4,5,11,11,10,10,6},{0,1,2,3,8,9,24},{7,7,4,5,3,2,24}}
    };
    auto Label=[&](FVector Position,int Side,int Type) {
        auto* Tag=B(Position,FVector(.009,.236,.059),White,false);
        if(Tag) Tag->SetActorRotation(FRotator(0,Side*90,0));
        DecorFinish(Tag,FString(TEXT("tag_"))+ANightShiftProduct::Definition(Type).Id);
    };
    FRandomStream Packing(17017);
    for(int Aisle=0;Aisle<2;++Aisle) {
        const int Y=Aisle==0?StoreLayout::FrontRack:StoreLayout::RearRack;
        B(FVector(-145,Y,8),FVector(5.52,.68,.15),Dark);
        for(int Bay=0;Bay<4;++Bay) {
            const int Center=-355+Bay*140;
            DecorFinish(B(FVector(Center,Y,94),FVector(1.40,.07,1.67),Steel),TEXT("pegboard"));
            if(Bay>0) B(FVector(Center-70,Y,96),FVector(.045,.11,1.65),Cream,false);
        }
        for(int X : {-425,135}) {
            B(FVector(X,Y,90),FVector(.10,.74,1.8),Cream);
            B(FVector(X,Y,177),FVector(.12,.78,.08),Steel,false);
        }
        for(int Level=0;Level<4;++Level) {
            const int Z=18+Level*48;
            B(FVector(-145,Y,Z),FVector(5.6,.76,.045),Cream);
            for(int Side : {-1,1}) {
                DecorFinish(B(FVector(-145,Y+Side*38,Z),FVector(5.6,.025,.073),Steel,false),TEXT("brushed"));
                B(FVector(-145,Y+Side*39,Z+3.45),FVector(5.6,.015,.011),Aisle==0?Red:Dark,false);
                for(int Group=0;Group<7;++Group) {
                    const int Type=ShelfTypes[Aisle][Level][Group];
                    const double Width=ANightShiftProduct::Definition(Type).Width;
                    const int Count=FMath::Clamp(FMath::FloorToInt(74.0/(Width+2)),3,7);
                    const double Center=-376+Group*77;
                    for(int Item=0;Item<Count;++Item) {
                        const double ProductX=Center+(Item-(Count-1)*.5)*74.0/Count;
                        const bool Pick=Aisle==0 && Side==-1 && Item==Count/2 && Level>=1;
                        const double Depth=Pick?30.0:Packing.FRandRange(25.f,31.f);
                        const FVector Base(ProductX,Y+Side*Depth,Z+2.25);
                        const float Yaw=Side*90.f+(Pick?0.f:Packing.FRandRange(-4.f,4.f));
                        AddStock(Type,Base,Yaw,FVector(Base.X,Y+Side*81,0),Pick);
                        if(Packing.FRand()>.38f)
                            AddStock(Type,FVector(ProductX,Y+Side*13,Z+2.25),Side*90.f,FVector::ZeroVector,false);
                    }
                    Label(FVector(Center,Y+Side*39.8,Z),Side,Type);
                }
            }
        }
        for(int Side:{-1,1}) {
            const auto Accent=Aisle==0?Red:FLinearColor(.04f,.22f,.17f);
            B(FVector(-145,Y+Side*39,193),FVector(2.42,.047,.22),Accent,false);
            B(FVector(-145,Y+Side*39,181),FVector(2.42,.042,.024),Cream,false);
            for(int End:{-1,1}) B(FVector(-145+End*108,Y+Side*37,172),FVector(.033,.033,.20),Steel,false);
            Sign(FVector(-145,Y+Side*42,193),FRotator(0,Side*90,0),Aisle==0?TEXT("01    SNACKS  /  PANTRY"):TEXT("02    BREAKFAST  /  GROCERY"),11,FColor(255,244,221));
        }
    }
    // Open-front refrigerated cases with shelves, rows of cans and bottles.
    for(int I=0;I<6;++I) {
        const int X=-560+I*180;
        DecorFinish(B(FVector(X,-485,108),FVector(1.64,.18,2.16),Dark),TEXT("louver"));
        DecorFinish(B(FVector(X,-445,12),FVector(1.66,.86,.24),Steel),TEXT("brushed"));
        B(FVector(X,-445,211),FVector(1.66,.86,.12),Steel);
        for(int Side : {-1,1}) B(FVector(X+Side*83,-445,111),FVector(.09,.86,2.02),Steel);
        for(int L=0;L<4;++L) {
            const int Z=29+L*44;
            const int Type=StoreLayout::ColdTypes[I][L];
            DecorFinish(B(FVector(X,-405,Z),FVector(1.54,.02,.068),Steel,false),TEXT("brushed"));
            Label(FVector(X,-403,Z),1,Type);
            const int Count=StoreLayout::ColdSlots(I,L);
            const double Gap=140.0/Count;
            if(Type==16 && L==1) {
                // A short central tray leaves an open return behind the two milk rows.
                const double Mid=X+Gap*.5;
                const FLinearColor Return(.0003f,.0006f,.0008f);
                B(FVector(Mid,-475,Z+22),FVector(.69,.01,.405),Return,false);
                B(FVector(Mid,-453,Z-5),FVector(.69,.44,.01),Return,false);
                B(FVector(X,-419,Z),FVector(1.55,.24,.035),White);
                for(int Side : {-1,1}) {
                    const double Width=77.5-34.5-Side*Gap*.5;
                    B(FVector(Mid+Side*(34.5+Width*.5),-457,Z),FVector(Width*.01,.52,.035),White);
                }
            } else B(FVector(X,-445,Z),FVector(1.55,.76,.035),White);
            for(int J=0;J<Count;++J) {
                const bool Selected=J==Count/2;
                // Keep the pickup lanes open for the real hand and the sleeve in the dairy case.
                const bool Milk=Type==16 && L==1;
                const double StockX=X-70+Gap*(J+.5);
                const FVector Base(StockX,Selected?-414.:Packing.FRandRange(-427.f,-418.f),Z+1.75);
                AddStock(Type,Base,Selected?90.f:Packing.FRandRange(85.f,95.f),FVector(Base.X,-360,0),Selected);
                if(Milk && Selected)
                    AddStock(Type,{StockX,-425.,Z+1.75},90.f,{},false);
                if((!Milk || FMath::Abs(J-Count/2)>1) && Packing.FRand()>.17f)
                    AddStock(Type,{StockX,-443.,Z+1.75},Packing.FRandRange(83.f,97.f),{},false);
            }
        }
        DecorFinish(B(FVector(X,-411,204),FVector(1.46,.046,.023),White,false),TEXT("lamp"));
        for(int Slit=0;Slit<4;++Slit) B(FVector(X,-401,6+Slit*4),FVector(1.36,.017,.013),Dark,false);
        Sign(FVector(X,-397,209),FRotator(0,90,0),I<2?TEXT("COLD DRINKS"):I<4?TEXT("DAIRY & JUICE"):TEXT("FRESH & CHILLED"),9,FColor(220,230,222));
        if(auto* Strip=Lamp(FVector(X,-399,175),585,229,FLinearColor(.77f,.90f,1.f)))
            if(auto* C=Strip->FindComponentByClass<UPointLightComponent>()) {
                C->SetCastShadows(false);
                C->SetSpecularScale(.43f);
                C->SetSourceRadius(5.f);
                C->SetSourceLength(104.f);
            }
    }
    // Checkout: laminate counter, scanner window, card terminal, candy rack and notices.
    B(FVector(375,-100,52),FVector(.95,2.5,1.04),FLinearColor(.46f,.37f,.24f));
    DecorFinish(B(FVector(375,-100,108),FVector(1.05,2.6,.10),Steel),TEXT("laminate"));
    DecorFinish(B(FVector(375,-100,105),FVector(1.07,2.61,.045),Steel,false),TEXT("brushed"));
    B(FVector(375,-154,115),FVector(.47,.43,.045),Dark,false);
    B(FVector(375,-154,118),FVector(.37,.33,.014),FLinearColor(.12f,.18f,.17f),false);
    BuildStoreDetails();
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
    ClockMinuteHand=B(ClockCenter+FVector(11,0,10),FVector(.025,.016,.20),Dark,false);
    ClockTime=Sign(ClockCenter+FVector(10,0,-40),FRotator(0,0,0),TEXT("00:00"),8,FColor(52,54,49));
    UpdateClock();
    // Diffuse, evenly spaced overhead fixtures; deliberately no horror colors.
    for(int X : {-585,-190,205,600}) for(int Y : {-225,225}) {
        B(FVector(X,Y,299),FVector(2.5,.38,.085),Steel,false);
        for(int Tube:{-8,8}) DecorFinish(B(FVector(X,Y+Tube,292),FVector(2.35,.10,.045),White,false),TEXT("lamp"));
        if(auto* Tube=Lamp(FVector(X,Y,258),4100,600,FLinearColor(.97f,.98f,.95f)))
            if(auto* C=Tube->FindComponentByClass<UPointLightComponent>()) {
                C->SetSourceLength(177.f);
                C->SetSourceRadius(8.f);
                C->SetSoftSourceRadius(11.f);
            }
    }
    for(int Center:{-345,45}) {
        B(FVector(Center,411,298),FVector(2.4,.31,.069),Steel,false);
        DecorFinish(B(FVector(Center,411,293),FVector(2.29,.21,.038),White,false),TEXT("lamp"));
    }
    Lamp(FVector(-2100,0,380),4000,1250,FLinearColor(.63f,.69f,.78f));
    CheckoutLight=Lamp(FVector(420,-55,218),3000,380,FLinearColor(.98f,.97f,.92f));
    // Broad soft frontal fill, especially at face level. No face spotlight
    // attached to the actor: lighting remains consistent for all customers.
    auto Fill=[&](FVector P,float Strength,float Radius){
        if(auto* L=Lamp(P,Strength,Radius,FLinearColor(.94f,.96f,1.f)))
            if(auto* C=L->FindComponentByClass<UPointLightComponent>()) {
                C->SetCastShadows(false); C->SetSourceRadius(45.f); C->SetSpecularScale(.09f);
            }
    };
    Fill(FVector(475,55,205),1050,390);
    Fill(FVector(-420,-20,212),850,450);
    Fill(FVector(-50,-165,215),950,440);
    Fill(FVector(240,-295,211),750,360);
    Fill(FVector(-968,38,235),4150,535);
    Fill(FVector(-958,397,215),2750,460);
    Fill(FVector(-1060,-335,165),2300,445);
    for(int Lane:{22,StoreLayout::MiddleLane,414})
        for(int Center:{-370,-145,80}) {
            Fill(FVector(Center,Lane,136),Lane==414?620.f:450.f,245.f);
            Fill(FVector(Center,Lane,58),Lane==414?320.f:235.f,190.f);
        }
    for(int Fridge=-560;Fridge<420;Fridge+=180)
        Fill(FVector(Fridge,-363,90),260,168);
    InstallCameras();
    BuildTelevision();
}
void ANightShiftMode::UpdateClock() {
    const float Minutes=NightClock::WallMinutes(GetHour(),RewindTime,RewindHour);
    const int32 Reading=FMath::FloorToInt(Minutes);
    if(RewindTime<0 && DisplayedMinute==Reading) return;
    auto Hand=[](AStaticMeshActor* Part,double Depth,double Radius,double Angle) {
        if(!Part) return;
        const FVector Dir(0,-FMath::Sin(Angle),FMath::Cos(Angle));
        Part->SetActorLocationAndRotation(ClockCenter+FVector(Depth,0,0)+Dir*Radius,
            FQuat::FindBetweenNormals(FVector::UpVector,Dir));
    };
    Hand(ClockHourHand,10,7,Minutes*PI/360.);
    Hand(ClockMinuteHand,11,10,Minutes*PI/30.);
    if(ClockTime && DisplayedMinute!=Reading) {
        DisplayedMinute=Reading;
        ClockTime->GetTextRender()->SetText(FText::FromString(FString::Printf(TEXT("%02d:%02d"),Reading/60,Reading%60)));
    }
}
void ANightShiftMode::UpdateStore(float DT) {
    if(RewindTime>=0 && !Rules.Won()) RewindTime+=DT;
    const bool bCustomer=!CustomerParts.IsEmpty() && FVector::Dist2D(CustomerPos,EntranceCenter)<220.f;
    bool bPlayer=false;
    if(auto* PC=GetWorld()->GetFirstPlayerController()) if(APawn* P=PC->GetPawn())
        bPlayer=FVector::Dist2D(P->GetActorLocation(),EntranceCenter)<185.f;
    DoorHold=bDoorLocked?0.f:(bCustomer||bPlayer)?.65f:FMath::Max(0.f,DoorHold-DT);
    const float Previous=DoorOpen;
    DoorOpen=FMath::FInterpConstantTo(DoorOpen,DoorHold>0.f?1.f:0.f,DT,DoorHold>0.f?2.25f:1.35f);
    const double Delta=(StoreLayout::DoorAperture(DoorOpen)-StoreLayout::DoorAperture(Previous))*96.0;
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
