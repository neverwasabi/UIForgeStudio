// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Layout/Margin.h"
#include "Math/Color.h"
#include "Math/Vector2D.h"
#include "Misc/Optional.h"
#include "UIForgeTypes.h"
#include "UObject/NameTypes.h"
#include "Widgets/Layout/Anchors.h"

class FJsonObject;
class UCanvasPanel;
class UPanelWidget;
class UUIForgeThemeDataAsset;
class UWidget;
class UWidgetBlueprint;
class UWidgetTree;

/**
 * Widget kinds supported by both SUIForgeThemePreviewTab and UUIForgeMCPEditorSubsystem.
 */
enum class EUIForgeWidgetKind : uint8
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
 * Optional slot & initial-property spec passed to AddWidget / ReparentWidget.
 * Only fields explicitly set (TOptional or non-empty) override defaults.
 */
struct FUIForgeWidgetSlotSpec
{
	/** Target parent container name inside WidgetTree; empty = RootCanvas (or first CanvasPanel). */
	FString ParentName;

	/** Optional named anchor preset (applied unless Anchors is explicitly provided). */
	TOptional<EUIForgeAnchorPreset> AnchorPreset;

	/** Explicit canvas anchors (overrides AnchorPreset when set). */
	TOptional<FAnchors> Anchors;

	/** Explicit canvas alignment (overrides preset alignment when set). */
	TOptional<FVector2D> Alignment;

	/** Convenience flag: sets anchors to (0,0,1,1), alignment (0,0), zero offsets, and Fill on box/overlay slots. */
	bool bStretchFill = false;

	TOptional<float> PosX;
	TOptional<float> PosY;
	TOptional<float> Width;
	TOptional<float> Height;
	TOptional<int32> ZOrder;
	TOptional<FMargin> Padding;
	TOptional<bool> bVisible;
	TOptional<bool> bAutoSize;

	/** Optional initial content properties for leaf widgets (Text, Button label, Bar, Panel/Image tint). */
	TOptional<FString> Text;
	TOptional<int32> FontSize;
	TOptional<FLinearColor> TextColor;
	TOptional<FLinearColor> FillColor;
	TOptional<float> Percent;
};

/**
 * Structured result returned by all FUIForgeWidgetTreeHelper CRUD operations.
 */
struct FUIForgeWidgetCRUDResult
{
	bool bOk = false;
	int32 HttpStatusHint = 200;
	FString Error;
	FName ElementName = NAME_None;
	FName LabelElementName = NAME_None;
	TArray<FName> RemovedNames;
	FString SavedFile;
	TArray<FString> CompileErrors;
};

/**
 * Shared WidgetTree inspection, safety validation, UE 5.6+ GUID sync, and transactional CRUD helper.
 * Single source of truth used by both SUIForgeThemePreviewTab and UUIForgeMCPEditorSubsystem.
 */
struct FUIForgeWidgetTreeHelper
{
	// Kind conversion & defaults
	static bool ParseWidgetKind(const FString& InStr, EUIForgeWidgetKind& OutKind);
	static const TCHAR* WidgetKindToString(EUIForgeWidgetKind Kind);
	static FVector2D GetDefaultWidgetSize(EUIForgeWidgetKind Kind);
	static const TCHAR* GetDefaultPrefix(EUIForgeWidgetKind Kind);
	static FName GetDefaultSemanticGroup(EUIForgeWidgetKind Kind);
	static FName ResolveSemanticGroupName(const UWidget* Widget);
	static int32 GetDefaultZOrder(EUIForgeWidgetKind Kind);

	// Anchor preset helpers
	static void ResolveAnchorPreset(EUIForgeAnchorPreset Preset, FAnchors& OutAnchors, FVector2D& OutAlignment);
	static bool ParseAnchorPreset(const FString& InStr, EUIForgeAnchorPreset& OutPreset);

	// UE 5.6+ WidgetVariableNameToGuidMap sync helpers
	static void SyncMissingWidgetGuids(UWidgetBlueprint* WidgetBP);
	static void NotifyWidgetRemoved(UWidgetBlueprint* WidgetBP, FName OldName);
	static void NotifyWidgetRenamed(UWidgetBlueprint* WidgetBP, FName OldName, FName NewName);

	// Safety guards
	static bool IsMutableGamePackage(const UObject* Obj);
	static bool IsValidBlueprintWidgetName(const FString& Name);
	static bool IsReservedRootWidgetName(const FString& Name);
	static bool IsProtectedSubtreeNode(const UWidgetTree* Tree, const UWidget* Node);

	// Tree lookup & naming helpers
	static UCanvasPanel* FindOrCreateTargetCanvas(UWidgetTree* Tree, bool bCreateIfMissing = true);
	static FName MakeUniqueWidgetName(const UWidgetTree* Tree, const UUIForgeThemeDataAsset* OptionalTheme, const FString& BaseName);
	static void CollectCompileErrors(UWidgetBlueprint* WidgetBP, TArray<FString>& OutErrors);

	// Inspection & discovery
	static bool InspectWidgetTree(UWidgetBlueprint* WidgetBP, TSharedPtr<FJsonObject>& OutJson, FString& OutError);
	static bool ScanWidgetElements(UWidgetBlueprint* WidgetBP, TSharedPtr<FJsonObject>& OutJson, FString& OutError);

	// Transactional CRUD (each operation scopes FScopedTransaction, modifies objects, syncs GUIDs, and compiles)
	static FUIForgeWidgetCRUDResult AddWidget(
		UWidgetBlueprint* WidgetBP,
		UUIForgeThemeDataAsset* OptionalTheme,
		FName GroupName,
		EUIForgeWidgetKind Kind,
		const FString& RequestedName,
		const FUIForgeWidgetSlotSpec& Spec);

	static FUIForgeWidgetCRUDResult RemoveWidget(
		UWidgetBlueprint* WidgetBP,
		UUIForgeThemeDataAsset* OptionalTheme,
		FName ElementName);

	static FUIForgeWidgetCRUDResult DuplicateWidget(
		UWidgetBlueprint* WidgetBP,
		UUIForgeThemeDataAsset* OptionalTheme,
		FName SourceElementName,
		const FString& RequestedNewName,
		float OffsetX,
		float OffsetY,
		bool bCopyThemeStyle);

	static FUIForgeWidgetCRUDResult RenameWidget(
		UWidgetBlueprint* WidgetBP,
		UUIForgeThemeDataAsset* OptionalTheme,
		FName OldName,
		const FString& NewName);

	static FUIForgeWidgetCRUDResult ReparentWidget(
		UWidgetBlueprint* WidgetBP,
		FName ElementName,
		FName NewParentName,
		const FUIForgeWidgetSlotSpec* OptionalSlotSpec);

	static FUIForgeWidgetCRUDResult SaveWidgetBlueprint(UWidgetBlueprint* WidgetBP);
};
