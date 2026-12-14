#include "ShiftRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "StoreLayout.h"
#include "RegularGait.h"
#include "NightEncounter.h"
#include "ShiftDialogue.h"
#include "Misc/FileHelper.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWatcherTest,"NightShift.Incidents.FirstVisit",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWatcherTest::RunTest(const FString& Parameters) {
    using namespace NightEncounter;
    TestTrue(TEXT("Direct access to strange visit"),IsThreat(EVisit::Strange,2,false));
    TestFalse(TEXT("Normal visit stays normal"),IsThreat(EVisit::Ordinary,2,true));
    TestFalse(TEXT("A normal hurried customer is safe"),IsThreat(EVisit::Ordinary,0,true));
    TestTrue(TEXT("Random visit can vary"),IsThreat(EVisit::Random,2,true) && !IsThreat(EVisit::Random,2,false));
    TestEqual(TEXT("One full second of eye contact"),Reveal(.18f)*Reveal(1.18f),1.f);
    TestEqual(TEXT("Normal again before shopping"),Reveal(1.43f),0.f);
    TestEqual(TEXT("Refusal starts with a silent stare"),RefusalReveal(1.5f),0.f);
    TestTrue(TEXT("Face changes gradually"),RefusalReveal(1.92f)>0.f && RefusalReveal(1.92f)<1.f);
    TestEqual(TEXT("Full face visible before turning"),RefusalReveal(RefusalTurn-1.f),1.f);
    TestEqual(TEXT("No fade on departure"),RefusalReveal(RefusalTurn),1.f);
    TestTrue(TEXT("The noise leads the turn and the TV is visible for a second"),
        LookAtTV>0 && ScreenInView>LookAtTV && SignalCut-ScreenInView>=1.f);
    TestTrue(TEXT("See the normal customer before the scream"),BackAtTill>SignalCut && ScreamAt-BackAtTill>.4f);
    TestTrue(TEXT("The cartoon returns outside the attack"),HasSnow(EIncident::Interference) &&
        HasSnow(EIncident::Lunge) && !HasSnow(EIncident::Grin) && !HasSnow(EIncident::None));
    TestEqual(TEXT("Feet planted during anticipation"),Flight(Takeoff),0.f);
    TestEqual(TEXT("Contact before blackout"),Flight(Impact),1.f);
    TestTrue(TEXT("Impact is visible"),FatalCut>Impact);
    const FVector InsideMat(-699,-321,100);
    TestTrue(TEXT("Key turn just before the deadline"),CanLock(InsideMat,9.999f));
    TestFalse(TEXT("Timeout"),CanLock(InsideMat,10.f));
    TestFalse(TEXT("No remote locking from the till"),CanLock(PhoneBase,1.f));
    TestFalse(TEXT("Inside only"),CanLock({-840,-227,100},1.f));
    TArray<uint8> Clip;
    TestTrue(TEXT("Ronny on the phone"),FFileHelper::LoadFileToArray(Clip,*(FPaths::ProjectContentDir()/TEXT("Voices/Ronny.pcm"))) && Clip.Num()>48000 && Clip.Num()%2==0);
    FShiftRules Shift;
    TestTrue(TEXT("Secure the door to advance"),Shift.Resolve(true,EShiftAnomaly::Watcher));
    TestEqual(TEXT("Next regular"),Shift.Hour,1);
    TestFalse(TEXT("Serving the watcher is fatal"),Shift.Resolve(false,EShiftAnomaly::Watcher));
    TestEqual(TEXT("Back to midnight"),Shift.Hour,0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShadowTest,"NightShift.Incidents.Shadow",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FShadowTest::RunTest(const FString& Parameters) {
    using namespace NightShadow;
    TestTrue(TEXT("Hurried regular can draw the shadow"),NightEncounter::IsThreat(EVisit::Strange,0,false));
    TestTrue(TEXT("Both draws possible"),NightEncounter::IsThreat(EVisit::Random,0,true) &&
        !NightEncounter::IsThreat(EVisit::Random,0,false));
    TestTrue(TEXT("First reach only"),Clue(0,true,.4f,false) && !Clue(1,true,.4f,false) &&
        !Clue(0,true,.4f,true) && !Clue(0,false,.4f,false));
    for(int Rate:{24,30,60,120}) {
        int Frames=0;
        for(int I=0;I<Rate*3;++I) if(Stray(float(I)/Rate)>.1f) ++Frames;
        TestTrue(TEXT("Brief departure independent of frame rate"),Frames>Rate && Frames<1.5f*Rate);
    }
    TestTrue(TEXT("Return to the feet"),Stray(0)==0 && Stray(.9f)==1 && Stray(Duration)==0);
    for(auto File:{TEXT("Voices/SawIt.pcm"),TEXT("Voices/ShadowHurry.pcm")}) {
        TArray<uint8> Samples;
        TestTrue(TEXT("Both voiced endings present"),FFileHelper::LoadFileToArray(Samples,*(FPaths::ProjectContentDir()/File)) &&
            Samples.Num()>48000 && Samples.Num()%2==0);
    }
    FShiftRules Shift;
    Shift.Hour=2;
    TestTrue(TEXT("Refusal survives"),Shift.Resolve(true,EShiftAnomaly::Shadow) && Shift.Won());
    Shift.Hour=2;
    TestTrue(TEXT("Payment is fatal"),!Shift.Resolve(false,EShiftAnomaly::Shadow) && Shift.Hour==0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRewindTest,"NightShift.Incidents.SecondVisit",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRewindTest::RunTest(const FString& Parameters) {
    using namespace NightClock;
    TestFalse(TEXT("Ordinary visit"),NightEncounter::IsThreat(EVisit::Ordinary,3,true));
    TestTrue(TEXT("Anomalous visit"),NightEncounter::IsThreat(EVisit::Strange,3,false));
    TestTrue(TEXT("Both draws possible"),NightEncounter::IsThreat(EVisit::Random,3,true) &&
        !NightEncounter::IsThreat(EVisit::Random,3,false));
    TestTrue(TEXT("The longer pause contains the tears"),LongStop>NormalStop && LongStop>Start+Duration);
    TestTrue(TEXT("Tears fade before shopping"),Tears(0)==0 && Tears(1.7f)==1 && Tears(Duration)==0);
    TestTrue(TEXT("Wait, smile, recover"),Smile(2.f)==0 && Smile(4.f)==1 && Smile(Goodbye)==0);
    TestEqual(TEXT("Normal clock at four"),WallMinutes(4,-1),240.f);
    TestEqual(TEXT("Starts at two"),WallMinutes(2,0),120.f);
    TestTrue(TEXT("Clock continues through the next customer"),WallMinutes(4,51)<WallMinutes(2,50));
    TestTrue(TEXT("Reverse across midnight"),WallMinutes(4,77)>1438.f && WallMinutes(4,77)<1440.f);
    TestEqual(TEXT("Reset at midnight"),WallMinutes(0,40),0.f);
    TestEqual(TEXT("Clock restored at shift end"),WallMinutes(6,40),360.f);
    FShiftRules Shift;
    Shift.Hour=1;
    TestTrue(TEXT("Refusal advances to four"),Shift.Resolve(true,EShiftAnomaly::Rewind) && Shift.Hour==2);
    Shift.Hour=1;
    TestTrue(TEXT("Payment returns to midnight"),!Shift.Resolve(false,EShiftAnomaly::Rewind) && Shift.Hour==0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRegularGaitTest,"NightShift.Customers.FootContact",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRegularGaitTest::RunTest(const FString& Parameters) {
    for(int32 FPS:{24,30,60,120}) {
        FRegularGait Gait;
        FVector Root=FVector::ZeroVector;
        double Heading=0., Peak[2]={}, MaxSlip=0.;
        Gait.Update(Root,Heading,0.);
        for(int32 I=0;I<FPS*8;++I) {
            const FVector Previous[2]={Gait.Feet[0].Point,Gait.Feet[1].Point};
            if(I<FPS*3) Root.X+=68./FPS;
            else if(I<FPS*4) Heading+=90./FPS;
            else if(I<FPS*6) Root.Y+=64./FPS;
            Gait.Update(Root,Heading,1./FPS);
            MaxSlip=FMath::Max(MaxSlip,FMath::Min(FVector::Dist(Previous[0],Gait.Feet[0].Point),
                                                  FVector::Dist(Previous[1],Gait.Feet[1].Point)));
            for(int32 S=0;S<2;++S) Peak[S]=FMath::Max(Peak[S],Gait.Feet[S].Point.Z);
        }
        TestTrue(TEXT("At least one shoe stays planted even while turning"),MaxSlip<.01);
        for(int32 S=0;S<2;++S) {
            TestTrue(TEXT("Foot clears the floor"),Peak[S]>3. && Peak[S]<9.);
            TestTrue(TEXT("Both soles settle when stopped"),FMath::Abs(Gait.Feet[S].Point.Z)<.01);
            TestTrue(TEXT("Feet finish under the hips"),FVector::Dist(Root,Gait.Feet[S].Point)<18.);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightShiftDialogueTest,"NightShift.Dialogue.CuesAndAssets",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNightShiftDialogueTest::RunTest(const FString& Parameters) {
    for(int32 Previous=INDEX_NONE;Previous<ShiftDialogue::Variations;++Previous) {
        TSet<int32> Choices;
        for(int32 Draw=0;Draw<12;++Draw) {
            const int32 Take=ShiftDialogue::NextTake(Previous,Draw);
            TestTrue(TEXT("Recording index valid"),Take>=0 && Take<ShiftDialogue::Variations);
            TestTrue(TEXT("No immediate repeat"),Take!=Previous);
            Choices.Add(Take);
        }
        TestEqual(TEXT("All alternatives available"),Choices.Num(),ShiftDialogue::Variations-(Previous==INDEX_NONE?0:1));
    }
    for(const auto& Clip:ShiftDialogue::Lines) {
        TArray<uint8> Samples;
        TestTrue(Clip.File,FFileHelper::LoadFileToArray(Samples,*ShiftDialogue::Path(Clip)));
        TestTrue(Clip.File,Samples.Num()>ShiftDialogue::SampleRate && Samples.Num()%2==0);
        for(int32 Language=0;Language<ShiftDialogue::Off;++Language)
            TestTrue(Clip.File,FCString::Strlen(Clip.Caption.In(Language))>0);
    }
    for(int32 Profile:{2,3}) TestEqual(TEXT("Patient"),FShiftRules::Impatience(Profile,EShiftPhase::Checkout,90),0);
    TestEqual(TEXT("Unloading"),FShiftRules::Impatience(0,EShiftPhase::Unloading,30),0);
    TestEqual(TEXT("Fast service"),FShiftRules::Impatience(0,EShiftPhase::Checkout,5.99f),0);
    TestEqual(TEXT("First reminder"),FShiftRules::Impatience(0,EShiftPhase::Checkout,6),1);
    TestEqual(TEXT("Second reminder"),FShiftRules::Impatience(0,EShiftPhase::Checkout,13),2);
    TestEqual(TEXT("Last reminder"),FShiftRules::Impatience(0,EShiftPhase::Checkout,22),3);
    TestEqual(TEXT("Paid"),FShiftRules::Impatience(0,EShiftPhase::Collecting,30),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightShiftRadioTest,"NightShift.Store.DoorRadio",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNightShiftRadioTest::RunTest(const FString& Parameters) {
    const FVector Outside=StoreLayout::EntranceCenter-FVector(105,0,0);
    const float Open=StoreLayout::RadioGain(Outside,1.f);
    const float Closing=StoreLayout::RadioGain(Outside,.5f);
    TestEqual(TEXT("Inside with closed doors"),StoreLayout::RadioGain(FVector(525,-100,100),0.f),1.f);
    TestTrue(TEXT("Open door leaks less than indoor level"),Open>0.f && Open<1.f);
    TestTrue(TEXT("Leakage falls as doors close"),Closing>0.f && Closing<Open);
    TestEqual(TEXT("No leakage with closed doors"),StoreLayout::RadioGain(Outside,0.f),0.f);
    TestEqual(TEXT("No leakage into park"),StoreLayout::RadioGain(FVector(-3610,-330,100),1.f),0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightShiftRulesTest,"NightShift.Rules.ConsecutiveDecisions",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNightShiftRulesTest::RunTest(const FString& Parameters) {
    TestEqual(TEXT("Elegant customer first"),FShiftRules::CustomerProfile(0),2);
    TestEqual(TEXT("Older woman second"),FShiftRules::CustomerProfile(1),3);
    TestEqual(TEXT("Hurried customer third"),FShiftRules::CustomerProfile(2),0);
    TestEqual(TEXT("Coffee"),FShiftRules::BasketSize(2),1);
    TestEqual(TEXT("Milk"),FShiftRules::BasketSize(3),1);
    TestEqual(TEXT("Energy drink and jerky"),FShiftRules::BasketSize(0),2);
    FShiftRules Ordinary;
    for(int32 I=0;I<3;++I) TestTrue(TEXT("All baseline scenes must be accepted"),Ordinary.Resolve(false,EShiftAnomaly::None));
    TestTrue(TEXT("Serving all three ends the shift"),Ordinary.Won());
    FShiftRules R;
    TestTrue(TEXT("Normal customer accepted"),R.Resolve(false,EShiftAnomaly::None));
    TestEqual(TEXT("Advance to 01"),R.Hour,1);
    TestFalse(TEXT("Normal customer rejected"),R.Resolve(true,EShiftAnomaly::None));
    TestEqual(TEXT("Wrong decision resets"),R.Hour,0);
    TestEqual(TEXT("Track mistakes"),R.Mistakes,1);
    TestFalse(TEXT("Anomaly accepted"),R.Resolve(false,EShiftAnomaly::Hand));
    for(int32 I=0;I<FShiftRules::TargetHours;++I) TestTrue(TEXT("Correct rejection"),R.Resolve(true,EShiftAnomaly::Product));
    TestTrue(TEXT("Win after three correct decisions"),R.Won());
    return true;
}
#endif
