#include "NightShiftMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace {
using namespace NightEncounter;
const FLinearColor Bakelite(.038f,.032f,.029f),Trim(.31f,.29f,.22f),Gold(.61f,.39f,.13f);
struct FRing { FVector Center; double Width; double Depth; };
struct FSurface {
    TArray<FVector> P,N;
    TArray<int32> I;
    void Sweep(const TArray<FRing>& Rings,FVector Side,int Sides=12) {
        for(int J=0;J<Rings.Num();++J) {
            const FRing& Ring=Rings[J];
            const FVector Along=(Rings[FMath::Min(J+1,Rings.Num()-1)].Center-Rings[FMath::Max(J-1,0)].Center).GetSafeNormal();
            Side=(Side-Along*(Along|Side)).GetSafeNormal();
            if(Side.IsNearlyZero()) Side=(Along^FVector::UpVector).GetSafeNormal();
            const FVector Across=Along^Side;
            const int Base=P.Num();
            for(int K=0;K<Sides;++K) {
                const double A=2.*PI*K/Sides;
                const FVector U=Side*FMath::Cos(A), V=Across*FMath::Sin(A);
                P.Add(Ring.Center+U*Ring.Width+V*Ring.Depth);
                N.Add((U/Ring.Width+V/Ring.Depth).GetSafeNormal());
                if(J>0) {
                    const int H=Base+K, Next=Base+(K+1)%Sides;
                    I.Append({H-Sides,H,Next,H-Sides,Next,Next-Sides});
                }
            }
        }
    }
    void Show(UProceduralMeshComponent* Mesh,int Slot,FLinearColor Color) {
        if(I.IsEmpty()) { Mesh->ClearMeshSection(Slot);return; }
        if(auto* Section=Mesh->GetProcMeshSection(Slot); Section && Section->ProcVertexBuffer.Num()==P.Num())
            Mesh->UpdateMeshSection_LinearColor(Slot,P,N,{},{},{});
        else Mesh->CreateMeshSection_LinearColor(Slot,P,I,N,{},{},{},false);
        auto* Mat=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Slot));
        if(!Mat) Mat=Mesh->CreateDynamicMaterialInstance(Slot,LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
        if(Mat) Mat->SetVectorParameterValue(TEXT("Color"),Color);
    }
};
}

