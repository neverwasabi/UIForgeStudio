// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Delegates/IDelegateInstance.h"
#include "Layout/Visibility.h"
#include "Styling/SlateColor.h"
#include "SUIForgeCanvasOverlay.h"
#include "UIForgeStudioHelpers.h"
#include "UIForgeTypes.h"
#include "UObject/GCObject.h"
#include "UObject/ObjectPtr.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class FScopedTransaction;
class IDetailsView;
class SBox;
class SButton;
template <typename OptionType> class SComboBox;
class SExpandableArea;
class SSplitter;
class SVerticalBox;
class SWrapBox;
class UClass;
class UMaterialInstanceDynamic;
class UUIForgeController;
class UUIForgeMCPEditorSubsystem;
class UUIForgeThemeDataAsset;
class USoundBase;
class UUserWidget;
class UWidgetBlueprint;
class UWidgetTree;
class UWorld;
enum class EUIForgeLayoutTemplate : uint8;
struct FAssetData;
struct FSlateBrush;

/**
 * Active screen/preset mode inside UI Forge Studio (kept for backwards compatibility with module open helpers).
 */
enum class EUIForgeStudioMode : uint8
{
	MaterialLab,
	ActionRPGHUD,
	MainMenu,
	InventoryLoadout,
	VictoryLootModal,
	ThemeBoard
};

/**
 * Left drawer mode inside UI Forge Studio v2.9.0 Always-Live Single Workspace.
 * Switching drawers swaps ONLY the left drawer — the center 1600x900 canvas never disappears.
 */
enum class EUIForgeDrawerTab : uint8
{
	Elements,
	Materials,
	Presets,
	Themes, // Backs the "PROJECTS" tab (index 0 in left drawer switcher).
	AI
};

/**
 * Live element state preview tabs inside the right-hand Inspector.
 */
enum class EUIForgePreviewState : uint8
{
	Idle,
	Hover,
	Pressed,
	Disabled
};

/**
 * Session snapshot used by Before/After toggle, Reset, and per-element Revert.
 * Stores both flat element lookup AND full ScreenGroups layout so added/deleted entries restore cleanly.
 */
struct FUIForgeSessionSnapshot
{
	TMap<FName, FUIForgeElementStyle> Elements;
	TArray<FUIForgeElementGroup> FullGroups;
	bool bValid = false;
};

/**
 * Widget types supported by the ELEMENTS drawer "+ Add" builder strip.
 */
enum class EUIForgeAddWidgetKind : uint8
{
	Panel,
	Button,
	Text,
	Image,
	Bar,
	Overlay,
	HorizontalBox,
	VerticalBox,
	SizeBox,
	ScrollBox,
	Slider,
	CheckBox,
	TextInput
};

/**
 * UI Forge Studio v2.9.0 — Always-Live Single Workspace.
 * Permanent 3-pane layout (Left Drawer + Always-Live 1600x900 Canvas + Spacious Readable Inspector).
 */
class SUIForgeThemePreviewTab : public SCompoundWidget, public FGCObject
{
public:
	SLATE_BEGIN_ARGS(SUIForgeThemePreviewTab)
		: _InitialTheme(nullptr)
	{}
		SLATE_ARGUMENT(UUIForgeThemeDataAsset*, InitialTheme)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SUIForgeThemePreviewTab() override;

	void SetTheme(UUIForgeThemeDataAsset* InTheme);
	void RefreshPreview();
	void ResetToShowcase();
	void SetStudioMode(EUIForgeStudioMode NewMode);
	void SetActiveDrawer(EUIForgeDrawerTab NewDrawer);

	//~ Begin SWidget Interface
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	//~ End SWidget Interface

	//~ Begin FGCObject Interface
	virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
	virtual FString GetReferencerName() const override { return TEXT("SUIForgeThemePreviewTab"); }
	//~ End FGCObject Interface

private:
	// Permanent workspace builders
	TSharedRef<SWidget> BuildTopBar();
	TSharedRef<SWidget> BuildLeftDrawerPane();
	TSharedRef<SWidget> BuildCenterCanvasPane();
	TSharedRef<SWidget> BuildRightInspectorPane();
	TSharedRef<SWidget> BuildScreenQuickStrip();

