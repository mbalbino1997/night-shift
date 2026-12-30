#include "NightShiftMode.h"
#include "NightShiftHuman.h"
#include "StoreLayout.h"
#include "Camera/CameraActor.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Sound/SoundWaveProcedural.h"
#include "Sound/SoundAttenuation.h"

bool ANightShiftMode::CanRead() const {
    auto* Player=GetWorld()->GetFirstPlayerController();
    return !bMenu && Incident==EIncident::None && Player && AtCounter(Player->GetPawn());
}

void ANightShiftMode::MenuKey(FKey Key) {
    auto* Player=GetWorld()->GetFirstPlayerController();
    if(!Player || !Player->GetPawn()) return;
    if(Key==EKeys::BackSpace && !bMenu) {
        if(NightMusicAudio) NightMusicAudio->SetPaused(true);
        if(Breathing) Breathing->SetPaused(true);
        OpenSetup();
        return;
    }
    if(bMenu) {
        const int32 Before=ShiftSetup.First;
        if(Key==EKeys::One) ShiftSetup.First=0;
        if(Key==EKeys::Two) ShiftSetup.First=1;
        if(Key==EKeys::Three) ShiftSetup.First=2;
        if(Key==EKeys::Down) ShiftSetup.First=ShiftSetup.RowFor(1);
        if(Key==EKeys::Up) ShiftSetup.First=ShiftSetup.RowFor(FShiftSetup::Count-1);
        if(Before!=ShiftSetup.First) PreviewFirst();
        if(Key==EKeys::V) ShiftSetup.Cycle(0);
        if(Key==EKeys::B) ShiftSetup.Cycle(1);
        if(Key==EKeys::M) ShiftSetup.Cycle(2);
        if(Key==EKeys::SpaceBar) ShiftSetup.Cycle(ShiftSetup.First);
        if(Key==EKeys::Left || Key==EKeys::Right)
            SubtitleLanguage=(SubtitleLanguage+ShiftDialogue::Choices+(Key==EKeys::Left?-1:1))%ShiftDialogue::Choices;
        if(Key!=EKeys::Enter) return;
        Player->bShowMouseCursor=false;
        Player->bEnableClickEvents=false;
        Player->SetInputMode(FInputModeGameOnly());
        Player->SetViewTarget(Player->GetPawn());
        if(PreviewCustomer) PreviewCustomer->Destroy();
        PreviewCustomer=nullptr;
        if(MenuView) MenuView->Destroy();
        bMenu=false;
        bReading=true;
        return;
    }
    if(bReading) {
        if(Key!=EKeys::N && Key!=EKeys::Enter) return;
        bReading=false;
        if(Voice) Voice->SetPaused(false);
        if(Breathing) Breathing->SetPaused(false);
        Player->SetIgnoreMoveInput(false);
        Player->SetIgnoreLookInput(false);
        if(bStartingShift) {
            bStartingShift=false;
            if(NightMusicAudio) NightMusicAudio->SetPaused(false);
            else StartNightMusic();
            SpawnCustomer();
        }
    } else if(Key==EKeys::N && CanRead()) {
        bReading=true;
        if(Voice) Voice->SetPaused(true);
        if(Breathing) Breathing->SetPaused(true);
        Player->SetIgnoreMoveInput(true);
        Player->SetIgnoreLookInput(true);
    }
}

void ANightShiftMode::PlaceNote() {
    const FRotator Rotation(0,-8,0);
    const FVector Origin(401,-36,113.32);
    auto Paper=[&](FVector Offset,FVector Size,FLinearColor Color) {
        auto* Strip=Shape(Origin+Rotation.RotateVector(Offset),Size*.01,Color,false);
        if(Strip) Strip->SetActorRotation(Rotation);
    };
    Paper(FVector(0,0,-.12),FVector(31,22,.20),FLinearColor(.13f,.12f,.08f));
    Paper(FVector::ZeroVector,FVector(30,21,.11),FLinearColor(.94f,.84f,.59f));
    Paper(FVector(-9,0,.08),FVector(.28,18,.04),FLinearColor(.57f,.06f,.025f));
    const TCHAR* Rows[]={TEXT("NIGHT SHIFT"),TEXT("Watch the regulars."),TEXT("Follow them closely."),TEXT("Check the store."),TEXT("Refuse anomalies."),TEXT("Ronny")};
    for(int32 Row=0;Row<6;++Row) {
        const bool Header=Row==0, Signed=Row==5;
        Sign(Origin+Rotation.RotateVector(FVector(Header?-11.6:Signed?11:Row*3.4-9,Signed?-4:0,.14)),
            FRotator(90,Rotation.Yaw,0),Rows[Row],Header||Signed?2.45:1.55,
            Header?FColor(160,47,24):FColor(29,55,72));
    }
}

void ANightShiftMode::StopVoice() {
    if(IsValid(Voice.Get())) Voice->DestroyComponent();
    Voice=nullptr;
    Line=ECustomerLine::None;
    Samples.Reset();
    LineTime=0;
    VoiceGain=0;
    Speech=0;
}