void ANightShiftMode::BuildIncidentProps() {
    using namespace NightEncounter;
    auto Block=[&](FVector Point,FVector Size,FLinearColor Tint) {return Shape(Point,Size*.01,Tint,false);};
    auto* Stand=Block(PhoneBase+FVector(0,0,2.1),{27,30,4.2},Bakelite);
    Block(PhoneBase+FVector(0,0,4.4),{26,29,.8},Trim);
    Block(PhoneBase+FVector(1,0,5),{22,27,1},Bakelite);
    for(int R=0;R<4;++R) for(int C=0;C<3;++C) {
        const FVector Button=PhoneBase+FVector(-1.+R*3.1,-4.+C*4,5.9);
        Block(Button,{2.48,3.35,.96},R==3 && C==2?FLinearColor(.51f,.043f,.022f):FLinearColor(.67f,.63f,.52f));
        const FString Label=R==3?(C==0?TEXT("*"):C==1?TEXT("0"):TEXT("#")):FString::FromInt(1+R*3+C);
        Sign(Button+FVector(0,0,.54),FRotator(90,0,0),Label,1.8f,FColor(20,18,16));
    }
    Block(PhoneBase+FVector(3,10,5.8),{11,3.6,.6},Trim);
    Sign(PhoneBase+FVector(3,10,6.17),FRotator(90,0,0),TEXT("LINE 1"),1.5,FColor(18,18,16));
    const FVector Cradle=PhoneBase+FVector(-8,0,10);
    Receiver=Block(Cradle,{4.6,22,3.6},Bakelite);
    auto Child=[](AStaticMeshActor* Parent,AStaticMeshActor* Part) {
        Part->AttachToActor(Parent,FAttachmentTransformRules::KeepWorldTransform);
    };
    for(int Side:{-1,1}) {
        const FVector End=Cradle+FVector(0,Side*10.4,-.5);
        Child(Receiver,Shape(End,{.079,.088,.071},Bakelite,false,true));
        Child(Receiver,Cylinder(End-FVector(0,0,2.45),{.076,.076,.022},Bakelite));
        Child(Receiver,Cylinder(End-FVector(0,0,3.65),{.063,.063,.003},Trim));
        Block(End+FVector(0,0,-4),{8,8,2},Bakelite);
    }
    auto Surface=[&]() {
        auto* Mesh=NewObject<UProceduralMeshComponent>(Stand);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        Mesh->RegisterComponent();
        Mesh->SetWorldTransform(FTransform::Identity);
        return Mesh;
    };
    ActionArm=Surface(); Cord=Surface();
    SetReceiver(Cradle,FRotator::ZeroRotator);
    Block(Lock-FVector(5,0,0),{8,12,25},Bakelite);
    Block(Lock-FVector(.95,0,0),{.5,10,23},Trim);
    Cylinder(Lock,{.073,.073,.028},Gold)->SetActorRotation(FRotator(90,0,0));
    Block(Lock+FVector(1.42,0,0),{.21,.93,4.1},Bakelite);
    LockIndicator=Block(Lock+FVector(0,0,8),{2.2,4.6,2.2},FLinearColor(.05f,.82f,.24f));
    LockIndicator->SetActorHiddenInGame(true);
    Sign(Lock+FVector(1,0,-8),FRotator::ZeroRotator,TEXT("LOCK"),2.4,FColor(17,19,19));
    DoorKey=Block(Lock,{9,.68,1.6},Gold);
    Child(DoorKey,Block(Lock+FVector(6.5,0,0),{4,.91,4.1},Gold));
    for(int I=0;I<3;++I) Child(DoorKey,Block(Lock+FVector(-3.+1.8*I,0,-.96),{.87,.65,.73},Gold));
    DoorKey->SetActorHiddenInGame(true);
    DoorKey->SetActorLocation({0,0,-500});
}

void ANightShiftMode::SetReceiver(FVector Center,FRotator Angle) {
    Receiver->SetActorLocationAndRotation(Center,Angle);
    const FVector A=PhoneBase+FVector(8.,-14.,3.);
    const FVector B=Center+Angle.RotateVector({0,-13,0});
    const FVector Axis=(B-A).GetSafeNormal();
    const FVector Across=(Axis^FVector::UpVector).GetSafeNormal();
    TArray<FRing> Rings;
    for(int J=0;J<=144;++J) {
        const double U=J/144., S=FMath::Sin(PI*U), Twist=U*32*PI;
        FVector P=FMath::Lerp(A,B,U)+FVector(6,-6,-FMath::Min(17.,.18*(B-A).Size()))*S;
        P+=.79*(Across*FMath::Cos(Twist)+(Across^Axis)*FMath::Sin(Twist));
        Rings.Add({P,.275,.275});
    }
    FSurface Cable;
    Cable.Sweep(Rings,Axis,6);
    Cable.Show(Cord,0,Bakelite);
}

