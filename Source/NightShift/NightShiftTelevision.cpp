#include "NightShiftMode.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace {
constexpr int32 ScreenWidth=288, ScreenHeight=216;

struct FCartoon {
    FColor* Pixels;
    void Oval(int32 Across,int32 Down,int32 Radius,int32 Height,FColor Paint) {
        for(int32 Row=FMath::Max(0,Down-Height); Row<=FMath::Min(ScreenHeight-1,Down+Height); ++Row) {
            const double Relative=(Row-Down)/double(Height);
            const int32 Half=FMath::RoundToInt(Radius*FMath::Sqrt(FMath::Max(0.,1.-Relative*Relative)));
            for(int32 Col=FMath::Max(0,Across-Half);Col<=FMath::Min(ScreenWidth-1,Across+Half);++Col)
                Pixels[Row*ScreenWidth+Col]=Paint;
        }
    }
    void Draw(float Time) {
        const FColor Ink(60,40,59),Cream(255,244,206),Pink(246,139,142),Red(217,51,54),Gold(252,193,54);
        const bool Night=FMath::Fmod(Time,32.f)>16.f;
        const FColor Sky=Night?FColor(38,60,117):FColor(102,188,220);
        for(int32 Index=0;Index<ScreenWidth*ScreenHeight;++Index) Pixels[Index]=Sky;
        if(Night) {
            for(int32 Star=0;Star<25;++Star) {
                const int32 Col=Star*107%ScreenWidth, Row=(Star*37+7)%112;
                Oval(Col,Row,1,2+FMath::Sin(Star+Time*4),Cream);
                Oval(Col,Row,2,1,Cream);
            }
            Oval(222,47,28,28,Cream);
            Oval(232,39,24,24,Sky);
        } else {
            for(int32 Ray=0;Ray<12;++Ray) {
                const float Angle=Time*.4f+Ray*PI/6.f;
                Oval(223+34*FMath::Cos(Angle),48+34*FMath::Sin(Angle),4,4,Gold);
            }
            Oval(223,48,25,25,Gold);
            Oval(215,46,2,4,Ink); Oval(231,46,2,4,Ink);
            Oval(223,55,6,4,Ink); Oval(223,53,6,3,Gold);
        }
        for(int32 Bank=0;Bank<3;++Bank) {
            const int32 Center=FMath::Fmod(400.f+Bank*131.f-Time*9.f,393.f)-56;
            const int32 Level=34+Bank*28;
            const FColor Cloud=Night?FColor(71,90,145):Cream;
            Oval(Center,Level,37,8,Cloud); Oval(Center+9,Level-6,17,13,Cloud); Oval(Center-12,Level-5,11,10,Cloud);
        }
        for(int32 Hill=0;Hill<5;++Hill) {
            const int32 HillX=Hill*115-50-FMath::Fmod(Time*19.f,115.f);
            Oval(HillX,178,88,72,Night?FColor(35,100,104):FColor(69,155,119));
            Oval(HillX+55,190,84,55,Night?FColor(63,132,119):FColor(159,199,97));
        }
        for(int32 Row=170;Row<ScreenHeight;++Row)
            for(int32 Col=0;Col<ScreenWidth;++Col)
                Pixels[Row*ScreenWidth+Col]=Night?FColor(111,116,132):FColor(240,191,110);
        const double Hop=FMath::Fmod(Time*1.35f,1.f);
        const double Flight=FMath::Max(0.,1.-FMath::Square((Hop-.46)/.46));
        const int32 Bunny=110+27*FMath::Sin(Time*1.2f);
        const int32 Floor=180-38*Flight;
        const int32 Head=Floor-51+4*(1-Flight);
        Oval(Bunny,183,25-7*Flight,5,Night?FColor(72,73,109):FColor(189,128,92));
        auto Fur=[&](int32 Across,int32 Down,int32 Wide,int32 High) {
            Oval(Across,Down,Wide+2,High+2,Ink);
            Oval(Across,Down,Wide,High,Cream);
        };
        Fur(Bunny-24,Floor-18,9,9);
        Fur(Bunny-7,Floor-21,19,21);
        Fur(Bunny-10-12*Flight,Floor-3,13,6);
        Fur(Bunny+8+12*Flight,Floor-4-5*Flight,13,6);
        Oval(Bunny-23,Floor-37+4*FMath::Sin(Time*10),26,5,Red);
        Oval(Bunny-3,Floor-35,21,6,Red);
        Fur(Bunny+12,Floor-26,10,6);
        for(int Side:{-1,1}) {
            const int32 Ear=Bunny+Side*10-5*Flight;
            Fur(Ear,Head-28,8,23);
            Oval(Ear,Head-31,4,15,Pink);
        }
        Fur(Bunny,Head,25,20);
        Fur(Bunny+16,Head+8,15,10);
        Oval(Bunny+27,Head+3,5,3,Ink);
        const bool Blink=FMath::Fmod(Time,3.8f)<.17f;
        Oval(Bunny+10,Head-4,Blink?5:4,Blink?1:7,Ink);
        if(!Blink) Oval(Bunny+11,Head-7,1,2,Cream);
        Oval(Bunny-3,Head+6,6,3,Pink);
        Oval(Bunny+17,Head+11,4,3,Ink); Oval(Bunny+17,Head+9,4,3,Cream);
        const int32 Bee=202+30*FMath::Sin(Time*1.64f),Fly=98+28*FMath::Cos(Time*2.35f);
        Oval(Bee,Fly-9,6,8+4*FMath::Sin(Time*19),Cream);
        Oval(Bee,Fly,13,9,Ink); Oval(Bee-4,Fly,7,7,Gold); Oval(Bee+6,Fly,3,6,Gold);
        Oval(Bee-7,Fly-1,2,2,Ink);
        for(int32 Flower=0;Flower<7;++Flower) {
            const int32 Stem=Flower*57-FMath::Fmod(Time*79.f,57.f);
            Oval(Stem,211,4,14,FColor(36,113,80));
            Oval(Stem,198,9,4,Pink); Oval(Stem,198,4,9,Pink); Oval(Stem,198,4,4,Gold);
        }
        for(int32 Row=0;Row<ScreenHeight;++Row) for(int32 Col=0;Col<ScreenWidth;++Col) {
            auto& Pixel=Pixels[Row*ScreenWidth+Col];
            const float Radius=FMath::Square((Col-144)/144.f)+FMath::Square((Row-108)/108.f);
            const float Gain=(Row%2?.87f:1.f)*(1.f-.16f*Radius);
            Pixel.R*=Gain; Pixel.G*=Gain; Pixel.B*=Gain;
        }
    }
};
}