	// Left drawer content builders
	TSharedRef<SWidget> BuildElementsDrawer();
	TSharedRef<SWidget> BuildMaterialsDrawer();
	TSharedRef<SWidget> BuildPresetsDrawer();
	TSharedRef<SWidget> BuildThemesDrawer();
	TSharedRef<SWidget> BuildAIDrawer();

	// Live data refreshes
	void RebuildActiveDrawer();
	void RebuildWorkspaceRoot();
	void ToggleLightDarkTheme();
	void SetCanvasZoom(float NewZoom, bool bPersist = true);
	void ResetCanvasZoomAndPan();
	void PanCanvasBy(const FVector2D& DeltaScreenPx);
	void OpenOverlayColorPicker(int32 LayerIndex);
	FReply HandleAddOverlayFXPreset(FName PresetId);
	void RebuildPreviewWidget();
	void ClearPreviewWidget();
	void ClearThemeBoardResources();
	void ClearMaterialCarouselResources();
	void OpenThemeSheetPreview(UUIForgeThemeDataAsset* SheetTheme);
	void CloseThemeSheetPreview();
	TSharedRef<SWidget> BuildThemeSheetPreviewWidget(UUIForgeThemeDataAsset* SheetTheme);
	void RebuildWidgetTreeList();
	void RebuildSelectedElementInspector();
	void BuildInspectorTextTypographyRows(
		TSharedRef<SVerticalBox> TextCardBody,
		TWeakPtr<SUIForgeThemePreviewTab> WeakSelf,
		const FUIForgeElementStyle* Style);
	void BuildInspectorQuickSwapSection(
		const TWeakPtr<SUIForgeThemePreviewTab>& WeakSelf,
		const FUIForgeElementStyle* Style,
		bool bShowQuickSwapCard,
		bool bSelIsImageOrBorder,
		bool bSelHasLegacyBtnSprites,
		bool bShowBtnStatesCard);
	void BuildInspectorMoveResizeSection(
		const TWeakPtr<SUIForgeThemePreviewTab>& WeakSelf,
		const FUIForgeElementStyle* Style,
		FName InspectedElem);
	void BuildInspectorFXLayersSection(
		const TWeakPtr<SUIForgeThemePreviewTab>& WeakSelf,
		const FUIForgeElementStyle* Style);
	void BuildInspectorColorAndAudioSection(
		const TWeakPtr<SUIForgeThemePreviewTab>& WeakSelf,
		const FUIForgeElementStyle* Style,
		bool bShowColorHueCard,
		bool bShowAudioCard);
	void RebuildAIBridgePanel();
	void RebuildPresetsPanel();
	void RebuildThemesPanel();
	void RebuildMaterialSwatches();
	void RefreshCanvasOverlayRects();
	void RequestOverlayRectRefresh(int32 Frames = 2) { OverlayRectRefreshFrames = FMath::Max(OverlayRectRefreshFrames, Frames); }
	bool DoesSelectedElementHaveMotionFX() const;
	void RefreshDiagnostics();
	void CaptureSessionSnapshot();
	void ClearBeforeToggleBackup();
	void ApplySnapshotComparison(bool bShowBefore);
	void RestoreThemeFromSnapshot(const FUIForgeSessionSnapshot& Snapshot);
	void SyncObservedThemeBinding(UUIForgeThemeDataAsset* ThemeToObserve);
	void SyncDetailsViewObject(UUIForgeThemeDataAsset* ThemeToInspect);
	void RefreshCachedThemeHeader(UUIForgeThemeDataAsset* ThemeToInspect);
	void HandleObservedThemeChanged(UUIForgeThemeDataAsset* ChangedTheme);
	void UnbindObservedTheme();
	void HandleBridgeStateChanged();
	void HandleCustomMotionPresetsChanged();
	void ReloadCustomMotionPresets();
	void HandleCustomOverlayPresetsChanged();
	void ReloadCustomOverlayPresets();
	void ResetPendingTransactions();

