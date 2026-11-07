#include "Misc/AutomationTest.h"
#include "Modules/ModuleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinVehicleModuleLoadedTest, "TwinCore.TwinVehicle.ModuleLoaded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinVehicleModuleLoadedTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("TwinVehicle module is loaded"), FModuleManager::Get().IsModuleLoaded(TEXT("TwinVehicle")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
