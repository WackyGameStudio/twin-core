#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

TWINBRIDGE_API DECLARE_LOG_CATEGORY_EXTERN(LogTwinBridge, Log, All);

class FTwinBridgeModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
