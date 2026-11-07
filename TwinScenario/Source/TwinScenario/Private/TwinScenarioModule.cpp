#include "TwinScenarioModule.h"

#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogTwinScenario);

void FTwinScenarioModule::StartupModule()
{
	UE_LOG(LogTwinScenario, Log, TEXT("TwinScenario module started"));
}

void FTwinScenarioModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FTwinScenarioModule, TwinScenario)
