#include "ShiftRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "StoreLayout.h"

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
    TestFalse(TEXT("First visit pays"),FShiftRules::RushSkipsPayment(1));
    TestFalse(TEXT("Second visit pays"),FShiftRules::RushSkipsPayment(2));
    TestTrue(TEXT("Third visit has unpaid departure"),FShiftRules::RushSkipsPayment(3));
    FShiftRules Ordinary;
    for(int32 I=0;I<3;++I) TestTrue(TEXT("All baseline scenes must be accepted"),Ordinary.Resolve(false,EShiftAnomaly::None));
    TestTrue(TEXT("Unpaid departure does not alter correct scoring"),Ordinary.Won());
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
