#include "Misc/AutomationTest.h"
#include "Modules/ModuleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinScenarioModuleLoadedTest, "TwinCore.TwinScenario.ModuleLoaded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinScenarioModuleLoadedTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("TwinScenario module is loaded"), FModuleManager::Get().IsModuleLoaded(TEXT("TwinScenario")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
