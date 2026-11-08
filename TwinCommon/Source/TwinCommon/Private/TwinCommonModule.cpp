#include "TwinCommonModule.h"

#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogTwinCommon);

void FTwinCommonModule::StartupModule()
{
	UE_LOG(LogTwinCommon, Log, TEXT("TwinCommon module started"));
}

void FTwinCommonModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FTwinCommonModule, TwinCommon)
