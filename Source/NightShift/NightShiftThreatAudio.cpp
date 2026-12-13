#include "NightShiftMode.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Sound/SoundWaveProcedural.h"
#include "Sound/SoundAttenuation.h"

void ANightShiftMode::PlayIncidentSound(EIncident Cue) {
    if(IsValid(IncidentAudio.Get())) IncidentAudio->DestroyComponent();
    IncidentAudio=nullptr;
    constexpr int Hz=24000;
    TArray<uint8> Bytes;
    FVector Source=CustomerPos+FVector(0,0,158);
    bool Spatial=true;
    if(Cue==EIncident::Call) {
        CallDuration=3.44f;
        if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("Voices/Ronny.pcm"))) || Bytes.IsEmpty()) return;
        CallDuration=Bytes.Num()/double(Hz*2);
        Spatial=false;
    } else {
        FRandomStream Noise(1967);
        double Length=1.35;
        switch(Cue) {
        case EIncident::Stare: Source=NightEncounter::TV;Length=2.36;break;
        case EIncident::Ring: Source=NightEncounter::PhoneBase;Length=1.4;break;
        case EIncident::TurnKey: Source=NightEncounter::Lock;Length=.42;break;
        case EIncident::Pull: Length=2.12;Spatial=false;break;
        case EIncident::Rush: Length=5.8;Spatial=false;break;
        case EIncident::Blackout: Length=1.22;Spatial=false;break;
        default: break;
        }
        TArray<int16> Buffer;
        Buffer.SetNumUninitialized(FMath::RoundToInt(Length*Hz));
        double Low=0.,Mid=0.;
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
            case EIncident::Stare:
                Y=(.23+.72*FMath::Square(Sin(1.7*T)))*(.4*Mid+.18*Sin(53*T)+.16*Sin(96*T+Sin(.9*T)))+
                  .2*Sin(415*T+26*Sin(.65*T))*FMath::Square(Sin(1.4*T));
                break;
            case EIncident::TurnKey: {
                const double Hit=T<.13?T:T-.13;
                Y=FMath::Exp(-36*Hit)*(.52*White+.33*Sin(634*Hit)+.34*Sin(164*Hit));
                break;
            }
            case EIncident::Grin:
                Y=FMath::Sin(PI*T/Length)*(.42*Low+.16*Sin(82*T-13*T*T)+.08*Sin(177*T+Sin(8*T)));
                break;
            case EIncident::Rush:
                Y=FMath::Min(1.,.24+T*.26)*(.25*Mid+.38*Sin(71*T+3*T*T)+.17*Sin(118*T))*
                    (.16+.84*FMath::Exp(-FMath::Fmod(T,.164)*19.));
                break;
            case EIncident::Pull:
                Y=(.23+.77*FMath::SmoothStep(.25,1.15,T))*(.45*Mid+.22*Sin(48*T+13*T*T)+.21*Sin(130*T+6*Sin(2*T)))+
                    FMath::Exp(-12*FMath::Abs(T-1.11))*.39*White;
                break;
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
