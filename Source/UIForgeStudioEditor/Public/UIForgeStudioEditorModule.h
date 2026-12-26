// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Logging/LogMacros.h"
#include "Modules/ModuleInterface.h"
#include "UObject/NameTypes.h"

class FSpawnTabArgs;
class SDockTab;
class UUIForgeThemeDataAsset;

DECLARE_LOG_CATEGORY_EXTERN(LogUIForgeStudioEditor, Log, All);

class FUIForgeStudioEditorModule : public IModuleInterface
{
public:
	static const FName LivePreviewTabName;

	static void OpenLivePreviewForTheme(UUIForgeThemeDataAsset* Theme);
	static void SyncOpenPreviewTheme(UUIForgeThemeDataAsset* Theme);

	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void RegisterMenus();
	TSharedRef<SDockTab> SpawnLivePreviewTab(const FSpawnTabArgs& SpawnTabArgs);
};
