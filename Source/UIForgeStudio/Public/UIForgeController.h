// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Map.h"
#include "Delegates/IDelegateInstance.h"
#include "Math/Color.h"
#include "Math/Vector2D.h"
#include "Tickable.h"
#include "UIForgeTypes.h"
#include "UObject/NameTypes.h"
#include "UObject/Object.h"
#include "UObject/ObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "UIForgeController.generated.h"

class UAudioComponent;
class UImage;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USizeBox;
class USoundBase;
class UTexture2D;
class UUIForgeThemeDataAsset;
class UUserWidget;
class UWidget;
class UWorld;

DECLARE_DELEGATE_ThreeParams(FUIForgeEditorPreviewSoundDelegate, USoundBase*, float /*Volume*/, float /*Pitch*/);

/**
 * Runtime controller binding a UUserWidget's named controls to a UUIForgeThemeDataAsset.
 * Supports live theme swapping, MID parameter updates, 9-slice sprite brushes, and smooth hover/press juice.
 */
UCLASS(BlueprintType)
class UIFORGESTUDIO_API UUIForgeController : public UObject, public FTickableGameObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void InitializeAndBindWidget(UUserWidget* TargetWidget, UUIForgeThemeDataAsset* InTheme, bool bAutoDiscoverNamedWidgets = true);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void RegisterWidgetElement(FName ElementName, UWidget* TransformWidget, UWidget* VisualWidget = nullptr, USizeBox* SizeBoxWidget = nullptr);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void SwapTheme(UUIForgeThemeDataAsset* NewTheme);

	UFUNCTION(BlueprintCallable, Category = "UIForge|Projects")
	bool SwapThemeByName(const TMap<FName, UUIForgeThemeDataAsset*>& VariantThemes);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void RefreshAllElements();

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void RefreshElement(FName ElementName);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void SetElementActiveState(FName ElementName, bool bActive);

	UFUNCTION(BlueprintPure, Category = "UI Forge Studio")
	bool IsElementActiveState(FName ElementName) const;

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void SetElementLockedState(FName ElementName, bool bLocked);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void ClearElementLockedStateOverride(FName ElementName);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void SetElementManualStates(FName ElementName, float HoverAlpha, float PressAlpha, float LockAlpha, float SheenProgress = -1.0f);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void ClearElementManualStates(FName ElementName);

	UFUNCTION(BlueprintCallable, Category = "UIForge|State")
	void ClearAllElementManualStates();

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void SetBarProgress(FName ElementName, float Percent, float DamageFlash = 0.0f);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void SetElementMaterialScalar(FName ElementName, FName ParamName, float Value);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void SetElementMaterialColor(FName ElementName, FName ParamName, FLinearColor Value);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void Unbind();

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Audio")
	void PlayScreenOpenSound() const;

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Audio")
	void PlayScreenCloseSound() const;

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Audio")
	void StartScreenMusic();

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Audio")
	void StopScreenMusic(bool bImmediate = false);

	/** Editor-only hook registered by UIForgeStudioEditor so live TEST mode clicks audition audio without UnrealEd in Runtime. */
	static void SetEditorPreviewSoundHandler(FUIForgeEditorPreviewSoundDelegate InHandler);
	static void ClearEditorPreviewSoundHandler();
	void SetAllowEditorAudioPreview(bool bAllow) { bAllowEditorAudioPreview = bAllow; }

	UFUNCTION(BlueprintPure, Category = "UI Forge Studio")
	UUIForgeThemeDataAsset* GetActiveTheme() const { return ActiveTheme; }

	/** Shared transform-target rule used identically by controller discovery, canvas overlay hit-testing, and editor registration. */
	static UWidget* ResolveTransformTarget(UWidget* ChildWidget, USizeBox*& OutSizeBox);

	// Helpers: Pixel 9-slice, Unified Procedural FX, Pseudo-Loc & Colorblind Preview
	static void ApplyNineSlicePixels(FSlateBrush& Brush, UTexture2D* Texture, float LeftPx, float TopPx, float RightPx, float BottomPx);

	static FMargin ComputeEffectiveNineSliceBorderPx(
		const UTexture2D* SpriteTex,
		const FVector2D& TargetWidgetSize,
		const FUIForgeElementStyle& Style,
		const FMargin& Default9SliceMargin);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|FX")
	static void ApplyProceduralFX(UMaterialInstanceDynamic* MID, const FUIFProceduralFXParams& FX);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Accessibility")
	void SetPseudoLocEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "UI Forge Studio|Accessibility")
	bool IsPseudoLocEnabled() const { return bPseudoLocEnabled; }

	UFUNCTION(BlueprintPure, Category = "UI Forge Studio|Accessibility")
	bool GetElementBaseText(FName ElementName, FText& OutText) const;

	UFUNCTION(BlueprintPure, Category = "UI Forge Studio|Accessibility")
	static FText BuildPseudoLocalizedText(const FText& SourceText);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|Accessibility")
	void SetColorblindMode(EUIForgeColorblindMode Mode);

	UFUNCTION(BlueprintPure, Category = "UI Forge Studio|Accessibility")
	EUIForgeColorblindMode GetColorblindMode() const { return ColorblindMode; }

	UFUNCTION(BlueprintPure, Category = "UI Forge Studio|Accessibility")
	static FLinearColor SimulateColorblind(const FLinearColor& InColor, EUIForgeColorblindMode Mode);

	//~ Begin FTickableGameObject Interface
	virtual void Tick(float DeltaTime) override;
	virtual ETickableTickType GetTickableTickType() const override;
	virtual bool IsTickable() const override;
	virtual bool IsTickableInEditor() const override { return false; }
	virtual bool IsTickableWhenPaused() const override { return false; }
	virtual UWorld* GetTickableGameObjectWorld() const override;
	virtual TStatId GetStatId() const override;
	//~ End FTickableGameObject Interface

	virtual void BeginDestroy() override;

	/** Internal per-overlay render-state cache used to avoid redundant Tick() MID and slot setter calls. */
	struct FUIForgeOverlayRenderCache
	{
		bool bHasImageState = false;
		ESlateVisibility LastVisibility = ESlateVisibility::Visible;
		FVector2D LastPivot = FVector2D(0.5f, 0.5f);
		FVector2D LastScale = FVector2D(1.0f, 1.0f);
		FVector2D LastTranslation = FVector2D::ZeroVector;
		float LastAngle = 0.0f;
		float LastOpacity = 1.0f;

		bool bHasMIDParams = false;
		float LastEnableAnim = -1.0f;
		float LastAnimSpeed = -1.0f;
		float LastSheen = -1.0f;
		float LastHover = -1.0f;
		float LastPress = -1.0f;
		float LastIntensity = -1.0f;
		float LastWaveAmp = -1.0f;

		bool bHasOverlayParams = false;
		FLinearColor LastOverlayColor = FLinearColor::Transparent;
		float LastOverlaySpeed = -1.0f;
		float LastOverlayIntensity = -1.0f;
		float LastOverlayOpacity = -1.0f;
		float LastOverlayScale = -1.0f;
		float LastOverlayFeather = -1.0f;
		float LastOverlayCornerRadius = -1.0f;
		float LastOverlayAspectRatio = -1.0f;
	};

