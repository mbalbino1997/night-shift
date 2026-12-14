#include "NightShiftHUD.h"
#include "NightShiftMode.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "CanvasItem.h"
#include "Engine/Font.h"
#include "Engine/TextureRenderTarget2D.h"

namespace {
class FShiftText : public FCanvasTextItem {
public:
    using FCanvasTextItem::FCanvasTextItem;
    using FCanvasTextItem::GetTextSize;
};
using ShiftDialogue::FTextSet;
constexpr FTextSet RulesPage[]={
    {TEXT("Follow each customer as closely as you can."),TEXT("Segui ogni cliente il più possibile."),TEXT("Sigue a cada cliente todo lo que puedas."),TEXT("Suis chaque client autant que possible.")},
    {TEXT("Remember their face, clothes, gestures and words."),TEXT("Ricorda il viso, i vestiti, i gesti e le parole."),TEXT("Recuerda su cara, su ropa, sus gestos y sus palabras."),TEXT("Retiens son visage, sa tenue, ses gestes et ses mots.")},
    {TEXT("Watch where they stop and what they buy."),TEXT("Osserva dove si ferma e cosa compra."),TEXT("Fíjate en dónde se para y qué compra."),TEXT("Observe ses arrêts et ses achats.")},
    {TEXT("The regulars always do things in the same order."),TEXT("I clienti abituali fanno tutto nello stesso ordine."),TEXT("Los habituales siempre siguen el mismo orden."),TEXT("Les habitués font tout dans le même ordre.")},
    {TEXT("Check the whole store for anomalies, too."),TEXT("Cerca anomalie anche nel resto del negozio."),TEXT("Busca anomalías también en el resto de la tienda."),TEXT("Cherche aussi des anomalies dans tout le magasin.")},
    {TEXT("Look at the clock, the lights and the aisles."),TEXT("Controlla l’orologio, le luci e le corsie."),TEXT("Revisa el reloj, las luces y los pasillos."),TEXT("Vérifie l’horloge, les lumières et les rayons.")},
    {TEXT("If anything is wrong, refuse the sale [R]."),TEXT("Se qualcosa non torna, rifiuta la vendita [R]."),TEXT("Si algo no encaja, rechaza la venta [R]."),TEXT("Si quelque chose cloche, refuse la vente [R].")},
    {TEXT("Otherwise scan each item [E] and take payment [F]."),TEXT("Altrimenti scansiona ogni prodotto [E] e incassa [F]."),TEXT("Si todo va bien, escanea cada artículo [E] y cobra [F]."),TEXT("Sinon, scanne chaque article [E] et encaisse [F].")}
};
}

