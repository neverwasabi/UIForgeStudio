// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Math/Color.h"
#include "Templates/SubclassOf.h"
#include "UIForgePreviewCaptureLibrary.generated.h"

class UMaterial;
class UMaterialExpressionComment;
class UMaterialFunction;
class UMaterialInterface;
class UTexture2D;
class UUIForgeShowcaseWidget;
class UUIForgeTemplateWidget;
class UUIForgeThemeDataAsset;
class UUserWidget;
class UWidgetBlueprint;

/**
 * Editor-only offscreen capture utilities for rendering procedural MD_UI materials
 * and 5-tab UIForgeShowcaseWidget previews directly to crisp PNG files.
 */
UCLASS()
class UIFORGESTUDIOEDITOR_API UUIForgePreviewCaptureLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Editor")
	static bool CaptureMaterialPreviewToPNG(
		UMaterialInterface* Material,
		const FString& OutputPNGPath,
		int32 Width = 512,
		int32 Height = 192,
		float HoverValue = 0.0f,
		float PressedValue = 0.0f,
		float FillPercent = 0.72f,
		float DamageFlash = 0.0f,
		float ActiveState = 0.0f,
		FLinearColor TintColor = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f),
		float ManualTime = -1.0f,
		float LockAlpha = 0.0f,
		float SheenProgress = -1.0f);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Preview")
	static bool CaptureTexturePreviewToPNG(
		UTexture2D* Texture,
		const FString& OutputPNGPath,
		int32 Width = 512,
		int32 Height = 192,
		FLinearColor TintColor = FLinearColor::White);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Editor")
	static bool CaptureShowcaseTabToPNG(
		TSubclassOf<UUIForgeShowcaseWidget> WidgetClass,
		UUIForgeThemeDataAsset* Theme,
		int32 TabIndex,
		const FString& OutputPNGPath,
		int32 Width = 1600,
		int32 Height = 900);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Editor")
	static bool CaptureTemplateWidgetToPNG(
		TSubclassOf<UUIForgeTemplateWidget> WidgetClass,
		UUIForgeThemeDataAsset* Theme,
		const FString& OutputPNGPath,
		int32 Width = 1600,
		int32 Height = 900);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Editor")
	static bool CaptureUserWidgetToPNG(
		UUserWidget* Widget,
		const FString& OutputPNGPath,
		int32 Width = 1600,
		int32 Height = 900);

	/**
	 * Instantiates a UWidgetBlueprint via CreateWidget, binds an optional UUIForgeThemeDataAsset,
	 * ticks the controller once for active FX/shader overlays, captures to PNG, and cleans up cleanly.
	 */
	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Editor")
	static bool CaptureWidgetBlueprintWithThemeToPNG(
		UWidgetBlueprint* WidgetBP,
		UUIForgeThemeDataAsset* Theme,
		const FString& OutputPNGPath,
		int32 Width = 1600,
		int32 Height = 900);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Editor")
	static bool ConfigureMaterialComment(
		UMaterialExpressionComment* Comment,
		const FString& Text,
		int32 SizeX = 480,
		int32 SizeY = 320,
		int32 FontSize = 16,
		FLinearColor CommentColor = FLinearColor(0.10f, 0.35f, 0.65f, 1.0f));

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Preview")
	static void ClearMaterialGraphCompletely(UMaterial* Material);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Preview")
	static void ClearMaterialFunctionCompletely(UMaterialFunction* MaterialFunction);

	/**
	 * Spawns missing widgets inside WidgetBP's RootCanvas for every entry in Theme->ScreenGroups,
	 * applying position, size, ZOrder, visibility, text/font/brush styling directly to the spawned widgets.
	 * When bBakeOffsetToSlot is true, Style.PositionOffset is zeroed on the theme entry so
	 * UUIForgeController (BaseCanvasPos + PositionOffset) never double-offsets the widget.
	 */
	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Editor")
	static int32 PopulateWidgetBlueprintFromTheme(
		UWidgetBlueprint* WidgetBP,
		UUIForgeThemeDataAsset* Theme,
		FVector2D BaseOrigin = FVector2D::ZeroVector,
		bool bBakeOffsetToSlot = true);

	/**
	 * Resets a mutable /Game/ WidgetBlueprint's WidgetTree to a fresh UCanvasPanel named RootCanvas.
	 * Rejects /UIForgeStudio/ plugin assets unless bAllowPluginContent is explicitly true (editor authoring only).
	 */
	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Editor")
	static bool ResetWidgetBlueprintCanvas(UWidgetBlueprint* WidgetBP, bool bAllowPluginContent = false);

	/**
	 * Adds a single widget (image, border/panel, button, text, bar/progressbar, slider, checkbox, textinput/editabletextbox)
	 * directly to a mutable /Game/ WidgetBlueprint's RootCanvas with TopLeft anchor and explicit layout/defaults.
	 */
	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Editor")
	static UWidget* AddCanvasWidgetToBlueprint(
		UWidgetBlueprint* WidgetBP,
		FName WidgetName,
		const FString& Kind,
		FVector2D Position,
		FVector2D Size,
		int32 ZOrder = 0,
		FLinearColor Color = FLinearColor::White,
		const FString& TextValue = TEXT(""),
		int32 FontSize = 18,
		float NumericValue = 0.0f,
		bool bFlag = false,
		float CornerRadius = 0.0f,
		bool bAllowPluginContent = false);
};
