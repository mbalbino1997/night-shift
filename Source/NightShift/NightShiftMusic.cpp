#include "NightShiftMode.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"

// Original composition: "Last Light at Mile 17". An uneasy, muffled
// instrumental shop-radio melody, not based on an existing recording or tune.
// Pentatonic melody, slightly detuned plucked strings, dark sustained harmony.
namespace {
constexpr int32 Rate=24000;
constexpr double Beat=.82;
constexpr int32 Beats=64;
double Hz(int32 Midi){return 440.0*FMath::Pow(2.0,(Midi-69)/12.0);}
double Pluck(double T,int32 Note,double Level) {
    if(T<0 || T>2.8) return 0;
    const double F=Hz(Note);
    const double Env=FMath::Min(T/.017,1.0)*FMath::Exp(-T*2.7)*(1.0-FMath::SmoothStep(2.35,2.8,T));
    return Level*Env*(FMath::Sin(2.0*PI*F*T)+.25*FMath::Sin(2.0*PI*F*2.006*T)+.09*FMath::Sin(2.0*PI*F*3.012*T));
}
}
void ANightShiftMode::StartNightMusic() {
    if(NightMusicAudio) return;
    const int32 Count=FMath::RoundToInt(Rate*Beat*Beats);
    NightMusicPCM.SetNumUninitialized(Count);
    const int32 Notes[32]={64,67,69,67,64,62,60,-1,62,64,67,71,69,64,62,-1,60,64,67,69,67,62,64,-1,69,71,67,64,62,60,64,-1};
    const int32 Bass[8]={40,45,43,47,40,45,38,47};
    double Lowpass=0;
    FRandomStream Noise(171717);
    for(int32 I=0;I<Count;++I) {
        const double T=static_cast<double>(I)/Rate;
        const double Pulse=T/Beat;
        const int32 B=FMath::FloorToInt(Pulse);
        double V=0.0;
        for(int32 J=0;J<5;++J) {
            const int32 N=B-J;
            if(N<0 || (N%2)!=0) continue;
            const int32 Note=Notes[(N/2)%32];
            if(Note<0) continue;
            const double Age=T-N*Beat;
            V+=Pluck(Age,Note,.24)+Pluck(Age-.32,Note,.05);
        }
        const int32 Chord=FMath::Clamp(B/8,0,7);
        const double Local=T-Chord*8*Beat;
        const double Pad=FMath::SmoothStep(0.0,.6,Local)*(1.0-FMath::SmoothStep(5.5,8*Beat,Local));
        V+=Pad*(.055*FMath::Sin(2*PI*Hz(Bass[Chord])*T)+.025*FMath::Sin(2*PI*Hz(Bass[Chord]+7)*T)+.019*FMath::Sin(2*PI*Hz(Bass[Chord]+15)*1.002*T));
        V+=Pluck(T-B*Beat,Bass[Chord]+12,.028);
        V+=Noise.FRandRange(-.004f,.004f);
        Lowpass+=.19*(V-Lowpass);
        const double Fade=FMath::SmoothStep(0.0,.35,T)*(1.0-FMath::SmoothStep(Beat*Beats-.5,Beat*Beats,T));
        NightMusicPCM[I]=static_cast<int16>(32767.0*FMath::Clamp(Lowpass*Fade,-1.0,1.0));
    }
    NightMusic=NewObject<USoundWaveProcedural>(this);
    NightMusic->SetSampleRate(Rate);
    NightMusic->NumChannels=1;
    NightMusic->Duration=10000.f;
    NightMusic->bLooping=false;
    NightMusic->QueueAudio(reinterpret_cast<const uint8*>(NightMusicPCM.GetData()),NightMusicPCM.Num()*sizeof(int16));
    // Keep the music quiet and continuous throughout the shift.
    NightMusicAudio=UGameplayStatics::SpawnSound2D(this,NightMusic,.32f,1.f,0.f,nullptr,false,false);
}
void ANightShiftMode::TickNightMusic() {
    if(!NightMusic || NightMusicPCM.IsEmpty()) return;
    // Refill before underrun, keeping sample-accurate repeats with no frame gap.
    if(NightMusic->GetAvailableAudioByteCount()<Rate*sizeof(int16)*3)
        NightMusic->QueueAudio(reinterpret_cast<const uint8*>(NightMusicPCM.GetData()),NightMusicPCM.Num()*sizeof(int16));
}