void ANightShiftMode::Say(ECustomerLine Cue) {
    StopVoice();
    Line=Cue;
    if(Cue>ECustomerLine::None) {
        PlayRecording(ShiftDialogue::FridgeLine(Cue));
        return;
    }
    const int32 Slot=static_cast<int32>(Cue);
    const FString History=FPaths::ProjectSavedDir()/TEXT("DialogueTakes.bin");
    if(LastTakes.IsEmpty()) {
        if(!FPaths::FileExists(History) || !FFileHelper::LoadFileToArray(LastTakes,*History) || LastTakes.Num()!=static_cast<int32>(ECustomerLine::None))
            LastTakes.Init(255,static_cast<int32>(ECustomerLine::None));
    }
    const int32 Previous=LastTakes[Slot]<ShiftDialogue::Variations?LastTakes[Slot]:INDEX_NONE;
    LastTakes[Slot]=ShiftDialogue::NextTake(Previous,Random.RandRange(0,11));
    FFileHelper::SaveArrayToFile(LastTakes,*History);
    RecordingIndex=Slot*ShiftDialogue::Variations+LastTakes[Slot];
    PlayRecording(ShiftDialogue::Lines[RecordingIndex]);
}

void ANightShiftMode::PlayRecording(const ShiftDialogue::FRecording& Recording) {
    if(!FFileHelper::LoadFileToArray(Samples,*ShiftDialogue::Path(Recording)) || Samples.IsEmpty() || Samples.Num()%2) {
        UE_LOG(LogTemp,Warning,TEXT("Missing or invalid voice: %s"),Recording.File);
        Samples.Reset();
        LineDuration=3.f;
        return;
    }
    LineDuration=Samples.Num()/(2.f*ShiftDialogue::SampleRate);
    auto* Wave=NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(ShiftDialogue::SampleRate);
    Wave->NumChannels=1;
    Wave->Duration=INDEFINITELY_LOOPING_DURATION;
    Wave->VirtualizationMode=EVirtualizationMode::PlayWhenSilent;
    Wave->QueueAudio(Samples.GetData(),Samples.Num());
    if(ShiftDialogue::FromCase(Line)) {
        auto* Falloff=NewObject<USoundAttenuation>(Wave);
        Falloff->Attenuation.bSpatialize=true;
        Falloff->Attenuation.AttenuationShapeExtents=FVector(220,0,0);
        Falloff->Attenuation.FalloffDistance=2300;
        Voice=UGameplayStatics::SpawnSoundAtLocation(this,Wave,SisterScene.Milk+FVector(0,0,20),
            FRotator::ZeroRotator,.001f,1,0,Falloff,nullptr,false);
    } else Voice=UGameplayStatics::SpawnSound2D(this,Wave,.001f);
}

void ANightShiftMode::TickBreathing() {
    auto* Player=GetWorld()->GetFirstPlayerController();
    float Gain=0.f;
    if(Human && Player && Player->GetPawn() && !bCCTV && !NightSister::Guided(Incident)) {
        const auto Listener=Player->GetPawn()->GetPawnViewLocation();
        const double Distance=FVector::Dist(Listener,CustomerPos+FVector(0,0,Profile==3?144:159));
        const double Airflow=FMath::Cos(FShiftRules::BreathingPhase(HumanIdleTime,Profile));
        const double Strength=(Airflow>0?.058:.035)*(Profile==0?1.55:1.);
        Gain=static_cast<float>(Strength*Airflow*Airflow*(1.-FMath::SmoothStep(45.,Profile==0?355.:195.,Distance))*
            (Line==ECustomerLine::None?1.:.09)*StoreLayout::RadioGain(Listener,DoorOpen));
    }
    if(Gain<=.0001f && !Air) return;
    if(!Air) {
        FRandomStream Noise(3381);
        float Low=0,High=0;
        BreathNoise.SetNumUninitialized(ShiftDialogue::SampleRate*2);
        for(auto& Value:BreathNoise) {
            const float White=Noise.FRandRange(-1.f,1.f);
            Low+=.09f*(White-Low);
            High+=.39f*(White-High);
            Value=static_cast<int16>((High-Low)*15200.f);
        }
        Air=NewObject<USoundWaveProcedural>(this);
        Air->SetSampleRate(ShiftDialogue::SampleRate);
        Air->NumChannels=1;
        Air->Duration=INDEFINITELY_LOOPING_DURATION;
        Air->VirtualizationMode=EVirtualizationMode::PlayWhenSilent;
    }
    if(Air->GetAvailableAudioByteCount()<ShiftDialogue::SampleRate)
        Air->QueueAudio(reinterpret_cast<const uint8*>(BreathNoise.GetData()),BreathNoise.Num()*sizeof(int16));
    if(!Breathing) Breathing=UGameplayStatics::SpawnSound2D(this,Air,Gain,1.f,0.f,nullptr,false,false);
    if(Breathing) Breathing->SetVolumeMultiplier(Gain);
}

