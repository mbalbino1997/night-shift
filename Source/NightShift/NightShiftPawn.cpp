#include "NightShiftPawn.h"
#include "NightShiftMode.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Engine/World.h"

ANightShiftPawn::ANightShiftPawn() {
    bUseControllerRotationYaw = true;
    GetCharacterMovement()->MaxWalkSpeed = 320.f;
    Eyes = CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    Eyes->SetupAttachment(GetRootComponent());
    Eyes->SetRelativeLocation(FVector(0,0,65));
    Eyes->bUsePawnControlRotation = true;
    Eyes->SetFieldOfView(83.f);
    Eyes->PostProcessSettings.bOverride_MotionBlurAmount=true;
    Eyes->PostProcessSettings.MotionBlurAmount=0.f;
}
void ANightShiftPawn::SetupPlayerInputComponent(UInputComponent* Input) {
    Super::SetupPlayerInputComponent(Input);
    for(const FKey& Key:{EKeys::One,EKeys::Two,EKeys::Three,EKeys::Up,EKeys::Down,EKeys::SpaceBar,
        EKeys::BackSpace,EKeys::Left,EKeys::Right,EKeys::Enter,EKeys::N,EKeys::V,EKeys::B,EKeys::M}) {
        Input->BindKey(Key,IE_Pressed,this,&ANightShiftPawn::MenuKey);
    }
    Input->BindAxis("MoveForward",this,&ANightShiftPawn::Forward);
    Input->BindAxis("MoveRight",this,&ANightShiftPawn::Right);
    Input->BindAxis("Turn",this,&ANightShiftPawn::AddControllerYawInput);
    Input->BindAxis("LookUp",this,&ANightShiftPawn::AddControllerPitchInput);
    Input->BindAction("Scan",IE_Pressed,this,&ANightShiftPawn::Scan);
    Input->BindAction("Serve",IE_Pressed,this,&ANightShiftPawn::Serve);
    Input->BindAction("Reject",IE_Pressed,this,&ANightShiftPawn::Reject);
    Input->BindAction("CCTV",IE_Pressed,this,&ANightShiftPawn::CCTV);
    Input->BindAction("RestartShift",IE_Pressed,this,&ANightShiftPawn::RestartShift);
}
void ANightShiftPawn::MenuKey(FKey Key) {
    if(auto* Mode=GetWorld()->GetAuthGameMode<ANightShiftMode>()) Mode->MenuKey(Key);
}
void ANightShiftPawn::Forward(float V) { if(Controller) AddMovementInput(FRotationMatrix(FRotator(0,Controller->GetControlRotation().Yaw,0)).GetUnitAxis(EAxis::X),V); }
void ANightShiftPawn::Right(float V) { if(Controller) AddMovementInput(FRotationMatrix(FRotator(0,Controller->GetControlRotation().Yaw,0)).GetUnitAxis(EAxis::Y),V); }
void ANightShiftPawn::Scan() { if(auto* M=GetWorld()->GetAuthGameMode<ANightShiftMode>()) M->Scan(this); }
void ANightShiftPawn::Serve() { if(auto* M=GetWorld()->GetAuthGameMode<ANightShiftMode>()) M->Decide(this,false); }
void ANightShiftPawn::Reject() { if(auto* M=GetWorld()->GetAuthGameMode<ANightShiftMode>()) M->Decide(this,true); }
void ANightShiftPawn::CCTV() { if(auto* M=GetWorld()->GetAuthGameMode<ANightShiftMode>()) M->ToggleCCTV(); }
void ANightShiftPawn::RestartShift() { if(auto* M=GetWorld()->GetAuthGameMode<ANightShiftMode>()) M->RestartShift(); }
