#include "NightShiftMode.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Sound/SoundWaveProcedural.h"
#include "Sound/SoundAttenuation.h"

namespace {
// Three vocal resonances shape the rough, pitched breath into an open vowel.
struct FScream {
    struct FResonance {
        double Last=0,Previous=0;
        double Filter(double X,double Coefficient,double Radius) {
            const double Out=(1-Radius)*X+Coefficient*Last-Radius*Radius*Previous;
            Previous=Last;
            Last=Out;
            return Out;
        }
    } Mouth,Throat,Edge;
    double Phase=0;
    double Sample(double T,double White,double Flutter) {
        const double Pitch=162+327*FMath::SmoothStep(0.,.21,T)-174*FMath::SmoothStep(.25,.91,T)
            +18*FMath::Sin(92*T)+33*Flutter;
        Phase+=Pitch/24000.;
        const double Cycle=Phase-FMath::FloorToDouble(Phase);
        const double Pulse=FMath::Exp(-11*Cycle)-.091;
        const double Voice=Pulse*(1.+.62*FMath::Sin(PI*Phase))+.16*White;
        const double Vowel=1.6*Mouth.Filter(Voice,1.907,.976)
            +1.4*Throat.Filter(Voice,1.802,.963)+Edge.Filter(Voice,1.403,.931);
        const double Growl=.28*FMath::Sin(PI*Phase*.5)+.19*FMath::Sin(PI*Phase);
        return .75*FMath::Tanh(2.1*Vowel+Growl+.11*White)*FMath::SmoothStep(0.,.046,T);
    }
};
}

