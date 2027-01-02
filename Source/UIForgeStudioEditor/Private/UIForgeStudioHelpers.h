// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Math/Color.h"
#include "Math/Vector2D.h"
#include "UIForgeTypes.h"
#include "UObject/NameTypes.h"

class UMaterialInterface;
class UTexture2D;
class UUIForgeThemeDataAsset;
class UUserWidget;
class UWidgetBlueprint;
class UWidgetTree;

/**
 * WCAG 2.1 contrast analysis result for a UTextBlock widget element.
 */
struct FUIForgeContrastResult
{
	FName ElementName = NAME_None;
	FLinearColor TextColor = FLinearColor::White;
	FLinearColor EstimatedBgColor = FLinearColor(0.05f, 0.08f, 0.14f, 1.0f);
	float FontSize = 16.0f;
	float ContrastRatio = 21.0f;
	float RequiredRatio = 4.5f;
	bool bHasOutline = false;
	bool bHasFXGlowBump = false;
	bool bIsLowContrast = false;
	FString Summary;
};

/**
 * Static WCAG 2.1 luminance & contrast analyzer + one-click auto-outline legibility fixer.
 */
struct FUIForgeContrastAnalyzer
{
	static float ComputeRelativeLuminance(const FLinearColor& Color);
	static float ComputeContrastRatio(const FLinearColor& Foreground, const FLinearColor& Background);

	static FUIForgeContrastResult AnalyzeTextElement(
		FName ElementName,
		const UUIForgeThemeDataAsset* Theme,
		const UWidgetTree* LiveWidgetTree = nullptr);

	static void AnalyzeAllTextElements(
		const UUIForgeThemeDataAsset* Theme,
		const UWidgetTree* LiveWidgetTree,
		TArray<FUIForgeContrastResult>& OutResults,
		int32& OutLowContrastCount);

	static bool ApplyAutoOutlineFix(
		UUIForgeThemeDataAsset* Theme,
		FName ElementName,
		const FUIForgeContrastResult& Result,
		bool bBroadcast = true);
};

/**
 * Binding status reported by FUIForgeBindingAnalyzer.
 */
enum class EUIForgeBindingStatus : uint8
{
	Bound,
	Partial,
	Unbound
};

struct FUIForgeBindingReport
{
	EUIForgeBindingStatus Status = EUIForgeBindingStatus::Unbound;
	bool bHasControllerReference = false;
	int32 MappedCount = 0;
	int32 TotalLeafCount = 0;
	TArray<FName> UnmappedWidgetNames;
	FString SummaryText;
};

/**
 * Single item inside the Pro UI Checklist report.
 */
struct FUIForgeChecklistItem
{
	bool bPassed = false;
	FString Title;
	FString Detail;
	TArray<FName> OffendingElements;
};

/**
 * 7-point mobile & accessibility quality audit for the active screen/theme.
 */
struct FUIForgeProChecklistReport
{
	int32 PassCount = 0;
	int32 TotalChecks = 7;
	TArray<FUIForgeChecklistItem> Items;
};

/**
 * Analyzes grid alignment, SafeZone root, 48x48px touch targets, FX text outlines,
 * WCAG contrast, controller binding, and center-pivot discipline.
 */
struct FUIForgeProChecklistAnalyzer
{
	static FUIForgeProChecklistReport Analyze(
		const UWidgetBlueprint* WidgetBP,
		const UWidgetTree* LiveWidgetTree,
		const UUIForgeThemeDataAsset* Theme,
		const TMap<FName, FVector2D>* LiveButtonSizes = nullptr);

	/**
	 * Safely wraps WidgetBP->WidgetTree->RootWidget inside a USafeZone inside an FScopedTransaction.
	 * Idempotent: returns true with "Already wrapped in SafeZone" if root is already a USafeZone.
	 */
	static bool WrapWidgetBlueprintRootInSafeZone(UWidgetBlueprint* WidgetBP, FString& OutMessage);
};

/**
 * Inspects active UWidgetBlueprint + UUIForgeThemeDataAsset to guide beginners on binding state.
 */
struct FUIForgeBindingAnalyzer
{
	static FUIForgeBindingReport Analyze(
		const UWidgetBlueprint* WidgetBP,
		const UWidgetTree* LiveWidgetTree,
		const UUIForgeThemeDataAsset* Theme);
};

/**
 * Quick Swap animation/material preset definition shared between Studio UI and AI Bridge API.
 */
struct FUIForgeQuickPreset
{
	FName PresetId = NAME_None;
	FText DisplayName;
	FText Description;
	FLinearColor AccentColor = FLinearColor::White;
};

/**
 * Stackable FX layer preset definition used by the "+ Add FX Layer" menu.
 */
struct FUIForgeFXLayerPreset
{
	FName PresetId = NAME_None;
	FText DisplayName;
	FText Description;
	EUIForgeFXLayerType LayerType = EUIForgeFXLayerType::MaterialOverlay;
	EUIForgeFXBlendMode BlendMode = EUIForgeFXBlendMode::Additive;
	const TCHAR* MaterialPath = nullptr;
	const TCHAR* SpritePath = nullptr;
	float Opacity = 0.65f;
	float Speed = 1.0f;
	float Intensity = 1.0f;
	FLinearColor TintColor = FLinearColor::White;
	int32 ZOffset = 1;
};

