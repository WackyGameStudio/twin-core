#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

TWINVEHICLE_API DECLARE_LOG_CATEGORY_EXTERN(LogTwinVehicle, Log, All);

class FTwinVehicleModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
