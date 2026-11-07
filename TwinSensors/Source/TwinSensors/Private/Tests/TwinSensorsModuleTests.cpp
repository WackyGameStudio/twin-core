#include "Misc/AutomationTest.h"
#include "Modules/ModuleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinSensorsModuleLoadedTest, "TwinCore.TwinSensors.ModuleLoaded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinSensorsModuleLoadedTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("TwinSensors module is loaded"), FModuleManager::Get().IsModuleLoaded(TEXT("TwinSensors")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
