#include "TwinVehicleModule.h"

#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogTwinVehicle);

void FTwinVehicleModule::StartupModule()
{
	UE_LOG(LogTwinVehicle, Log, TEXT("TwinVehicle module started"));
}

void FTwinVehicleModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FTwinVehicleModule, TwinVehicle)
