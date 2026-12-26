// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Containers/Array.h"
#include "Containers/Map.h"
#include "Math/Color.h"
#include "Math/Vector2D.h"
#include "UIForgeTypes.h"
#include "UObject/NameTypes.h"
#include "UObject/ObjectPtr.h"
#include "UIForgeTemplateWidget.generated.h"

class UCanvasPanel;
class USizeBox;
class UUIForgeController;
class UUIForgeThemeDataAsset;
class UWidget;

/**
 * Built-in ready-to-use 1600x900 game UI layout templates driven by UUIForgeThemeDataAsset.
 */
UENUM(BlueprintType)
enum class EUIForgeLayoutTemplate : uint8
{
	ActionRPGHUD,
	MainMenu,
	InventoryLoadout,
	VictoryLootModal
};

/**
 * Programmatic 1600x900 game UI layout template widget with live UIForgeController theme binding.
 * Supports instant runtime and editor preview switching across 4 production game UI screens.
 */
UCLASS(BlueprintType, Blueprintable)
class UIFORGESTUDIO_API UUIForgeTemplateWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Forge Template")
	EUIForgeLayoutTemplate TemplatePreset = EUIForgeLayoutTemplate::ActionRPGHUD;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Forge Template")
	TObjectPtr<UUIForgeThemeDataAsset> DefaultTheme = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "UI Forge Template")
	TObjectPtr<UUIForgeController> Controller = nullptr;

public:
	UFUNCTION(BlueprintCallable, Category = "UI Forge Template")
	void ApplyTemplateTheme(UUIForgeThemeDataAsset* InTheme);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Template")
	void SetTemplatePreset(EUIForgeLayoutTemplate NewPreset);

	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void SynchronizeProperties() override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	enum class ETemplateElementKind : uint8
	{
		Border,
		Button,
		ProgressBar,
		Image
	};

	struct FTemplateElementBinding
	{
		FName ElementName = NAME_None;
		TWeakObjectPtr<UWidget> TransformWidget;
		TWeakObjectPtr<UWidget> VisualWidget;
		TWeakObjectPtr<USizeBox> SizeBoxWidget;
	};

	struct FTemplateBoxConfig
	{
		FName Name = NAME_None;
		ETemplateElementKind Kind = ETemplateElementKind::Border;
		EUIForgeAnchorPreset Anchor = EUIForgeAnchorPreset::TopLeft;
		FVector2D Position = FVector2D::ZeroVector;
		FVector2D Size = FVector2D(100.0f, 100.0f);
		int32 ZOrder = 1;
		FString LabelText;
		FString BottomLabelText;
		int32 FontSize = 14;
		bool bBold = true;
		FLinearColor FallbackFill = FLinearColor(0.08f, 0.11f, 0.20f, 0.94f);
		FLinearColor FallbackStroke = FLinearColor(0.24f, 0.56f, 0.92f, 0.85f);
		FLinearColor TextColor = FLinearColor(0.97f, 0.98f, 1.0f, 1.0f);
		FLinearColor BottomTextColor = FLinearColor(0.84f, 0.90f, 0.98f, 1.0f);
		float FillPercent = -1.0f;
		bool bTopAlignLabel = false;
		bool bLeftAlignLabel = false;
		float CornerRadius = 10.0f;
		float BorderWidth = 1.6f;
		FMargin LabelPadding = FMargin(10.0f, 6.0f);
		FMargin BottomLabelPadding = FMargin(12.0f, 0.0f, 12.0f, 22.0f);
		int32 BottomFontSize = 13;
	};

	void BuildTemplateUI();
	void ClearTemplateCanvasChildren();
	void BuildActionRPGHUD();
	void BuildMainMenu();
	void BuildInventoryLoadout();
	void BuildVictoryLootModal();

	void AddTemplateBoxElement(const FTemplateBoxConfig& Config);
	void RegisterBindingsAndApplyBars();
	void ApplyDefaultBarProgress();
	void CleanupController();

private:
	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UUIForgeThemeDataAsset> ActiveThemeCache = nullptr;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> BuiltChildWidgets;

	TArray<FTemplateElementBinding> ElementBindings;
	TMap<FName, float> DefaultBarFillPercents;
	EUIForgeLayoutTemplate BuiltPreset = EUIForgeLayoutTemplate::ActionRPGHUD;
	bool bHasBuiltLayout = false;
};