void ANightShiftMode::BuildTelevision() {
    const FVector Origin(748,-233,110);
    const FLinearColor Wood(.23f,.096f,.041f),Coal(.025f,.022f,.023f),Brass(.52f,.37f,.18f);
    auto Case=[&](FVector Spot,FVector Size,FLinearColor Color) {
        return Shape(Origin+Spot,Size*.01,Color,false);
    };
    auto* Cabinet=Case({3,0,0},{47,69,46},Wood);
    Case({-20,0,0},{3,66,43},Coal);
    Case({-21.7,26,0},{1,12,41},Brass);
    Case({-22,-6,0},{2,50,39},FLinearColor(.07f,.066f,.055f));
    for(int Side:{-1,1}) {
        Case({0,Side*23.,-24.5},{34,6,3},Coal);
        auto* Rod=Case({5,Side*15.,37},{.55,.55,36},Brass);
        Rod->SetActorRotation(FRotator(0,0,Side*36));
        Shape(Origin+FVector(5,Side*25.6,51.6),FVector(.017),Coal,false,true);
    }
    for(int Level:{4,14}) {
        auto* Dial=Cylinder(Origin+FVector(-23,26,Level),FVector(.08,.08,.033),Coal);
        Dial->SetActorRotation(FRotator(90,0,0));
        Case({-24.8,26,double(Level)},{.6,1,6},Brass)->SetActorRotation(FRotator(0,0,Level==4?-26:52));
    }
    for(int Slot=0;Slot<10;++Slot) Case({-22.6,26,-4.-Slot*1.4},{1,9,.62},Coal);
    Sign(Origin+FVector(-23,26,-19),FRotator(0,180,0),TEXT("VISTA"),2,FColor(41,32,28));
    auto* Panel=NewObject<UProceduralMeshComponent>(Cabinet);
    Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Panel->SetCastShadow(false);
    Panel->RegisterComponent();
    Panel->SetWorldLocation(Origin+FVector(-23.1,-6,0));
    TArray<FVector> Vertices,Normals;
    TArray<FVector2D> UV;
    TArray<int32> Faces;
    for(int Row=0;Row<=16;++Row) for(int Col=0;Col<=20;++Col) {
        const double Horizontal=Col/10.-1, Vertical=Row/8.-1;
        const double Curve=(1-Horizontal*Horizontal)*(1-Vertical*Vertical);
        Vertices.Add({-1.6*Curve,23.5*Horizontal*(1-.055*FMath::Pow(Vertical,8.)),-17.5*Vertical*(1-.075*FMath::Pow(Horizontal,8.))});
        UV.Add({Col/20.,Row/16.});
        Normals.Add({-1,0,0});
        const int32 End=Vertices.Num()-1;
        if(Col && Row) Faces.Append({End-22,End-1,End,End-22,End,End-21});
    }
    Panel->CreateMeshSection_LinearColor(0,Vertices,Faces,Normals,UV,{},{},false);
    Screen=UTexture2D::CreateTransient(ScreenWidth,ScreenHeight,PF_B8G8R8A8);
    Screen->SRGB=true;
    Screen->UpdateResource();
    auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Opaque.Widget3DPassThrough_Opaque"));
    if(auto* Display=Panel->CreateDynamicMaterialInstance(0,Material)) {
        Display->SetTextureParameterValue(TEXT("SlateUI"),Screen);
        Display->SetVectorParameterValue(TEXT("TintColorAndOpacity"),FLinearColor::White);
    }
    ShowTime=Random.FRandRange(0,32);
    TickTelevision(0);
}

