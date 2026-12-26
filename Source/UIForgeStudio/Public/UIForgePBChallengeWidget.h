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
#include "UIForgePBChallengeWidget.generated.h"

class UButton;
class UCanvasPanel;
class UImage;
class USizeBox;
class UTextBlock;
class UUIForgeController;
class UUIForgeThemeDataAsset;
class UWidget;

/**
 * PunchBags Challenge target screen selector for Stage 1 Studio previews & Stage 2 live UI.
 */
UENUM(BlueprintType)
enum class EUIForgePBChallengeScreen : uint8
{
	MainScreen,
	InventoryStats
};

/**
 * Programmatic 1600x900 PunchBags high-craft challenge screen widget featuring overhanging crests,
 * 4-state layered PvE/PvP buttons, 9-slot paperdoll, stat diff tooltip, and 2x5 cyan backpack tray.
 */
UCLASS(BlueprintType, Blueprintable)
class UIFORGESTUDIO_API UUIForgePBChallengeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Forge PB Challenge")
	EUIForgePBChallengeScreen ActiveScreen = EUIForgePBChallengeScreen::InventoryStats;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Forge PB Challenge")
	TObjectPtr<UUIForgeThemeDataAsset> DefaultTheme = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "UI Forge PB Challenge")
	TObjectPtr<UUIForgeController> Controller = nullptr;

	/** When true, leaves the center 3D SK_MuscleMan stage transparent so the live 3D actor shines through. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Forge PB Challenge")
	bool bTransparentStageFor3D = false;

public:
	UFUNCTION(BlueprintCallable, Category = "UI Forge PB Challenge")
	void SetChallengeScreen(EUIForgePBChallengeScreen NewScreen);

	UFUNCTION(BlueprintCallable, Category = "UI Forge PB Challenge")
	void ApplyChallengeTheme(UUIForgeThemeDataAsset* InTheme);

	UFUNCTION(BlueprintCallable, Category = "UI Forge PB Challenge")
	void SetPvPButtonLocked(bool bLocked);

	UFUNCTION(BlueprintCallable, Category = "UI Forge PB Challenge")
	void SetModeButtonStatePreview(FName ElementName, float HoverAlpha, float PressAlpha, float LockAlpha, float SheenProgress);

	UFUNCTION(BlueprintCallable, Category = "UI Forge PB Challenge")
	void TickPreviewController(float DeltaTime);

	UFUNCTION(BlueprintPure, Category = "UI Forge PB Challenge")
	UButton* GetPvEButton() const { return PvEButton.Get(); }

	UFUNCTION(BlueprintPure, Category = "UI Forge PB Challenge")
	UButton* GetPvPButton() const { return PvPButton.Get(); }

	UFUNCTION(BlueprintPure, Category = "UI Forge PB Challenge")
	UButton* GetInventoryButton() const { return InventoryTabButton.Get(); }

	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void SynchronizeProperties() override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	struct FChallengeElementBinding
	{
		FName ElementName = NAME_None;
		TWeakObjectPtr<UWidget> TransformWidget;
		TWeakObjectPtr<UWidget> VisualWidget;
		TWeakObjectPtr<USizeBox> SizeBoxWidget;
	};

	void BuildChallengeUI();
	void ClearChallengeCanvasChildren();
	void BuildMainScreen();
	void BuildInventoryStatsScreen();

	void BuildArenaBackdrop();
	void AddPaperdollSlot(
		UCanvasPanel* ParentCanvas,
		FName SlotName,
		const FVector2D& Pos,
		const FVector2D& Size,
		const FLinearColor& FrameFill,
		const FLinearColor& FrameStroke,
		float BorderWidth,
		const FString& FallbackLabel,
		const FString& BadgeText,
		bool bAllowOverhang,
		bool bActiveGlow,
		bool bMythicNotch,
		bool bEmptySlot,
		int32 ZOrder,
		const TCHAR* ItemTextureName = nullptr);

	void AddBackpackCell(
		UCanvasPanel* ParentCanvas,
		int32 CellIndex,
		const FVector2D& Pos,
		const FVector2D& Size,
		const FLinearColor& FrameFill,
		const FLinearColor& FrameStroke,
		const FString& FallbackLabel,
		const FString& BadgeText,
		bool bEmptyCell,
		const TCHAR* ItemTextureName = nullptr);

	void AddStatRow(
		UCanvasPanel* ParentCanvas,
		FName IconElementName,
		const FLinearColor& IconBg,
		const FLinearColor& IconStroke,
		const FString& Label,
		const FString& Value,
		const FLinearColor& ValueColor,
		const FVector2D& Pos,
		float Width,
		float RowHeight);

	void RegisterBinding(FName ElementName, UWidget* TransformWidget, UWidget* VisualWidget = nullptr, USizeBox* SizeBoxWidget = nullptr);
	void RegisterBindingsAndApplyBars();
	void ApplyDefaultBarProgress();
	void UpdatePvPLockVisuals(float LockAlpha);
	void CleanupController();

private:
	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UUIForgeThemeDataAsset> ActiveThemeCache = nullptr;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> BuiltChildWidgets;

	TWeakObjectPtr<UButton> PvEButton;
	TWeakObjectPtr<UButton> PvPButton;
	TWeakObjectPtr<UButton> InventoryTabButton;
	TWeakObjectPtr<UImage> PvPChainsImage;
	TWeakObjectPtr<UImage> PvPPadlockImage;
	TWeakObjectPtr<UWidget> PvPRibbonContainer;
	TWeakObjectPtr<UTextBlock> PvPButtonLabel;
	TArray<TWeakObjectPtr<UWidget>> PvEInnerWidgets;
	TArray<TWeakObjectPtr<UWidget>> PvPInnerWidgets;

	TArray<FChallengeElementBinding> ElementBindings;
	TMap<FName, float> DefaultBarFillPercents;
	EUIForgePBChallengeScreen BuiltScreen = EUIForgePBChallengeScreen::InventoryStats;
	bool bBuiltTransparentStage = false;
	bool bIsPvPLocked = true;
	bool bHasBuiltLayout = false;
};
