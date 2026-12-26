// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Logging/LogMacros.h"
#include "Modules/ModuleInterface.h"

UIFORGESTUDIO_API DECLARE_LOG_CATEGORY_EXTERN(LogUIForgeStudio, Log, All);

class FUIForgeStudioModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
