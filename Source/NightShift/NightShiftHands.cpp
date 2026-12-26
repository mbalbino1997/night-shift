#include "NightShiftMode.h"
#include "NightShiftHuman.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace {
using namespace NightEncounter;
const FLinearColor Bakelite(.038f,.032f,.029f),Trim(.31f,.29f,.22f),Gold(.61f,.39f,.13f);
// The right thumb is on the -Y side in hand space. A negative roll about
// the prop's X axis turns it upwards on the way to the right ear.
struct FClerkGrip {
    FQuat Prop,Hand;
    FVector Contact;
    FVector Wrist(FVector Pivot) const { return Pivot-Hand.RotateVector(Contact); }
    FVector Elbow(FVector Joint,FVector Guide) const {
        // Let the forearm follow the palm instead of folding at the wrist.
        const FVector Axis=Hand.GetForwardVector();
        const FVector Toward=(Joint-Guide).GetSafeNormal();
        const double Bend=FMath::Acos(FMath::Clamp(Axis|Toward,-1.,1.));
        const double Follow=FMath::Min(1.,FMath::DegreesToRadians(24.)/FMath::Max(Bend,.001));
        const FQuat Swing=FQuat::Slerp(FQuat::Identity,FQuat::FindBetweenNormals(Axis,Toward),Follow);
        return Joint-Swing.RotateVector(Axis)*29.;
    }
    static FClerkGrip Phone(float Lift) {
        const double Roll=FMath::SmoothStep(.08f,.96f,Lift);
        const FQuat R=FRotator(-16*Lift,0,-90*Roll).Quaternion();
        return {R,R*FRotator(0,180,0).Quaternion(),{6.62,0,-3.78}};
    }
    static FClerkGrip Key(float Turn) {
        const FQuat R=FRotator(0,0,-90*Turn).Quaternion();
        return {R,R*FRotator(-10,165,5).Quaternion(),{9.92,-3.04,-4.32}};
    }
};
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
    Receiver=Cylinder(Cradle,{.041,.032,.22},Bakelite);
    Receiver->SetActorRotation(FRotator(0,0,90));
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
    // Load both close-up materials at store startup, before the first call.
    ActionArm->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/GeneratedCustomers/ElegantV6/M_ClerkSkin.M_ClerkSkin")));
    ActionArm->SetMaterial(1,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/GeneratedCustomers/ElegantV6/M_ClerkSleeve.M_ClerkSleeve")));
    // In editor game mode the renderer may defer the shaders until the
    // first visible draw. Finish just these two while loading the store.
    for(int Slot=0;Slot<2;++Slot)
        if(auto* Material=ActionArm->GetMaterial(Slot)) Material->EnsureIsComplete();
    ActionArm->SetCastShadow(true);
    ActionArm->SetHiddenInSceneCapture(true);
    // Create the actual procedural sections below the floor while the menu
    // loads, so the first visible frame already has the correct vertex factory.
    DrawLimb({44,-30,-540},{0,0,-500},FRotator(0,180,0),0);
    SetReceiver(Cradle,FRotator::ZeroRotator);
    Block(Lock-FVector(5,0,0),{8,12,25},Bakelite);
    Block(Lock-FVector(.95,0,0),{.5,10,23},Trim);
    Cylinder(Lock,{.073,.073,.028},Gold)->SetActorRotation(FRotator(90,0,0));
    Block(Lock+FVector(1.42,0,0),{.21,.93,4.1},Bakelite);
    LockIndicator=Block(Lock+FVector(0,0,8),{2.2,4.6,2.2},FLinearColor(.05f,.82f,.24f));
    LockIndicator->SetActorHiddenInGame(true);
    Sign(Lock+FVector(1,0,-8),FRotator::ZeroRotator,TEXT("LOCK"),2.4f,FColor(17,19,19));
    DoorKey=Block(Lock,{9,.68,1.6},Gold);
    Child(DoorKey,Block(Lock+FVector(6.5,0,0),{4,.91,4.1},Gold));
    for(int I=0;I<3;++I) Child(DoorKey,Block(Lock+FVector(-3.+1.8*I,0,-.96),{.87,.65,.73},Gold));
    DoorKey->SetActorHiddenInGame(true);
    DoorKey->SetActorLocation({0,0,-500});
}

