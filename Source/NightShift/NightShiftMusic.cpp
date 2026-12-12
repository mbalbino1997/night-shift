#include "NightShiftMode.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"

// Original score: "The Same Minute". Short repeating minor-second motif,
// irregular low pulse and dry wooden taps. No borrowed melody or recording.
namespace {
constexpr int32 Rate=24000;
constexpr double Step=.32;
constexpr int32 Steps=64;
double Hz(int32 N){return 440.0*FMath::Pow(2.0,(N-69)/12.0);}
double Bell(double T,int32 N,double A) {
    if(T<0.0||T>1.8) return 0.0;
    const double F=Hz(N);
    const double E=FMath::SmoothStep(0.0,.008,T)*FMath::Exp(-T*5.2)*(1-FMath::SmoothStep(1.5,1.8,T));
    return A*E*(FMath::Sin(2*PI*F*T)+.26*FMath::Sin(2*PI*F*2.013*T)+.10*FMath::Sin(2*PI*F*3.12*T));
}
double Thud(double T,double A) {
    if(T<0||T>.32)return 0;
    const double E=FMath::SmoothStep(0.0,.006,T)*FMath::Exp(-T*15.0)*(1-FMath::SmoothStep(.25,.32,T));
    return A*E*FMath::Sin(2*PI*(57*T+1.6*(1-FMath::Exp(-T*25))));
}
}
void ANightShiftMode::StartNightMusic() {
    if(NightMusicAudio)return;
    const int32 Count=FMath::RoundToInt(Rate*Step*Steps);
    NightMusicPCM.SetNumUninitialized(Count);
    const int32 Motif[16]={64,-1,65,64,-1,58,-1,59,64,-1,65,-1,58,59,-1,-1};
    const int32 Var[16]={64,-1,65,64,-1,58,-1,59,64,65,-1,61,60,-1,59,-1};
    FRandomStream Noise(171717);
    double Low=0;
    for(int32 I=0;I<Count;++I){
        const double T=static_cast<double>(I)/Rate;
        const int32 Index=FMath::FloorToInt(T/Step);
        double V=0;
        for(int32 J=0;J<6;++J) {
            const int32 N=Index-J;
            const int32 P=(N+Steps)%Steps;
            const double Age=T-N*Step;
            const int32 Note=P>=48?Var[P%16]:Motif[P%16];
            if(Note>=0) V+=Bell(Age,Note,.22)+Bell(Age-.22,Note,.035);
            const int32 R=P%8;
            if(R==0||R==3||R==6) V+=Thud(Age,R==0?.28:.13);
            if(R==1||R==5||R==7) V+=Bell(Age,94,.026);
        }
        // Integer frequencies ensure the sustained tones join at the loop
        // boundary. Beating intervals maintain tension without jump scares.
        const double F0=FMath::RoundToInt(Hz(40)*Step*Steps)/(Step*Steps);
        const double F1=FMath::RoundToInt(Hz(41)*Step*Steps)/(Step*Steps);
        V+=.036*FMath::Sin(2*PI*F0*T)+.022*FMath::Sin(2*PI*F1*T);
        V+=Noise.FRandRange(-.0025f,.0025f);
        Low+=.26*(V-Low);
        NightMusicPCM[I]=static_cast<int16>(32767.0*FMath::Clamp(Low,-1.0,1.0));
    }
    // Crossfade the first 12ms against the tail to remove a seam click.
    const int32 Fade=288;
    for(int32 I=0;I<Fade;++I){
        const double A=static_cast<double>(I)/Fade;
        const int16 Tail=NightMusicPCM[Count-Fade+I];
        NightMusicPCM[I]=static_cast<int16>(FMath::Lerp(static_cast<double>(Tail),static_cast<double>(NightMusicPCM[I]),A));
    }
    NightMusic=NewObject<USoundWaveProcedural>(this);
    NightMusic->SetSampleRate(Rate);
    NightMusic->NumChannels=1;
    NightMusic->Duration=10000.f;
    NightMusic->bLooping=false;
    NightMusic->QueueAudio(reinterpret_cast<const uint8*>(NightMusicPCM.GetData()),NightMusicPCM.Num()*sizeof(int16));
    NightMusicAudio=UGameplayStatics::SpawnSound2D(this,NightMusic,.47f,1.f,0.f,nullptr,false,false);
}
void ANightShiftMode::TickNightMusic() {
    if(!NightMusic||NightMusicPCM.IsEmpty())return;
    if(NightMusic->GetAvailableAudioByteCount()<Rate*sizeof(int16)*3)
        NightMusic->QueueAudio(reinterpret_cast<const uint8*>(NightMusicPCM.GetData()),NightMusicPCM.Num()*sizeof(int16));
}
