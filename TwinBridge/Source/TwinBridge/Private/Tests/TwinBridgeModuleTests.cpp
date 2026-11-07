#include "Misc/AutomationTest.h"
#include "Modules/ModuleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinBridgeModuleLoadedTest, "TwinCore.TwinBridge.ModuleLoaded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinBridgeModuleLoadedTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("TwinBridge module is loaded"), FModuleManager::Get().IsModuleLoaded(TEXT("TwinBridge")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
