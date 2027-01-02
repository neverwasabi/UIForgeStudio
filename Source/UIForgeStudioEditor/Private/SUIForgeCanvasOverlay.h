// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Input/Reply.h"
#include "Math/Vector2D.h"
#include "Misc/Attribute.h"
#include "ScopedTransaction.h"
#include "Templates/UniquePtr.h"
#include "UIForgeTypes.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class SBox;
class UUserWidget;
class UWidget;

/**
 * Viewport safe-area & mobile notch overlay guide modes.
 */
enum class EUIForgeSafeAreaGuide : uint8
{
	None,
	TV_16_9,
	Ultrawide_20_9,
	PhoneNotch,
	Tablet_4_3
};

/**
 * Bounding box entry in logical 1600x900 canvas coordinates for wireframe + hit-testing.
 */
struct FUIForgeCanvasElementRect
{
	FName ElementName = NAME_None;
	FName ParentElementName = NAME_None;
	FVector2D TopLeft = FVector2D::ZeroVector;
	FVector2D Size = FVector2D::ZeroVector;
	FVector2D Alignment = FVector2D::ZeroVector;
	FVector2D RenderScale = FVector2D(1.0f, 1.0f);
	FVector2D RenderPivot = FVector2D(0.5, 0.5);
	FVector2D UnscaledLocalSize = FVector2D::ZeroVector;
	bool bHasActive9Slice = false;
	FMargin NineSliceRenderedPx = FMargin(0.0f);
	int32 ZOrder = 0;
	int32 HierarchyDepth = 0;
	/** Root-to-leaf ancestor CanvasPanelSlot/Overlay draw order path so nested children always beat their parent containers. */
	TArray<int32> ZOrderPath;
	bool bHasCanvasSlot = false;
	bool bHasSizeBox = false;
	bool bIsRotated = false;
	bool bIsText = false;
	bool bIsButton = false;
	bool bIsUnmapped = false;
	bool bIsLowContrast = false;
};

DECLARE_DELEGATE_OneParam(FOnUIForgeCanvasSelectElement, FName /*ElementName*/);
DECLARE_DELEGATE_TwoParams(FOnUIForgeCanvasOffsetChanged, FName /*ElementName*/, FVector2D /*NewPositionOffset*/);
DECLARE_DELEGATE_TwoParams(FOnUIForgeCanvasSizeChanged, FName /*ElementName*/, FVector2D /*NewSizeOverride*/);
DECLARE_DELEGATE_OneParam(FOnUIForgeCanvasDragEnded, FName /*ElementName*/);
DECLARE_DELEGATE_OneParam(FOnUIForgeCanvasDeleteElement, FName /*ElementName*/);
DECLARE_DELEGATE_OneParam(FOnUIForgeCanvasRenameElement, FName /*ElementName*/);
DECLARE_DELEGATE_TwoParams(FOnUIForgeCanvasContextMenu, FName /*ElementName*/, const FVector2D& /*ScreenPos*/);
DECLARE_DELEGATE_TwoParams(FOnUIForgeCanvasGuidesChanged, const TArray<float>& /*VerticalGuideXs*/, const TArray<float>& /*HorizontalGuideYs*/);
DECLARE_DELEGATE_RetVal_ThreeParams(bool, FOnUIForgeCanvasQueryDragMetrics, FName /*ElementName*/, FVector2D& /*OutOffset*/, FVector2D& /*OutSize*/);

/**
 * Interactive 1600x900 live canvas overlay providing pixel rulers, grid, rule-of-thirds,
 * wireframe widget bounds, TV/ultrawide/phone-notch/tablet safe-area guides, and
 * glowing cyan drag/resize selection handles wrapped in a single FScopedTransaction per gesture.
 */
class SUIForgeCanvasOverlay : public SCompoundWidget
{
public:
	static constexpr float CanvasWidth = 1600.0f;
	static constexpr float CanvasHeight = 900.0f;