void ANightShiftMode::PlayIncidentSound(EIncident Cue) {
    if(IsValid(IncidentAudio.Get())) IncidentAudio->DestroyComponent();
    IncidentAudio=nullptr;
    constexpr int Hz=24000;
    TArray<uint8> Bytes;
    FVector Source=CustomerPos+FVector(0,0,158);
    bool Spatial=true;
    if(Cue==EIncident::Feed) {
        if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("Voices/Noticed.pcm")))) return;
        Spatial=false;
    } else if(Cue==EIncident::Call) {
        CallDuration=3.44f;
        if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/(Profile==0?TEXT("Voices/Broke.pcm"):TEXT("Voices/Ronny.pcm")))) || Bytes.IsEmpty()) return;
        CallDuration=Bytes.Num()/double(Hz*2);
        Spatial=false;
    } else {
        FRandomStream Noise(1967);
        double Length=1.35;
        switch(Cue) {
        case EIncident::Interference: Source=NightEncounter::TV;Length=NightEncounter::SignalCut;break;
        case EIncident::Ring: Source=NightEncounter::PhoneBase;Length=1.4;break;
        case EIncident::TurnKey: Source=NightEncounter::Lock;Length=.42;break;
        case EIncident::Soul: Length=NightFeed::Cut-NightFeed::Shout;Spatial=false;break;
        case EIncident::Lunge: Length=NightEncounter::FatalCut;Spatial=false;break;
        case EIncident::Sister: Length=1.42;Source=SisterScene.Milk+FVector(0,0,22);break;
        case EIncident::Captive: Length=1.65;Source=SisterScene.Milk+FVector(0,20,20);break;
        case EIncident::Ambush: Length=1.02;Spatial=false;break;
        case EIncident::LastTick: Length=2.4;Spatial=false;break;
        case EIncident::Rush: Length=5.8;Spatial=false;break;
        case EIncident::Blackout: Length=1.22;Spatial=false;break;
        default: break;
        }
        TArray<int16> Buffer;
        Buffer.SetNumUninitialized(FMath::RoundToInt(Length*Hz));
        double Low=0.,Mid=0.;
        FScream Scream;
        TArray<uint8> Shout;
        if(Cue==EIncident::Soul)
            FFileHelper::LoadFileToArray(Shout,*(FPaths::ProjectContentDir()/TEXT("Voices/Soul.pcm")));
        auto Sin=[](double P){return FMath::Sin(2.*PI*P);};
        for(int32 I=0;I<Buffer.Num();++I) {
            const double T=double(I)/Hz;
            const double White=Noise.FRandRange(-1,1);
            Low+=.031*(White-Low);
            Mid+=.28*(White-Mid);
            double Y=0;
            switch(Cue) {
            case EIncident::Ring: {
                const double Striker=FMath::Fmod(T,.067);
                const double Gate=FMath::Fmod(T,.72)<.48?1.:.09;
                Y=Gate*FMath::Exp(-Striker*23)*(.35*Sin(948*T)+.24*Sin(1362*T)+.13*Sin(1951*T)+.07*White);
                break;
            }
            case EIncident::Interference:
                Y=(.34*Mid+.18*(White-Low)+.042*Sin(60*T)+.022*Sin(3170*T))*
                    (.81+.19*Sin(9*T))*(FMath::Fmod(T,.37)<.019?.21:1.);
                break;
            case EIncident::TurnKey: {
                const double Hit=T<.13?T:T-.13;
                Y=FMath::Exp(-36*Hit)*(.52*White+.33*Sin(634*Hit)+.34*Sin(164*Hit));
                break;
            }
            case EIncident::Sister: {
                // Three impacts excite the same hollow steel panel.
                for(double Hit:{0.,.37,.86}) {
                    const double Age=T-Hit;
                    if(Age<0.) continue;
                    const double Force=Hit==0?.79:Hit<.4?.62:.94;
                    Y+=Force*(.41*Mid*FMath::Exp(-67*Age)+.32*Sin(186*Age)*FMath::Exp(-16*Age)
                        +.19*Sin(414*Age)*FMath::Exp(-12*Age)+.16*Sin(913*Age)*FMath::Exp(-10*Age));
                }
                break;
            }
            case EIncident::Captive: {
                for(double Hit:{.07,.23,.45,.82,1.,1.22}) {
                    const double Age=T-Hit;
                    if(Age>=0.) Y+=FMath::Exp(-32*Age)*(.35*Mid+.18*Sin((Hit<.5?202:93)*Age)+.08*White);
                }
                break;
            }
            case EIncident::Ambush:
                Y=FMath::Tanh(1.38*Scream.Sample(T,White,Mid)+.23*Low+.19*Sin(61*T-18*T*T))*FMath::Exp(-3*FMath::Max(0.,T-.68));
                break;
            case EIncident::LastTick: {
                // Reversed clock ticks accelerate as the room goes dark.
                const double Beat=2*T+1.4*T*T;
                const double Rise=Beat-FMath::FloorToDouble(Beat);
                Y=FMath::Exp(13*(Rise-1))*(.36*Mid+.18*Sin(861*T)+.13*Sin(1375*T))
                    +(.05+.065*T)*Sin(92*T-12*T*T);
                break;
            }
            case EIncident::Grin:
                Y=FMath::Sin(PI*T/Length)*(.42*Low+.16*Sin(82*T-13*T*T)+.08*Sin(177*T+Sin(8*T)));
                break;
            case EIncident::Rush:
                Y=FMath::Min(1.,.24+T*.26)*(.25*Mid+.38*Sin(71*T+3*T*T)+.17*Sin(118*T))*
                    (.16+.84*FMath::Exp(-FMath::Fmod(T,.164)*19.));
                break;
            case EIncident::Soul: {
                const double Spoken=I*2+1<Shout.Num()?int16(Shout[I*2]|(Shout[I*2+1]<<8))/32768.:0.;
                const double Hit=FMath::Max(0.,T+NightFeed::Shout-NightFeed::Hit);
                const double Cry=Scream.Sample(T,White,Mid)*FMath::SmoothStep(.42,.93,T);
                Y=FMath::Tanh(Spoken*1.38+Cry*1.13+.14*Low+.13*Sin(T*42))*FMath::Exp(-6*Hit);
                if(Hit>0.) Y+=FMath::Exp(-16*Hit)*(.47*White+.42*Sin(85*Hit));
                break;
            }
            case EIncident::Lunge: {
                const double Hit=FMath::Max(0.,T-NightEncounter::Impact);
                Y=Scream.Sample(T,White,Mid)*FMath::Exp(-19*Hit);
                if(Hit>0) Y+=FMath::Exp(-17*Hit)*(.61*Sin(80*Hit-145*Hit*Hit)+.34*Mid);
                break;
            }
            default:
                Y=FMath::Exp(-6*T)*(.72*Mid+.53*Sin(89*T-45*T*T));
            }
            const double Edge=FMath::Min3(1.,T*150.,(Length-T)*21.);
            Buffer[I]=int16(FMath::Clamp(Edge*Y,-.92,.92)*31000.);
        }
        Bytes.Append(reinterpret_cast<const uint8*>(Buffer.GetData()),Buffer.Num()*2);
    }
    auto* Wave=NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(Hz);
    Wave->NumChannels=1;
    Wave->Duration=Bytes.Num()/float(2*Hz);
    Wave->QueueAudio(Bytes.GetData(),Bytes.Num());
    if(Spatial) {
        auto* Attenuation=NewObject<USoundAttenuation>(Wave);
        Attenuation->Attenuation.bSpatialize=true;
        Attenuation->Attenuation.bAttenuate=true;
        Attenuation->Attenuation.AttenuationShapeExtents=FVector(365,0,0);
        Attenuation->Attenuation.FalloffDistance=1900;
        IncidentAudio=UGameplayStatics::SpawnSoundAtLocation(this,Wave,Source,FRotator::ZeroRotator,.87f,1,0,Attenuation,nullptr,false);
    } else IncidentAudio=UGameplayStatics::SpawnSound2D(this,Wave,.82f,1,0,nullptr,false,false);
}

void ANightShiftMode::SisterStep(float Strength) {
    if(IsValid(GuideStep.Get())) GuideStep->DestroyComponent();
    constexpr int Rate=24000;
    FRandomStream Noise(801+int32(SisterScene.Step));
    TArray<int16> Foot;
    for(int I=0;I<Rate/4;++I) {
        const double T=double(I)/Rate;
        const double Shoe=.41*FMath::Sin(2*PI*(95*T-52*T*T))+.21*Noise.FRandRange(-1,1);
        const double Rubber=.14*Noise.FRandRange(-1,1)*FMath::Exp(-38*FMath::Abs(T-.075));
        Foot.Add(int16(24000*(Shoe*FMath::Exp(-35*T)+Rubber)*FMath::Min(1.,T*400)));
    }
    auto* Wave=NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(Rate);
    Wave->NumChannels=1;
    Wave->Duration=.25f;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Foot.GetData()),Foot.Num()*2);
    GuideStep=UGameplayStatics::SpawnSound2D(this,Wave,.37f*Strength,1.f,0.f,nullptr,false,false);
}
