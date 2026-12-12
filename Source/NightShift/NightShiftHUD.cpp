#include "NightShiftHUD.h"
#include "NightShiftMode.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

void ANightShiftHUD::DrawHUD() {
    Super::DrawHUD();
    if(!Canvas || !GEngine) return;
    auto* M=GetWorld()->GetAuthGameMode<ANightShiftMode>();
    if(!M) return;
    auto* Font=GEngine->GetSmallFont();
    const float W=Canvas->ClipX,H=Canvas->ClipY;
    DrawRect(FLinearColor(0,0,0,.7),16,16,420,102);
    DrawText(FString::Printf(TEXT("NIGHT SHIFT  |  %02d:00"),M->GetHour()),FLinearColor(.86,.95,.89),28,26,Font,1.8f);
    DrawText(TEXT("Practice shift: serve all three customers. [E6 RAW]"),FLinearColor::White,28,58,Font,1.15f);
    DrawText(FString::Printf(TEXT("Resets: %d  |  3 customers / 06:00"),M->GetMistakes()),FLinearColor(.7,.74,.77),28,82,Font,1.15f);
    DrawText(M->GetStatus(),FLinearColor::White,28,H-100,Font,1.3f);
    if(M->IsCheckout()) DrawText(FString::Printf(TEXT("%s   |   Products scanned: %d/%d"),*M->GetCustomerLabel(),M->GetScanned(),M->GetRequired()),FLinearColor(.8,.9,.8),28,H-130,Font,1.3f);
    DrawText(TEXT("WASD: walk  |  E: scan  |  F: serve  |  R: reject  |  C: CCTV  |  T: restart"),FLinearColor(.8,.8,.8),28,H-56,Font,1.2f);
    if(M->IsCCTV()) {
        DrawRect(FLinearColor(0,.15,.09,.16),0,0,W,H);
        DrawText(TEXT("CAM 01  /  LIVE   [C] EXIT"),FLinearColor(.55,1,.65),W*.65f,25,Font,1.5f);
        for(float Y=0;Y<H;Y+=8) DrawRect(FLinearColor(0,0,0,.13),0,Y,W,1);
    } else {
        DrawRect(FLinearColor(1,1,1,.7),W/2-2,H/2-2,4,4);
    }
    if(M->IsWon()) { DrawRect(FLinearColor(0,0,0,.75),0,H*.39f,W,H*.2f); DrawText(TEXT("06:00 - SHIFT COMPLETE"),FLinearColor(.7,1,.8),W*.34f,H*.46f,Font,2.f); }
}
