#include "NightShiftMode.h"
#include "StoreLayout.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

namespace {
constexpr int32 Rate=24000;
constexpr int32 Beat=18000;
constexpr int32 Bars=28;
constexpr int32 Samples=Bars*4*Beat;
constexpr float RadioLevel=.46f;
constexpr double Tau=2.0*PI;

void RecordNightRadio(TArray<int16>& Output) {
    TArray<float> Mix;
    Mix.SetNumZeroed(Samples);
    auto Keys=[&](int32 Start,int32 Note,double Level,double Length,double Detune=0.0) {
        const double Frequency=440.0*FMath::Pow(2.0,(Note-69+Detune)/12.0);
        const double Phase=Tau*Frequency/Rate;
        const double Decay=FMath::Exp(-3.9/(Length*Rate));
        double Amplitude=Level;
        const int32 Count=FMath::RoundToInt(Length*Rate);
        for(int32 Sample=0;Sample<Count;++Sample) {
            const double Angle=Phase*Sample;
            const double Envelope=FMath::Min(1.0,Sample/220.0)*FMath::Min(1.0,(Count-Sample)/1200.0);
            Mix[(Start+Sample)%Samples]+=static_cast<float>(Amplitude*Envelope*
                (FMath::Sin(Angle)+.21*FMath::Sin(Angle*2.002)+.085*FMath::Sin(Angle*3.007)));
            Amplitude*=Decay;
        }
    };
    auto Pulse=[&](int32 Start,double Volume) {
        for(int32 Sample=0;Sample<Rate/3;++Sample) {
            const double Age=static_cast<double>(Sample)/Rate;
            const double Shape=FMath::Min(1.0,Age*180)*FMath::Exp(-Age*20);
            Mix[Start+Sample]+=static_cast<float>(Volume*Shape*FMath::Sin(Tau*(61*Age+1.5*(1-FMath::Exp(-Age*38)))));
        }
    };
    const int32 Chords[][4]={{41,57,60,64},{40,55,59,62},{38,53,57,60},{36,52,55,59},
                              {41,56,60,64},{40,55,58,62},{38,53,56,61},{37,52,55,60}};
    const int32 Tune[][4]={{69,72,76,72},{71,67,62,67},{65,69,72,76},{74,71,67,64}};
    const int32 Onsets[]={0,3,5,6};
    for(int32 Bar=0;Bar<Bars;++Bar) {
        const int32 Start=Bar*Beat*4;
        const int32 Row=Bar%4;
        const double Unease=FMath::SmoothStep(4.0,18.0,static_cast<double>(Bar))*
            (1-FMath::SmoothStep(23.0,28.0,static_cast<double>(Bar)));
        const auto& Chord=Chords[Row+(Bar>=9 && Bar<26?4:0)];
        Keys(Start,Chord[0],.18,2.85);
        for(int32 Voice=1;Voice<4;++Voice) {
            Keys(Start+Voice*320,Chord[Voice],.078,3.35);
            Keys(Start+2*Beat+Voice*290,Chord[Voice],.041,1.36,-.09*Unease);
        }
        for(int32 Phrase=0;Phrase<4;++Phrase) {
            if(Bar>=19 && Bar<26 && Phrase==1)continue;
            const int32 Onset=Start+Onsets[Phrase]*Beat/2;
            const int32 Note=Tune[Row][Phrase]-(Bar>=12 && Bar<26 && Phrase==2?1:0);
            Keys(Onset,Note,Phrase==0?.155:.115,1.48);
            Keys(Onset+Beat/3,Note,.027,1.14,-.24*Unease);
        }
        Pulse(Start,.095+.13*Unease);
        Pulse(Start+2*Beat,.085+.078*Unease);
        if(Bar>=6) {
            Pulse(Start+Beat/2,.132*Unease);
            Pulse(Start+(Bar%3==0?7:5)*Beat/2,.114*Unease);
            Keys(Start,46,.091*Unease,5.8);
            Keys(Start,46,.066*Unease,5.8,.22);
            Keys(Start+Beat,47,.052*Unease,3.9);
        }
    }
    Output.SetNumUninitialized(Samples);
    double Filter=0;
    for(int32 Sample=0;Sample<Samples;++Sample) {
        const double Echo=Mix[(Sample+Samples-Beat*3/4)%Samples]*.105;
        Filter+=.48*(Mix[Sample]+Echo-Filter);
        Output[Sample]=static_cast<int16>(32767.0*FMath::Clamp(Filter,-1.0,1.0));
    }
}
}
void ANightShiftMode::StartNightMusic() {
    if(NightMusicAudio)return;
    RecordNightRadio(NightMusicPCM);
    NightMusic=NewObject<USoundWaveProcedural>(this);
    NightMusic->SetSampleRate(Rate);
    NightMusic->NumChannels=1;
    NightMusic->Duration=INDEFINITELY_LOOPING_DURATION;
    NightMusic->VirtualizationMode=EVirtualizationMode::PlayWhenSilent;
    NightMusic->bLooping=false;
    NightMusic->QueueAudio(reinterpret_cast<const uint8*>(NightMusicPCM.GetData()),NightMusicPCM.Num()*sizeof(int16));
    NightMusicAudio=UGameplayStatics::SpawnSound2D(this,NightMusic,RadioLevel,1.f,0.f,nullptr,false,false);
    if(NightMusicAudio) NightMusicAudio->SetLowPassFilterEnabled(true);
}
void ANightShiftMode::TickNightMusic() {
    if(!NightMusicAudio || !NightMusic || NightMusicPCM.IsEmpty())return;
    if(NightMusic->GetAvailableAudioByteCount()<Rate*sizeof(int16)*3)
        NightMusic->QueueAudio(reinterpret_cast<const uint8*>(NightMusicPCM.GetData()),NightMusicPCM.Num()*sizeof(int16));
    const auto* Player=GetWorld()->GetFirstPlayerController();
    if(!Player || !Player->GetPawn())return;
    const float Gain=StoreLayout::RadioGain(Player->GetPawn()->GetActorLocation(),DoorOpen);
    float Duck=.12f;
    if(Incident==EIncident::None || Incident==EIncident::Aisle) Duck=1;
    if(Incident==EIncident::Sister) Duck=1.f-FMath::SmoothStep(.1f,2.4f,Elapsed);
    if(NightSister::Guided(Incident) || Incident==EIncident::Blackout) Duck=0;
    NightMusicAudio->SetVolumeMultiplier(RadioLevel*Gain*RadioMix*Duck);
    NightMusicAudio->SetLowPassFilterFrequency(850.f+18150.f*Gain*Gain);
}