/**
 * Adaptive Overlay & Aura FX shader preset definition under /UIForgeStudio/Materials/Overlays/.
 */
struct FUIForgeOverlayPresetInfo
{
	FName PresetId;
	FString DisplayName;
	FString Description;
	FString MaterialPath;
	FLinearColor DefaultColor = FLinearColor(1.0f, 0.82f, 0.35f, 1.0f);
	FVector2D DefaultPadding = FVector2D(24.0f, 24.0f);
	float DefaultSpeed = 1.0f;
	float DefaultIntensity = 1.0f;
	float DefaultScale = 1.0f;
	float DefaultFeather = 0.35f;
	float DefaultOpacity = 0.85f;
};

/**
 * Custom AI-generated or user-saved Overlay & Aura FX shader preset definition.
 */
struct FUIForgeCustomOverlayPreset
{
	FName PresetId;
	FString DisplayName;
	FString Description;
	FString Prompt;
	FString MaterialPath; // must start with /UIForgeStudio/Materials/Overlays/ or /UIForgeStudio/Materials/ or /Game/
	FLinearColor Color = FLinearColor(1.0f, 0.82f, 0.35f, 1.0f);
	FVector2D Padding = FVector2D(24.0f, 24.0f);
	float Speed = 1.0f;
	float Intensity = 1.0f;
	float Opacity = 0.85f;
	float Scale = 1.0f;
	float Feather = 0.35f;
	float CornerRadius = 0.0f;
	int32 ZOffset = -1; // -1 behind widget, +1 in front
};

/**
 * Genre starter pack card linking templates/demo themes in the Templates tab.
 */
struct FUIForgeGenrePackInfo
{
	EUIForgeGenrePack Genre = EUIForgeGenrePack::General;
	FText Title;
	FText Subtitle;
	FString BadgeText;
	FLinearColor AccentColor = FLinearColor::White;
	TArray<FString> ThemeAssetPaths;
};

/**
 * Discovered UI Project folder metadata under /Game/UI/<Name> or the built-in read-only Sample Project.
 */
struct FUIForgeProjectInfo
{
	FString Name;
	FString RootPath;
	bool bIsBuiltInSample = false;
	TArray<FString> ScreenWBPs;
	TArray<FString> DefaultThemes;
	TArray<FString> VariantNames;
};

/**
 * Scope for runtime AssetRegistry material/sprite discovery inside UI Forge Studio.
 * Zero hard /Game/ dependencies — /Game is only scanned dynamically when requested by the user.
 */
enum class EUIForgeAssetScope : uint8
{
	Plugin,
	Project,
	All
};

/**
 * Shared preset catalog, asset discovery (plugin / project / all), and safe naming helpers.
 */
struct FUIForgePresetCatalog
{
	static const TArray<FUIForgeQuickPreset>& GetQuickPresets();
	static const TArray<FUIForgeFXLayerPreset>& GetFXLayerPresets();
	static const TArray<FUIForgeOverlayPresetInfo>& GetOverlayFXPresets();
	static const TArray<FUIForgeGenrePackInfo>& GetGenrePacks();

	static bool ApplyQuickPresetToStyle(FUIForgeElementStyle& Style, FName PresetId, FString& OutSummary, bool bClearMaterials = false);
	static bool ApplyOverlayFXPresetToStyle(FUIForgeElementStyle& Style, const FName& PresetId);
	static bool ApplyTopNav5x2PresetToStyle(FUIForgeElementStyle& Style, FString& OutSummary);
	static int32 AutoFillButtonStateSpritesFromFolder(FUIForgeElementStyle& Style, FString& OutSummary);
	static bool BuildFXLayerFromPreset(FName PresetId, FUIForgeFXLayer& OutLayer);

	/** Computes the PositionOffset that keeps a widget visually pinned at CurrentTopLeft under a new anchor preset. */
	static FVector2D ComputeCompensatedAnchorOffset(
		const FVector2D& CanvasSize,
		const FVector2D& CurrentTopLeft,
		const FVector2D& WidgetSize,
		EUIForgeAnchorPreset NewPreset,
		const FVector2D& BaseCanvasPos);

	// Custom Agent Motion Presets (persisted at Saved/UIForgeStudio/CustomMotionPresets.json)
	static FString GetCustomMotionPresetsFilePath();
	static bool LoadCustomMotionPresets(TArray<FUIForgeCustomMotionRecipe>& OutPresets);
	static bool SaveCustomMotionPresets(const TArray<FUIForgeCustomMotionRecipe>& Presets, FString& OutError);
	static bool UpsertCustomMotionPresets(const TArray<FUIForgeCustomMotionRecipe>& Incoming, int32& OutAdded, int32& OutUpdated, FString& OutError);
	static bool DeleteCustomMotionPreset(FName PresetId, FString& OutError);
	static bool ClearCustomMotionPresets(FString& OutError);
	static bool ParseCustomMotionPresetsJson(const FString& JsonText, TArray<FUIForgeCustomMotionRecipe>& OutPresets, FString& OutError, bool bAllowEmpty = false);
	static FString SerializeCustomMotionPresetsJson(const TArray<FUIForgeCustomMotionRecipe>& Presets);
	static FString BuildMotionAgentPrompt(const FString& UserRequest, int32 Count = 3);
	static void GenerateLocalMotionPresets(const FString& UserPrompt, int32 Count, TArray<FUIForgeCustomMotionRecipe>& OutPresets);
	static bool ApplyCustomMotionPresetToStyle(FUIForgeElementStyle& Style, const FUIForgeCustomMotionRecipe& Recipe);