void ANightShiftHUD::DrawHUD() {
    Super::DrawHUD();
    if(!Canvas || !GEngine) return;
    auto* Shift=GetWorld()->GetAuthGameMode<ANightShiftMode>();
    if(!Shift) return;
    const int32 Lang=Shift->Language();
    const float Width=Canvas->ClipX, Height=Canvas->ClipY;
    const float Scale=FMath::Min(Width/1280.f,Height/720.f);
    if(Scale<=0.f) return;
    const float Left=(Width-1280*Scale)*.5f, Top=(Height-720*Scale)*.5f;
    const FLinearColor Cream(.97f,.90f,.69f),Mint(.44f,.93f,.72f),Pine(.012f,.065f,.052f),Red(.64f,.095f,.044f);
    const FLinearColor Glass(.004f,.012f,.011f,.83f),Ink(.024f,.039f,.037f),Blue(.04f,.135f,.21f);
    auto Box=[&](float Across,float Down,float Span,float Depth,FLinearColor Color) {
        DrawRect(Color,Left+Across*Scale,Top+Down*Scale,Span*Scale,Depth*Scale);
    };
    auto Print=[&](const FString& Text,float Across,float Down,float Size,FLinearColor Color,float Limit,bool Center=false) {
        const FName Style=Text==TEXT("Ronny")?TEXT("BoldItalic"):Size>=34?TEXT("Bold"):TEXT("Regular");
        const FSlateFontInfo Font(GEngine->GetLargeFont(),FMath::Max(7.f,Size*Scale*.68f),Style);
        FShiftText Item(FVector2D::ZeroVector,FText::FromString(Text),Font,Color);
        const FVector2D Extent=Item.GetTextSize(1.f);
        if(Extent.X<=0 || Extent.Y<=0) return;
        const double Zoom=FMath::Min(Size*Scale/Extent.Y,Limit*Scale/Extent.X);
        Item.Scale=FVector2D(Zoom,Zoom);
        Item.Position=FVector2D(FMath::RoundToFloat(Left+Across*Scale-(Center?Extent.X*Zoom*.5f:0)),FMath::RoundToFloat(Top+Down*Scale));
        Canvas->DrawItem(Item);
    };
    auto Local=[&](const TCHAR* English,const TCHAR* Italian,const TCHAR* Spanish,const TCHAR* French) {
        return FTextSet{English,Italian,Spanish,French}.In(Lang);
    };
    if(Shift->InMenu()) {
        DrawRect(FLinearColor(0,.01f,.01f,.26f),0,0,Width,Height);
        Box(74,79,496,562,FLinearColor(.004f,.024f,.021f,.95f));
        Box(74,79,496,9,Red);
        Box(74,93,496,3,Cream);
        Print(TEXT("MILE 17    /    FOOD MART"),117,137,24,Mint,385);
        Print(TEXT("NIGHT SHIFT"),110,184,85,Cream,425);
        Print(TEXT("00:00     -     06:00     /     24 HRS"),117,282,22,Cream,395);
        Box(118,341,408,1,FLinearColor(.24f,.38f,.29f));
        Print(Local(TEXT("SUBTITLES"),TEXT("SOTTOTITOLI"),TEXT("SUBTÍTULOS"),TEXT("SOUS-TITRES")),118,366,21,Mint,390);
        const TCHAR* Choices[]={TEXT("Italiano"),TEXT("English"),TEXT("Español"),TEXT("Français"),TEXT("Off")};
        Box(118,401,408,58,Pine);
        Print(TEXT("<"),145,412,32,Cream,32);
        Print(Choices[Lang],322,411,34,Cream,300,true);
        Print(TEXT(">"),482,412,32,Cream,32);
        Print(Local(TEXT("Voices in English"),TEXT("Voci in inglese"),TEXT("Voces en inglés"),TEXT("Voix en anglais")),118,465,19,Mint,390);
        auto Option=[&](EVisit Mode) {
            return Mode==EVisit::Strange?Local(TEXT("Anomaly"),TEXT("Anomalia"),TEXT("Anomalía"),TEXT("Anomalie")):
                Mode==EVisit::Random?Local(TEXT("Random"),TEXT("Casuale"),TEXT("Aleatorio"),TEXT("Aléatoire")):
                Local(TEXT("Normal"),TEXT("Normale"),TEXT("Normal"),TEXT("Normal"));
        };
        Print(FString::Printf(TEXT("[V]    00:00    /    %s"),Option(Shift->VisitMode())),118,492,22,Mint,408);
        Print(FString::Printf(TEXT("[B]    02:00    /    %s"),Option(Shift->SecondVisitMode())),118,518,22,Mint,408);
        Print(FString::Printf(TEXT("[M]    04:00    /    %s"),Option(Shift->ThirdVisitMode())),118,544,22,Mint,408);
        Box(118,574,408,51,Cream);
        Print(Local(TEXT("[ENTER]    Start shift"),TEXT("[INVIO]    Inizia il turno"),TEXT("[INTRO]    Iniciar turno"),TEXT("[ENTRÉE]    Commencer")),322,584,29,Pine,370,true);
        return;
    }
    if(Shift->IsReading()) {
        DrawRect(FLinearColor(0,0,0,.72f),0,0,Width,Height);
        Box(289,41,724,616,FLinearColor(0,0,0,.55f));
        Box(278,32,724,616,FLinearColor(.87f,.785f,.58f));
        Box(278,32,724,10,Red);
        Box(278,46,724,4,Pine);
        Box(594,20,92,34,FLinearColor(.68f,.56f,.34f,.65f));
        Print(TEXT("MILE 17   /   FOOD MART"),322,75,21,Pine,330);
        Print(TEXT("00:00   -   06:00"),786,75,21,Pine,180);
        Print(Local(TEXT("Night shift rules"),TEXT("Regole del turno di notte"),TEXT("Reglas del turno de noche"),TEXT("Consignes de nuit")),321,108,41,Ink,636);
        Box(321,164,638,2,Red);
        for(int32 Row=0;Row<4;++Row) {
            const float Down=192+Row*83;
            Print(FString::Printf(TEXT("0%d"),Row+1),321,Down,24,Red,42);
            Print(RulesPage[Row*2].In(Lang),380,Down,25,Ink,574);
            Print(RulesPage[Row*2+1].In(Lang),380,Down+30,24,Blue,574);
            Box(321,Down+68,638,1,FLinearColor(.51f,.46f,.31f));
        }
        Print(Local(TEXT("Leave this by the till."),TEXT("Lascia il foglio in cassa."),TEXT("Deja la nota en la caja."),TEXT("Laisse ce mot à la caisse.")),322,567,23,Blue,352);
        Print(TEXT("Ronny"),846,536,45,Blue,145,true);
        Print(Local(TEXT("Owner"),TEXT("Il titolare"),TEXT("Propietario"),TEXT("Le patron")),846,590,21,Pine,170,true);
        Print(Local(TEXT("[N]   Put the note down"),TEXT("[N]   Riponi il foglio"),TEXT("[N]   Dejar la nota"),TEXT("[N]   Reposer le mot")),640,668,26,Cream,580,true);
        return;
    }
    if(Shift->IsCCTV()) {
        DrawRect(FLinearColor(.002f,.009f,.008f),0,0,Width,Height);
        const TCHAR* Zones[]={
            Local(TEXT("DOOR"),TEXT("INGRESSO"),TEXT("ENTRADA"),TEXT("ENTRÉE")),
            Local(TEXT("AISLES"),TEXT("CORSIE"),TEXT("PASILLOS"),TEXT("RAYONS")),
            Local(TEXT("TILL"),TEXT("CASSA"),TEXT("CAJA"),TEXT("CAISSE")),
            Local(TEXT("COOLERS"),TEXT("FRIGORIFERI"),TEXT("NEVERAS"),TEXT("FRIGOS"))
        };
        for(int32 Index=0;Index<4;++Index) {
            const float Across=30+(Index%2)*612, Down=40+(Index/2)*342;
            if(auto* Feed=Shift->Monitor(Index))
                DrawTexture(Feed,Left+Across*Scale,Top+Down*Scale,606*Scale,338*Scale,0,0,1,1,
                    FLinearColor(.88f,1.f,.94f),BLEND_Opaque);
            for(int32 Row=0;Row<338;Row+=4) Box(Across,Down+Row,606,1,FLinearColor(0,0,0,.10f));
            Box(Across+10,Down+10,230,30,Glass);
            Box(Across+20,Down+20,9,9,Red);
            Print(FString::Printf(TEXT("CAM 0%d   /   %s"),Index+1,Zones[Index]),Across+40,Down+15,19,Mint,193);
        }
        Print(FString::Printf(TEXT("MILE 17    /    CCTV      %02d:00"),Shift->GetHour()),30,8,21,Cream,410);
        Print(Local(TEXT("[C]   Close"),TEXT("[C]   Chiudi"),TEXT("[C]   Cerrar"),TEXT("[C]   Fermer")),1116,8,21,Cream,134);
        const auto Speech=Shift->Subtitle();
        if(!Speech.IsEmpty()) {
            Box(240,328,800,48,Glass);
            Print(Speech,640,338,25,FLinearColor::White,772,true);
        }
        return;
    }
    const EIncident Scene=Shift->IncidentState();
    if(Scene==EIncident::Blackout) {
        DrawRect(FLinearColor::Black,0,0,Width,Height);
        if(Shift->IncidentSeconds()>.48f)
            Print(Local(TEXT("YOU DIED"),TEXT("SEI MORTO"),TEXT("HAS MUERTO"),TEXT("VOUS ÊTES MORT")),640,333,48,Red,710,true);
        return;
    }
    if(NightEncounter::HasSnow(Scene) || Scene==EIncident::Grin || Scene==EIncident::QuietSmile || Scene==EIncident::LastTick) return;
    if(Scene==EIncident::ShadowRise || Scene==EIncident::SawIt) {
        const auto Speech=Shift->Subtitle();
        if(!Speech.IsEmpty()) {
            Box(240,608,800,48,Glass);
            Print(Speech,640,618,25,Cream,772,true);
        }
        return;
    }
    DrawRect(FLinearColor(1,1,1,.65f),Width/2-2,Height/2-2,4,4);
    Box(27,26,252,45,Glass);
    Box(27,26,5,45,Red);
    Print(FString::Printf(TEXT("MILE 17     /     %02d:00"),Shift->GetHour()),48,35,25,Cream,215);
    if(Shift->CanRead()) {
        Box(1017,26,236,45,Glass);
        Print(Local(TEXT("[N]   Ronny’s note"),TEXT("[N]   Foglio di Ronny"),TEXT("[N]   Nota de Ronny"),TEXT("[N]   Mot de Ronny")),1135,36,23,Cream,212,true);
    }
    const FString Caption=Shift->Subtitle();
    if(!Caption.IsEmpty()) {
        // Keep the floor visible during shopping, including ordinary visits.
        if(Shift->GetPhase()==EShiftPhase::Shopping) {
            Box(294,25,692,47,Glass);
            Print(Caption,640,34,27,FLinearColor::White,664,true);
        } else {
            Box(158,551,964,61,Glass);
            Print(Caption,640,564,32,FLinearColor::White,927,true);
        }
    }
    FString Prompt=Local(TEXT("WASD   Walk      [C]   CCTV      [T]   Restart"),TEXT("WASD   Muoviti      [C]   Telecamere      [T]   Ricomincia"),TEXT("WASD   Caminar      [C]   Cámaras      [T]   Reiniciar"),TEXT("WASD   Marcher      [C]   Caméras      [T]   Rejouer"));
    if(Shift->IsCheckout()) {
        Prompt=FString::Printf(TEXT("%d / %d      %s"),Shift->GetScanned(),Shift->GetRequired(),
            Local(TEXT("[E]   Scan      [F]   Charge      [R]   Refuse"),TEXT("[E]   Scansiona      [F]   Incassa      [R]   Rifiuta"),TEXT("[E]   Escanear      [F]   Cobrar      [R]   Rechazar"),TEXT("[E]   Scanner      [F]   Encaisser      [R]   Refuser")));
        if(!Shift->CanRead()) Prompt=Local(TEXT("Return to the till"),TEXT("Torna alla cassa"),TEXT("Vuelve a la caja"),TEXT("Retourne à la caisse"));
    }
    if(Shift->GetPhase()==EShiftPhase::Resetting)
        Prompt=Local(TEXT("Wrong call. The shift starts over."),TEXT("Scelta sbagliata. Il turno ricomincia."),TEXT("Error. Vuelve a empezar."),TEXT("Erreur. Le service recommence."));
    if(Shift->IsWon()) {
        Box(0,294,1280,124,Glass);
        Print(Local(TEXT("06:00   /   Shift complete"),TEXT("06:00   /   Turno completato"),TEXT("06:00   /   Fin del turno"),TEXT("06:00   /   Fin du service")),640,330,48,Mint,1100,true);
    } else if(Shift->GetPhase()==EShiftPhase::Won) Prompt=Shift->GetStatus();
    if(Scene!=EIncident::None && Scene!=EIncident::Aisle) {
        Prompt=Shift->IncidentHint();
        if(Scene==EIncident::Deadline) {
            const float LeftTime=FMath::Max(0.f,NightEncounter::Seconds-Shift->IncidentSeconds());
            Box(520,25,240,64,Glass);
            Print(FString::Printf(TEXT("%04.1f"),FMath::CeilToFloat(LeftTime*10.f)/10.f),640,30,44,LeftTime<4.f?FLinearColor(1,.21f,.09f):Cream,216,true);
            Box(520,85,240*LeftTime/NightEncounter::Seconds,4,Red);
        }
        if(Prompt.IsEmpty()) return;
    }
    Box(283,648,714,45,Glass);
    Print(Prompt,640,658,23,Cream,684,true);
}