private:
	void CaptureBaseState(FUIForgeRegisteredWidget& Entry);
	void RestoreBaseState(FUIForgeRegisteredWidget& Entry);
	void ResetElementJuiceAndMID(FName ElementName, FUIForgeRegisteredWidget& Entry);
	void ApplyStyleToElement(FUIForgeRegisteredWidget& Entry, const FUIForgeElementStyle& Style);
	UMaterialInstanceDynamic* GetOrCreateElementMID(FName ElementName, UMaterialInterface* SourceMaterial);
	UMaterialInstanceDynamic* GetOrCreateMIDInMap(TMap<FName, TObjectPtr<UMaterialInstanceDynamic>>& TargetMap, FName ElementName, UMaterialInterface* SourceMaterial);
	void ConfigureMIDParameters(UMaterialInstanceDynamic* MID, const FUIForgeRegisteredWidget& Entry, const FUIForgeElementStyle& Style, const FLinearColor& SafeTintColor, UTexture2D* ChosenSprite, float HoverVal, float PressedVal, float LockVal, float SheenVal) const;
	void RemoveElementMIDs(FName ElementName);
	void EmptyAllMIDs();
	void SyncFXLayersForElement(FUIForgeRegisteredWidget& Entry, const FUIForgeElementStyle& Style);
	void RemoveElementFXLayers(FName ElementName);
	void EmptyAllFXLayers();
	void SyncSliderLiveState(FUIForgeRegisteredWidget& Entry, const FUIForgeElementStyle& Style, bool bForceUpdate);
	void RemoveSliderFillImage(FName ElementName);
	void EmptyAllSliderFillImages();
	void SyncElementClipping(FUIForgeRegisteredWidget& Entry, const FUIForgeElementStyle& Style, const FVector2D& SafeOffset);
	void AcquireParentUnclip(FUIForgeRegisteredWidget& Entry, UWidget* ParentWidget, TArray<TWeakObjectPtr<UWidget>>& DesiredParents);
	void RestoreElementClipping(FUIForgeRegisteredWidget& Entry);
	void ApplyBrushToVisualWidget(
		UWidget* VisualWidget,
		const FSlateBrush& Brush,
		const FLinearColor& TintColor,
		bool bKeepBaseDisabledDimming,
		const FSlateBrush* HoveredBrushOverride = nullptr,
		const FSlateBrush* PressedBrushOverride = nullptr,
		const FMargin* BasePressedPadding = nullptr);
	UMaterialInterface* ResolveFallbackMaterial(const UWidget* VisualWidget) const;
	void HandleThemeChanged(UUIForgeThemeDataAsset* ChangedTheme);
	void DiscoverNamedWidgets();
	void PlayElementSound(USoundBase* Sound, bool bApplyJitter = true) const;

private:
	UPROPERTY(Transient)
	TObjectPtr<UUIForgeThemeDataAsset> ActiveTheme = nullptr;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> ActiveMIDs;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> HoveredMIDs;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> PressedMIDs;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UImage>> ActiveFXLayerImages;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UImage>> ActiveSliderFillImages;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UImage>> ActiveSliderTrackImages;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UImage>> ActiveSliderThumbImages;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveScreenMusicComponent = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> ActiveScreenMusicAsset = nullptr;

	bool bAllowEditorAudioPreview = false;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> ActiveFXLayerMIDs;

	TMap<FName, TArray<FName>> ElementFXLayerKeys;
	TMap<FName, FUIForgeOverlayRenderCache> OverlayRenderCaches;

	struct FUIForgeClipRestoreInfo
	{
		EWidgetClipping OriginalClipping = EWidgetClipping::Inherit;
		int32 RefCount = 0;
	};
	TMap<TWeakObjectPtr<UWidget>, FUIForgeClipRestoreInfo> SharedParentClipRefCounts;

	UPROPERTY(Transient)
	TMap<FName, FUIForgeRegisteredWidget> RegisteredElements;

	TWeakObjectPtr<UUserWidget> BoundWidget;
	FDelegateHandle ThemeChangedHandle;
	bool bRootNeedsHiddenReset = false;
	bool bPseudoLocEnabled = false;
	EUIForgeColorblindMode ColorblindMode = EUIForgeColorblindMode::Normal;
};
