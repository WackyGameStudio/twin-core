#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

TWINSCENARIO_API DECLARE_LOG_CATEGORY_EXTERN(LogTwinScenario, Log, All);

class FTwinScenarioModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