void ANightShiftMode::DrawLimb(FVector Start,FVector Palm,FRotator Facing,float Grip,bool Monster) {
    ActionArm->SetVisibility(true);
    const double Size=Monster?2.12:1.;
    const auto P=[&](double X,double Y,double Z){return Palm+Facing.RotateVector(FVector(X,Y,Z)*Size);};
    const FVector Right=Facing.RotateVector(FVector::RightVector);
    const FVector Wrist=P(-6,0,-.4);
    FSurface Skin,Sleeve,Nails,Creases;
    const auto Mid=FMath::Lerp(Start,Wrist,.55)+FVector(0,0,Monster?-8.:-6.);
    if(Monster) {
        Skin.Sweep({{Start,9,10},{Mid,11,10},{FMath::Lerp(Mid,Wrist,.62),7,8},{Wrist,6.9,5.5}},Right,18);
    } else {
        const FVector Cuff=FMath::Lerp(Start,Wrist,.91);
        Sleeve.Sweep({{Start,7.3,7},{Mid,6.3,5.4},{FMath::Lerp(Mid,Cuff,.74),4.8,4.5},
            {Cuff,5.15,4.65},{Cuff+(Wrist-Cuff)*.54,4.5,3.9},{Wrist,4.4,3.7},{Wrist+.06*(Wrist-Start),3.1,2.8}},Right,18);
    }
    Skin.Sweep({{P(-7,0,-.4),3.1*Size,2.6*Size},{P(-4,0,0),3.38*Size,2.45*Size},
        {P(-1,0,0),4.45*Size,2.13*Size},{P(2,0,0),4.35*Size,1.9*Size},
        {P(4,0,-.15),3.85*Size,1.4*Size},{P(4.5,0,-.35),3.25*Size,.28*Size}},Right,16);
    if(Monster) {
        // Raised muscle at the base of the thumb and folds across the palm.
        Skin.Sweep({{P(-5,-1,-1.7),.7,.6},{P(-3,-1.8,-1.7),3.3,1.9},
                    {P(-1,-2.3,-1.6),2.6,1.7},{P(.45,-2.4,-1.4),.15,.12}},Right);
        for(int J=0;J<3;++J) {
            const double X=1.98-J*1.23;
            Creases.Sweep({{P(X+.31,-3,-1.36),.04,.04},{P(X,-1.5,-1.90),.135,.12},
                {P(X-.28,0,-2.05),.11,.12},{P(X-.27,1.5,-1.93),.13,.14},
                {P(X+.12,3.8,-1.05),.02,.02}},Facing.Vector(),7);
        }
    }
    for(int D=0;D<5;++D) {
        const bool Thumb=D==4;
        const double Y=Thumb?-3.25:(D-1.5)*2.;
        const double Radius=(Thumb?1.19:1.-.048*D)*Size;
        const double Length=(Monster?1.64:1.)*(Thumb?6.8:D==1?8.:D==3?6.2:7.25);
        FVector Tip=Thumb?P(-2,Y,-.45):P(2.6,Y,0);
        TArray<FRing> Finger={{Tip,Radius,Radius}};
        FVector Direction;
        for(int J=0;J<3;++J) {
            const double Curl=Thumb?.57+Grip*.38+J*.42:(Monster?.21:.23)+Grip*(.73+.77*J)+J*.17;
            const double Fan=Thumb?-.99+.46*J:(Monster?.188:.086)*Y*(1.-.91*Grip);
            Direction=Facing.RotateVector({(Thumb?-1.:1.)*FMath::Cos(Curl)*FMath::Cos(Fan),FMath::Sin(Fan),-FMath::Sin(Curl)*FMath::Cos(Fan)});
            Tip+=Direction*Size*Length*(J==0?.45:J==1?.31:.24);
            const double R=Radius*(1.-.096*J);
            Finger.Add({Tip-Direction*R*.5,R*.87,R*.88});
            Finger.Add({Tip,R*(Monster?1.16:1.),R*(Monster?1.13:1.)});
        }
        Finger.Add({Tip+Direction*Radius*.68,Radius*.71,Radius*.71});
        Finger.Add({Tip+Direction*Radius*.94,.055,.055});
        Skin.Sweep(Finger,Right,10);
        if(Monster) {
            const FVector Down=Facing.RotateVector({0,0,-1});
            Nails.Sweep({{Tip,Radius*.89,Radius*.8},{Tip+Direction*4,Radius*.63,Radius*.59},
                {Tip+Direction*7+Down*1.1,.85,.85},{Tip+Direction*10+Down*3,.05,.05}},Right);
        }
    }
    Skin.Show(ActionArm,0,Monster?FLinearColor(.22f,.13f,.12f):FLinearColor(.51f,.28f,.17f));
    Sleeve.Show(ActionArm,1,FLinearColor(.026f,.089f,.078f));
    Nails.Show(ActionArm,2,FLinearColor(.034f,.015f,.009f));
    Creases.Show(ActionArm,3,FLinearColor(.052f,.014f,.013f));
}

