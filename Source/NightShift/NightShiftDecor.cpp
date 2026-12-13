#include "NightShiftMode.h"
#include "NightShiftProduct.h"
#include "StoreLayout.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

namespace {
const FLinearColor Ink(.035f,.04f,.04f), Paper(.89f,.86f,.76f), Steel(.25f,.27f,.27f), Red(.57f,.055f,.04f), Blue(.05f,.19f,.32f), Green(.055f,.29f,.19f);
}
void ANightShiftMode::DecorFinish(AStaticMeshActor* Actor,const FString& Name) {
    if(!Actor)return;
    const FString Path=FString::Printf(TEXT("/Game/GeneratedDecor/M_%s.M_%s"),*Name,*Name);
    if(auto* Material=LoadObject<UMaterialInterface>(nullptr,*Path))
        Actor->GetStaticMeshComponent()->SetMaterial(0,Material);
}
void ANightShiftMode::BuildStoreDetails() {
    auto B=[this](FVector P,FVector S,FLinearColor C,bool Coll=false) {
        auto* A=Shape(P,S,C,Coll); Fixtures.Add(A); return A;
    };
    auto C=[this](FVector P,FVector S,FLinearColor Color) {
        auto* A=Cylinder(P,S,Color,false); Fixtures.Add(A); return A;
    };
    // A real sign is a panel, not lettering suspended in space.
    // Forward face along +X or -X; width follows local Y.
    auto Board=[&](FVector Center,double Width,double Height,float Yaw,FLinearColor Background,
                   const FString& Title,const FString& Line,const FString& Price,FColor Fore) {
        const FRotator Rotation(0,Yaw,0);
        const FVector N=Rotation.Vector();
        const FVector Right=Rotation.RotateVector(FVector(0,1,0));
        auto Panel=[&](FVector P,FVector S,FLinearColor Color) {
            auto* A=B(P,S,Color); if(A) A->SetActorRotation(Rotation); return A;
        };
        Panel(Center,FVector(.025,Width/100.,Height/100.),Background);
        Panel(Center+N*1.6+FVector(0,0,Height*.34),FVector(.008,Width*.0092,Height*.0022),Paper);
        Sign(Center+N*2.15+FVector(0,0,Height*.34),Rotation,Title,FMath::Min(Width/Title.Len()*1.45,Height*.17),FColor(35,38,34));
        if(!Line.IsEmpty()) Sign(Center+N*2.15+FVector(0,0,Height*.045),Rotation,Line,FMath::Min(Width/Line.Len()*1.5,Height*.17),Fore);
        Sign(Center+N*2.15+FVector(0,0,-Height*.23),Rotation,Price,FMath::Min(Width/FMath::Max(Price.Len(),1)*1.45,Height*.30),Fore);
        for(int Side:{-1,1}) Panel(Center+Right*(Side*(Width*.5-1.0))+N*1.7,FVector(.015,.018,Height/100.),Paper);
    };
    // Two-sided opening hours sign fixed to the glass, within its frame.
    B(FVector(-797,350,204),FVector(.045,1.05,.42),Ink);
    for(int Side:{-1,1}) {
        const FRotator R(0,Side>0?0:180,0);
        Sign(FVector(-797+Side*3.1,350,212),R,TEXT("OPEN"),15,FColor(235,63,45));
        Sign(FVector(-797+Side*3.1,350,193),R,TEXT("24 HOURS"),7,FColor(222,224,207));
    }
    // Printed photographic-style product artwork on physical panels.
    auto Poster=[&](FVector P,double W,double H,float Yaw,const TCHAR* Id) {
        const FRotator R(0,Yaw,0);
        auto* Back=B(P,FVector(.018,W/100.,H/100.),Paper);
        if(Back) Back->SetActorRotation(R);
        auto* Surface=B(P+R.Vector()*1.1,FVector(.006,W*.0097,H*.0097),Paper);
        if(Surface) {
            Surface->SetActorRotation(R);
            DecorFinish(Surface,Id);
            Surface->GetStaticMeshComponent()->SetCastShadow(false);
        }
    };
    Poster(FVector(-793,90,132),88,108,0,TEXT("coffee"));
    Poster(FVector(-807,90,132),88,108,180,TEXT("coffee"));
    Poster(FVector(-793,237,121),75,85,0,TEXT("chips"));
    Poster(FVector(-807,237,121),75,85,180,TEXT("chips"));
    Poster(FVector(142,StoreLayout::FrontRack,123),60,84,0,TEXT("ramen"));
    Poster(FVector(142,StoreLayout::RearRack,123),60,84,0,TEXT("pasta"));
    Poster(FVector(-432,StoreLayout::FrontRack,124),54,74,180,TEXT("sale"));
    Poster(FVector(-432,StoreLayout::RearRack,124),54,74,180,TEXT("chips"));
    for(int Side:{-1,1}) {
        B(FVector(0,Side*489,54),FVector(15.8,.019,1.02),FLinearColor(.29f,.38f,.34f));
        B(FVector(0,Side*487,106),FVector(15.8,.035,.065),Steel);
        for(int Post=-750;Post<790;Post+=100)
            B(FVector(Post,Side*487,57),FVector(.015,.022,.90),FLinearColor(.20f,.27f,.24f));
        for(int Band:{0,1,2}) B(FVector(0,Side*489,247+Band*9),FVector(15.8,.018,Band==1?.035:.078),Band==1?Paper:Band==0?Green:Red);
    }
    B(FVector(789,0,254),FVector(.018,9.78,.24),Green);
    B(FVector(788,0,254),FVector(.018,9.78,.035),Paper);
    for(int Cross=-600;Cross<=600;Cross+=200) B(FVector(Cross,0,304.5),FVector(.022,9.8,.015),Steel);
    for(int Seam=-400;Seam<=400;Seam+=100) B(FVector(0,Seam,304.5),FVector(15.8,.02,.015),Steel);
    B(FVector(-140,485,163),FVector(3.12,.044,1.00),Ink);
    B(FVector(-140,482,163),FVector(3.05,.025,.94),FLinearColor(.31f,.18f,.08f));
    for(int Index=0;Index<5;++Index) {
        const TCHAR* Ads[]={TEXT("chips"),TEXT("coffee"),TEXT("sale"),TEXT("milk"),TEXT("pasta")};
        const double Center=-258+Index*59;
        Poster(FVector(Center,479,159+Index%2*6),50,68,-90,Ads[Index]);
        for(int Edge:{-1,1}) B(FVector(Center+Edge*18,477,190+Index%2*6),FVector(.092,.012,.033),Paper);
    }
    Board(FVector(-140,485,222),175,21,-90,Green,TEXT("MILE 17"),TEXT(""),TEXT("THIS WEEK'S OFFERS"),FColor(245,232,189));
    for(int Vent:{-574,344,602}) {
        B(FVector(Vent,488,218),FVector(.73,.03,.32),Steel);
        for(int Slat=0;Slat<6;++Slat) B(FVector(Vent,486,207+Slat*4),FVector(.65,.02,.015),Ink);
    }
    Poster(FVector(-786,-185,149),52,69,0,TEXT("sale"));
    // Back counter: stock cabinets, work surface, notices and supply bins.
    B(FVector(748,64,43),FVector(.78,4.0,.86),FLinearColor(.38f,.34f,.27f),true);
    B(FVector(748,64,88),FVector(.84,4.06,.045),Steel,true);
    for(int I=0;I<5;++I) {
        const double Y=-96+I*80;
        B(FVector(707,Y,43),FVector(.035,.76,.77),FLinearColor(.55f,.49f,.39f));
        B(FVector(703,Y+20,63),FVector(.05,.13,.025),Ink);
    }
    for(int Z:{160,210}) {
        B(FVector(760,95,Z),FVector(.65,3.55,.045),Steel,true);
        for(int I=0;I<9;++I) AddStock(I%3==0?7:I%3==1?11:9,FVector(745,-65+I*40,Z+2.3),180.f,FVector::ZeroVector,false);
    }
    Poster(FVector(788,-348,188),64,75,180,TEXT("milk"));
    Board(FVector(788,-140,225),65,43,180,Ink,TEXT("STORE POLICY"),TEXT("NO CASH BACK"),TEXT("ID REQUIRED"),FColor(241,241,230));
    // Checkout equipment stays clear of the grocery handoff area (x337, y-42..20).
    // Cash drawer, monitor, bezel, stand and display face the cashier (+X).
    B(FVector(390,-211,119.5),FVector(.61,.55,.13),Ink,true);
    B(FVector(423,-211,120),FVector(.025,.49,.055),Steel);
    B(FVector(425,-211,120),FVector(.028,.12,.02),Paper);
    B(FVector(393,-211,131),FVector(.19,.22,.11),Ink);
    B(FVector(393,-211,151.5),FVector(.12,.12,.30),Ink);
    B(FVector(395,-211,167),FVector(.115,.49,.34),Ink);
    B(FVector(402,-211,167),FVector(.022,.445,.29),FLinearColor(.075f,.13f,.14f));
    Sign(FVector(404,-211,177),FRotator(0,0,0),TEXT("MILE 17 POS"),5.2f,FColor(166,217,182));
    Sign(FVector(404,-211,165),FRotator(0,0,0),TEXT("READY"),6.2f,FColor(206,228,207));
    Sign(FVector(404,-211,154),FRotator(0,0,0),TEXT("SCAN ITEM"),4.7f,FColor(166,217,182));
    // Small separate receipt printer with paper emerging from a slot.
    B(FVector(404,-146,125),FVector(.27,.29,.23),Ink);
    B(FVector(404,-146,137),FVector(.24,.24,.025),Steel);
    B(FVector(405,-146,139),FVector(.035,.19,.015),Ink);
    B(FVector(405,-146,144),FVector(.013,.18,.11),Paper);
    // Card terminal angled toward the customer, rubber keys and display.
    auto* Terminal=B(FVector(345,-102,121),FVector(.28,.22,.10),Ink);
    if(Terminal) Terminal->SetActorRotation(FRotator(0,0,0));
    B(FVector(337,-102,127),FVector(.10,.18,.012),FLinearColor(.16f,.31f,.29f));
    for(int I=0;I<3;++I) for(int J=0;J<3;++J)
        B(FVector(344+I*5,-108+J*6,127),FVector(.032,.035,.02),Steel);
    B(FVector(356,-108,127),FVector(.035,.035,.02),Red);
    B(FVector(356,-96,127),FVector(.035,.035,.02),Green);
    // The silent alarm is discreetly recessed underneath the cashier-facing edge.
    B(FVector(420,7,92),FVector(.17,.18,.095),Ink);
    C(FVector(420,7,84),FVector(.085,.085,.045),Red);
    // Physical impulse-buy display and loose change tray.
    B(FVector(388,14,119),FVector(.42,.29,.11),Paper);
    B(FVector(388,27,135),FVector(.43,.025,.32),Blue);
    B(FVector(388,0,125),FVector(.43,.025,.11),Paper);
    Sign(FVector(388,29,143),FRotator(0,90,0),TEXT("SWEET DEAL"),4,FColor(246,231,172));
    for(int J=0;J<3;++J) AddStock(J%2?3:2,FVector(375+J*12,12,125),0.f,FVector::ZeroVector,false);
    B(FVector(418,-73,116),FVector(.18,.23,.05),Ink);
    for(int J=0;J<4;++J) C(FVector(414+J*3,-75+J%2*4,120),FVector(.025,.025,.009),Steel);
    // Bag holder and cashier coffee; sit off the active checkout surface.
    B(FVector(458,19,59),FVector(.34,.32,.04),Steel);
    B(FVector(458,28,83),FVector(.025,.025,.49),Steel);
    for(int I=0;I<4;++I) B(FVector(456+I*2,16,73),FVector(.017,.20,.24),Paper);
    B(FVector(750,-240,42),FVector(.68,1.3,.84),Steel,true);
    AddStock(22,FVector(750,-239,84),180.f,FVector::ZeroVector,false);
    // Floor bin near entrance, with a lid, anchored to floor.
    C(FVector(-669,430,33),FVector(.38,.38,.66),Steel);
    C(FVector(-669,430,67),FVector(.40,.40,.045),Ink);
}
