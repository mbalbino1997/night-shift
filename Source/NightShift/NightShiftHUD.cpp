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

void ANightShiftHUD::NotifyHitBoxClick(FName BoxName) {
    auto* Shift=GetWorld()->GetAuthGameMode<ANightShiftMode>();
    if(Shift && Shift->InMenu()) Shift->MenuKey(FKey(BoxName));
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
        const auto& Setup=Shift->Setup();
        const FLinearColor Panel(.004f,.024f,.021f,.975f),Line(.12f,.25f,.19f),Active(.95f,.84f,.58f);
        const FLinearColor Warm(1.f,.46f,.28f),LightPine(.032f,.13f,.106f);
        auto Button=[&](FKey Key,float X,float Y,float W,float H,FLinearColor Normal,FLinearColor Hot) {
            AddHitBox({Left+X*Scale,Top+Y*Scale},{W*Scale,H*Scale},Key.GetFName(),true);
            Box(X,Y,W,H,Hover==Key.GetFName()?Hot:Normal);
        };
        const TCHAR* Customers[]={
            Local(TEXT("Businessman"),TEXT("Uomo d’affari"),TEXT("Empresario"),TEXT("Homme d’affaires")),
            Local(TEXT("Elderly woman"),TEXT("Signora anziana"),TEXT("Señora mayor"),TEXT("Dame âgée")),
            Local(TEXT("Frightened man"),TEXT("Ragazzo spaventato"),TEXT("Joven asustado"),TEXT("Jeune homme effrayé"))
        };
        const TCHAR* Anomalies[]={
            Local(TEXT("The stare"),TEXT("Lo sguardo"),TEXT("La mirada"),TEXT("Le regard")),
            Local(TEXT("Backwards clock"),TEXT("Orologio al contrario"),TEXT("Reloj al revés"),TEXT("Horloge inversée")),
            Local(TEXT("Still on camera"),TEXT("Immobile in video"),TEXT("Inmóvil en vídeo"),TEXT("Immobile à l’écran"))
        };
        auto Option=[&](EVisit Version) {
            if(Version==EVisit::Sister) return Local(TEXT("Shelf hand"),TEXT("La mano"),TEXT("La mano"),TEXT("La main"));
            if(Version==EVisit::Strange) return Local(TEXT("Anomaly"),TEXT("Anomalia"),TEXT("Anomalía"),TEXT("Anomalie"));
            if(Version==EVisit::Random) return Local(TEXT("Random"),TEXT("Casuale"),TEXT("Aleatorio"),TEXT("Aléatoire"));
            return Local(TEXT("Normal"),TEXT("Normale"),TEXT("Normal"),TEXT("Normal"));
        };
        DrawRect(FLinearColor(0,.01f,.01f,.13f),0,0,Width,Height);
        Box(55,43,614,634,Panel);
        Box(55,43,614,8,Red);
        Box(55,56,614,3,Cream);
        Print(TEXT("MILE 17    /    FOOD MART"),94,84,21,Mint,310);
        Print(TEXT("00:00   -   06:00"),484,84,21,Mint,150);
        Print(TEXT("NIGHT SHIFT"),89,115,82,Cream,536);
        Box(94,213,536,1,Line);
        Print(Local(TEXT("FIRST CUSTOMER"),TEXT("PRIMO CLIENTE"),TEXT("PRIMER CLIENTE"),TEXT("PREMIER CLIENT")),94,232,20,Mint,290);
        Print(Local(TEXT("VERSION"),TEXT("VERSIONE"),TEXT("VERSIÓN"),TEXT("VERSION")),421,232,20,Mint,180);
        const FKey Pick[]={EKeys::One,EKeys::Two,EKeys::Three};
        const FKey Toggle[]={EKeys::V,EKeys::B,EKeys::M};
        for(int32 I=0;I<FShiftSetup::Count;++I) {
            const float Y=265+I*63;
            const bool Selected=Setup.First==I;
            Button(Pick[I],94,Y,320,55,Selected?Active:Pine,Selected?Cream:LightPine);
            if(Selected) Box(94,Y,6,55,Red);
            Box(110,Y+13,29,29,Selected?Pine:Panel);
            Print(FString::FromInt(I+1),125,Y+16,22,Selected?Cream:Mint,24,true);
            Print(Customers[I],154,Y+13,28,Selected?Pine:Cream,247);
            Button(Toggle[I],421,Y,209,55,Pine,LightPine);
            Box(434,Y+13,29,29,Panel);
            Print(Toggle[I].GetFName().ToString(),449,Y+16,22,Mint,24,true);
            const auto Version=Setup.Versions[I];
            Print(I==1 && Version==EVisit::Strange?Local(TEXT("Clock"),TEXT("Orologio"),TEXT("Reloj"),TEXT("Horloge")):Option(Version),
                477,Y+14,26,(Version==EVisit::Strange || Version==EVisit::Sister)?Warm:Cream,121);
            Print(TEXT(">"),604,Y+15,23,Mint,20);
        }
        Box(94,474,536,1,Line);
        Print(Local(TEXT("SUBTITLES"),TEXT("SOTTOTITOLI"),TEXT("SUBTÍTULOS"),TEXT("SOUS-TITRES")),94,504,20,Mint,195);
        const TCHAR* Languages[]={TEXT("Italiano"),TEXT("English"),TEXT("Español"),TEXT("Français"),TEXT("Off")};
        Button(EKeys::Left,318,487,48,51,Pine,LightPine);
        Button(EKeys::Right,582,487,48,51,Pine,LightPine);
        Print(TEXT("<"),342,499,26,Cream,22,true);
        Print(Languages[Lang],474,498,28,Cream,196,true);
        Print(TEXT(">"),606,499,26,Cream,22,true);
        Button(EKeys::Enter,94,560,536,58,Cream,Active);
        Print(Local(TEXT("[ENTER]    Start shift"),TEXT("[INVIO]    Inizia il turno"),TEXT("[INTRO]    Iniciar turno"),TEXT("[ENTRÉE]    Commencer")),362,573,31,Pine,480,true);
        Print(Local(TEXT("Backspace opens this menu and resets the shift"),TEXT("Backspace riapre il menu e azzera il turno"),TEXT("Retroceso abre el menú y reinicia el turno"),TEXT("Retour arrière ouvre le menu et réinitialise le service")),362,635,18,Mint,534,true);
        const EVisit Selected=Setup.Versions[Setup.First];
        const FString Summary=Selected==EVisit::Sister?
            Local(TEXT("Anomaly   /   The hand in the fridge"),TEXT("Anomalia   /   La mano nel frigo"),TEXT("Anomalía   /   La mano en la nevera"),TEXT("Anomalie   /   La main dans le frigo")):
            Selected==EVisit::Strange?
            FString::Printf(TEXT("%s   /   %s"),Option(Selected),Anomalies[Setup.First]):FString(Option(Selected));
        Box(736,557,478,103,Glass);
        Box(736,557,6,103,Red);
        Print(FString::Printf(TEXT("00:00    /    %s"),Customers[Setup.First]),765,574,34,Cream,424);
        Print(Summary,766,619,23,(Selected==EVisit::Strange || Selected==EVisit::Sister)?Warm:Mint,421);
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
        const bool Attack=Shift->IncidentState()==EIncident::Feed;
        const float Time=Shift->IncidentSeconds();
        if(Attack && Time>=NightFeed::Solo) {
            const float Hit=FMath::SmoothStep(NightFeed::Hit-.05f,NightFeed::Hit+.04f,Time);
            if(auto* Feed=Shift->Monitor(2)) {
                DrawTexture(Feed,Left,Top,1280*Scale,720*Scale,0,0,1,1,
                    FLinearColor(.88f,1.f,.94f),BLEND_Opaque);
                for(int Row=0;Row<720;Row+=4) Box(0,Row,1280,1,FLinearColor(0,0,0,.12f));
                if(Hit>0) for(int Row=0;Row<720;Row+=26) {
                    const float Jump=Hit*FMath::Sin(Time*162+Row*.41f);
                    DrawTexture(Feed,Left,Top+Row*Scale,1280*Scale,20*Scale,.012f*Jump,Row/720.f,1,20/720.f,
                        FLinearColor(1.f,.94f,.94f,.66f),BLEND_Translucent);
                }
            }
            Box(32,34,270,42,Glass);
            Box(49,48,13,13,Red);
            Print(FString::Printf(TEXT("CAM 03   /   %s"),Zones[2]),78,42,25,Cream,213);
            const auto Words=Shift->Subtitle();
            if(!Words.IsEmpty()) {
                Box(241,620,798,58,Glass);
                Print(Words,640,633,31,Cream,752,true);
            }
            return;
        }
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
        if(!Attack) Print(Local(TEXT("[C]   Close"),TEXT("[C]   Chiudi"),TEXT("[C]   Cerrar"),TEXT("[C]   Fermer")),1116,8,21,Cream,134);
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
    if(NightSister::Guided(Scene)) {
        if(Scene==EIncident::TurnBack)
            DrawRect(FLinearColor(0,0,0,NightSister::Fade(Shift->IncidentSeconds())),0,0,Width,Height);
        const FString Words=Shift->Subtitle();
        if(!Words.IsEmpty()) {
            const float Y=Scene==EIncident::Captive?30.f:585.f;
            Box(202,Y,876,58,Glass);
            Print(Words,640,Y+13,30,FLinearColor::White,846,true);
        }
        return;
    }
    if(NightEncounter::HasSnow(Scene) || Scene==EIncident::Grin || Scene==EIncident::QuietSmile || Scene==EIncident::LastTick) return;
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
