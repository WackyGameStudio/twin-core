#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

TWINCOMMON_API DECLARE_LOG_CATEGORY_EXTERN(LogTwinCommon, Log, All);

class FTwinCommonModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
