#include "NightShiftMode.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

void ANightShiftMode::BuildPlayground() {
    enum EForm { Block, Pipe, Crown };
    enum EFinish { Iron, Rust, Paint, Ochre, Teal, Wood, Bark, Leaf, Moss, Concrete, Gravel, Bulb, Paper, Rubber, Steel, FinishCount };
    const FLinearColor Palette[]={
        {.054f,.065f,.069f},{.31f,.10f,.04f},{.42f,.058f,.028f},{.67f,.36f,.063f},{.049f,.22f,.19f},
        {.22f,.121f,.064f},{.073f,.048f,.029f},{.031f,.072f,.042f},{.115f,.135f,.051f},{.31f,.30f,.26f},
        {.14f,.11f,.08f},{1.f,.82f,.49f},{.63f,.57f,.44f},{.016f,.017f,.015f},{.35f,.38f,.37f}
    };
    static_assert(UE_ARRAY_COUNT(Palette)==FinishCount);
    UStaticMesh* Meshes[]={
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")),
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")),
        LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"))
    };
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    auto* Park=GetWorld()->SpawnActor<AActor>();
    auto* Root=NewObject<USceneComponent>(Park);
    Root->SetMobility(EComponentMobility::Static);
    Park->SetRootComponent(Root);
    Root->RegisterComponent();
    TMap<int32,UInstancedStaticMeshComponent*> Batches;
    auto Part=[&](EForm Form,EFinish Finish,FVector Center,FVector Size,bool Solid=false,FQuat Rotation=FQuat::Identity) {
        const int32 Key=(Form*FinishCount+Finish)*2+(Solid?1:0);
        auto*& Batch=Batches.FindOrAdd(Key);
        if(!Batch) {
            Batch=NewObject<UInstancedStaticMeshComponent>(Park);
            Batch->SetupAttachment(Root);
            Batch->SetMobility(EComponentMobility::Static);
            Batch->SetStaticMesh(Meshes[Form]);
            Batch->SetCollisionEnabled(Solid?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
            if(Solid) Batch->SetCollisionProfileName(TEXT("BlockAll"));
            Batch->SetCastShadow(Finish!=Bulb && Finish!=Paper);
            UMaterialInterface* Material=nullptr;
            if(Finish==Rust || Finish==Gravel || Finish==Bulb) {
                const TCHAR* Name=Finish==Rust?TEXT("rust"):Finish==Gravel?TEXT("gravel"):TEXT("lamp");
                Material=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/GeneratedDecor/M_%s.M_%s"),Name,Name));
            }
            if(!Material && Base) {
                auto* Tint=UMaterialInstanceDynamic::Create(Base,Batch);
                Tint->SetVectorParameterValue(TEXT("Color"),Palette[Finish]);
                Material=Tint;
            }
            if(Material) Batch->SetMaterial(0,Material);
            Batch->RegisterComponent();
        }
        Batch->AddInstance(FTransform(Rotation,Center,Size/100.0));
    };
    auto Beam=[&](FVector Start,FVector End,double Diameter,EFinish Finish,bool Solid=false) {
        const FVector Axis=End-Start;
        Part(Pipe,Finish,(Start+End)*.5,FVector(Diameter,Diameter,Axis.Size()),Solid,
            FQuat::FindBetweenNormals(FVector::UpVector,Axis.GetSafeNormal()));
    };
    auto Light=[&](FVector Position,float Power,float Radius,FLinearColor Color,bool Shadow) {
        auto* Source=GetWorld()->SpawnActor<APointLight>(Position,FRotator::ZeroRotator);
        auto* Lamp=Source->FindComponentByClass<UPointLightComponent>();
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetIntensity(Power);
        Lamp->SetAttenuationRadius(Radius);
        Lamp->SetSourceRadius(22);
        Lamp->SetLightColor(Color);
        Lamp->SetCastShadows(Shadow);
    };
    auto* Haze=GetWorld()->SpawnActor<AExponentialHeightFog>(FVector(0,0,20),FRotator::ZeroRotator)->GetComponent();
    Haze->SetMobility(EComponentMobility::Movable);
    Haze->SetFogDensity(.034f);
    Haze->SetFogHeightFalloff(.18f);
    Haze->SetFogInscatteringColor(FLinearColor(.028f,.044f,.070f));
    Haze->SetStartDistance(850);
    Haze->SetFogMaxOpacity(.92f);
    for(int StreetY:{-2360,-970,530,2080,3150}) {
        const FVector Origin(-3060,StreetY,-6);
        Part(Pipe,Concrete,Origin+FVector(0,0,19),FVector(42,42,38),true);
        Part(Pipe,Iron,Origin+FVector(0,0,285),FVector(13,13,570),true);
        Part(Pipe,Steel,Origin+FVector(0,0,69),FVector(18,18,62));
        Beam(Origin+FVector(0,0,489),Origin+FVector(88,0,560),6,Iron);
        Beam(Origin+FVector(0,0,560),Origin+FVector(164,0,560),10,Iron);
        Part(Crown,Iron,Origin+FVector(161,0,552),FVector(90,45,21));
        Part(Crown,Bulb,Origin+FVector(161,0,544),FVector(72,34,11));
        Light(Origin+FVector(160,0,526),33200,1190,FLinearColor(1.f,.67f,.33f),false);
    }
    const FVector Gate(-3150,-300,-6);
    for(int TileX=0;TileX<5;++TileX) for(int TileY=-3;TileY<=3;++TileY)
        Part(Block,Gravel,Gate+FVector(-189-258*TileX,210*TileY,1),FVector(258,210,3),true);
    for(int Step=0;Step<4;++Step)
        Part(Block,Concrete,Gate+FVector(122-Step*107,0,1),FVector(105,166,5),true);
    for(int Side:{-1,1}) {
        for(int Post=0;Post<=6;++Post) {
            const FVector Foot=Gate+FVector(0,Side*(115+Post*103),0);
            Part(Pipe,Rust,Foot+FVector(0,0,56),FVector(7,7,112),true);
            Part(Crown,Iron,Foot+FVector(0,0,113),FVector(10,10,9));
            if(Post==6)continue;
            for(int Height:{14,91}) Beam(Foot+FVector(0,0,Height),Foot+FVector(0,Side*103,Height),4,Iron,true);
            for(int Rod=1;Rod<=6;++Rod) {
                if(Post==2 && Side==1 && Rod==5)continue;
                const double Offset=Side*Rod*14.7;
                Beam(Foot+FVector(0,Offset,9),Foot+FVector(0,Offset,100),2.3,Rust);
            }
        }
        for(int End=0;End<=10;++End) {
            const FVector Foot=Gate+FVector(-End*135,Side*733,0);
            Part(Pipe,Rust,Foot+FVector(0,0,52),FVector(7,7,104),true);
            if(End<10)for(int Height:{30,92}) Beam(Foot+FVector(0,0,Height),Foot+FVector(-135,0,Height),5,Iron,true);
        }
    }
    Part(Block,Wood,Gate+FVector(0,200,125),FVector(8,147,56),true);
    Sign(Gate+FVector(5,200,134),FRotator::ZeroRotator,TEXT("CEDAR HOLLOW"),13,FColor(215,204,161));
    Sign(Gate+FVector(5,200,114),FRotator::ZeroRotator,TEXT("CLOSED AT DUSK"),9,FColor(204,157,99));
    for(FVector Foot:{FVector(-3325,-870,-5),FVector(-4170,305,-5),FVector(-4410,-920,-5)}) {
        Part(Pipe,Iron,Foot+FVector(0,0,168),FVector(10,10,336),true);
        Part(Pipe,Rust,Foot+FVector(0,0,25),FVector(24,24,55),true);
        Part(Pipe,Iron,Foot+FVector(0,0,330),FVector(38,38,10));
        Part(Crown,Foot.X<-4300?Steel:Bulb,Foot+FVector(0,0,350),FVector(36,36,43));
        Part(Pipe,Iron,Foot+FVector(0,0,372),FVector(48,48,7));
        if(Foot.X>-4300) Light(Foot+FVector(0,0,310),16500,910,FLinearColor(.84f,.89f,1.f),true);
    }
    Light(FVector(-3750,-320,465),19400,1340,FLinearColor(.52f,.68f,.95f),true);
    Light(FVector(-3360,-270,214),4800,935,FLinearColor(.88f,.76f,.58f),false);
    Light(FVector(-2970,-210,259),4200,610,FLinearColor(1.f,.69f,.40f),false);
    Light(FVector(-4240,-695,251),7400,865,FLinearColor(.50f,.68f,.89f),false);
    const FVector Swing(-3730,-658,0);
    for(int Side:{-1,1}) {
        const FVector Apex=Swing+FVector(0,Side*182,253);
        for(int Leg:{-1,1}) {
            const FVector Foot=Swing+FVector(Leg*100,Side*182,0);
            Beam(Foot,Apex,9,Teal,true);
            Beam(Foot,FMath::Lerp(Foot,Apex,.17),10,Rust);
            Part(Pipe,Concrete,Foot,FVector(34,34,15));
        }
        Beam(Apex+FVector(-45,0,-109),Apex+FVector(45,0,-109),5,Rust);
        Part(Pipe,Rust,Apex,FVector(14,14,18));
    }
    Beam(Swing+FVector(0,-195,253),Swing+FVector(0,195,253),11,Rust,true);
    for(int Seat:{-1,1}) {
        const FVector Center=Swing+FVector(0,Seat*78,Seat<0?48:65);
        const FQuat Tilt(FVector::ForwardVector,Seat<0?.035:.56);
        Part(Block,Rubber,Center,FVector(27,58,5),true,Tilt);
        for(int Edge:{-1,1}) {
            const FVector Bottom=Center+Tilt.RotateVector(FVector(0,Edge*25,1));
            const FVector Top=Swing+FVector(0,Seat*78+Edge*28,249);
            Beam(Top,Bottom,1.3,Iron);
            for(int Link=0;Link<33;++Link)
                Part(Crown,Rust,FMath::Lerp(Top,Bottom,Link/33.0),FVector(Link%2?1.7:3.4,Link%2?3.4:1.7,5.1));
            Part(Crown,Ochre,Top,FVector(10,10,14));
        }
    }
    const FVector Slide(-3980,71,0);
    Part(Block,Paint,Slide+FVector(0,0,151),FVector(77,68,9),true);
    const FVector Top=Slide+FVector(36,0,150),End=Slide+FVector(276,0,24);
    const FQuat Slope=FQuat::FindBetweenNormals(FVector::ForwardVector,(End-Top).GetSafeNormal());
    Part(Block,Steel,(Top+End)*.5,FVector((End-Top).Size(),62,5),true,Slope);
    Part(Block,Steel,End+FVector(21,0,-1),FVector(46,62,5),true);
    for(int Edge:{-1,1}) {
        const FVector Rail(0,Edge*31,7);
        Beam(Top+Rail,End+Rail,10,Paint,true);
        Beam(End+Rail,End+Rail+FVector(43,0,0),10,Rust);
        Beam(Slide+FVector(28,Edge*29,-5),Slide+FVector(28,Edge*29,195),6,Rust,true);
        Beam(Slide+FVector(-99,Edge*29,-5),Slide+FVector(-21,Edge*29,195),6,Ochre,true);
        Beam(Slide+FVector(-21,Edge*29,195),Slide+FVector(28,Edge*29,195),6,Ochre);
        Beam(End+FVector(18,Edge*22,-5),End+FVector(18,Edge*22,0),6,Rust,true);
    }
    for(int Rung=1;Rung<=6;++Rung) {
        const FVector Step=Slide+FVector(-96+Rung*9.36,0,Rung*24);
        Beam(Step-FVector(0,29,0),Step+FVector(0,29,0),5,Rust,true);
    }
    const FVector Spinner(-4160,-335,0);
    Part(Pipe,Iron,Spinner+FVector(0,0,12),FVector(51,51,25),true);
    Part(Pipe,Rust,Spinner+FVector(0,0,26),FVector(197,197,9),true);
    Part(Pipe,Teal,Spinner+FVector(0,0,31),FVector(185,185,3));
    Part(Pipe,Ochre,Spinner+FVector(0,0,67),FVector(14,14,84),true);
    for(int Arm=0;Arm<6;++Arm) {
        const double Angle=Arm*PI/3;
        const FVector Radial(FMath::Cos(Angle),FMath::Sin(Angle),0);
        const FVector Outer=Spinner+Radial*84;
        Beam(Outer+FVector(0,0,32),Outer+FVector(0,0,88),5,Arm%2?Rust:Paint,true);
        Beam(Outer+FVector(0,0,88),Spinner+FVector(0,0,101),5,Arm%2?Rust:Paint);
        Beam(Spinner+FVector(0,0,32),Outer+FVector(0,0,32),2,Iron);
    }
    const FVector Bench(-3360,216,0);
    for(int Leg:{-64,64}) {
        Beam(Bench+FVector(-12,Leg,0),Bench+FVector(-12,Leg,45),6,Rust,true);
        Beam(Bench+FVector(20,Leg,0),Bench+FVector(29,Leg,93),6,Rust,true);
        Beam(Bench+FVector(-24,Leg,42),Bench+FVector(24,Leg,42),5,Iron);
    }
    for(int Slat=0;Slat<4;++Slat) {
        Part(Block,Wood,Bench+FVector(-19+Slat*12,0,46),FVector(10,178,4),true);
        if(Slat!=1) Part(Block,Wood,Bench+FVector(20+Slat,0,56+Slat*11),FVector(4,178,9),true);
    }
    FRandomStream ParkRandom(417);
    for(int Tree=0;Tree<44;++Tree) {
        const double TreeX=Tree<10?-4630+ParkRandom.FRandRange(-80,50):ParkRandom.FRandRange(-4480,-3210);
        FVector Foot(TreeX,Tree<10?-1040+Tree*165:(Tree%2?1:-1)*ParkRandom.FRandRange(840,1560)-300,-10);
        if(Tree>=30 && Tree<34) Foot=FVector(-1250-(Tree%2)*850,Tree<32?-1210:1210,-12);
        if(Tree>=34) Foot=FVector(-990-245*((Tree-34)/2),Tree%2?-1520:1500,-19);
        const double Height=ParkRandom.FRandRange(335,575);
        const FVector Fork=Foot+FVector(ParkRandom.FRandRange(-48,48),ParkRandom.FRandRange(-26,26),Height*.45);
        const FVector Split=FMath::Lerp(Foot,Fork,.68)+FVector(ParkRandom.FRandRange(-16,16),ParkRandom.FRandRange(-15,15),0);
        Beam(Foot,Split+FVector(0,0,4),ParkRandom.FRandRange(22,32),Bark,true);
        Beam(Split,Fork,19,Bark,true);
        for(int Limb=0;Limb<7;++Limb) {
            const double Angle=Limb*2.4+Tree;
            const FVector Direction(FMath::Cos(Angle),FMath::Sin(Angle),0);
            const FVector Joint=Fork+Direction*ParkRandom.FRandRange(38,96)+FVector(0,0,38+Limb*24);
            Beam(FMath::Lerp(Split,Fork,.35+Limb*.10),Joint,13-Limb,Bark);
            for(int Twig:{-1,1}) {
                const FVector Tip=Joint+Direction*47+FVector(Twig*24,Twig*34,ParkRandom.FRandRange(37,76));
                Beam(Joint,Tip,4,Bark);
                for(int Shoot=0;Shoot<3;++Shoot) {
                    const FVector EndTwig=Tip+FVector(ParkRandom.FRandRange(-58,58),ParkRandom.FRandRange(-58,58),ParkRandom.FRandRange(11,69));
                    Beam(Tip,EndTwig,1.8,Bark);
                    Beam(EndTwig,EndTwig+Direction*27+FVector(0,0,ParkRandom.FRandRange(11,38)),.85,Bark);
                    if(Tree%3==1 && Twig==1)
                        Part(Crown,Leaf,EndTwig,FVector(91,70,ParkRandom.FRandRange(39,77)));
                }
            }
        }
    }
    for(int Patch=0;Patch<155;++Patch) {
        const FVector Foot(-ParkRandom.FRandRange(3190,4480),-300+(Patch%2?1:-1)*ParkRandom.FRandRange(536,731),0);
        for(int Blade=0;Blade<7;++Blade)
            Part(Block,Blade%3?Moss:Wood,Foot+FVector(ParkRandom.FRandRange(-15,15),ParkRandom.FRandRange(-15,15),8),
                FVector(2,2,ParkRandom.FRandRange(18,37)),false,FRotator(ParkRandom.FRandRange(-38,38),Blade*52,0).Quaternion());
    }
    for(int Scrap=0;Scrap<175;++Scrap) {
        const FVector Point(-ParkRandom.FRandRange(3220,4460),ParkRandom.FRandRange(-1000,400),-2.25);
        Part(Block,Scrap%19==0?Paper:Scrap%3?Wood:Moss,Point,Scrap%19==0?FVector(17,12,.3):FVector(9,4,.4),
            false,FRotator(0,ParkRandom.FRandRange(0,360),0).Quaternion());
    }
}