	// Custom Agent Overlay & Aura Presets (persisted at Saved/UIForgeStudio/CustomOverlayPresets.json)
	static FString GetCustomOverlayPresetsFilePath();
	static bool LoadCustomOverlayPresets(TArray<FUIForgeCustomOverlayPreset>& OutPresets);
	static bool SaveCustomOverlayPresets(const TArray<FUIForgeCustomOverlayPreset>& Presets, FString& OutError);
	static bool UpsertCustomOverlayPresets(const TArray<FUIForgeCustomOverlayPreset>& Incoming, int32& OutAdded, int32& OutUpdated, FString& OutError);
	static bool DeleteCustomOverlayPreset(FName PresetId, FString& OutError);
	static bool ClearCustomOverlayPresets(FString& OutError);
	static bool ParseCustomOverlayPresetsJson(const FString& JsonText, TArray<FUIForgeCustomOverlayPreset>& OutPresets, FString& OutError, bool bAllowEmpty = false, bool bValidateMaterialAsset = true);
	static FString SerializeCustomOverlayPresetsJson(const TArray<FUIForgeCustomOverlayPreset>& Presets);
	static FString BuildOverlayAgentPrompt(const FString& UserPrompt, int32 Count = 3);
	static void GenerateLocalOverlayPresets(const FString& UserPrompt, int32 Count, TArray<FUIForgeCustomOverlayPreset>& OutPresets);
	static bool ApplyCustomOverlayPresetToStyle(FUIForgeElementStyle& Style, const FUIForgeCustomOverlayPreset& Preset);

	static FString MotionWaveToString(EUIForgeMotionWave Wave);
	static bool StringToMotionWave(const FString& InStr, EUIForgeMotionWave& OutWave);
	static FString MotionChannelToString(EUIForgeMotionChannel Channel);
	static bool StringToMotionChannel(const FString& InStr, EUIForgeMotionChannel& OutChannel);

	// UI Project Folder & Theme Variant Pack Helpers
	static const FString& GetBuiltInSampleProjectRoot();
	static void GetBuiltInSampleHierarchy(TArray<struct FUIForgeScreenHierarchyEntry>& OutEntries);
	static bool CloneBuiltInSampleProjectToGame(const FString& DestProjectName, FString& OutRootPath, FString& OutError);
	static void ListUIProjects(TArray<FUIForgeProjectInfo>& OutProjects);
	static bool CreateUIProject(const FString& ProjectName, FString& OutRootPath, FString& OutError);
	static void ListProjectThemes(const FString& ProjectRootPath, const FString& VariantName, TArray<FString>& OutThemePaths);
	static bool DuplicateProjectAsVariant(const FString& ProjectRootPath, const FString& VariantName, int32& OutCopiedCount, FString& OutVariantFolder, FString& OutError);

	static bool IsWindowsReservedName(const FString& Segment);
	static FString SanitizeSafePackageName(const FString& RawName, const FString& Fallback = TEXT("MyUITheme"));
	static bool IsSafeUserPackageFolder(const FString& RawFolder, FString& OutNormalizedFolder);

	static FString GenreToString(EUIForgeGenrePack Genre);
	static FString GenrePackToEnumString(EUIForgeGenrePack Genre);
	static bool StringToGenrePack(const FString& InStr, EUIForgeGenrePack& OutGenre);
	static FString FXLayerTypeToString(EUIForgeFXLayerType Type);
	static bool StringToFXLayerType(const FString& InStr, EUIForgeFXLayerType& OutType);
	static FString FXBlendModeToString(EUIForgeFXBlendMode Mode);
	static bool StringToFXBlendMode(const FString& InStr, EUIForgeFXBlendMode& OutMode);
	static FString ColorblindModeToString(EUIForgeColorblindMode Mode);
	static bool StringToColorblindMode(const FString& InStr, EUIForgeColorblindMode& OutMode);
	static FLinearColor SimulateColorblind(const FLinearColor& InColor, EUIForgeColorblindMode Mode);

	static void DiscoverMaterialsByScope(EUIForgeAssetScope Scope, TArray<FString>& OutObjectPaths, int32 MaxCount = 1024);
	static void DiscoverTexturesByScope(EUIForgeAssetScope Scope, TArray<FString>& OutObjectPaths, int32 MaxCount = 1024);
	static void DiscoverPluginMaterials(TArray<FString>& OutObjectPaths);
	static void DiscoverPluginTextures(TArray<FString>& OutObjectPaths);
};
