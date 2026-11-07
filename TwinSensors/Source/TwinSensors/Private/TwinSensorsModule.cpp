#include "TwinSensorsModule.h"

#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogTwinSensors);

void FTwinSensorsModule::StartupModule()
{
	UE_LOG(LogTwinSensors, Log, TEXT("TwinSensors module started"));
}

void FTwinSensorsModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FTwinSensorsModule, TwinSensors)
