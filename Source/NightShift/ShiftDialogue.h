#pragma once
#include "CoreMinimal.h"

enum class ECustomerLine : uint8 {
    Meeting, Receipt, Briefcase, Clock, Cat, Tuesday, Bus, Hurry, Pay, Late, Thanks, None
};

namespace ShiftDialogue {
    constexpr int32 Off=4;
    constexpr int32 Choices=Off+1;
    struct FTextSet {
        const TCHAR* English;
        const TCHAR* Italian;
        const TCHAR* Spanish;
        const TCHAR* French;
        const TCHAR* In(int32 Language) const {
            return Language==0?Italian:Language==2?Spanish:Language==3?French:English;
        }
    };
    struct FRecording {
        const TCHAR* File;
        FTextSet Caption;
    };
    inline constexpr FRecording Lines[]={
        {TEXT("Meeting.pcm"),{TEXT("They moved the board meeting to seven. Again."),
            TEXT("Hanno anticipato la riunione del consiglio alle sette. Di nuovo."),
            TEXT("Han adelantado la reunión del consejo a las siete. Otra vez."),
            TEXT("Ils ont avancé la réunion du conseil à sept heures. Encore.")}},
        {TEXT("Receipt.pcm"),{TEXT("I'll need a receipt for the office, please."),
            TEXT("Mi serve lo scontrino per l’ufficio, per favore."),
            TEXT("Necesito el recibo para la oficina, por favor."),
            TEXT("Il me faudrait un reçu pour le bureau, s’il vous plaît.")}},
        {TEXT("Briefcase.pcm"),{TEXT("Thank you. Have a good night."),
            TEXT("Grazie. Buonanotte."),
            TEXT("Gracias. Buenas noches."),
            TEXT("Merci. Bonne nuit.")}},
        {TEXT("Clock.pcm"),{TEXT("Two o'clock already? I only came out to water the geraniums."),
            TEXT("Già le due? Ero uscita solo per annaffiare i gerani."),
            TEXT("¿Ya son las dos? Solo salí a regar los geranios."),
            TEXT("Déjà deux heures ? J’étais juste sortie arroser les géraniums.")}},
        {TEXT("Cat.pcm"),{TEXT("My cat likes the box more than the cereal."),
            TEXT("Al mio gatto piace più la scatola dei cereali che i cereali."),
            TEXT("A mi gato le gusta más la caja que los cereales."),
            TEXT("Mon chat préfère la boîte aux céréales.")}},
        {TEXT("Tuesday.pcm"),{TEXT("See you Tuesday, dear."),
            TEXT("A martedì, tesoro."),
            TEXT("Hasta el martes, cariño."),
            TEXT("À mardi, mon chou.")}},
        {TEXT("Bus.pcm"),{TEXT("Just these two. My bus is due."),
            TEXT("Solo questi due. Sta arrivando il mio autobus."),
            TEXT("Solo esto. Ya llega mi autobús."),
            TEXT("Juste ces deux articles. Mon bus va arriver.")}},
        {TEXT("Hurry.pcm"),{TEXT("Hey, can you hurry up? I'm gonna miss my bus."),
            TEXT("Ehi, puoi sbrigarti? Perdo l’autobus."),
            TEXT("Oye, ¿puedes darte prisa? Voy a perder el autobús."),
            TEXT("Hé, tu peux te dépêcher ? Je vais rater mon bus.")}},
        {TEXT("Pay.pcm"),{TEXT("Come on! Just let me pay already."),
            TEXT("Dai! Fammi pagare una buona volta."),
            TEXT("¡Vamos! Déjame pagar de una vez."),
            TEXT("Allez ! Laisse-moi payer, enfin.")}},
        {TEXT("Late.pcm"),{TEXT("Seriously? How long does it take to ring up two things?"),
            TEXT("Sul serio? Quanto ci vuole a battere due cose in cassa?"),
            TEXT("¿En serio? ¿Cuánto se tarda en cobrar dos cosas?"),
            TEXT("Sérieusement ? Il faut combien de temps pour deux articles ?")}},
        {TEXT("Thanks.pcm"),{TEXT("Thanks. Gotta go."),
            TEXT("Grazie. Devo andare."),
            TEXT("Gracias. Me voy."),
            TEXT("Merci. Je file.")}},
    };
    static_assert(UE_ARRAY_COUNT(Lines)==static_cast<int32>(ECustomerLine::None));
    constexpr int32 SampleRate=24000;
    inline FString Path(const FRecording& Audio) {
        return FPaths::ProjectContentDir()/TEXT("Voices")/Audio.File;
    }
}
