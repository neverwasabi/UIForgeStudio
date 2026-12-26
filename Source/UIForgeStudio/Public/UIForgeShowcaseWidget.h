// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Containers/Array.h"
#include "Containers/Map.h"
#include "Containers/UnrealString.h"
#include "Math/Color.h"
#include "Math/Vector2D.h"
#include "UObject/NameTypes.h"
#include "UObject/ObjectPtr.h"
#include "UIForgeShowcaseWidget.generated.h"

class UBorder;
class UButton;
class UImage;
class UProgressBar;
class UTextBlock;
class UUIForgeController;
class UUIForgeThemeDataAsset;
class UWidget;
class UWidgetSwitcher;

/**
 * Self-contained 5-Tab Interactive UI Material Lab Showcase demonstrating
 * live theme swapping across 7 themes, 2026 shaders, liquid/radial bars, RPG rarity gallery,
 * wave/motion FX speed controls, and live Canvas Slot positioning overrides.
 */
UCLASS(BlueprintType, Blueprintable)
class UIFORGESTUDIO_API UUIForgeShowcaseWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Forge Studio|Showcase")
	TObjectPtr<UUIForgeThemeDataAsset> PrimaryTheme = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Forge Studio|Showcase")
	TObjectPtr<UUIForgeThemeDataAsset> AlternateTheme = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Forge Studio|Showcase")
	TObjectPtr<UUIForgeThemeDataAsset> ThemeInfernoWave = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Forge Studio|Showcase")
	TObjectPtr<UUIForgeThemeDataAsset> ThemeRoyalMythic = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Forge Studio|Showcase")
	TObjectPtr<UUIForgeThemeDataAsset> ThemeFantasyRPG = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Forge Studio|Showcase")
	TObjectPtr<UUIForgeThemeDataAsset> ThemeArcadeFighter = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Forge Studio|Showcase")
	TObjectPtr<UUIForgeThemeDataAsset> ThemePureSprites9Slice = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "UI Forge Studio|Showcase")
	TObjectPtr<UUIForgeController> Controller = nullptr;

public:
	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Showcase")
	void SelectShowcaseTab(int32 TabIndex);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Showcase")
	void SelectThemeByIndex(int32 ThemeIndex);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Showcase")
	void ApplyPreviewTheme(UUIForgeThemeDataAsset* InTheme);

#if WITH_EDITOR
	virtual void SynchronizeProperties() override;
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildShowcaseLayout();
	UWidget* BuildTab0Buttons();
	UWidget* BuildTab1Bars();
	UWidget* BuildTab2CardsAndRarity();
	UWidget* BuildTab3WaveAndMotionFX();
	UWidget* BuildTab4PositioningLab();

	UButton* CreateShowcaseButton(FName WidgetName, const FString& LabelText, const FVector2D& MinSize, const FLinearColor& DefaultTint, int32 FontSize = 13);
	UWidget* CreateLabeledBar(FName BarName, const FString& LabelText, float InitialPercent, const FLinearColor& DefaultColor);
	UWidget* CreateCooldownRing(FName RingName, const FString& LabelText, float InitialPercent, const FLinearColor& DefaultColor);
	UBorder* CreateShowcaseCard(FName CardName, const FString& TitleText, const FString& BodyText, const FVector2D& CardSize, const FLinearColor& DefaultTint);
	UBorder* CreatePedestalFrame(FName FrameName, const FString& TitleText, const FString& SubtitleText, UWidget* InnerContent);

	void UpdateAllBarReadouts();
	void ApplyGlobalMotionSpeed(float SpeedMultiplier, bool bEnableAnim);
	void RefreshHeaderReadouts();
	void EnsureShowcaseBindings();
	void SyncControllerToShowcaseState();
	int32 ResolveThemeIndex(const UUIForgeThemeDataAsset* InTheme) const;

	UFUNCTION() void HandleThemeNeonClicked();
	UFUNCTION() void HandleThemeGlassClicked();
	UFUNCTION() void HandleThemeInfernoClicked();
	UFUNCTION() void HandleThemeMythicClicked();
	UFUNCTION() void HandleThemeFantasyClicked();
	UFUNCTION() void HandleThemeArcadeClicked();
	UFUNCTION() void HandleThemeSpritesClicked();
	UFUNCTION() void HandleGlobalSpeedClicked();

	UFUNCTION() void HandleLabTabButtonsClicked();
	UFUNCTION() void HandleLabTabBarsClicked();
	UFUNCTION() void HandleLabTabCardsClicked();
	UFUNCTION() void HandleLabTabMotionClicked();
	UFUNCTION() void HandleLabTabLayoutClicked();

	UFUNCTION() void HandleTestDamageClicked();
	UFUNCTION() void HandleAnimateBarsClicked();

	UFUNCTION() void HandleMotionSlowClicked();
	UFUNCTION() void HandleMotionNormalClicked();
	UFUNCTION() void HandleMotionFastClicked();
	UFUNCTION() void HandleMotionPauseClicked();

private:
	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> ShowcaseTabSwitcher = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ActiveThemeStatusText = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SpeedButtonLabel = nullptr;

	UPROPERTY(Transient) TObjectPtr<UButton> BtnThemeNeonRef = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnThemeGlassRef = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnThemeInfernoRef = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnThemeMythicRef = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnThemeFantasyRef = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnThemeArcadeRef = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnThemeSpritesRef = nullptr;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> ThemeButtons;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnGlobalSpeedRef = nullptr;

	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> LabTabButtons;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnTestDamageFlashRef = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnAnimateBarsRef = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnMotionSlowRef = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnMotionNormalRef = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnMotionFastRef = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> BtnMotionPauseRef = nullptr;

	UPROPERTY(Transient) TMap<FName, TObjectPtr<UProgressBar>> BarWidgets;
	UPROPERTY(Transient) TMap<FName, TObjectPtr<UTextBlock>> BarPercentTexts;
	UPROPERTY(Transient) TMap<FName, TObjectPtr<UImage>> RingWidgets;

	TMap<FName, FLinearColor> BarBaseColors;
	TMap<FName, float> BarSimulatedFlashes;
	TArray<FName> RegisteredLabNames;

	int32 ActiveTabIndex = 0;
	int32 ActiveThemeIndex = 0;
	float CurrentMotionSpeed = 1.0f;
	bool bMotionPaused = false;

	float LiquidHP = 0.84f;
	float ShieldEnergy = 0.68f;
	float PlasmaMana = 0.74f;
	float XPShimmer = 0.52f;
	float UltimateCooldown = 0.78f;
	float DashCooldown = 0.45f;
};