void ANightShiftMode::SetReceiver(FVector Center,FRotator Angle) {
    // The mesh runs along Z. The handset and cord use the cradle's Y axis.
    Receiver->SetActorLocationAndRotation(Center,Angle.Quaternion()*FRotator(0,0,90).Quaternion());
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

void ANightShiftMode::DrawLimb(FVector Start,FVector Wrist,FRotator Facing,float Grip) {
    if(!ClerkRig) {
        ClerkRig=GetWorld()->SpawnActor<ANightShiftHuman>();
        if(!ClerkRig) return;
        ClerkRig->SetActorHiddenInGame(true);
        if(!ClerkRig->Init(2)) return;
    }
    ActionArm->SetWorldLocation(FVector::ZeroVector);
    ActionArm->SetVisibility(true);
    ClerkRig->DrawClerkArm(ActionArm,Start,Wrist,Facing,Grip,Incident==EIncident::TurnKey);
}

void ANightShiftMode::AnimateIncident() {
    using namespace NightEncounter;
    // Keep the render proxy alive throughout the camera transition. Hiding
    // and recreating it on the first visible frame flashes the default shader.
    auto ParkArm=[&]() {
        ActionArm->SetWorldLocation(FVector(0,0,-600));
        ActionArm->SetVisibility(true);
    };
    auto Ease=[&](float A,float B){return FMath::SmoothStep(A,B,Elapsed);};
    auto View=[&](FVector End,FVector Aim,float W) {
        const auto Pos=FMath::Lerp(ViewOrigin,End,W);
        const auto Q=FQuat::Slerp(ViewAngle.Quaternion(),(Aim-End).Rotation().Quaternion(),W);
        ActionView->SetActorLocationAndRotation(Pos,Q);
    };
    if(Incident==EIncident::Call) {
        const float Finish=.85f+CallDuration;
        const float Focus=Ease(0,.27f)*(1-Ease(Finish+.53f,Finish+.79f));
        const float Grip=Ease(.26f,.49f)*(1-Ease(Finish+.35f,Finish+.53f));
        const float Lift=Ease(.48f,1.02f)*(1-Ease(Finish,Finish+.38f));
        const FVector Eye=PhoneBase+FVector(48,22,59);
        View(Eye,PhoneBase+FVector(-4,0,7+Lift*42),Focus);
        const FVector Center=PhoneBase+FMath::Lerp(FVector(-8,0,10),FVector(40,-8,56),Lift)+FVector(0,0,10*FMath::Sin(PI*Lift));
        const auto Pose=FClerkGrip::Phone(Lift);
        SetReceiver(Center,Pose.Prop.Rotator());
        const float Reach=Ease(.12f,.43f)*(1-Ease(Finish+.41f,Finish+.71f));
        if(Reach<=.001f || Focus<.72f) { ParkArm(); return; }
        const FVector Wrist=Pose.Wrist(Center)+FVector(49,-35,-16)*(1-Reach)
            +FVector(0,0,9*FMath::Sin(PI*Reach));
        const FVector Guide=Eye+FVector(9+15*Lift,-53+8*Lift,-52+20*Lift);
        DrawLimb(Pose.Elbow(Wrist,Guide),Wrist,Pose.Hand.Rotator(),Grip);
    } else if(Incident==EIncident::TurnKey) {
        const float Focus=Ease(0,.22f)*(1-Ease(1.45f,1.65f));
        const float Reach=Ease(.21f,.54f)*(1-Ease(1.13f,1.45f));
        const float Turn=Ease(.54f,.82f)*(1-Ease(.9f,1.13f));
        View(Lock+FVector(50,22,22),Lock,Focus);
        // Keep the arm out of the wide shot while the player's view turns
        // towards the lock, including when approaching from the side.
        DoorKey->SetActorHiddenInGame(Reach<=.001f);
        if(Reach<=.001f) { ParkArm(); return; }
        const FVector At=Lock+FVector(4,0,0)+FVector(32,-34,-32)*(1-Reach)+FVector(0,0,6*FMath::Sin(PI*Reach));
        const auto Pose=FClerkGrip::Key(Turn);
        DoorKey->SetActorLocationAndRotation(At,Pose.Prop);
        const FVector Wrist=Pose.Wrist(At+FVector(6.5,0,0));
        const FVector Guide=Lock+FVector(65,-34+10*Turn,-14-9*Turn);
        DrawLimb(Pose.Elbow(Wrist,Guide),Wrist,Pose.Hand.Rotator(),1.f);
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClerkGripTest,"NightShift.Clerk.RightHand",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FClerkGripTest::RunTest(const FString& Parameters) {
    const auto Lifted=FClerkGrip::Phone(1.f);
    TestTrue(TEXT("Cord hangs from the lower end"),Lifted.Prop.GetRightVector().Z>.9);
    TestTrue(TEXT("Earpiece faces the right ear"),Lifted.Prop.GetUpVector().Y<-.9);
    TestTrue(TEXT("Thumb faces up on the handset"),Lifted.Hand.GetRightVector().Z<-.85);
    TestTrue(TEXT("Thumb rotates upwards with the key"),FClerkGrip::Key(1.f).Hand.GetRightVector().Z<-.85);
    for(int Step=0;Step<=24;++Step) {
        const float T=Step/24.f;
        for(const auto& Pose:{FClerkGrip::Phone(T),FClerkGrip::Key(T)}) {
            const FVector Pivot(4,0,10);
            const FVector Wrist=Pose.Wrist(Pivot);
            const FVector Elbow=Pose.Elbow(Wrist,FVector(52,-40,-20));
            const double Alignment=Pose.Hand.GetForwardVector()|(Wrist-Elbow).GetSafeNormal();
            TestTrue(TEXT("Wrist follows the forearm"),Alignment>=FMath::Cos(FMath::DegreesToRadians(24.1)));
            TestTrue(TEXT("Grip stays on the prop"),(Wrist+Pose.Hand.RotateVector(Pose.Contact)).Equals(Pivot,.001));
        }
    }
    return true;
}
#endif
