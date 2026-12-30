#include "ShiftRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "StoreLayout.h"
#include "RegularGait.h"
#include "NightEncounter.h"
#include "ShiftDialogue.h"
#include "Misc/FileHelper.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSetupTest,"NightShift.Menu.StartingCustomer",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSetupTest::RunTest(const FString& Parameters) {
    FShiftSetup Setup;
    for(int32 Row=0;Row<FShiftSetup::Count;++Row) {
        Setup.First=Row;
        FShiftRules Shift;
        TSet<int32> Seen;
        for(int32 Round=0;Round<FShiftRules::TargetHours;++Round) {
            const int32 Current=Setup.RowFor(Shift.Hour);
            if(Round==0) TestEqual(TEXT("Selected opener at midnight"),Current,Row);
            Seen.Add(FShiftRules::CustomerProfile(Current));
            TestTrue(TEXT("Version belongs to customer"),Setup.Versions[Current]==
                (Current==2?EVisit::Strange:EVisit::Ordinary));
            Shift.Resolve(false,EShiftAnomaly::None);
        }
        TestTrue(TEXT("Everyone visits exactly once"),Shift.Won() && Seen.Num()==3);
        Shift.Fail();
        TestEqual(TEXT("Midnight keeps the opener"),Setup.RowFor(Shift.Hour),Row);
        const EVisit Initial=Setup.Versions[Row];
        TSet<EVisit> Modes;
        const int32 Count=Row==1?4:3;
        for(int32 Step=0;Step<Count;++Step) {
            Setup.Cycle(Row);
            Modes.Add(Setup.Versions[Row]);
        }
        TestTrue(TEXT("All versions cycle independently"),Modes.Num()==Count && Setup.Versions[Row]==Initial);
    }
    return true;
}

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStillTest,"NightShift.Incidents.StillAtTill",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStillTest::RunTest(const FString& Parameters) {
    const auto Still=EShiftAnomaly::CCTV;
    TestTrue(TEXT("Both draws possible"),NightEncounter::IsThreat(EVisit::Random,0,true) &&
        !NightEncounter::IsThreat(EVisit::Random,0,false));
    TestTrue(TEXT("Only the waiting customer"),FShiftRules::StillOnCamera(0,EShiftPhase::Checkout,Still));
    for(auto Phase:{EShiftPhase::Arriving,EShiftPhase::Routine,EShiftPhase::Shopping,EShiftPhase::Unloading,
                    EShiftPhase::Collecting,EShiftPhase::Departing,EShiftPhase::Incident,EShiftPhase::Resetting,EShiftPhase::Won})
        TestFalse(TEXT("Live outside the decision window"),FShiftRules::StillOnCamera(0,Phase,Still));
    for(int Profile:{2,3})
        TestFalse(TEXT("Other customers stay live"),FShiftRules::StillOnCamera(Profile,EShiftPhase::Checkout,Still));
    TestFalse(TEXT("Ordinary visit stays live"),FShiftRules::StillOnCamera(0,EShiftPhase::Checkout,EShiftAnomaly::None));
    FShiftRules Shift;
    Shift.Hour=2;
    TestTrue(TEXT("Refusal survives"),Shift.Resolve(true,Still) && Shift.Won());
    Shift.Hour=2;
    TestTrue(TEXT("Wrong decision"),!Shift.IsCorrect(false,Still) && !Shift.IsCorrect(true,EShiftAnomaly::None));
    Shift.Fail();
    TestTrue(TEXT("One mistake and back to midnight"),Shift.Hour==0 && Shift.Mistakes==1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUrgencyTest,"NightShift.Customers.FrightenedVisit",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FUrgencyTest::RunTest(const FString& Parameters) {
    using namespace NightPanic;
    TestTrue(TEXT("Checks over his shoulder as he enters"),EntryCheck(-800)==0 && EntryCheck(-700)==-1 && EntryCheck(-560)==0);
    TestTrue(TEXT("Both sides of the aisle"),AisleCheck(1)>0 && AisleCheck(4.8f)<0);
    TestTrue(TEXT("Looks back at the clerk"),TillCheck(.9f)<0 && TillCheck(2.5f)==0);
    TestTrue(TEXT("No repeated gestures during silence"),Plea(.2f,0)==0 && Plea(2.1f,2)==0);
    TestTrue(TEXT("The gesture follows the line length"),Plea(.7f,1)==Plea(1.4f,2) && Plea(1.4f,2)>.9f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFeedTest,"NightShift.Incidents.MonitorTrap",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFeedTest::RunTest(const FString& Parameters) {
    using namespace NightFeed;
    const auto Still=EShiftAnomaly::CCTV;
    TestFalse(TEXT("Safe to inspect before deciding"),FShiftRules::MonitorTrap(EShiftPhase::Checkout,Still,false));
    for(auto Phase:{EShiftPhase::Departing,EShiftPhase::WaitingForMonitor}) {
        TestTrue(TEXT("Taking payment arms the monitor"),FShiftRules::MonitorTrap(Phase,Still,false));
        TestFalse(TEXT("No attack on refusal"),FShiftRules::MonitorTrap(Phase,Still,true));
        TestFalse(TEXT("Ordinary refusal only gets a call"),FShiftRules::MonitorTrap(Phase,EShiftAnomaly::None,false));
    }
    TestTrue(TEXT("Notice in the grid, shout on CAM 03"),Speak<Solo && Solo<Shout && Shout<Launch);
    TestTrue(TEXT("Impact before signal loss"),Flight(Launch)==0 && Flight(Hit)==1 && Hit<Cut);
    for(const TCHAR* File:{TEXT("Noticed"),TEXT("Soul"),TEXT("Broke"),TEXT("Ronny")}) {
        TArray<uint8> Samples;
        const FString Path=FPaths::ProjectContentDir()/TEXT("Voices")/(FString(File)+TEXT(".pcm"));
        TestTrue(File,FFileHelper::LoadFileToArray(Samples,*Path) && Samples.Num()>24000 && Samples.Num()%2==0);
        const float Duration=Samples.Num()/48000.f;
        if(FCString::Strcmp(File,TEXT("Soul"))==0) TestTrue(TEXT("Full shout before blackout"),Duration<=Cut-Shout);
        if(FCString::Strcmp(File,TEXT("Noticed"))==0) TestTrue(TEXT("No overlapping dialogue"),Duration<=Shout-Speak);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSisterTest,"NightShift.Incidents.Sister",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSisterTest::RunTest(const FString& Parameters) {
    using namespace NightSister;
    TestTrue(TEXT("Only the elder has a sister"),NightEncounter::IsThreat(EVisit::Sister,3,false) &&
        !NightEncounter::IsThreat(EVisit::Sister,2,true) && !NightEncounter::IsThreat(EVisit::Sister,0,true));
    TestTrue(TEXT("Hidden before and after the offer"),Reach(.5f)==0 && Reach(2.2f)==0);
    TestTrue(TEXT("The sister grips before moving the milk"),Grip(1.1f)>.9f && Offer(.97f).IsNearlyZero());
    TestTrue(TEXT("Both hands meet at pickup"),Reach(1.48f)==1 && Grip(1.48f)==1 && Offer(1.48f).Equals(Offer(1.72f)));
    TestTrue(TEXT("Release before arm withdraws"),Grip(1.82f)==0 && Reach(1.82f)>.8f);
    TArray<uint8> Samples;
    for(const auto& Clip:ShiftDialogue::Fridge) TestTrue(Clip.File,FFileHelper::LoadFileToArray(Samples,*ShiftDialogue::Path(Clip))
        && Samples.Num()>ShiftDialogue::SampleRate && Samples.Num()%2==0);
    FShiftRules Shift;
    TestTrue(TEXT("Refusal advances"),Shift.Resolve(true,EShiftAnomaly::Sister) && Shift.Hour==1);
    TestTrue(TEXT("Fatal sale resets"),!Shift.Resolve(false,EShiftAnomaly::Sister) && Shift.Hour==0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FColdCaseTest,"NightShift.Incidents.ColdCase",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FColdCaseTest::RunTest(const FString& Parameters) {
    using namespace NightSister;
    TestFalse(TEXT("The player can keep walking for five seconds"),TakeControl(Help+4.99f,700.,{525,-100,0}));
    TestTrue(TEXT("No interaction required"),TakeControl(Help+Free,700.,{525,-100,0}));
    TestTrue(TEXT("Volunteer near the case"),TakeControl(Help+.1f,90.,{-191,-334,0}));
    TestTrue(TEXT("Intercept flight before the doorway"),TakeControl(.5f,550.,{-720,-330,0}));
    const FVector End(-191.25,-320,0);
    for(const FVector Start:{FVector(525,-100,160),FVector(-740,-320,160),FVector(-135,210,160),
        FVector(-300,408,160),FVector(194,310,160),FVector(-460,120,160),End}) {
        TArray<FVector> Path;
        TestTrue(TEXT("Reach the fridge"),PlanPath(Start,End,Path));
        TestTrue(TEXT("No camera cut"),FVector::Dist2D(Along(Path,0),Start)<.01);
        TestTrue(TEXT("Stop at the same mark"),Along(Path,5000.).Equals(End));
        for(int D=0;D<2200;D+=5) {
            const FVector V=Along(Path,D);
            const bool Till=V.X>320 && V.X<430 && V.Y<32 && V.Y>-230;
            const bool Gondola=V.X>-430 && V.X<140 && (FMath::Abs(V.Y-StoreLayout::FrontRack)<40 || FMath::Abs(V.Y-StoreLayout::RearRack)<40);
            if(Till || Gondola) { AddError(TEXT("Camera path crosses a fixture")); break; }
        }
    }
    TestTrue(TEXT("Full turn precedes the cut"),Twist(TurnStart)==0 && Twist(Darkness)==1);
    TestTrue(TEXT("Half second of darkness"),Fade(Darkness)==1 && Fade(Darkness+.49f)==1 && Fade(Reveal+.04f)==0);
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
    TestEqual(TEXT("Normal clock at four"),WallMinutes(4,-1,2),240.f);
    TestEqual(TEXT("Starts at two"),WallMinutes(2,0,2),120.f);
    TestTrue(TEXT("Clock continues through the next customer"),WallMinutes(4,51,2)<WallMinutes(2,50,2));
    TestTrue(TEXT("Reverse across midnight"),WallMinutes(4,77,2)>1438.f && WallMinutes(4,77,2)<1440.f);
    TestEqual(TEXT("Reset at midnight"),WallMinutes(0,-1,0),0.f);
    TestTrue(TEXT("Midnight opener rewinds through midnight"),FMath::IsNearlyEqual(WallMinutes(0,1,0),WallMinutes(2,1,2)+1320.f,.001f));
    TestTrue(TEXT("Midnight rewind continues at two"),WallMinutes(2,51,0)<WallMinutes(0,50,0));
    TestEqual(TEXT("Last visit rewind begins at four"),WallMinutes(4,0,4),240.f);
    TestEqual(TEXT("Clock restored at shift end"),WallMinutes(6,40,2),360.f);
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