void ANightShiftMode::AnimateIncident() {
    using namespace NightEncounter;
    auto Ease=[&](float A,float B){return FMath::SmoothStep(A,B,Elapsed);};
    auto View=[&](FVector End,FVector Aim,float W) {
        const auto Pos=FMath::Lerp(ViewOrigin,End,W);
        const auto Q=FQuat::Slerp(ViewAngle.Quaternion(),(Aim-End).Rotation().Quaternion(),W);
        ActionView->SetActorLocationAndRotation(Pos,Q);
    };
    if(Incident==EIncident::Call) {
        const float Finish=.85f+CallDuration;
        const float Focus=Ease(0,.37f)*(1-Ease(Finish+.39f,Finish+.79f));
        const float Grip=Ease(.26f,.49f)*(1-Ease(Finish+.35f,Finish+.53f));
        const float Lift=Ease(.48f,1.02f)*(1-Ease(Finish,Finish+.38f));
        const FVector Eye=PhoneBase+FVector(62,1,48);
        View(Eye,PhoneBase+FVector(-4,0,7+Lift*31),Focus);
        const FVector Center=PhoneBase+FMath::Lerp(FVector(-8,0,10),FVector(49,-22,42),Lift)+FVector(0,0,10*FMath::Sin(PI*Lift));
        const FRotator R(0,0,90*Lift);
        SetReceiver(Center,R);
        const FVector Palm=Center+R.RotateVector({0,0,4.1})+FVector(21,-20,-9)*(1-Focus);
        DrawLimb(Eye+FVector(15,-36,-48),Palm,FRotator(0,180,-90*Lift),Grip,false);
    } else if(Incident==EIncident::TurnKey) {
        const float Focus=Ease(0,.33f)*(1-Ease(1.01f,1.35f));
        const float Reach=Ease(.12f,.54f)*(1-Ease(.94f,1.28f));
        const float Turn=Ease(.54f,.84f);
        View(Lock+FVector(62,-15,21),Lock,Focus);
        const FVector At=Lock+FVector(4,0,0)+FVector(30,-16,-13)*(1-Reach);
        DoorKey->SetActorLocationAndRotation(At,FRotator(0,0,90*Turn));
        const FRotator Q(2,180,22-90*Turn);
        DrawLimb(Lock+FVector(82,-39,-18),At+Q.RotateVector({-13,0,4}),Q,.69f,false);
    } else if(Incident==EIncident::Pull) {
        const float Reach=Ease(.42f,1.11f), Grab=Ease(.99f,1.29f), Drag=Ease(1.26f,2.16f);
        const FVector Eye=FMath::Lerp(FVector(535,-190,156),TV+FVector(-5,0,1),Drag)+
            FMath::Sin(Drag*PI)*FVector(0,11,-7);
        View(Eye,TV,Ease(0,.44f));
        const FVector Toward=(Eye-TV).GetSafeNormal();
        const FVector Palm=TV+Toward*FMath::Lerp(-29.,FMath::Max(7.,(Eye-TV).Size()-51.),Reach)
            +FVector(0,-29*Drag,-13*Reach-24*Drag);
        DrawLimb(TV-Toward*10,Palm,Toward.Rotation()+FRotator(69+27*Grab,0,21-42*Grab),Grab*.81f,true);
        if(Drag>.83) ActionArm->SetVisibility(false);
    }
}
