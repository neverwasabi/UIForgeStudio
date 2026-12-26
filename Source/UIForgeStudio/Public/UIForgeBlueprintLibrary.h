// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UIForgeBlueprintLibrary.generated.h"

class UUIForgeController;
class UUIForgeThemeDataAsset;
class UUserWidget;

/**
 * Blueprint helper library for attaching a UIForgeController to any UUserWidget in one node.
 */
UCLASS()
class UIFORGESTUDIO_API UUIForgeBlueprintLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio", meta = (DefaultToSelf = "TargetWidget"))
	static UUIForgeController* ApplyUIForgeTheme(UUserWidget* TargetWidget, UUIForgeThemeDataAsset* Theme, bool bAutoDiscoverWidgets = true);
};