	SLATE_BEGIN_ARGS(SUIForgeCanvasOverlay)
		: _bShowGrid(false)
		, _bSnapToGrid(true)
		, _bShowWireframe(false)
		, _bShowRuleOfThirds(false)
		, _bShowThumbZones(false)
		, _bUseFine4px8pxGrid(false)
		, _bPseudoLocActive(false)
		, _ColorblindMode(EUIForgeColorblindMode::Normal)
		, _SafeAreaGuide(EUIForgeSafeAreaGuide::None)
		, _SelectedElement(NAME_None)
		, _bAllowInteraction(true)
		, _bPassThroughMode(false)
		, _bShowNineSliceGuides(true)
		, _bShowSelectionChrome(true)
	{}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_ATTRIBUTE(bool, bShowGrid)
		SLATE_ATTRIBUTE(bool, bSnapToGrid)
		SLATE_ATTRIBUTE(bool, bShowWireframe)
		SLATE_ATTRIBUTE(bool, bShowRuleOfThirds)
		SLATE_ATTRIBUTE(bool, bShowThumbZones)
		SLATE_ATTRIBUTE(bool, bUseFine4px8pxGrid)
		SLATE_ATTRIBUTE(bool, bPseudoLocActive)
		SLATE_ATTRIBUTE(EUIForgeColorblindMode, ColorblindMode)
		SLATE_ATTRIBUTE(EUIForgeSafeAreaGuide, SafeAreaGuide)
		SLATE_ATTRIBUTE(FName, SelectedElement)
		SLATE_ATTRIBUTE(bool, bAllowInteraction)
		SLATE_ATTRIBUTE(bool, bPassThroughMode)
		SLATE_ATTRIBUTE(bool, bShowNineSliceGuides)
		SLATE_ATTRIBUTE(bool, bShowSelectionChrome)
		SLATE_EVENT(FSimpleDelegate, OnToggleSelectionChrome)
		SLATE_EVENT(FOnUIForgeCanvasSelectElement, OnSelectElement)
		SLATE_EVENT(FOnUIForgeCanvasOffsetChanged, OnOffsetChanged)
		SLATE_EVENT(FOnUIForgeCanvasSizeChanged, OnSizeChanged)
		SLATE_EVENT(FOnUIForgeCanvasDragEnded, OnDragEnded)
		SLATE_EVENT(FOnUIForgeCanvasDeleteElement, OnDeleteElement)
		SLATE_EVENT(FOnUIForgeCanvasRenameElement, OnRenameElement)
		SLATE_EVENT(FOnUIForgeCanvasContextMenu, OnElementContextMenu)
		SLATE_EVENT(FOnUIForgeCanvasGuidesChanged, OnGuidesChanged)
		SLATE_EVENT(FOnUIForgeCanvasQueryDragMetrics, OnQueryDragMetrics)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SUIForgeCanvasOverlay() override;

	void SetElementRects(const TArray<FUIForgeCanvasElementRect>& InRects);
	void SetActiveDragContext(FName ElementName, const FVector2D& CurrentOffset, const FVector2D& CurrentSize);
	bool IsDragging() const { return ActiveDragMode != EDragMode::None; }
	void SetCanvasDimensions(const FVector2D& NewDims);
	FVector2D GetCanvasDimensions() const { return CanvasDimensions; }

	void SetSnapStep(float InStepPx);
	float GetSnapStep() const { return SnapStepPx; }

	void SetGuides(const TArray<float>& InVGuides, const TArray<float>& InHGuides);
	void AddVerticalGuideAt(float X);
	void AddHorizontalGuideAt(float Y);
	void ClearGuides();
	const TArray<float>& GetVerticalGuides() const { return VerticalGuideXs; }
	const TArray<float>& GetHorizontalGuides() const { return HorizontalGuideYs; }

	//~ Begin SWidget Interface
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;
	virtual FReply OnPreviewMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FCursorReply OnCursorQuery(const FGeometry& MyGeometry, const FPointerEvent& CursorEvent) const override;
	//~ End SWidget Interface

private:
	enum class EDragMode : uint8
	{
		None,
		Move,
		ResizeNW,
		ResizeN,
		ResizeNE,
		ResizeE,
		ResizeSE,
		ResizeS,
		ResizeSW,
		ResizeW,
		MoveVGuide,
		MoveHGuide
	};

