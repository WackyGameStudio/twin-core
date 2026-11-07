#include "TwinBridgeModule.h"

#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogTwinBridge);

void FTwinBridgeModule::StartupModule()
{
	UE_LOG(LogTwinBridge, Log, TEXT("TwinBridge module started"));
}

void FTwinBridgeModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FTwinBridgeModule, TwinBridge)