void ANightShiftMode::TickDialogue(float DT) {
    if(Line!=ECustomerLine::None) {
        LineTime+=DT;
        if(LineTime>=LineDuration+.08f) StopVoice();
    }
    const int32 Stage=FShiftRules::Impatience(Profile,Phase,PhaseTime);
    if(bFarewell && Line==ECustomerLine::None && PhaseTime>=.25f) {
        bFarewell=false;
        Say(Profile==2?ECustomerLine::Briefcase:Profile==3?ECustomerLine::Tuesday:ECustomerLine::Thanks);
    }
    if(Stage>Complaints && Line==ECustomerLine::None) {
        Complaints=Stage;
        Say(Stage==1?ECustomerLine::Hurry:Stage==2?ECustomerLine::Pay:ECustomerLine::Late);
    }
    if(Line!=ECustomerLine::None) {
        auto* Player=GetWorld()->GetFirstPlayerController();
        if(Player && Player->GetPawn()) {
            const FVector Listener=Player->GetPawn()->GetActorLocation();
            const double Distance=FVector::Dist2D(Listener,CustomerPos);
            VoiceGain=StoreLayout::RadioGain(Listener,DoorOpen)*static_cast<float>(1.-.84*FMath::SmoothStep(225.,1480.,Distance));
            if(ShiftDialogue::FromCase(Line)) VoiceGain=Line==ECustomerLine::QuietThanks?.22f:.84f;
            if(Voice) Voice->SetVolumeMultiplier(VoiceGain*.87f);
        }
        const int32 Start=FMath::Max(0,FMath::RoundToInt((LineTime-.045f)*ShiftDialogue::SampleRate));
        const int32 End=FMath::Min(Start+1080,Samples.Num()/2);
        double Energy=0;
        for(int32 Index=Start;Index<End;++Index) {
            const int16 Sample=static_cast<int16>(Samples[2*Index]|(Samples[2*Index+1]<<8));
            Energy+=FMath::Square(Sample/32768.);
        }
        const float Level=FMath::Sqrt(Energy/FMath::Max(1,End-Start));
        Speech=FMath::FInterpTo(Speech,FMath::SmoothStep(.012f,.28f,Level),DT,19.f);
    }
    RadioMix=FMath::FInterpTo(RadioMix,VoiceGain>.05f?.42f:1.f,DT,6.f);
}

FString ANightShiftMode::Subtitle() const {
    if(SubtitleLanguage==ShiftDialogue::Off) return {};
    if(Incident==EIncident::Feed) {
        if(Elapsed>=NightFeed::Shout)
            return ShiftDialogue::FTextSet{TEXT("I’LL TAKE YOUR SOUL!"),TEXT("MI PRENDERÒ LA TUA ANIMA!"),
                TEXT("¡ME LLEVARÉ TU ALMA!"),TEXT("JE PRENDRAI TON ÂME !")}.In(SubtitleLanguage);
        if(Elapsed>=NightFeed::Speak && Elapsed<2.94f)
            return ShiftDialogue::FTextSet{TEXT("You finally noticed."),TEXT("Finalmente te ne sei accorto."),
                TEXT("Por fin te has dado cuenta."),TEXT("Tu as enfin remarqué.")}.In(SubtitleLanguage);
    }
    if(Incident==EIncident::Call && Elapsed>=.85f && Elapsed<.85f+CallDuration) {
        if(Profile==0) {
            if(Elapsed<3.63f) return ShiftDialogue::FTextSet{
                TEXT("Ronny  /  Kid, it’s Ronny. I run a store, not a charity!"),
                TEXT("Ronny  /  Ragazzo, sono Ronny. Qui mica facciamo beneficenza!"),
                TEXT("Ronny  /  Soy Ronny, chico. ¡Esto no es una ONG!"),
                TEXT("Ronny  /  C’est Ronny, petit. Ici, on ne fait pas la charité !")}.In(SubtitleLanguage);
            return ShiftDialogue::FTextSet{TEXT("Keep turning people away and you’ll bankrupt me!"),
                TEXT("Ti rendi conto che se mandi via i clienti mi mandi in bancarotta?"),
                TEXT("¡Si sigues echando a la gente me vas a arruinar!"),
                TEXT("À force de faire fuir les clients, tu vas me ruiner !")}.In(SubtitleLanguage);
        }
        return ShiftDialogue::FTextSet{TEXT("Ronny  /  Hey, it’s Ronny. Listen to me. Lock that front door. Right now!"),
            TEXT("Ronny  /  Sono Ronny. Ascoltami. Chiudi a chiave l’ingresso. Subito!"),
            TEXT("Ronny  /  Soy Ronny. Escúchame. ¡Cierra la entrada con llave ya!"),
            TEXT("Ronny  /  C’est Ronny. Écoute. Ferme l’entrée à clé. Tout de suite !")}.In(SubtitleLanguage);
    }
    if(Line==ECustomerLine::None || VoiceGain<=.05f) return {};
    if(Line>ECustomerLine::None) return ShiftDialogue::FridgeLine(Line).Caption.In(SubtitleLanguage);
    return ShiftDialogue::Lines[RecordingIndex].Caption.In(SubtitleLanguage);
}
