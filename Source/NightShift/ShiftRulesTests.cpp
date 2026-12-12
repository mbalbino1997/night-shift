#include "ShiftRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightShiftRulesTest,"NightShift.Rules.ConsecutiveDecisions",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNightShiftRulesTest::RunTest(const FString& Parameters) {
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
