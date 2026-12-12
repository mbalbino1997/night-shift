#include "ShiftRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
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