	// Element selection & mutations
	static FName ResolveElementGroupName(const UWidget* Widget);
	bool CanMutateCustomWidgetTree() const;
	bool CanEditPreviewTheme() const;
	bool IsDemoThemeAsset() const;
	void SelectElement(FName ElementName);
	bool SelectFirstElementOfType(bool bPreferText, bool bPreferButton, bool bPreferPanel);
	FUIForgeElementStyle* GetSelectedStyleMutable();
	const FUIForgeElementStyle* GetSelectedStyle() const;
	FUIForgeElementStyle* EnsureSelectedStyleMutable(FName FallbackGroup = NAME_None);
	void NotifyThemeEdited(bool bForceDetailsRefresh = false);
	void ApplyLivePreviewEdit();
	void ApplyPreviewStateToSelected(EUIForgePreviewState NewState);
	bool IsSelectedElementText() const;
	bool IsSelectedElementResizable() const;
	bool IsSelectedElementStretchedCanvas() const;
	bool ShouldShowButtonStatesCard() const;
	FText GetSelectedTextDisplayValue() const;
	void HandleAddWidgetClicked(EUIForgeAddWidgetKind Kind);
	void HandleDeleteWidget(FName ElementName);
	void HandleDuplicateWidget(FName ElementName);
	void HandleRenameWidgetClicked(FName ElementName);
	void OpenElementContextMenu(FName ElementName, const FVector2D& ScreenPos);
	void HandleToggleElementVisibility(FName ElementName);
	FReply HandleCleanOrphansClicked();
	FReply HandleBuildFromThemeClicked();

	// Menu Builders & Helpers
	TSharedRef<SWidget> BuildScreenContextMenuContent();
	TSharedRef<SWidget> BuildSkinContextMenuContent();
	TSharedRef<SWidget> BuildEventSkinCanvasStrip();
	TSharedRef<SWidget> BuildThemeActionsMenuContent();
	TSharedRef<SWidget> BuildGuidesMenuContent();
	TSharedRef<SWidget> BuildQAMenuContent();
	TSharedRef<SWidget> BuildMoreWidgetsMenuContent();
	void ApplyPixelStep(float NewStepPx);
	void LoadCanvasSettingsFromConfig();
	void SaveGuidesToConfig(const TArray<float>& InVGuides, const TArray<float>& InHGuides) const;
	void AlignSelectedElementToCanvas(int32 AlignAxis, int32 AlignDir);
	void OpenAskAgentMotionModal();
	FReply HandleApplyCustomMotionPreset(FName PresetId);
	FReply HandleDeleteCustomMotionPreset(FName PresetId);
	FReply HandleClearCustomMotionPresetsClicked();
	FReply HandleSaveMotionPackClicked();
	FReply HandleLoadMotionPackClicked();
	void OpenAskAgentOverlayModal();
	void OpenSaveOverlayPresetModal(int32 LayerIndex);
	FReply HandleApplyCustomOverlayPreset(FName PresetId);
	FReply HandleDeleteCustomOverlayPreset(FName PresetId);
	FReply HandleClearCustomOverlayPresetsClicked();
	FReply HandleSaveOverlayPackClicked();
	FReply HandleLoadOverlayPackClicked();
	bool WriteJsonFileAtomically(const FString& FilePath, const FString& JsonText, FString& OutError) const;
	void OpenCreateProjectModal();
	void OpenDuplicateVariantModal(const FString& ProjectRootPath);
	void OpenSaveScreenToProjectModal(const FString& PreselectedProjectRoot = FString());
	void OpenProjectScreenAsset(const FString& WBPObjectPath, const FString& ProjectRootPath);
	bool WouldCreateScreenCycle(const FString& ProjectRootPath, const FString& ChildWBPPath, const FString& CandidateParentWBPPath) const;
	void SetScreenHierarchyLink(const FString& ProjectRootPath, const FString& ChildWBPPath, const FString& ParentWBPPath, const FString& LinkLabel);
	void OpenLinkScreenChildModal(const FString& ProjectRootPath, const FString& ParentWBPPath);
	FReply OpenNewScreenWizardWithParent(const FString& OptionalParentWBPPath, const FString& OptionalLinkLabel, const FString& SuggestedName = FString(), const FString& SuggestedStarter = FString(), const FString& ExplicitProjectRootPath = FString());
	bool SaveCurrentScreenToProject(const FString& ProjectRootPath, FString& OutNewWBPPath, FString& OutNewThemePath, FString& OutError);
	void SyncScreenPickerWithActiveScreen();
	void SwitchLeftDrawerTab(int32 TabIndex);
	void SelectUIProject(const FString& ProjectRootPath);
	void SelectProjectVariant(const FString& VariantName);
	UUIForgeThemeDataAsset* ResolveMatchingDefaultTheme() const;
	void RefreshHasMatchingDefaultTheme();
	void ApplyLivePreviewThemeOnly(UUIForgeThemeDataAsset* DisplayTheme);
	void SetCompareDefaultSkin(bool bEnable);
	void ExitCompareDefaultSkinIfActive(bool bRestoreLiveDisplay = true);

