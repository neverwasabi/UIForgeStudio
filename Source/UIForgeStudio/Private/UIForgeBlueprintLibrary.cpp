// Open-source under the MIT License. See LICENSE.

#include "UIForgeBlueprintLibrary.h"
#include "Blueprint/UserWidget.h"
#include "UIForgeController.h"
#include "UIForgeThemeDataAsset.h"

UUIForgeController* UUIForgeBlueprintLibrary::ApplyUIForgeTheme(UUserWidget* TargetWidget, UUIForgeThemeDataAsset* Theme, bool bAutoDiscoverWidgets)
{
	if (!IsValid(TargetWidget))
	{
		return nullptr;
	}

	UUIForgeController* Controller = NewObject<UUIForgeController>(TargetWidget);
	if (!IsValid(Controller))
	{
		return nullptr;
	}

	Controller->InitializeAndBindWidget(TargetWidget, Theme, bAutoDiscoverWidgets);
	return Controller;
}
