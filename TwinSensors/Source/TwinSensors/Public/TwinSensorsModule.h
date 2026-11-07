#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

TWINSENSORS_API DECLARE_LOG_CATEGORY_EXTERN(LogTwinSensors, Log, All);

class FTwinSensorsModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