	// Utilities
	void SwitchCanvasScreen(EUIForgeStudioMode NewMode);
	void LoadQuickThemeAsset(FName Key, const TCHAR* PackagePath, const TCHAR* ObjectPath);
	int32 SyncWidgetsIntoTheme(UWidgetTree* WidgetTree, UUIForgeThemeDataAsset* Theme, int32& OutTextCount);
	void ShowStudioToast(const FText& Message, bool bSuccess = true) const;
	void OpenCopyAndRenameModal(UUIForgeThemeDataAsset* SourceTheme, const FString& SuggestedName = FString());
	bool ExportThemeToJsonFile(UUIForgeThemeDataAsset* Theme);

	void HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);
	void HandleMapOpened(const FString& Filename, bool bAsTemplate);

	// Asset pickers
	FString GetThemePath() const;
	void OnThemePicked(const FAssetData& AssetData);
	FString GetCustomWidgetPath() const;
	void OnCustomWidgetPicked(const FAssetData& AssetData);
	FString GetSelectedSpritePath() const;
	void OnSelectedSpritePicked(const FAssetData& AssetData);
	FString GetSelectedMaterialPath() const;
	void OnSelectedMaterialPicked(const FAssetData& AssetData);
	FString GetButtonStateSpritePath(int32 SlotIndex) const;
	void OnButtonStateSpritePicked(const FAssetData& AssetData, int32 SlotIndex);
	FReply HandleClearButtonStateSprite(int32 SlotIndex);
	FReply HandleClearButtonStateSpritesClicked();
	FReply HandleApplyTopNav5x2Clicked();
	FReply HandleAutoFillButtonStateFolderClicked();
	FReply HandleSwapActiveInactiveSpritesClicked();
	FString GetSelectedSoundPath(int32 SlotIndex) const;
	void OnSelectedSoundPicked(const FAssetData& AssetData, int32 SlotIndex);
	FString GetThemeAudioPath(int32 SlotIndex) const;
	void OnThemeAudioPicked(const FAssetData& AssetData, int32 SlotIndex);
	void AuditionSound(USoundBase* Sound, bool bAsMusicLoop = false);
	void StopStudioMusicPreview();
	TSharedRef<SWidget> BuildScreenAudioCard(const TWeakPtr<SUIForgeThemePreviewTab>& WeakSelf);

	// Helpers
	bool IsShowcaseActive() const;
	bool TryGetTemplatePresetForMode(EUIForgeStudioMode Mode, EUIForgeLayoutTemplate& OutPreset) const;
	FString GetTemplateAssetSuffix(EUIForgeStudioMode Mode) const;
	FString GetTemplateThemePath(EUIForgeStudioMode Mode, const FString& VariantSuffix) const;
	void ApplyTemplateVariant(EUIForgeStudioMode Mode, const FString& VariantSuffix);
	FString GetScreenDisplayLabel(EUIForgeStudioMode Mode) const;
	UClass* ResolveTargetWidgetClass() const;
	FText GetInspectorHeaderText() const;
	FText GetBridgeStatusText() const;
	FSlateColor GetBridgeStatusColor() const;

	// Canvas callbacks
	void EnsureElementRegisteredInController(FName ElementName);
	void HandleCanvasSelectElement(FName ElementName);
	void HandleCanvasOffsetChanged(FName ElementName, FVector2D NewOffset);
	void HandleCanvasSizeChanged(FName ElementName, FVector2D NewSize);
	void HandleCanvasDragEnded(FName ElementName);
	void HandleCanvasDeleteElement(FName ElementName);
	void HandleCanvasRenameElement(FName ElementName);
	void HandleCanvasElementContextMenu(FName ElementName, const FVector2D& ScreenPos);
	void HandleCanvasGuidesChanged(const TArray<float>& InVGuides, const TArray<float>& InHGuides);
	bool HandleQueryCanvasDragMetrics(FName ElementName, FVector2D& OutOffset, FVector2D& OutSize);

	// Action handlers
	FReply HandleImportPNGClicked();
	FReply HandleImportFontClicked();
	FReply HandleOpenThemeSheetClicked(FString ObjectPath);
	FReply HandleSyncWidgetsClicked();
	FReply HandleNewScreenClicked();
	FReply HandleCopyRenameClicked();
	FReply HandleDuplicateThemeClicked();
	FReply HandleSaveThemeClicked();
	FReply HandleRefreshClicked();
	FReply HandleResetClicked();
	FReply HandleTabJumpClicked(int32 TabIndex);
	FReply HandleQuickThemeClicked(FName Key, FString PackagePath, FString ObjectPath);
	FReply HandleScreenSwitchClicked(EUIForgeStudioMode Mode);
	FReply HandleAutoFixAllContrastClicked();
	FReply HandleAutoFixSelectedContrastClicked();
	FReply HandleRevertSelectedClicked();
	FReply HandleResetThemeToSnapshotClicked();
	FReply HandleSaveSnapshotClicked();
	FReply HandleApplyQuickPreset(FName PresetId);
	FReply HandleAddFXLayerPreset(FName PresetId);
	FReply HandleMoveFXLayer(int32 LayerIndex, int32 Direction);
	FReply HandleDeleteFXLayer(int32 LayerIndex);
	FReply HandleCommitPendingBatchClicked();
	FReply HandleRollbackPendingBatchClicked();
	FReply HandleToggleBridgeClicked();
	FReply HandleCycleUnmappedClicked();
	FReply HandleExportThemeJsonClicked();
	FReply HandleWrapSafeZoneClicked();
	void SyncAccessibilityToActiveController();
	void PersistLastSessionPaths() const;
	void TryRestoreLastSession();
	void OpenTintColorPicker();
	void ApplyLayerOrderDelta(int32 Mode);

	bool ShouldShowDetailsProperty(const struct FPropertyAndParent& PropertyAndParent) const;