	const FUIForgeCanvasElementRect* FindRect(FName ElementName) const;
	EDragMode HitTestHandles(const FVector2D& LocalPos, const FUIForgeCanvasElementRect& Rect) const;
	bool HitTestGuides(const FVector2D& LocalPos, bool& OutIsVertical, int32& OutIndex) const;
	FName HitTestElementBody(const FVector2D& LocalPos, bool bAllowInnerButtonText = false) const;
	FVector2D ClampAndSnap(const FVector2D& Value, bool bSnap, float MinGrid = 8.0f) const;
	void EndActiveDrag();
	void EmitGuidesChanged() const;

private:
	TAttribute<bool> bShowGridAttr;
	TAttribute<bool> bSnapToGridAttr;
	TAttribute<bool> bShowWireframeAttr;
	TAttribute<bool> bShowRuleOfThirdsAttr;
	TAttribute<bool> bShowThumbZonesAttr;
	TAttribute<bool> bUseFine4px8pxGridAttr;
	TAttribute<bool> bPseudoLocActiveAttr;
	TAttribute<EUIForgeColorblindMode> ColorblindModeAttr;
	TAttribute<EUIForgeSafeAreaGuide> SafeAreaGuideAttr;
	TAttribute<FName> SelectedElementAttr;
	TAttribute<bool> bAllowInteractionAttr;
	TAttribute<bool> bPassThroughModeAttr;
	TAttribute<bool> bShowNineSliceGuidesAttr;
	TAttribute<bool> bShowSelectionChromeAttr;

	TSharedPtr<SBox> CanvasSizeBox;
	FVector2D CanvasDimensions = FVector2D(CanvasWidth, CanvasHeight);
	float SnapStepPx = 8.0f;

	TArray<float> VerticalGuideXs;
	TArray<float> HorizontalGuideYs;
	int32 DragGuideIndex = INDEX_NONE;
	int32 SnappedVGuideIndex = INDEX_NONE;
	int32 SnappedHGuideIndex = INDEX_NONE;

	FOnUIForgeCanvasSelectElement OnSelectElement;
	FOnUIForgeCanvasOffsetChanged OnOffsetChanged;
	FOnUIForgeCanvasSizeChanged OnSizeChanged;
	FOnUIForgeCanvasDragEnded OnDragEnded;
	FOnUIForgeCanvasDeleteElement OnDeleteElement;
	FOnUIForgeCanvasRenameElement OnRenameElement;
	FOnUIForgeCanvasContextMenu OnElementContextMenu;
	FOnUIForgeCanvasGuidesChanged OnGuidesChanged;
	FOnUIForgeCanvasQueryDragMetrics OnQueryDragMetrics;
	FSimpleDelegate OnToggleSelectionChrome;

	TArray<FUIForgeCanvasElementRect> ElementRects;

	EDragMode ActiveDragMode = EDragMode::None;
	FName DragElementName = NAME_None;
	FVector2D DragStartLocalPos = FVector2D::ZeroVector;
	FVector2D DragStartOffset = FVector2D::ZeroVector;
	FVector2D DragStartSize = FVector2D::ZeroVector;
	FVector2D DragStartRectTopLeft = FVector2D::ZeroVector;
	FVector2D DragStartRectSize = FVector2D::ZeroVector;
	FVector2D DragStartAlignment = FVector2D::ZeroVector;
	FVector2D DragStartRenderScale = FVector2D(1.0f, 1.0f);
	FVector2D DragStartRenderPivot = FVector2D(0.5, 0.5);
	bool DragStartHasCanvasSlot = false;
	bool bDragMoved = false;
	FVector2D DragThresholdOrigin = FVector2D::ZeroVector;
	FVector2D CurrentKnownOffset = FVector2D::ZeroVector;
	FVector2D CurrentKnownSize = FVector2D::ZeroVector;
	TUniquePtr<FScopedTransaction> ActiveTransaction;
};