void ANightShiftMode::TickTelevision(float DT) {
    if(!Screen) return;
    ShowTime=FMath::Fmod(ShowTime+DT,32.f);
    const bool StaticNoise=NightEncounter::HasSnow(Incident);
    const int32 Frame=FMath::FloorToInt(ShowTime*(StaticNoise?30:15));
    if(TVFrame==Frame) return;
    TVFrame=Frame;
    FCartoon Film{new FColor[ScreenWidth*ScreenHeight]};
    if(StaticNoise) {
        FRandomStream Snow(Frame+851);
        for(int Row=0;Row<ScreenHeight;++Row) {
            const int Band=FMath::Abs((Row+Frame*5)%ScreenHeight-126);
            const float Gain=(Row%2?.78f:1.f)*(Band<6?.32f:Band<22?1.12f:Snow.FRandRange(.76f,1.f));
            for(int Col=0;Col<ScreenWidth;++Col) {
                const int Gray=Snow.RandRange(9,216)*Gain;
                Film.Pixels[Row*ScreenWidth+Col]=FColor(Gray*.87,Gray,Gray+12);
            }
        }
    } else Film.Draw(ShowTime);
    static FUpdateTextureRegion2D Region(0,0,0,0,ScreenWidth,ScreenHeight);
    Screen->UpdateTextureRegions(0,1,&Region,ScreenWidth*sizeof(FColor),sizeof(FColor),
        reinterpret_cast<uint8*>(Film.Pixels),[](uint8* Data,const FUpdateTextureRegion2D*) {
            delete[] reinterpret_cast<FColor*>(Data);
        });
}
