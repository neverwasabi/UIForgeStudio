// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Delegates/Delegate.h"
#include "Engine/DataAsset.h"
#include "Layout/Margin.h"
#include "UIForgeTypes.h"
#include "UObject/NameTypes.h"
#include "UObject/ObjectPtr.h"
#include "UIForgeThemeDataAsset.generated.h"

class UMaterialInterface;
class UUIForgeThemeDataAsset;
struct FPropertyChangedChainEvent;
struct FPropertyChangedEvent;
class FTransactionObjectEvent;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnUIForgeThemeChanged, UUIForgeThemeDataAsset*);

/**
 * Primary Data Asset storing grouped UMG element styles, animation/juice parameters,
 * and fallback UI-domain materials for live theme swapping.
 */
UCLASS(BlueprintType)
class UIFORGESTUDIO_API UUIForgeThemeDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	FOnUIForgeThemeChanged OnThemeChanged;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "00. Theme Metadata",
		meta = (ToolTip = "Genre starter pack classification for filtering in UI Forge Studio."))
	EUIForgeGenrePack GenrePack = EUIForgeGenrePack::General;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "00. Theme Metadata",
		meta = (ToolTip = "Optional short rarity/tier badge displayed on the Theme Board (e.g. EPIC, MYTHIC, RARE, COMMON)."))
	FString DisplayBadge;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01. Theme Elements (Grouped by Screen)",
		meta = (TitleProperty = "GroupName",
			ToolTip = "Organized groups of widget element styles keyed by exact UMG widget name."))
	TArray<FUIForgeElementGroup> ScreenGroups;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Global Animation & Juice",
		meta = (ToolTip = "When enabled, elements with an IdleSprite/ActiveSprite render textures instead of procedural UI materials."))
	bool bPreferSpritesOverMaterials = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Global Animation & Juice",
		meta = (ToolTip = "Master switch for procedural UI shader animations (sets bEnableAnim on driven MaterialInstanceDynamics)."))
	bool bEnableMaterialAnimations = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Global Animation & Juice",
		meta = (EditCondition = "bEnableMaterialAnimations", ClampMin = "0.0", ClampMax = "4.0",
			ToolTip = "Global speed multiplier applied to all procedural UI shader animations."))
	float GlobalAnimSpeed = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Global Animation & Juice",
		meta = (ToolTip = "Enables smooth hover/press scale juice and Hover/Pressed shader blending across bound controls."))
	bool bEnableHoverPressJuice = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Global Animation & Juice",
		meta = (EditCondition = "bEnableHoverPressJuice", ClampMin = "0.85", ClampMax = "1.35",
			ToolTip = "Default hover scale multiplier for buttons unless overridden per element."))
	float DefaultHoverScale = 1.055f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Global Animation & Juice",
		meta = (EditCondition = "bEnableHoverPressJuice", ClampMin = "0.65", ClampMax = "1.05",
			ToolTip = "Default pressed scale multiplier for buttons unless overridden per element."))
	float DefaultPressScale = 0.93f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Global Animation & Juice",
		meta = (EditCondition = "bEnableHoverPressJuice", ClampMin = "1.0", ClampMax = "60.0",
			ToolTip = "Interpolation speed for hover/press scale and shader parameter blending."))
	float JuiceInterpSpeed = 16.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Global Animation & Juice",
		meta = (ToolTip = "Normalized 0..1 UV-space 9-slice margin used when an element has bUse9Slice and bUseGlobalSliceMargin enabled."))
	FMargin Default9SliceMargin = FMargin(0.14f, 0.22f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Theme Palette & Fallbacks",
		meta = (ToolTip = "Fallback MD_UI material applied to styled UButton widgets that have no IdleMaterial or IdleSprite assigned."))
	TObjectPtr<UMaterialInterface> DefaultButtonMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Theme Palette & Fallbacks",
		meta = (ToolTip = "Fallback MD_UI material applied to styled UBorder/UImage widgets that have no IdleMaterial or IdleSprite assigned."))
	TObjectPtr<UMaterialInterface> DefaultCardMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Theme Palette & Fallbacks",
		meta = (ToolTip = "Fallback MD_UI material applied to styled UProgressBar widgets that have no IdleMaterial or IdleSprite assigned."))
	TObjectPtr<UMaterialInterface> DefaultProgressBarMaterial = nullptr;

public:
	const FUIForgeElementStyle* FindElementStyle(FName ElementName) const;
	FUIForgeElementStyle* FindElementStyleMutable(FName ElementName);
	FUIForgeElementStyle* FindOrAddElementStyle(FName GroupName, FName ElementName);

	UFUNCTION(BlueprintPure, Category = "UI Forge Studio")
	static bool IsValidUIMaterial(const UMaterialInterface* Candidate);

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio")
	void GetAllElementNames(TArray<FName>& OutNames) const;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent) override;
	virtual void PostTransacted(const FTransactionObjectEvent& TransactionEvent) override;
#endif

private:
#if WITH_EDITORONLY_DATA
	bool bSuppressEditorChangeBroadcast = false;
#endif
};
