// Open-source under the MIT License. See LICENSE.

#include "UIForgeStudioModule.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogUIForgeStudio);

#define LOCTEXT_NAMESPACE "FUIForgeStudioModule"

void FUIForgeStudioModule::StartupModule()
{
}

void FUIForgeStudioModule::ShutdownModule()
{
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUIForgeStudioModule, UIForgeStudio)