private:
	// GC-referenced UObjects
	TObjectPtr<UUserWidget> PreviewWidget = nullptr;
	TObjectPtr<UUIForgeController> CustomWidgetController = nullptr;
	TObjectPtr<UUIForgeController> ActiveController = nullptr;
	TObjectPtr<UUIForgeThemeDataAsset> PreviewTheme = nullptr;
	TObjectPtr<UUIForgeThemeDataAsset> PreviewSheetTheme = nullptr;
	TObjectPtr<UUIForgeThemeDataAsset> SavedLiveThemeBeforeSheet = nullptr;
	TObjectPtr<UClass> CustomWidgetClass = nullptr;
	TObjectPtr<UWidgetBlueprint> CustomWidgetBlueprint = nullptr;
	TArray<TObjectPtr<UMaterialInstanceDynamic>> ThemeBoardMIDs;
	TArray<TSharedPtr<FSlateBrush>> ThemeBoardBrushes;
	TArray<TObjectPtr<UMaterialInstanceDynamic>> MaterialCarouselMIDs;
	TArray<TSharedPtr<FSlateBrush>> MaterialCarouselBrushes;
	TArray<TSharedPtr<FSlateBrush>> ButtonStateSlotBrushes;

	// Permanent workspace containers
	TSharedPtr<SBox> LeftDrawerHost;
	TSharedPtr<SBox> PreviewHost;
	TSharedPtr<SBox> ThemeSheetOverlayHost;
	TSharedPtr<SUIForgeCanvasOverlay> CanvasOverlay;
	TSharedPtr<SVerticalBox> WidgetTreeContainer;
	TSharedPtr<SVerticalBox> SelectedElementCardsContainer;
	TSharedPtr<SVerticalBox> AIBridgeBodyContainer;
	TSharedPtr<SVerticalBox> PresetsBodyContainer;
	TSharedPtr<SVerticalBox> ThemesBodyContainer;
	TSharedPtr<SWrapBox> MaterialSwatchGrid;
	TSharedPtr<STextBlock> MaterialFooterText;
	TSharedPtr<STextBlock> AssetsPageLabelText;
	TSharedPtr<SExpandableArea> RawDetailsExpandableArea;
	TSharedPtr<IDetailsView> ThemeDetailsView;

	// Persistent ComboBox option sources (member-owned so pointers never dangle)
	TSharedPtr<SComboBox<TSharedPtr<FString>>> ScreenPickerComboBox;
	TArray<TSharedPtr<FString>> ScreenPickerOptions;
	TSharedPtr<FString> SelectedScreenPickerOption;
	TSharedPtr<FString> CustomScreenPickerOption;
	TArray<TSharedPtr<FString>> SafeAreaOptions;
	TSharedPtr<FString> SelectedSafeAreaOption;
	TArray<TSharedPtr<FString>> QuickPresetOptions;
	TMap<FString, FName> QuickPresetLabelToId;
	TSharedPtr<FString> SelectedQuickPresetOption;
	TArray<TSharedPtr<FString>> AspectPresetOptions;
	TSharedPtr<FString> SelectedAspectPresetOption;
	TArray<TSharedPtr<FString>> ColorblindOptions;
	TSharedPtr<FString> SelectedColorblindOption;

	// Live state
	TWeakObjectPtr<UUIForgeThemeDataAsset> ObservedTheme;
	FDelegateHandle ObservedThemeChangedHandle;
	FDelegateHandle BridgeStateChangedHandle;
	FDelegateHandle CustomMotionPresetsChangedHandle;
	FDelegateHandle CustomOverlayPresetsChangedHandle;
	FDelegateHandle WidgetTreeMutatedHandle;
	FDelegateHandle WorldCleanupHandle;
	FDelegateHandle MapOpenedHandle;

	TArray<TSharedPtr<FString>> AnchorPresetOptions;
	TMap<FString, EUIForgeAnchorPreset> AnchorPresetLabelMap;
	TArray<FUIForgeCustomMotionRecipe> CustomMotionPresets;
	TArray<FUIForgeCustomOverlayPreset> CustomOverlayPresets;
	TArray<FUIForgeCanvasElementRect> LastCanvasRects;
	TArray<float> CachedVerticalGuides;
	TArray<float> CachedHorizontalGuides;
	float ActivePixelStep = 8.0f;
	float BarPreviewPercent = 0.75f;
	FString ActiveUIProjectPath;
	FString ActiveProjectVariantName;
	bool bShowDemoThemes = false;

	FString CachedThemeName;
	int32 CachedThemeElementCount = 0;

	EUIForgeDrawerTab ActiveDrawer = EUIForgeDrawerTab::Elements;
	EUIForgeStudioMode ActiveMode = EUIForgeStudioMode::ActionRPGHUD;
	EUIForgePreviewState ActivePreviewState = EUIForgePreviewState::Idle;
	bool bPreviewActiveState = false;
	EUIForgeGenrePack TemplatesGenreFilter = EUIForgeGenrePack::General;
	bool bTemplatesFilterAll = true;
	FName ActiveQuickThemeKey = NAME_None;
	FName SelectedElementName = NAME_None;
	FString WidgetSearchText;
	FString MaterialSearchText;
	int32 UnmappedCycleIndex = 0;
	int32 AddWidgetStaggerIndex = 0;

	// Assets drawer mode, scope, pagination & AssetRegistry cache
	enum class EUIForgeAssetLibraryTab : uint8
	{
		Materials = 0,
		Sprites   = 1,
		Audio     = 2
	};
	EUIForgeAssetLibraryTab ActiveAssetTab = EUIForgeAssetLibraryTab::Materials;
	EUIForgeAssetScope ActiveAssetScope = EUIForgeAssetScope::Plugin;
	bool bApplySpriteAsPrimary = true;
	int32 AssetsPageIndex = 0;
	int32 AssetsPageSize = 60;
	bool bAssetsShowAll = false;
	int32 LastAssetsTotalMatching = 0;
	bool bShowingThemeSheetOverlay = false;
	TArray<FString> CachedMaterialPaths;
	TArray<FString> CachedTexturePaths;
	TArray<FString> CachedAudioPaths;
	bool bMaterialCacheValid = false;
	bool bTextureCacheValid = false;
	bool bAudioCacheValid = false;
	EUIForgeAssetScope CachedMaterialScope = EUIForgeAssetScope::Plugin;
	EUIForgeAssetScope CachedTextureScope = EUIForgeAssetScope::Plugin;
	EUIForgeAssetScope CachedAudioScope = EUIForgeAssetScope::Plugin;
	bool bMusicPreviewPlaying = false;
	FString ActivePreviewMusicPath;

	// Active built-in template theme variant ("Flame" / "" = default, "Frost", "Void")
	FString ActiveTemplateVariantName;

	// Track extra canvas-registered elements so we never overwrite explicit bindings repeatedly
	TSet<FName> ExtraRegisteredElements;

	// Collapsible category groups in ELEMENTS drawer (default all expanded)
	TSet<FName> CollapsedElementGroups;

	// Active Slate popup windows (closed cleanly on tab destroy)
	TWeakPtr<SWindow> ActiveColorPickerWindow;
	TWeakPtr<SWindow> ActiveMotionModalWindow;
	TWeakPtr<SWindow> ActiveOverlayModalWindow;
	TWeakPtr<SWindow> ActiveSavePresetModalWindow;
	TWeakPtr<SWindow> ActiveLinkScreenModalWindow;
	TWeakPtr<SWindow> ActiveDuplicateVariantModalWindow;

	// Non-destructive Compare Default skin pointers (GC-traced; PreviewTheme itself is never mutated)
	TObjectPtr<UUIForgeThemeDataAsset> SavedVariantThemeBeforeCompare = nullptr;
	TObjectPtr<UUIForgeThemeDataAsset> ActiveCompareDefaultTheme = nullptr;
	bool bComparingDefaultSkin = false;
	bool bHasMatchingDefaultTheme = false;

	// Pre-mutation transactions held during live drags & inline edits
	TUniquePtr<FScopedTransaction> PendingColorTx;
	TUniquePtr<FScopedTransaction> PendingLayoutTx;
	TUniquePtr<FScopedTransaction> PendingEditTx;

	// Canvas overlay & v2.9.0 viewport flags
	bool bLightTheme = false;
	bool bTestClickMode = false;
	float CanvasZoom = 1.0f;
	FVector2D CanvasPanOffset = FVector2D::ZeroVector;
	bool bShowGrid = false;
	bool bSnapToGrid = true;
	bool bShowWireframe = false;
	bool bShowRuleOfThirds = false;
	bool bShowThumbZones = false;
	bool bUseFine4px8pxGrid = false;
	bool bShowNineSliceGuides = true;
	bool bShowSelectionChrome = true;
	bool bLinkNineSliceMargins = false;
	bool bPseudoLocEnabled = false;
	EUIForgeColorblindMode ActiveColorblindMode = EUIForgeColorblindMode::Normal;
	FVector2D ActiveCanvasDims = FVector2D(1600.0f, 900.0f);
	bool bChecklistExpanded = false;
	bool bShowBeforeSnapshot = false;
	bool bAdvancedFXMode = false;
	bool bShowRawDetailsView = false;
	EUIForgeSafeAreaGuide ActiveSafeAreaGuide = EUIForgeSafeAreaGuide::None;

	// Anti-flash settle counter (hides PreviewHost for 1 frame while layout/theme settle)
	int32 SettleFramesRemaining = 0;

	// Diagnostics & snapshots
	FUIForgeBindingReport LastBindingReport;
	FUIForgeProChecklistReport LastChecklistReport;
	TMap<FName, FUIForgeContrastResult> ContrastResultsMap;
	int32 LowContrastCount = 0;
	FUIForgeSessionSnapshot SessionSnapshot;
	FUIForgeSessionSnapshot BeforeToggleBackup;

	// Guards
	bool bIsSyncingDetailsView = false;
	bool bNeedsThemeBoardRefresh = false;
	bool bNeedsLazyRebuild = false;
	bool bNeedsWidgetTreeRefresh = false;
	bool bNeedsInspectorCardsRefresh = false;
	bool bNeedsAIBridgeRefresh = false;
	bool bSuppressNextInspectorRebuild = false;

	// Overlay rect throttling state (multi-frame post-layout countdown + live drag/motion tracking)
	int32 OverlayRectRefreshFrames = 2;
	FVector2D LastOverlayAbsSize = FVector2D::ZeroVector;
	FVector2D LastOverlayCanvasDims = FVector2D::ZeroVector;
	FVector2D LastOverlayPan = FVector2D::ZeroVector;
	float LastOverlayZoom = -1.0f;
	FName LastOverlaySelected = NAME_None;
	bool bLastOverlayTestClickMode = false;
};
