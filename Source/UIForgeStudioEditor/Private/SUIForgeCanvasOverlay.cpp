// Open-source under the MIT License. See LICENSE.

#include "SUIForgeCanvasOverlay.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "SUIForgeStyle.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBox.h"

namespace UIForgeCanvasPrivate
{
	constexpr float RulerSize = 20.0f;
	constexpr float SelectionOutset = 1.5f;
	constexpr float HandleHalf = 3.5f;
	constexpr float HandleOutwardPush = 4.0f;
	constexpr float HandleHitRadius = 11.0f;

	void ComputeHandlePositions(const FUIForgeCanvasElementRect& Rect, FVector2D OutPos[8])
	{
		const FVector2D P0 = Rect.TopLeft;
		const FVector2D P1 = Rect.TopLeft + Rect.Size;
		const FVector2D Mid = (P0 + P1) * 0.5;
		const double Push = HandleOutwardPush;
		// Order: NW, N, NE, E, SE, S, SW, W
		OutPos[0] = FVector2D(P0.X - Push, P0.Y - Push);
		OutPos[1] = FVector2D(Mid.X,       P0.Y - Push);
		OutPos[2] = FVector2D(P1.X + Push, P0.Y - Push);
		OutPos[3] = FVector2D(P1.X + Push, Mid.Y);
		OutPos[4] = FVector2D(P1.X + Push, P1.Y + Push);
		OutPos[5] = FVector2D(Mid.X,       P1.Y + Push);
		OutPos[6] = FVector2D(P0.X - Push, P1.Y + Push);
		OutPos[7] = FVector2D(P0.X - Push, Mid.Y);
	}

	void DrawLine(
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FGeometry& Geo,
		const FVector2D& A,
		const FVector2D& B,
		const FLinearColor& Color,
		float Thickness = 1.0f)
	{
		TArray<FVector2f> Pts;
		Pts.Reserve(2);
		Pts.Add(FVector2f(A));
		Pts.Add(FVector2f(B));
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geo.ToPaintGeometry(), Pts, ESlateDrawEffect::None, Color, false, Thickness);
	}

	void DrawCornerTicks(
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FGeometry& Geo,
		const FVector2D& Pos,
		const FVector2D& Size,
		const FLinearColor& Color,
		float Thickness = 1.0f,
		float LegLen = 6.0f,
		float Outset = SelectionOutset)
	{
		if (Size.X <= 0.5 || Size.Y <= 0.5)
		{
			return;
		}
		const FVector2D TL = Pos - FVector2D(Outset, Outset);
		const FVector2D BR = Pos + Size + FVector2D(Outset, Outset);
		const FVector2D TR(BR.X, TL.Y);
		const FVector2D BL(TL.X, BR.Y);
		const double LegX = FMath::Min(static_cast<double>(LegLen), FMath::Max(0.0, (BR.X - TL.X) * 0.5));
		const double LegY = FMath::Min(static_cast<double>(LegLen), FMath::Max(0.0, (BR.Y - TL.Y) * 0.5));
		DrawLine(OutDrawElements, LayerId, Geo, TL, TL + FVector2D(LegX, 0.0), Color, Thickness);
		DrawLine(OutDrawElements, LayerId, Geo, TL, TL + FVector2D(0.0, LegY), Color, Thickness);
		DrawLine(OutDrawElements, LayerId, Geo, TR, TR + FVector2D(-LegX, 0.0), Color, Thickness);
		DrawLine(OutDrawElements, LayerId, Geo, TR, TR + FVector2D(0.0, LegY), Color, Thickness);
		DrawLine(OutDrawElements, LayerId, Geo, BR, BR + FVector2D(-LegX, 0.0), Color, Thickness);
		DrawLine(OutDrawElements, LayerId, Geo, BR, BR + FVector2D(0.0, -LegY), Color, Thickness);
		DrawLine(OutDrawElements, LayerId, Geo, BL, BL + FVector2D(LegX, 0.0), Color, Thickness);
		DrawLine(OutDrawElements, LayerId, Geo, BL, BL + FVector2D(0.0, -LegY), Color, Thickness);
	}

	void DrawBoxOutline(
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FGeometry& Geo,
		const FVector2D& Pos,
		const FVector2D& Size,
		const FLinearColor& Color,
		float Thickness = 1.0f)
	{
		if (Size.X <= 0.5f || Size.Y <= 0.5f)
		{
			return;
		}
		TArray<FVector2f> Points;
		Points.Reserve(5);
		Points.Add(FVector2f(Pos));
		Points.Add(FVector2f(Pos + FVector2D(Size.X, 0.0f)));
		Points.Add(FVector2f(Pos + Size));
		Points.Add(FVector2f(Pos + FVector2D(0.0f, Size.Y)));
		Points.Add(FVector2f(Pos));
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geo.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Thickness);
	}

	void DrawFilledRect(
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FGeometry& Geo,
		const FVector2D& Pos,
		const FVector2D& Size,
		const FLinearColor& Color)
	{
		if (Size.X <= 0.5f || Size.Y <= 0.5f)
		{
			return;
		}
		FSlateDrawElement::MakeBox(
			OutDrawElements,
			LayerId,
			Geo.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)),
			FUIForgeStyle::SolidWhiteBrush(),
			ESlateDrawEffect::None,
			Color);
	}

	void DrawDashedLine(
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FGeometry& Geo,
		const FVector2D& A,
		const FVector2D& B,
		const FLinearColor& Color,
		float Thickness = 1.4f,
		float DashLen = 8.0f,
		float GapLen = 6.0f)
	{
		const FVector2D Dir = B - A;
		const float TotalLen = static_cast<float>(Dir.Size());
		if (TotalLen < 0.5f)
		{
			return;
		}
		const FVector2D Step = Dir / TotalLen;
		const float Period = FMath::Max(DashLen + GapLen, 2.0f);
		for (float Dist = 0.0f; Dist < TotalLen; Dist += Period)
		{
			const float EndDist = FMath::Min(Dist + DashLen, TotalLen);
			DrawLine(OutDrawElements, LayerId, Geo, A + Step * Dist, A + Step * EndDist, Color, Thickness);
		}
	}

	void DrawDashedBoxOutline(
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FGeometry& Geo,
		const FVector2D& Pos,
		const FVector2D& Size,
		const FLinearColor& Color,
		float Thickness = 1.6f,
		float DashLen = 8.0f,
		float GapLen = 6.0f)
	{
		if (Size.X <= 0.5f || Size.Y <= 0.5f)
		{
			return;
		}
		const FVector2D TL = Pos;
		const FVector2D TR = Pos + FVector2D(Size.X, 0.0f);
		const FVector2D BR = Pos + Size;
		const FVector2D BL = Pos + FVector2D(0.0f, Size.Y);
		DrawDashedLine(OutDrawElements, LayerId, Geo, TL, TR, Color, Thickness, DashLen, GapLen);
		DrawDashedLine(OutDrawElements, LayerId, Geo, TR, BR, Color, Thickness, DashLen, GapLen);
		DrawDashedLine(OutDrawElements, LayerId, Geo, BR, BL, Color, Thickness, DashLen, GapLen);
		DrawDashedLine(OutDrawElements, LayerId, Geo, BL, TL, Color, Thickness, DashLen, GapLen);
	}

	void DrawCornerArc(
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FGeometry& Geo,
		const FVector2D& Center,
		float Radius,
		float StartAngleRad,
		float EndAngleRad,
		const FLinearColor& Color,
		float Thickness = 2.0f,
		int32 Segments = 28)
	{
		TArray<FVector2f> Pts;
		Pts.Reserve(Segments + 1);
		for (int32 i = 0; i <= Segments; ++i)
		{
			const float T = static_cast<float>(i) / static_cast<float>(Segments);
			const float Ang = FMath::Lerp(StartAngleRad, EndAngleRad, T);
			Pts.Add(FVector2f(Center.X + FMath::Cos(Ang) * Radius, Center.Y + FMath::Sin(Ang) * Radius));
		}
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geo.ToPaintGeometry(), Pts, ESlateDrawEffect::None, Color, true, Thickness);
	}

	void DrawLabel(
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FGeometry& Geo,
		const FVector2D& Pos,
		const FString& Text,
		const FLinearColor& Color,
		int32 FontSize = 9)
	{
		const int32 SafeFontSize = FMath::Max(FontSize, 9);
		FSlateDrawElement::MakeText(
			OutDrawElements,
			LayerId,
			Geo.ToPaintGeometry(FVector2D(320.0f, 22.0f), FSlateLayoutTransform(Pos)),
			Text,
			FCoreStyle::GetDefaultFontStyle("Bold", SafeFontSize),
			ESlateDrawEffect::None,
			Color);
	}

	FString ColorblindChipLabel(EUIForgeColorblindMode Mode)
	{
		switch (Mode)
		{
		case EUIForgeColorblindMode::Deuteranopia: return TEXT("CB: DEUTERANOPIA");
		case EUIForgeColorblindMode::Protanopia:   return TEXT("CB: PROTANOPIA");
		case EUIForgeColorblindMode::Tritanopia:   return TEXT("CB: TRITANOPIA");
		default: return FString();
		}
	}
}

void SUIForgeCanvasOverlay::Construct(const FArguments& InArgs)
{
	bShowGridAttr = InArgs._bShowGrid;
	bSnapToGridAttr = InArgs._bSnapToGrid;
	bShowWireframeAttr = InArgs._bShowWireframe;
	bShowRuleOfThirdsAttr = InArgs._bShowRuleOfThirds;
	bShowThumbZonesAttr = InArgs._bShowThumbZones;
	bUseFine4px8pxGridAttr = InArgs._bUseFine4px8pxGrid;
	bPseudoLocActiveAttr = InArgs._bPseudoLocActive;
	ColorblindModeAttr = InArgs._ColorblindMode;
	SafeAreaGuideAttr = InArgs._SafeAreaGuide;
	SelectedElementAttr = InArgs._SelectedElement;
	bAllowInteractionAttr = InArgs._bAllowInteraction;
	bPassThroughModeAttr = InArgs._bPassThroughMode;
	bShowNineSliceGuidesAttr = InArgs._bShowNineSliceGuides;
	bShowSelectionChromeAttr = InArgs._bShowSelectionChrome;

	SetClipping(EWidgetClipping::ClipToBoundsAlways);

	OnSelectElement = InArgs._OnSelectElement;
	OnOffsetChanged = InArgs._OnOffsetChanged;
	OnSizeChanged = InArgs._OnSizeChanged;
	OnDragEnded = InArgs._OnDragEnded;
	OnDeleteElement = InArgs._OnDeleteElement;
	OnRenameElement = InArgs._OnRenameElement;
	OnElementContextMenu = InArgs._OnElementContextMenu;
	OnGuidesChanged = InArgs._OnGuidesChanged;
	OnQueryDragMetrics = InArgs._OnQueryDragMetrics;
	OnToggleSelectionChrome = InArgs._OnToggleSelectionChrome;

	CanvasDimensions = FVector2D(CanvasWidth, CanvasHeight);

	ChildSlot
	[
		SAssignNew(CanvasSizeBox, SBox)
		.WidthOverride(CanvasWidth)
		.HeightOverride(CanvasHeight)
		[
			InArgs._Content.Widget
		]
	];
}

void SUIForgeCanvasOverlay::SetCanvasDimensions(const FVector2D& NewDims)
{
	const float SafeW = FMath::IsFinite(NewDims.X) ? FMath::Clamp(NewDims.X, 320.0f, 3840.0f) : CanvasWidth;
	const float SafeH = FMath::IsFinite(NewDims.Y) ? FMath::Clamp(NewDims.Y, 320.0f, 3840.0f) : CanvasHeight;
	CanvasDimensions = FVector2D(SafeW, SafeH);
	for (float& X : VerticalGuideXs)
	{
		X = FMath::Clamp(FMath::IsFinite(X) ? X : 0.0f, 0.0f, SafeW);
	}
	for (float& Y : HorizontalGuideYs)
	{
		Y = FMath::Clamp(FMath::IsFinite(Y) ? Y : 0.0f, 0.0f, SafeH);
	}
	if (CanvasSizeBox.IsValid())
	{
		CanvasSizeBox->SetWidthOverride(SafeW);
		CanvasSizeBox->SetHeightOverride(SafeH);
	}
}

void SUIForgeCanvasOverlay::SetSnapStep(float InStepPx)
{
	SnapStepPx = FMath::IsFinite(InStepPx) ? FMath::Clamp(InStepPx, 1.0f, 128.0f) : 8.0f;
}

void SUIForgeCanvasOverlay::SetGuides(const TArray<float>& InVGuides, const TArray<float>& InHGuides)
{
	VerticalGuideXs.Reset(InVGuides.Num());
	for (float X : InVGuides)
	{
		if (FMath::IsFinite(X))
		{
			VerticalGuideXs.Add(FMath::Clamp(X, 0.0f, static_cast<float>(CanvasDimensions.X)));
		}
	}
	HorizontalGuideYs.Reset(InHGuides.Num());
	for (float Y : InHGuides)
	{
		if (FMath::IsFinite(Y))
		{
			HorizontalGuideYs.Add(FMath::Clamp(Y, 0.0f, static_cast<float>(CanvasDimensions.Y)));
		}
	}
}

void SUIForgeCanvasOverlay::AddVerticalGuideAt(float X)
{
	const float Clamped = FMath::Clamp(FMath::IsFinite(X) ? X : static_cast<float>(CanvasDimensions.X * 0.5), 0.0f, static_cast<float>(CanvasDimensions.X));
	VerticalGuideXs.Add(Clamped);
	EmitGuidesChanged();
}

void SUIForgeCanvasOverlay::AddHorizontalGuideAt(float Y)
{
	const float Clamped = FMath::Clamp(FMath::IsFinite(Y) ? Y : static_cast<float>(CanvasDimensions.Y * 0.5), 0.0f, static_cast<float>(CanvasDimensions.Y));
	HorizontalGuideYs.Add(Clamped);
	EmitGuidesChanged();
}

void SUIForgeCanvasOverlay::ClearGuides()
{
	if (VerticalGuideXs.Num() == 0 && HorizontalGuideYs.Num() == 0)
	{
		return;
	}
	VerticalGuideXs.Reset();
	HorizontalGuideYs.Reset();
	SnappedVGuideIndex = INDEX_NONE;
	SnappedHGuideIndex = INDEX_NONE;
	EmitGuidesChanged();
}

void SUIForgeCanvasOverlay::EmitGuidesChanged() const
{
	OnGuidesChanged.ExecuteIfBound(VerticalGuideXs, HorizontalGuideYs);
}

bool SUIForgeCanvasOverlay::HitTestGuides(const FVector2D& LocalPos, bool& OutIsVertical, int32& OutIndex) const
{
	constexpr float GuideTol = 6.0f;
	float BestDist = GuideTol + 0.001f;
	bool bFound = false;

	for (int32 i = 0; i < VerticalGuideXs.Num(); ++i)
	{
		const float Dist = FMath::Abs(static_cast<float>(LocalPos.X) - VerticalGuideXs[i]);
		if (Dist < BestDist)
		{
			BestDist = Dist;
			OutIsVertical = true;
			OutIndex = i;
			bFound = true;
		}
	}
	for (int32 i = 0; i < HorizontalGuideYs.Num(); ++i)
	{
		const float Dist = FMath::Abs(static_cast<float>(LocalPos.Y) - HorizontalGuideYs[i]);
		if (Dist < BestDist)
		{
			BestDist = Dist;
			OutIsVertical = false;
			OutIndex = i;
			bFound = true;
		}
	}
	return bFound;
}

SUIForgeCanvasOverlay::~SUIForgeCanvasOverlay()
{
	EndActiveDrag();
}

void SUIForgeCanvasOverlay::SetElementRects(const TArray<FUIForgeCanvasElementRect>& InRects)
{
	ElementRects = InRects;
}

void SUIForgeCanvasOverlay::SetActiveDragContext(FName ElementName, const FVector2D& CurrentOffset, const FVector2D& CurrentSize)
{
	if (ActiveDragMode == EDragMode::None)
	{
		DragElementName = ElementName;
		CurrentKnownOffset = FVector2D(
			FMath::IsFinite(CurrentOffset.X) ? FMath::Clamp(CurrentOffset.X, -4000.0, 4000.0) : 0.0,
			FMath::IsFinite(CurrentOffset.Y) ? FMath::Clamp(CurrentOffset.Y, -4000.0, 4000.0) : 0.0);
		CurrentKnownSize = FVector2D(
			FMath::IsFinite(CurrentSize.X) ? FMath::Clamp(CurrentSize.X, 0.0, 4096.0) : 0.0,
			FMath::IsFinite(CurrentSize.Y) ? FMath::Clamp(CurrentSize.Y, 0.0, 4096.0) : 0.0);
	}
}

const FUIForgeCanvasElementRect* SUIForgeCanvasOverlay::FindRect(FName ElementName) const
{
	if (ElementName.IsNone())
	{
		return nullptr;
	}
	for (const FUIForgeCanvasElementRect& R : ElementRects)
	{
		if (R.ElementName == ElementName)
		{
			return &R;
		}
	}
	return nullptr;
}

FVector2D SUIForgeCanvasOverlay::ClampAndSnap(const FVector2D& Value, bool bSnap, float MinGrid) const
{
	FVector2D Out = Value;
	if (bSnap && MinGrid > 0.5f)
	{
		Out.X = FMath::GridSnap(Out.X, MinGrid);
		Out.Y = FMath::GridSnap(Out.Y, MinGrid);
	}
	Out.X = FMath::IsFinite(Out.X) ? Out.X : 0.0f;
	Out.Y = FMath::IsFinite(Out.Y) ? Out.Y : 0.0f;
	return Out;
}

SUIForgeCanvasOverlay::EDragMode SUIForgeCanvasOverlay::HitTestHandles(const FVector2D& LocalPos, const FUIForgeCanvasElementRect& Rect) const
{
	const FVector2D P0 = Rect.TopLeft;
	const FVector2D P1 = Rect.TopLeft + Rect.Size;

	const bool bCanResize = (Rect.bHasCanvasSlot || Rect.bHasSizeBox);
	if (bCanResize)
	{
		FVector2D HandlePos[8];
		UIForgeCanvasPrivate::ComputeHandlePositions(Rect, HandlePos);
		static const EDragMode Modes[8] = {
			EDragMode::ResizeNW, EDragMode::ResizeN, EDragMode::ResizeNE, EDragMode::ResizeE,
			EDragMode::ResizeSE, EDragMode::ResizeS, EDragMode::ResizeSW, EDragMode::ResizeW
		};
		const double HitRadSq = UIForgeCanvasPrivate::HandleHitRadius * UIForgeCanvasPrivate::HandleHitRadius;
		for (int32 i = 0; i < 8; ++i)
		{
			if (FVector2D::DistSquared(LocalPos, HandlePos[i]) <= HitRadSq)
			{
				return Modes[i];
			}
		}
	}

	if (LocalPos.X >= P0.X && LocalPos.X <= P1.X && LocalPos.Y >= P0.Y && LocalPos.Y <= P1.Y)
	{
		return EDragMode::Move;
	}

	return EDragMode::None;
}

FName SUIForgeCanvasOverlay::HitTestElementBody(const FVector2D& LocalPos, bool bAllowInnerButtonText) const
{
	// Compare root-to-leaf ZOrderPath lexicographically so ANY child inside a higher-Z container
	// (e.g., Bot Head or Fight Buttons inside PvEWrap) ALWAYS beats its parent container (e.g., FightCard).
	// If one path is a strict prefix of another, the deeper child wins. Tie-break by HierarchyDepth, then smaller area.
	auto IsCandidateBetter = [](const FUIForgeCanvasElementRect& A, const FUIForgeCanvasElementRect& B, double AreaA, double AreaB) -> bool
	{
		const int32 MinLen = FMath::Min(A.ZOrderPath.Num(), B.ZOrderPath.Num());
		for (int32 i = 0; i < MinLen; ++i)
		{
			if (A.ZOrderPath[i] != B.ZOrderPath[i])
			{
				return A.ZOrderPath[i] > B.ZOrderPath[i];
			}
		}
		if (A.ZOrderPath.Num() != B.ZOrderPath.Num())
		{
			return A.ZOrderPath.Num() > B.ZOrderPath.Num();
		}
		if (A.ZOrder != B.ZOrder)
		{
			return A.ZOrder > B.ZOrder;
		}
		if (A.HierarchyDepth != B.HierarchyDepth)
		{
			return A.HierarchyDepth > B.HierarchyDepth;
		}
		return AreaA < AreaB;
	};

	const FUIForgeCanvasElementRect* BestRect = nullptr;
	double BestArea = TNumericLimits<double>::Max();

	for (const FUIForgeCanvasElementRect& R : ElementRects)
	{
		if (R.Size.X < 2.0f || R.Size.Y < 2.0f)
		{
			continue;
		}
		if (LocalPos.X >= R.TopLeft.X && LocalPos.X <= R.TopLeft.X + R.Size.X
			&& LocalPos.Y >= R.TopLeft.Y && LocalPos.Y <= R.TopLeft.Y + R.Size.Y)
		{
			const double Area = static_cast<double>(R.Size.X) * static_cast<double>(R.Size.Y);
			if (!BestRect || IsCandidateBetter(R, *BestRect, Area, BestArea))
			{
				BestRect = &R;
				BestArea = Area;
			}
		}
	}

	if (!BestRect)
	{
		return NAME_None;
	}

	// H1: Normal clicks on a UTextBlock nested directly inside a UButton select the parent UButton.
	// Hold Ctrl+Click (or pick from ELEMENTS list) to target the inner text label directly.
	if (!bAllowInnerButtonText && BestRect->bIsText && !BestRect->ParentElementName.IsNone())
	{
		if (const FUIForgeCanvasElementRect* ParentRect = FindRect(BestRect->ParentElementName))
		{
			if (ParentRect->bIsButton)
			{
				return ParentRect->ElementName;
			}
		}
	}

	return BestRect->ElementName;
}

void SUIForgeCanvasOverlay::EndActiveDrag()
{
	const EDragMode EndedMode = ActiveDragMode;
	const bool bWasWidgetDrag = (EndedMode != EDragMode::None && EndedMode != EDragMode::MoveVGuide && EndedMode != EDragMode::MoveHGuide);
	const bool bWasGuideDrag = (EndedMode == EDragMode::MoveVGuide || EndedMode == EDragMode::MoveHGuide);
	const bool bDidMove = bDragMoved;
	const FName EndedElem = DragElementName;

	ActiveDragMode = EDragMode::None;
	bDragMoved = false;
	DragGuideIndex = INDEX_NONE;
	SnappedVGuideIndex = INDEX_NONE;
	SnappedHGuideIndex = INDEX_NONE;

	if (!bDidMove)
	{
		if (ActiveTransaction.IsValid())
		{
			ActiveTransaction->Cancel();
		}
		ActiveTransaction.Reset();
		return;
	}

	ActiveTransaction.Reset(); // Commits single FScopedTransaction cleanly

	if (bWasGuideDrag)
	{
		EmitGuidesChanged();
	}
	if (bWasWidgetDrag && !EndedElem.IsNone())
	{
		OnDragEnded.ExecuteIfBound(EndedElem);
	}
}

int32 SUIForgeCanvasOverlay::OnPaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	int32 OutLayerId = SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const int32 OverlayLayer = OutLayerId + 1;
	const FVector2D GeoSize = AllottedGeometry.GetLocalSize();
	const float W = FMath::Max(GeoSize.X, 1.0f);
	const float H = FMath::Max(GeoSize.Y, 1.0f);
	const bool bGeoValidForLabels = (GeoSize.X >= 80.0f && GeoSize.Y >= 80.0f);
	const FLinearColor AccentP = FUIForgeStyle::AccentPrimary();
	const FLinearColor AccentS = FUIForgeStyle::AccentSecondary();
	const FLinearColor GridBase = FUIForgeStyle::GridLineColor();
	const FLinearColor GuideVCol = FUIForgeStyle::GuideVColor();
	const FLinearColor GuideHCol = FUIForgeStyle::GuideHColor();
	const FLinearColor RulerBg = FUIForgeStyle::RulerBgColor();
	const FLinearColor TxtMuted = FUIForgeStyle::TextMuted();
	const FLinearColor TxtPrimary = FUIForgeStyle::TextPrimary();
	const FLinearColor TxtOnAccent = FUIForgeStyle::TextOnAccent();

	// 1. Toggleable Grid: Fine 4/8/16px spacing grid OR classic 40/160px layout grid
	if (bUseFine4px8pxGridAttr.Get(false))
	{
		const FLinearColor Col4(GridBase.R, GridBase.G, GridBase.B, GridBase.A * 0.45f);
		const FLinearColor Col8(AccentS.R, AccentS.G, AccentS.B, 0.16f);
		const FLinearColor Col16(AccentP.R, AccentP.G, AccentP.B, 0.28f);
		// Draw 4px ticks smoothly when viewport is moderate so Slate stays ultra-responsive.
		const float Step = (W <= 1920.0f && H <= 1920.0f) ? 8.0f : 16.0f;
		for (float X = 0.0f; X <= W; X += Step)
		{
			const bool bMajor16 = FMath::IsNearlyZero(FMath::Fmod(X, 16.0f), 0.25f);
			UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer, AllottedGeometry, FVector2D(X, 0.0f), FVector2D(X, H), bMajor16 ? Col16 : Col8, bMajor16 ? 1.1f : 1.0f);
		}
		for (float Y = 0.0f; Y <= H; Y += Step)
		{
			const bool bMajor16 = FMath::IsNearlyZero(FMath::Fmod(Y, 16.0f), 0.25f);
			UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer, AllottedGeometry, FVector2D(0.0f, Y), FVector2D(W, Y), bMajor16 ? Col16 : Col8, bMajor16 ? 1.1f : 1.0f);
		}
		// Subtle 4px cross-dot ticks inside top-left 256x256 guide corner for precision alignment without line bloat
		const float FineMaxX = FMath::Min(W, 256.0f);
		const float FineMaxY = FMath::Min(H, 256.0f);
		for (float X = 4.0f; X <= FineMaxX; X += 8.0f)
		{
			UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer, AllottedGeometry, FVector2D(X, 0.0f), FVector2D(X, FineMaxY), Col4, 1.0f);
		}
		for (float Y = 4.0f; Y <= FineMaxY; Y += 8.0f)
		{
			UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer, AllottedGeometry, FVector2D(0.0f, Y), FVector2D(FineMaxX, Y), Col4, 1.0f);
		}
		if (bGeoValidForLabels)
		{
			UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 4, AllottedGeometry, FVector2D(28.0f, 24.0f), TEXT("4 / 8 / 16px GRID"), AccentS, 9);
		}
	}
	else if (bShowGridAttr.Get(false))
	{
		const FLinearColor MajorCol(AccentP.R, AccentP.G, AccentP.B, 0.24f);
		const FLinearColor MinorCol(GridBase.R, GridBase.G, GridBase.B, GridBase.A);
		for (float X = 0.0f; X <= W; X += 40.0f)
		{
			const bool bMajor = FMath::IsNearlyZero(FMath::Fmod(X, 160.0f), 0.5f);
			UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer, AllottedGeometry, FVector2D(X, 0.0f), FVector2D(X, H), bMajor ? MajorCol : MinorCol, 1.0f);
		}
		for (float Y = 0.0f; Y <= H; Y += 40.0f)
		{
			const bool bMajor = FMath::IsNearlyZero(FMath::Fmod(Y, 160.0f), 0.5f);
			UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer, AllottedGeometry, FVector2D(0.0f, Y), FVector2D(W, Y), bMajor ? MajorCol : MinorCol, 1.0f);
		}
	}

	// 2. Toggleable Rule of Thirds
	if (bShowRuleOfThirdsAttr.Get(false))
	{
		const FLinearColor ThirdsCol(AccentS.R, AccentS.G, AccentS.B, 0.52f);
		for (int32 I = 1; I <= 2; ++I)
		{
			const float X = W * (static_cast<float>(I) / 3.0f);
			const float Y = H * (static_cast<float>(I) / 3.0f);
			UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer, AllottedGeometry, FVector2D(X, 0.0f), FVector2D(X, H), ThirdsCol, 1.2f);
			UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer, AllottedGeometry, FVector2D(0.0f, Y), FVector2D(W, Y), ThirdsCol, 1.2f);
		}
	}

	// 3. Toggleable Wireframe Bounds
	if (bShowWireframeAttr.Get(false))
	{
		for (const FUIForgeCanvasElementRect& R : ElementRects)
		{
			FLinearColor WireCol = R.bIsText
				? FLinearColor(0.96f, 0.62f, 0.04f, 0.55f)
				: FLinearColor(0.55f, 0.72f, 0.90f, 0.35f);
			if (R.bIsLowContrast)
			{
				WireCol = FLinearColor(0.94f, 0.27f, 0.27f, 0.85f);
			}
			else if (R.bIsUnmapped)
			{
				WireCol = FLinearColor(0.96f, 0.62f, 0.04f, 0.75f);
			}
			UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 1, AllottedGeometry, R.TopLeft, R.Size, WireCol, 1.0f);
		}
	}

	// 4. Safe-Area & Mobile Notch Guides
	const EUIForgeSafeAreaGuide Guide = SafeAreaGuideAttr.Get(EUIForgeSafeAreaGuide::None);
	if (Guide == EUIForgeSafeAreaGuide::TV_16_9)
	{
		const FVector2D ActionPos(W * 0.05f, H * 0.05f);
		const FVector2D ActionSize(W * 0.90f, H * 0.90f);
		const FVector2D TitlePos(W * 0.10f, H * 0.10f);
		const FVector2D TitleSize(W * 0.80f, H * 0.80f);
		UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 2, AllottedGeometry, ActionPos, ActionSize, FLinearColor(0.13f, 0.77f, 0.37f, 0.68f), 1.6f);
		UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 2, AllottedGeometry, ActionPos + FVector2D(6.0f, 4.0f), TEXT("90% ACTION SAFE"), FLinearColor(0.13f, 0.77f, 0.37f, 0.85f));
		UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 2, AllottedGeometry, TitlePos, TitleSize, FLinearColor(0.96f, 0.62f, 0.04f, 0.75f), 1.6f);
		UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 2, AllottedGeometry, TitlePos + FVector2D(6.0f, 4.0f), TEXT("80% TITLE SAFE"), FLinearColor(0.96f, 0.62f, 0.04f, 0.9f));
	}
	else if (Guide == EUIForgeSafeAreaGuide::Ultrawide_20_9)
	{
		const float SideMargin = W * 0.08f;
		UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(0.0f, 0.0f), FVector2D(SideMargin, H), FLinearColor(0.0f, 0.0f, 0.0f, 0.35f));
		UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(W - SideMargin, 0.0f), FVector2D(SideMargin, H), FLinearColor(0.0f, 0.0f, 0.0f, 0.35f));
		UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(SideMargin, 16.0f), FVector2D(W - SideMargin * 2.0f, H - 32.0f), FLinearColor(0.13f, 0.83f, 0.93f, 0.75f), 1.8f);
		UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(SideMargin + 10.0f, 24.0f), TEXT("20:9 ULTRAWIDE SAFE ZONE"), FLinearColor(0.13f, 0.83f, 0.93f, 0.95f));
	}
	else if (Guide == EUIForgeSafeAreaGuide::PhoneNotch)
	{
		if (H > W)
		{
			// M7: Portrait phone — Dynamic Island pill cutout centered at top edge + bottom home indicator bar
			const float SafeInsetTop = 64.0f;
			const float SafeInsetBottom = 42.0f;
			UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(0.0f, 0.0f), FVector2D(W, SafeInsetTop), FLinearColor(0.94f, 0.27f, 0.27f, 0.14f));
			UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(0.0f, H - SafeInsetBottom), FVector2D(W, SafeInsetBottom), FLinearColor(0.94f, 0.27f, 0.27f, 0.14f));
			// Top pill notch (portrait Dynamic Island)
			UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 3, AllottedGeometry, FVector2D(W * 0.5f - 95.0f, 16.0f), FVector2D(190.0f, 34.0f), FLinearColor(0.01f, 0.01f, 0.02f, 0.92f));
			UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 3, AllottedGeometry, FVector2D(W * 0.5f - 95.0f, 16.0f), FVector2D(190.0f, 34.0f), FLinearColor(0.94f, 0.27f, 0.27f, 0.85f), 1.5f);
			// Home indicator bar
			UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 3, AllottedGeometry, FVector2D(W * 0.5f - 140.0f, H - 18.0f), FVector2D(280.0f, 7.0f), FLinearColor(1.0f, 1.0f, 1.0f, 0.72f));
			// Safe inner rectangle
			UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(16.0f, SafeInsetTop), FVector2D(W - 32.0f, H - SafeInsetTop - SafeInsetBottom), FLinearColor(0.13f, 0.83f, 0.93f, 0.8f), 1.6f);
			UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 3, AllottedGeometry, FVector2D(26.0f, SafeInsetTop + 8.0f), TEXT("PHONE NOTCH / HOME BAR SAFE"), FLinearColor(0.13f, 0.83f, 0.93f, 0.95f));
		}
		else
		{
			// Landscape phone — safe side insets + Dynamic Island pill cutout + bottom home indicator bar
			const float SafeInsetX = 68.0f;
			const float SafeInsetBottom = 38.0f;
			UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(0.0f, 0.0f), FVector2D(SafeInsetX, H), FLinearColor(0.94f, 0.27f, 0.27f, 0.14f));
			UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(W - SafeInsetX, 0.0f), FVector2D(SafeInsetX, H), FLinearColor(0.94f, 0.27f, 0.27f, 0.14f));
			// Pill notch (left landscape cutout)
			UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 3, AllottedGeometry, FVector2D(18.0f, H * 0.5f - 85.0f), FVector2D(34.0f, 170.0f), FLinearColor(0.01f, 0.01f, 0.02f, 0.92f));
			UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 3, AllottedGeometry, FVector2D(18.0f, H * 0.5f - 85.0f), FVector2D(34.0f, 170.0f), FLinearColor(0.94f, 0.27f, 0.27f, 0.85f), 1.5f);
			// Home indicator bar
			UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 3, AllottedGeometry, FVector2D(W * 0.5f - 160.0f, H - 18.0f), FVector2D(320.0f, 7.0f), FLinearColor(1.0f, 1.0f, 1.0f, 0.72f));
			// Safe inner rectangle
			UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(SafeInsetX, 16.0f), FVector2D(W - SafeInsetX * 2.0f, H - SafeInsetBottom - 16.0f), FLinearColor(0.13f, 0.83f, 0.93f, 0.8f), 1.6f);
			UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 3, AllottedGeometry, FVector2D(SafeInsetX + 10.0f, 24.0f), TEXT("PHONE NOTCH / HOME BAR SAFE"), FLinearColor(0.13f, 0.83f, 0.93f, 0.95f));
		}
	}
	else if (Guide == EUIForgeSafeAreaGuide::Tablet_4_3)
	{
		const float CropW = H * (4.0f / 3.0f);
		const float Side = FMath::Max((W - CropW) * 0.5f, 0.0f);
		UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(0.0f, 0.0f), FVector2D(Side, H), FLinearColor(0.0f, 0.0f, 0.0f, 0.35f));
		UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(W - Side, 0.0f), FVector2D(Side, H), FLinearColor(0.0f, 0.0f, 0.0f, 0.35f));
		UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(Side, 0.0f), FVector2D(CropW, H), FLinearColor(0.96f, 0.62f, 0.04f, 0.82f), 1.8f);
		UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 3, AllottedGeometry, FVector2D(Side + 10.0f, 24.0f), TEXT("4:3 TABLET CENTER CROP"), FLinearColor(0.96f, 0.62f, 0.04f, 0.95f));
	}

	// 4b. Mobile Thumb Zones & 48x48px Touch-Target Audit
	if (bShowThumbZonesAttr.Get(false))
	{
		const float MinDim = FMath::Min(W, H);
		const float EasyR = MinDim * 0.42f;
		const float StretchR = MinDim * 0.62f;

		// Top hard-to-reach dead zone (Red)
		const FVector2D DeadZoneSize(W * 0.46f, H * 0.20f);
		const FVector2D DeadZonePos((W - DeadZoneSize.X) * 0.5f, UIForgeCanvasPrivate::RulerSize + 10.0f);
		UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 2, AllottedGeometry, DeadZonePos, DeadZoneSize, FLinearColor(0.94f, 0.27f, 0.27f, 0.14f));
		UIForgeCanvasPrivate::DrawDashedBoxOutline(OutDrawElements, OverlayLayer + 2, AllottedGeometry, DeadZonePos, DeadZoneSize, FLinearColor(0.94f, 0.27f, 0.27f, 0.72f), 1.4f);
		UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 3, AllottedGeometry, DeadZonePos + FVector2D(10.0f, 6.0f), TEXT("HARD TO REACH (TOP)"), FLinearColor(0.98f, 0.52f, 0.52f, 0.95f), 9);

		// Bottom-center secondary comfort zone (Yellow)
		const FVector2D YellowSize(W * 0.30f, H * 0.16f);
		const FVector2D YellowPos((W - YellowSize.X) * 0.5f, H - YellowSize.Y - 18.0f);
		UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 2, AllottedGeometry, YellowPos, YellowSize, FLinearColor(0.96f, 0.78f, 0.08f, 0.13f));
		UIForgeCanvasPrivate::DrawDashedBoxOutline(OutDrawElements, OverlayLayer + 2, AllottedGeometry, YellowPos, YellowSize, FLinearColor(0.96f, 0.78f, 0.08f, 0.72f), 1.4f);
		UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 3, AllottedGeometry, YellowPos + FVector2D(10.0f, 6.0f), TEXT("COMFORT / SECONDARY"), FLinearColor(0.99f, 0.86f, 0.32f, 0.95f), 9);

		// Left & Right natural thumb arcs (Green Easy inner + soft lime Stretch outer)
		const FLinearColor EasyGreen(0.13f, 0.85f, 0.42f, 0.88f);
		const FLinearColor StretchGreen(0.45f, 0.92f, 0.32f, 0.56f);
		UIForgeCanvasPrivate::DrawCornerArc(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(0.0f, H), EasyR, -HALF_PI, 0.0f, EasyGreen, 2.4f);
		UIForgeCanvasPrivate::DrawCornerArc(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(0.0f, H), StretchR, -HALF_PI, 0.0f, StretchGreen, 1.8f);
		UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 3, AllottedGeometry, FVector2D(28.0f, H - EasyR * 0.55f), TEXT("EASY THUMB"), EasyGreen, 9);
		UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 3, AllottedGeometry, FVector2D(28.0f, H - StretchR * 0.88f), TEXT("STRETCH"), StretchGreen, 9);

		UIForgeCanvasPrivate::DrawCornerArc(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(W, H), EasyR, PI, PI + HALF_PI, EasyGreen, 2.4f);
		UIForgeCanvasPrivate::DrawCornerArc(OutDrawElements, OverlayLayer + 2, AllottedGeometry, FVector2D(W, H), StretchR, PI, PI + HALF_PI, StretchGreen, 1.8f);
		UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 3, AllottedGeometry, FVector2D(FMath::Max(W - 140.0f, 32.0f), H - EasyR * 0.55f), TEXT("EASY THUMB"), EasyGreen, 9);

		// Cyan dashed safe-zone border
		const float SafePadX = FMath::Max(32.0f, W * 0.035f);
		const float SafePadY = FMath::Max(24.0f, H * 0.035f);
		UIForgeCanvasPrivate::DrawDashedBoxOutline(OutDrawElements, OverlayLayer + 2, AllottedGeometry,
			FVector2D(SafePadX, SafePadY), FVector2D(W - SafePadX * 2.0f, H - SafePadY * 2.0f),
			FLinearColor(0.13f, 0.83f, 0.93f, 0.78f), 1.5f);
		UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 3, AllottedGeometry,
			FVector2D(SafePadX + 8.0f, SafePadY + 4.0f), TEXT("SAFE ZONE"), FLinearColor(0.13f, 0.83f, 0.93f, 0.95f), 9);

		// 48x48px Touch-Target Audit on every visible interactive UButton
		const FLinearColor BadTouchCol(0.98f, 0.24f, 0.24f, 0.95f);
		for (const FUIForgeCanvasElementRect& R : ElementRects)
		{
			if (R.bIsButton && (R.Size.X < 48.0f || R.Size.Y < 48.0f))
			{
				UIForgeCanvasPrivate::DrawDashedBoxOutline(OutDrawElements, OverlayLayer + 5, AllottedGeometry, R.TopLeft - FVector2D(2.0f, 2.0f), R.Size + FVector2D(4.0f, 4.0f), BadTouchCol, 1.8f, 5.0f, 4.0f);
				const FVector2D ChipPos(R.TopLeft.X, FMath::Max(R.TopLeft.Y - 19.0f, UIForgeCanvasPrivate::RulerSize + 2.0f));
				UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 6, AllottedGeometry, ChipPos, FVector2D(52.0f, 17.0f), FLinearColor(0.45f, 0.05f, 0.05f, 0.92f));
				UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 7, AllottedGeometry, ChipPos + FVector2D(4.0f, 1.0f), TEXT("<48px"), FLinearColor(1.0f, 0.82f, 0.82f, 1.0f), 9);
			}
		}
	}

	// 5. Pixel Rulers along top (0..W) and left (0..H)
	if (bGeoValidForLabels)
	{
		const FLinearColor RulerTick(TxtMuted.R, TxtMuted.G, TxtMuted.B, 0.55f);
		UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 3, AllottedGeometry, FVector2D(0.0f, 0.0f), FVector2D(W, UIForgeCanvasPrivate::RulerSize), RulerBg);
		UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 3, AllottedGeometry, FVector2D(0.0f, UIForgeCanvasPrivate::RulerSize), FVector2D(UIForgeCanvasPrivate::RulerSize, H - UIForgeCanvasPrivate::RulerSize), RulerBg);
		for (int32 X = 0; X <= static_cast<int32>(W); X += 100)
		{
			const bool bMajor = (X % 200 == 0);
			const float TickH = bMajor ? 10.0f : 5.0f;
			UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer + 4, AllottedGeometry,
				FVector2D(static_cast<float>(X), UIForgeCanvasPrivate::RulerSize - TickH), FVector2D(static_cast<float>(X), UIForgeCanvasPrivate::RulerSize),
				RulerTick, 1.0f);
			if (bMajor && X > 0)
			{
				UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 4, AllottedGeometry, FVector2D(static_cast<float>(X) + 3.0f, 2.0f), FString::FromInt(X), TxtMuted, 9);
			}
		}
		for (int32 Y = 100; Y <= static_cast<int32>(H); Y += 100)
		{
			const bool bMajor = (Y % 200 == 0);
			const float TickW = bMajor ? 10.0f : 5.0f;
			UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer + 4, AllottedGeometry,
				FVector2D(UIForgeCanvasPrivate::RulerSize - TickW, static_cast<float>(Y)), FVector2D(UIForgeCanvasPrivate::RulerSize, static_cast<float>(Y)),
				RulerTick, 1.0f);
			if (bMajor)
			{
				UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 4, AllottedGeometry, FVector2D(2.0f, static_cast<float>(Y) + 2.0f), FString::FromInt(Y), TxtMuted, 9);
			}
		}
	}

	// 5b. Movable X & Y Ruler Guidelines (theme-aware GuideV/GuideH colors)
	const FLinearColor ChipBg = FUIForgeStyle::CardBg();
	for (int32 i = 0; i < VerticalGuideXs.Num(); ++i)
	{
		const float GX = VerticalGuideXs[i];
		const bool bHighlighted = (ActiveDragMode == EDragMode::MoveVGuide && DragGuideIndex == i) || (SnappedVGuideIndex == i);
		const FLinearColor LineCol = bHighlighted
			? FLinearColor(FMath::Min(GuideVCol.R + 0.12f, 1.0f), FMath::Min(GuideVCol.G + 0.12f, 1.0f), FMath::Min(GuideVCol.B + 0.12f, 1.0f), 1.0f)
			: FLinearColor(GuideVCol.R, GuideVCol.G, GuideVCol.B, 0.85f);
		UIForgeCanvasPrivate::DrawDashedLine(OutDrawElements, OverlayLayer + 4, AllottedGeometry,
			FVector2D(GX, 0.0f), FVector2D(GX, H), LineCol, bHighlighted ? 2.2f : 1.3f, 7.0f, 5.0f);
		if (bGeoValidForLabels)
		{
			const FString PillText = FString::Printf(TEXT("X:%.0f"), GX);
			const float PillX = FMath::Clamp(GX + 3.0f, UIForgeCanvasPrivate::RulerSize + 2.0f, FMath::Max(W - 56.0f, 22.0f));
			UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 8, AllottedGeometry, FVector2D(PillX, 1.0f), FVector2D(50.0f, 17.0f), ChipBg);
			UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 8, AllottedGeometry, FVector2D(PillX, 1.0f), FVector2D(50.0f, 17.0f), LineCol, 1.0f);
			UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 9, AllottedGeometry, FVector2D(PillX + 4.0f, 1.0f), PillText, LineCol, 9);
		}
	}
	for (int32 i = 0; i < HorizontalGuideYs.Num(); ++i)
	{
		const float GY = HorizontalGuideYs[i];
		const bool bHighlighted = (ActiveDragMode == EDragMode::MoveHGuide && DragGuideIndex == i) || (SnappedHGuideIndex == i);
		const FLinearColor LineCol = bHighlighted
			? FLinearColor(FMath::Min(GuideHCol.R + 0.12f, 1.0f), FMath::Min(GuideHCol.G + 0.12f, 1.0f), FMath::Min(GuideHCol.B + 0.12f, 1.0f), 1.0f)
			: FLinearColor(GuideHCol.R, GuideHCol.G, GuideHCol.B, 0.85f);
		UIForgeCanvasPrivate::DrawDashedLine(OutDrawElements, OverlayLayer + 4, AllottedGeometry,
			FVector2D(0.0f, GY), FVector2D(W, GY), LineCol, bHighlighted ? 2.2f : 1.3f, 7.0f, 5.0f);
		if (bGeoValidForLabels)
		{
			const FString PillText = FString::Printf(TEXT("Y:%.0f"), GY);
			const float PillY = FMath::Clamp(GY + 3.0f, UIForgeCanvasPrivate::RulerSize + 2.0f, FMath::Max(H - 20.0f, 22.0f));
			UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 8, AllottedGeometry, FVector2D(2.0f, PillY), FVector2D(48.0f, 17.0f), ChipBg);
			UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 8, AllottedGeometry, FVector2D(2.0f, PillY), FVector2D(48.0f, 17.0f), LineCol, 1.0f);
			UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 9, AllottedGeometry, FVector2D(5.0f, PillY + 1.0f), PillText, LineCol, 9);
		}
	}

	// Active Accessibility / Localization Indicator Chips on top ruler (guarded against tiny transient layouts)
	if (bGeoValidForLabels)
	{
		float ChipRightX = W - 8.0f;
		const EUIForgeColorblindMode CBMode = ColorblindModeAttr.Get(EUIForgeColorblindMode::Normal);
		if (CBMode != EUIForgeColorblindMode::Normal)
		{
			const FString CBLabel = UIForgeCanvasPrivate::ColorblindChipLabel(CBMode);
			const float CBW = FMath::Max(128.0f, static_cast<float>(CBLabel.Len()) * 7.8f + 16.0f);
			ChipRightX -= CBW;
			UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 8, AllottedGeometry, FVector2D(ChipRightX, 1.0f), FVector2D(CBW, 18.0f), AccentS);
			UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 8, AllottedGeometry, FVector2D(ChipRightX, 1.0f), FVector2D(CBW, 18.0f), TxtPrimary, 1.0f);
			UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 9, AllottedGeometry, FVector2D(ChipRightX + 7.0f, 1.0f), CBLabel, TxtOnAccent, 9);
			ChipRightX -= 8.0f;
		}
		if (bPseudoLocActiveAttr.Get(false))
		{
			const FString PLText = TEXT("PSEUDO-LOC +40%");
			const float PLW = 132.0f;
			ChipRightX -= PLW;
			UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 8, AllottedGeometry, FVector2D(ChipRightX, 1.0f), FVector2D(PLW, 18.0f), AccentP);
			UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 8, AllottedGeometry, FVector2D(ChipRightX, 1.0f), FVector2D(PLW, 18.0f), TxtPrimary, 1.0f);
			UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 9, AllottedGeometry, FVector2D(ChipRightX + 7.0f, 1.0f), PLText, TxtOnAccent, 9);
			ChipRightX -= 8.0f;
		}
		if (!bPassThroughModeAttr.Get(false) && !bShowSelectionChromeAttr.Get(true))
		{
			const FString BHText = TEXT("BOX HIDDEN (H)");
			const float BHW = 112.0f;
			if (ChipRightX - BHW >= UIForgeCanvasPrivate::RulerSize + 4.0f)
			{
				ChipRightX -= BHW;
				UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 8, AllottedGeometry, FVector2D(ChipRightX, 1.0f), FVector2D(BHW, 18.0f), ChipBg);
				UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 8, AllottedGeometry, FVector2D(ChipRightX, 1.0f), FVector2D(BHW, 18.0f), AccentS, 1.0f);
				UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 9, AllottedGeometry, FVector2D(ChipRightX + 7.0f, 1.0f), BHText, AccentS, 9);
			}
		}
	}

	// 6. Selected Element Highlight (outward-offset thin resting frame, auto-ghost corner ticks + neighbor gap readouts while dragging/resizing, or hidden via H / Box toggle)
	const FName SelName = SelectedElementAttr.Get(NAME_None);
	if (!bPassThroughModeAttr.Get(false) && bShowSelectionChromeAttr.Get(true))
	{
		if (const FUIForgeCanvasElementRect* SelRect = FindRect(SelName))
		{
			const bool bActivelyTransforming = (ActiveDragMode != EDragMode::None
				&& ActiveDragMode != EDragMode::MoveVGuide
				&& ActiveDragMode != EDragMode::MoveHGuide
				&& bDragMoved);
			const FLinearColor SelSolid(AccentP.R, AccentP.G, AccentP.B, bActivelyTransforming ? 0.72f : 0.90f);

			if (bActivelyTransforming)
			{
				// Auto-ghost chrome: razor-thin 1px outward L-corner ticks so 100% of real art edges stay visible!
				UIForgeCanvasPrivate::DrawCornerTicks(OutDrawElements, OverlayLayer + 6, AllottedGeometry, SelRect->TopLeft, SelRect->Size, SelSolid, 1.0f, 6.0f, UIForgeCanvasPrivate::SelectionOutset);

				// Live neighbor gap readouts (0..24px facing edges with >=4px perpendicular overlap)
				constexpr double MaxGapPx = 24.0;
				constexpr double MinOverlapPx = 4.0;
				const double FullAreaThresh = 0.85 * static_cast<double>(W) * static_cast<double>(H);
				const FVector2D S0 = SelRect->TopLeft;
				const FVector2D S1 = SelRect->TopLeft + SelRect->Size;

				struct FGapHit { bool bFound = false; double Gap = MaxGapPx + 1.0; FVector2D A = FVector2D::ZeroVector; FVector2D B = FVector2D::ZeroVector; bool bHoriz = true; };
				FGapHit GapL, GapR, GapT, GapB;

				for (const FUIForgeCanvasElementRect& N : ElementRects)
				{
					if (N.ElementName == SelName || N.ElementName == SelRect->ParentElementName || N.ParentElementName == SelName)
					{
						continue;
					}
					if (N.Size.X < 2.0 || N.Size.Y < 2.0 || (N.Size.X * N.Size.Y) >= FullAreaThresh)
					{
						continue;
					}
					const FVector2D N0 = N.TopLeft;
					const FVector2D N1 = N.TopLeft + N.Size;

					const double OverlapY = FMath::Min(S1.Y, N1.Y) - FMath::Max(S0.Y, N0.Y);
					if (OverlapY >= MinOverlapPx)
					{
						const double MidY = 0.5 * (FMath::Max(S0.Y, N0.Y) + FMath::Min(S1.Y, N1.Y));
						if (N1.X <= S0.X)
						{
							const double G = S0.X - N1.X;
							if (G <= MaxGapPx && G < GapL.Gap) { GapL = { true, G, FVector2D(N1.X, MidY), FVector2D(S0.X, MidY), true }; }
						}
						else if (N0.X >= S1.X)
						{
							const double G = N0.X - S1.X;
							if (G <= MaxGapPx && G < GapR.Gap) { GapR = { true, G, FVector2D(S1.X, MidY), FVector2D(N0.X, MidY), true }; }
						}
					}

					const double OverlapX = FMath::Min(S1.X, N1.X) - FMath::Max(S0.X, N0.X);
					if (OverlapX >= MinOverlapPx)
					{
						const double MidX = 0.5 * (FMath::Max(S0.X, N0.X) + FMath::Min(S1.X, N1.X));
						if (N1.Y <= S0.Y)
						{
							const double G = S0.Y - N1.Y;
							if (G <= MaxGapPx && G < GapT.Gap) { GapT = { true, G, FVector2D(MidX, N1.Y), FVector2D(MidX, S0.Y), false }; }
						}
						else if (N0.Y >= S1.Y)
						{
							const double G = N0.Y - S1.Y;
							if (G <= MaxGapPx && G < GapB.Gap) { GapB = { true, G, FVector2D(MidX, S1.Y), FVector2D(MidX, N0.Y), false }; }
						}
					}
				}

				const FLinearColor GapCol(0.13f, 0.88f, 0.96f, 0.92f);
				const FGapHit Gaps[4] = { GapL, GapR, GapT, GapB };
				for (const FGapHit& GH : Gaps)
				{
					if (!GH.bFound || !FMath::IsFinite(GH.Gap)) { continue; }
					UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer + 7, AllottedGeometry, GH.A, GH.B, GapCol, 1.0f);
					if (GH.bHoriz)
					{
						UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer + 7, AllottedGeometry, GH.A + FVector2D(0.0, -3.0), GH.A + FVector2D(0.0, 3.0), GapCol, 1.0f);
						UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer + 7, AllottedGeometry, GH.B + FVector2D(0.0, -3.0), GH.B + FVector2D(0.0, 3.0), GapCol, 1.0f);
					}
					else
					{
						UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer + 7, AllottedGeometry, GH.A + FVector2D(-3.0, 0.0), GH.A + FVector2D(3.0, 0.0), GapCol, 1.0f);
						UIForgeCanvasPrivate::DrawLine(OutDrawElements, OverlayLayer + 7, AllottedGeometry, GH.B + FVector2D(-3.0, 0.0), GH.B + FVector2D(3.0, 0.0), GapCol, 1.0f);
					}
					if (bGeoValidForLabels)
					{
						const FString GText = FString::Printf(TEXT("%.0fpx"), GH.Gap);
						const float PillW = 40.0f;
						const float PillH = 15.0f;
						const FVector2D Mid = (GH.A + GH.B) * 0.5;
						const float PX = FMath::Clamp(static_cast<float>(Mid.X) - PillW * 0.5f, UIForgeCanvasPrivate::RulerSize + 2.0f, FMath::Max(W - PillW - 2.0f, UIForgeCanvasPrivate::RulerSize + 2.0f));
						const float PY = FMath::Clamp(static_cast<float>(Mid.Y) + (GH.bHoriz ? -PillH - 3.0f : -PillH * 0.5f), UIForgeCanvasPrivate::RulerSize + 2.0f, FMath::Max(H - PillH - 2.0f, UIForgeCanvasPrivate::RulerSize + 2.0f));
						UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 8, AllottedGeometry, FVector2D(PX, PY), FVector2D(PillW, PillH), ChipBg);
						UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 8, AllottedGeometry, FVector2D(PX, PY), FVector2D(PillW, PillH), GapCol, 1.0f);
						UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 9, AllottedGeometry, FVector2D(PX + 4.0f, PY), GText, GapCol, 9);
					}
				}
			}
			else
			{
				// Resting state: razor-thin 1px frame offset +1.5px OUTSIDE bounds (no 4px inner glow!)
				const float Outset = UIForgeCanvasPrivate::SelectionOutset;
				UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 6, AllottedGeometry,
					SelRect->TopLeft - FVector2D(Outset, Outset),
					SelRect->Size + FVector2D(Outset * 2.0f, Outset * 2.0f),
					SelSolid, 1.0f);

				// Live dashed 9-slice cut-line preview on non-rotated widgets with active 9-slice
				if (bShowNineSliceGuidesAttr.Get(true) && SelRect->bHasActive9Slice && !SelRect->bIsRotated
					&& SelRect->Size.X > 8.0 && SelRect->Size.Y > 8.0)
				{
					const FLinearColor SliceCol(0.98f, 0.72f, 0.16f, 0.90f);
					const float MaxX = static_cast<float>(SelRect->Size.X) * 0.49f;
					const float MaxY = static_cast<float>(SelRect->Size.Y) * 0.49f;
					const float CutL = FMath::IsFinite(SelRect->NineSliceRenderedPx.Left) ? FMath::Clamp(SelRect->NineSliceRenderedPx.Left, 0.0f, MaxX) : 0.0f;
					const float CutT = FMath::IsFinite(SelRect->NineSliceRenderedPx.Top) ? FMath::Clamp(SelRect->NineSliceRenderedPx.Top, 0.0f, MaxY) : 0.0f;
					const float CutR = FMath::IsFinite(SelRect->NineSliceRenderedPx.Right) ? FMath::Clamp(SelRect->NineSliceRenderedPx.Right, 0.0f, MaxX) : 0.0f;
					const float CutB = FMath::IsFinite(SelRect->NineSliceRenderedPx.Bottom) ? FMath::Clamp(SelRect->NineSliceRenderedPx.Bottom, 0.0f, MaxY) : 0.0f;
					const FVector2D P0 = SelRect->TopLeft;
					const FVector2D P1 = SelRect->TopLeft + SelRect->Size;
					if (CutL > 0.5f) { UIForgeCanvasPrivate::DrawDashedLine(OutDrawElements, OverlayLayer + 6, AllottedGeometry, FVector2D(P0.X + CutL, P0.Y), FVector2D(P0.X + CutL, P1.Y), SliceCol, 1.3f, 5.0f, 4.0f); }
					if (CutR > 0.5f) { UIForgeCanvasPrivate::DrawDashedLine(OutDrawElements, OverlayLayer + 6, AllottedGeometry, FVector2D(P1.X - CutR, P0.Y), FVector2D(P1.X - CutR, P1.Y), SliceCol, 1.3f, 5.0f, 4.0f); }
					if (CutT > 0.5f) { UIForgeCanvasPrivate::DrawDashedLine(OutDrawElements, OverlayLayer + 6, AllottedGeometry, FVector2D(P0.X, P0.Y + CutT), FVector2D(P1.X, P0.Y + CutT), SliceCol, 1.3f, 5.0f, 4.0f); }
					if (CutB > 0.5f) { UIForgeCanvasPrivate::DrawDashedLine(OutDrawElements, OverlayLayer + 6, AllottedGeometry, FVector2D(P0.X, P1.Y - CutB), FVector2D(P1.X, P1.Y - CutB), SliceCol, 1.3f, 5.0f, 4.0f); }
				}

				// H2: Only draw 8 compact outward-pushed handles when the widget has a non-stretched CanvasPanelSlot or SizeBox override.
				if (SelRect->bHasCanvasSlot || SelRect->bHasSizeBox)
				{
					FVector2D HandlePoints[8];
					UIForgeCanvasPrivate::ComputeHandlePositions(*SelRect, HandlePoints);
					const float HS = UIForgeCanvasPrivate::HandleHalf;
					const FLinearColor HollowBg(ChipBg.R, ChipBg.G, ChipBg.B, 0.65f);
					for (const FVector2D& HP : HandlePoints)
					{
						UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 7, AllottedGeometry, HP - FVector2D(HS, HS), FVector2D(HS * 2.0f, HS * 2.0f), HollowBg);
						UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 8, AllottedGeometry, HP - FVector2D(HS, HS), FVector2D(HS * 2.0f, HS * 2.0f), SelSolid, 1.2f);
					}
				}
			}

			// Chip label clear of outward top/bottom handles and clamped within canvas bounds
			if (bGeoValidForLabels)
			{
				const FString ChipText = FString::Printf(TEXT("%s  %.0f×%.0f"), *SelName.ToString(), SelRect->Size.X, SelRect->Size.Y);
				const float ChipW = FMath::Clamp(static_cast<float>(ChipText.Len()) * 6.5f + 12.0f, 88.0f, 360.0f);
				const float RawChipY = (SelRect->TopLeft.Y > 52.0f) ? (SelRect->TopLeft.Y - 30.0f) : (SelRect->TopLeft.Y + SelRect->Size.Y + 12.0f);
				const float ChipX = FMath::Clamp(static_cast<float>(SelRect->TopLeft.X), UIForgeCanvasPrivate::RulerSize + 2.0f, FMath::Max(W - ChipW - 2.0f, UIForgeCanvasPrivate::RulerSize + 2.0f));
				const float ChipY = FMath::Clamp(RawChipY, UIForgeCanvasPrivate::RulerSize + 2.0f, FMath::Max(H - 21.0f, UIForgeCanvasPrivate::RulerSize + 2.0f));
				const FLinearColor ChipFill(SelSolid.R, SelSolid.G, SelSolid.B, bActivelyTransforming ? 0.85f : 0.95f);
				UIForgeCanvasPrivate::DrawFilledRect(OutDrawElements, OverlayLayer + 7, AllottedGeometry, FVector2D(ChipX, ChipY), FVector2D(ChipW, 19.0f), ChipFill);
				UIForgeCanvasPrivate::DrawBoxOutline(OutDrawElements, OverlayLayer + 7, AllottedGeometry, FVector2D(ChipX, ChipY), FVector2D(ChipW, 19.0f), TxtPrimary, 1.0f);
				UIForgeCanvasPrivate::DrawLabel(OutDrawElements, OverlayLayer + 8, AllottedGeometry, FVector2D(ChipX + 6.0f, ChipY + 1.0f), ChipText, TxtOnAccent, 9);
			}
		}
	}

	return OverlayLayer + 10;
}

FReply SUIForgeCanvasOverlay::OnPreviewMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	// TEST mode: let all clicks/hover pass straight through to live UButton/SButton widgets!
	if (bPassThroughModeAttr.Get(false))
	{
		return FReply::Unhandled();
	}

	if (!bAllowInteractionAttr.Get(true))
	{
		return SCompoundWidget::OnPreviewMouseButtonDown(MyGeometry, MouseEvent);
	}

	const FKey Button = MouseEvent.GetEffectingButton();
	const bool bIsLeft = (Button == EKeys::LeftMouseButton);
	const bool bIsRight = (Button == EKeys::RightMouseButton);
	if (!bIsLeft && !bIsRight)
	{
		return SCompoundWidget::OnPreviewMouseButtonDown(MyGeometry, MouseEvent);
	}

	const FVector2D LocalPos = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	const FVector2D GeoSize = MyGeometry.GetLocalSize();
	if (LocalPos.X < 0.0 || LocalPos.Y < 0.0 || LocalPos.X > GeoSize.X || LocalPos.Y > GeoSize.Y)
	{
		return SCompoundWidget::OnPreviewMouseButtonDown(MyGeometry, MouseEvent);
	}

	const FName CurrentSel = SelectedElementAttr.Get(NAME_None);
	const bool bCtrlDown = MouseEvent.IsControlDown();
	const bool bAltDown = MouseEvent.IsAltDown();

	// Right-click deletes a guide directly under the cursor, or opens element context menu.
	if (bIsRight)
	{
		if (ActiveDragMode == EDragMode::MoveVGuide || ActiveDragMode == EDragMode::MoveHGuide)
		{
			return FReply::Handled();
		}
		bool bIsVertical = false;
		int32 GuideIdx = INDEX_NONE;
		if (HitTestGuides(LocalPos, bIsVertical, GuideIdx))
		{
			if (bIsVertical && VerticalGuideXs.IsValidIndex(GuideIdx))
			{
				VerticalGuideXs.RemoveAt(GuideIdx);
				SnappedVGuideIndex = INDEX_NONE;
				EmitGuidesChanged();
				return FReply::Handled();
			}
			if (!bIsVertical && HorizontalGuideYs.IsValidIndex(GuideIdx))
			{
				HorizontalGuideYs.RemoveAt(GuideIdx);
				SnappedHGuideIndex = INDEX_NONE;
				EmitGuidesChanged();
				return FReply::Handled();
			}
		}

		FName HitElem = HitTestElementBody(LocalPos, bCtrlDown);
		if (HitElem.IsNone() && !CurrentSel.IsNone() && bShowSelectionChromeAttr.Get(true))
		{
			if (const FUIForgeCanvasElementRect* CurRect = FindRect(CurrentSel))
			{
				if (HitTestHandles(LocalPos, *CurRect) != EDragMode::None)
				{
					HitElem = CurrentSel;
				}
			}
		}
		if (!HitElem.IsNone())
		{
			OnSelectElement.ExecuteIfBound(HitElem);
			OnElementContextMenu.ExecuteIfBound(HitElem, MouseEvent.GetScreenSpacePosition());
			return FReply::Handled();
		}
		return SCompoundWidget::OnPreviewMouseButtonDown(MyGeometry, MouseEvent);
	}

	auto BeginDragForRect = [this, &LocalPos](FName TargetName, const FUIForgeCanvasElementRect& SelRect, EDragMode HitMode) -> FReply
	{
		const FVector2D SafeInitScale(
			(FMath::IsFinite(SelRect.RenderScale.X) ? FMath::Max(FMath::Abs(SelRect.RenderScale.X), 0.05) : 1.0),
			(FMath::IsFinite(SelRect.RenderScale.Y) ? FMath::Max(FMath::Abs(SelRect.RenderScale.Y), 0.05) : 1.0));
		const FVector2D UnscaledRectSize(
			(SelRect.UnscaledLocalSize.X > 4.0 && FMath::IsFinite(SelRect.UnscaledLocalSize.X))
				? SelRect.UnscaledLocalSize.X
				: (FMath::IsFinite(SelRect.Size.X) ? (SelRect.Size.X / SafeInitScale.X) : 0.0),
			(SelRect.UnscaledLocalSize.Y > 4.0 && FMath::IsFinite(SelRect.UnscaledLocalSize.Y))
				? SelRect.UnscaledLocalSize.Y
				: (FMath::IsFinite(SelRect.Size.Y) ? (SelRect.Size.Y / SafeInitScale.Y) : 0.0));
		// Always pull freshest live offset/size so repeated drags, SpinBox edits & Ctrl+Z never jump from stale metrics.
		FVector2D FreshOffset = FVector2D::ZeroVector;
		FVector2D FreshSize = FVector2D::ZeroVector;
		if (OnQueryDragMetrics.IsBound() && OnQueryDragMetrics.Execute(TargetName, FreshOffset, FreshSize))
		{
			CurrentKnownOffset = FreshOffset;
			CurrentKnownSize = FreshSize;
		}
		else
		{
			CurrentKnownOffset = FVector2D::ZeroVector;
			CurrentKnownSize = UnscaledRectSize;
		}

		ActiveDragMode = HitMode;
		DragElementName = TargetName;
		DragStartLocalPos = LocalPos;
		DragThresholdOrigin = LocalPos;
		bDragMoved = false;
		DragStartOffset = CurrentKnownOffset;
		DragStartSize = FVector2D(
			(CurrentKnownSize.X > 4.0 && FMath::IsFinite(CurrentKnownSize.X)) ? CurrentKnownSize.X : UnscaledRectSize.X,
			(CurrentKnownSize.Y > 4.0 && FMath::IsFinite(CurrentKnownSize.Y)) ? CurrentKnownSize.Y : UnscaledRectSize.Y);
		DragStartRectTopLeft = SelRect.TopLeft;
		DragStartRectSize = SelRect.Size;
		DragStartAlignment = SelRect.Alignment;
		DragStartHasCanvasSlot = SelRect.bHasCanvasSlot;
		DragStartRenderScale = SafeInitScale;
		DragStartRenderPivot = FVector2D(
			FMath::IsFinite(SelRect.RenderPivot.X) ? FMath::Clamp(SelRect.RenderPivot.X, 0.0, 1.0) : 0.5,
			FMath::IsFinite(SelRect.RenderPivot.Y) ? FMath::Clamp(SelRect.RenderPivot.Y, 0.0, 1.0) : 0.5);
		SnappedVGuideIndex = INDEX_NONE;
		SnappedHGuideIndex = INDEX_NONE;
		ActiveTransaction = MakeUnique<FScopedTransaction>(
			HitMode == EDragMode::Move
				? NSLOCTEXT("UIForgeStudio", "CanvasMoveElement", "UI Forge: Move Element")
				: NSLOCTEXT("UIForgeStudio", "CanvasResizeElement", "UI Forge: Resize Element"));
		return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this), EFocusCause::Mouse);
	};

	const FUIForgeCanvasElementRect* SelRect = FindRect(CurrentSel);

	// 1. Check ONLY the 8 resize handles first (not the body; skip when selection chrome is hidden).
	if (SelRect && bShowSelectionChromeAttr.Get(true) && !bCtrlDown && !bAltDown)
	{
		const EDragMode HandleMode = HitTestHandles(LocalPos, *SelRect);
		if (HandleMode != EDragMode::None && HandleMode != EDragMode::Move)
		{
			return BeginDragForRect(CurrentSel, *SelRect, HandleMode);
		}
	}

	// 2. Check movable X/Y guidelines (before widget bodies, after resize handles).
	{
		bool bIsVertical = false;
		int32 GuideIdx = INDEX_NONE;
		if (HitTestGuides(LocalPos, bIsVertical, GuideIdx))
		{
			ActiveDragMode = bIsVertical ? EDragMode::MoveVGuide : EDragMode::MoveHGuide;
			DragGuideIndex = GuideIdx;
			DragStartLocalPos = LocalPos;
			DragThresholdOrigin = LocalPos;
			bDragMoved = false;
			return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this), EFocusCause::Mouse);
		}
	}

	// 3. Alt+drag moves the currently selected parent directly without selecting smaller children.
	if (SelRect && bAltDown && !bCtrlDown)
	{
		const EDragMode BodyMode = HitTestHandles(LocalPos, *SelRect);
		if (BodyMode == EDragMode::Move)
		{
			return BeginDragForRect(CurrentSel, *SelRect, EDragMode::Move);
		}
	}

	// 4. Smart click-through & instant drag on click #1 (tunnel phase beats child UButton/SButton!).
	const FName HitElem = HitTestElementBody(LocalPos, bCtrlDown);
	if (!HitElem.IsNone())
	{
		if (HitElem != CurrentSel)
		{
			OnSelectElement.ExecuteIfBound(HitElem);
		}
		if (!bCtrlDown)
		{
			if (const FUIForgeCanvasElementRect* HitRect = FindRect(HitElem))
			{
				return BeginDragForRect(HitElem, *HitRect, EDragMode::Move);
			}
		}
		return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse);
	}

	// 5. Fallback: inside CurrentSel body when HitTestElementBody returned none.
	if (SelRect && !bCtrlDown)
	{
		const EDragMode BodyMode = HitTestHandles(LocalPos, *SelRect);
		if (BodyMode == EDragMode::Move)
		{
			return BeginDragForRect(CurrentSel, *SelRect, EDragMode::Move);
		}
	}

	return SCompoundWidget::OnPreviewMouseButtonDown(MyGeometry, MouseEvent);
}

FReply SUIForgeCanvasOverlay::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	// Selection, guides, and dragging are handled in OnPreviewMouseButtonDown (tunnel phase)
	// so child interactive widgets (UButton/SButton) cannot swallow canvas drag gestures.
	return SCompoundWidget::OnMouseButtonDown(MyGeometry, MouseEvent);
}

FReply SUIForgeCanvasOverlay::OnMouseButtonDoubleClick(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (!bPassThroughModeAttr.Get(false) && bAllowInteractionAttr.Get(true) && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		const FVector2D LocalPos = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
		const FVector2D GeoSize = MyGeometry.GetLocalSize();
		if (LocalPos.X >= 0.0 && LocalPos.Y >= 0.0 && LocalPos.X <= GeoSize.X && LocalPos.Y <= GeoSize.Y)
		{
			return FReply::Handled();
		}
	}
	return SCompoundWidget::OnMouseButtonDoubleClick(MyGeometry, MouseEvent);
}

FReply SUIForgeCanvasOverlay::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (ActiveDragMode == EDragMode::None)
	{
		return SCompoundWidget::OnMouseMove(MyGeometry, MouseEvent);
	}

	const FVector2D LocalPos = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	// Require >4px pointer delta before engaging move/resize/guide drag so 0px clicks never trigger mutations or flicker.
	if (!bDragMoved)
	{
		if (FVector2D::Distance(LocalPos, DragThresholdOrigin) <= 4.0)
		{
			return FReply::Handled();
		}
		bDragMoved = true;
	}

	const bool bSnap = bSnapToGridAttr.Get(true) && !MouseEvent.IsAltDown();
	const float EffectiveStep = MouseEvent.IsShiftDown() ? ((SnapStepPx > 1.0f) ? 1.0f : 8.0f) : SnapStepPx;

	// Guide drag mode
	if (ActiveDragMode == EDragMode::MoveVGuide && VerticalGuideXs.IsValidIndex(DragGuideIndex))
	{
		float NewX = static_cast<float>(LocalPos.X);
		if (bSnap && EffectiveStep > 0.5f)
		{
			NewX = FMath::GridSnap(NewX, EffectiveStep);
		}
		VerticalGuideXs[DragGuideIndex] = FMath::Clamp(NewX, 0.0f, static_cast<float>(CanvasDimensions.X));
		return FReply::Handled();
	}
	if (ActiveDragMode == EDragMode::MoveHGuide && HorizontalGuideYs.IsValidIndex(DragGuideIndex))
	{
		float NewY = static_cast<float>(LocalPos.Y);
		if (bSnap && EffectiveStep > 0.5f)
		{
			NewY = FMath::GridSnap(NewY, EffectiveStep);
		}
		HorizontalGuideYs[DragGuideIndex] = FMath::Clamp(NewY, 0.0f, static_cast<float>(CanvasDimensions.Y));
		return FReply::Handled();
	}

	if (DragElementName.IsNone())
	{
		return SCompoundWidget::OnMouseMove(MyGeometry, MouseEvent);
	}

	const FVector2D Delta = LocalPos - DragStartLocalPos;
	if (ActiveDragMode == EDragMode::Move)
	{
		FVector2D NewOffset = ClampAndSnap(DragStartOffset + Delta, bSnap, EffectiveStep);
		SnappedVGuideIndex = INDEX_NONE;
		SnappedHGuideIndex = INDEX_NONE;

		// Magnetic snap-to-guide (left, center, right / top, center, bottom within 8px)
		if (bSnap)
		{
			constexpr float GuideSnapTol = 8.0f;
			const FVector2D AppliedDelta = NewOffset - DragStartOffset;
			const float ProposedLeft = static_cast<float>(DragStartRectTopLeft.X + AppliedDelta.X);
			const float ProposedW = static_cast<float>(DragStartRectSize.X);
			const float ProposedXs[3] = { ProposedLeft, ProposedLeft + ProposedW * 0.5f, ProposedLeft + ProposedW };
			float BestDX = GuideSnapTol + 0.001f;
			float SnapShiftX = 0.0f;
			for (int32 gi = 0; gi < VerticalGuideXs.Num(); ++gi)
			{
				for (int32 ei = 0; ei < 3; ++ei)
				{
					const float Diff = VerticalGuideXs[gi] - ProposedXs[ei];
					if (FMath::Abs(Diff) < BestDX)
					{
						BestDX = FMath::Abs(Diff);
						SnapShiftX = Diff;
						SnappedVGuideIndex = gi;
					}
				}
			}
			if (SnappedVGuideIndex != INDEX_NONE)
			{
				NewOffset.X += SnapShiftX;
			}

			const float ProposedTop = static_cast<float>(DragStartRectTopLeft.Y + AppliedDelta.Y);
			const float ProposedH = static_cast<float>(DragStartRectSize.Y);
			const float ProposedYs[3] = { ProposedTop, ProposedTop + ProposedH * 0.5f, ProposedTop + ProposedH };
			float BestDY = GuideSnapTol + 0.001f;
			float SnapShiftY = 0.0f;
			for (int32 gi = 0; gi < HorizontalGuideYs.Num(); ++gi)
			{
				for (int32 ei = 0; ei < 3; ++ei)
				{
					const float Diff = HorizontalGuideYs[gi] - ProposedYs[ei];
					if (FMath::Abs(Diff) < BestDY)
					{
						BestDY = FMath::Abs(Diff);
						SnapShiftY = Diff;
						SnappedHGuideIndex = gi;
					}
				}
			}
			if (SnappedHGuideIndex != INDEX_NONE)
			{
				NewOffset.Y += SnapShiftY;
			}
		}

		NewOffset.X = FMath::Clamp(NewOffset.X, -4000.0f, 4000.0f);
		NewOffset.Y = FMath::Clamp(NewOffset.Y, -4000.0f, 4000.0f);
		CurrentKnownOffset = NewOffset;
		OnOffsetChanged.ExecuteIfBound(DragElementName, NewOffset);
		return FReply::Handled();
	}

	// Resize handles — account for RenderScale, RenderTransformPivot, and slot alignment
	// so the opposite edge stays strictly pinned across all 8 handles at any SX/SY scale.
	const FVector2D SafeScale(
		FMath::IsFinite(DragStartRenderScale.X) ? FMath::Max(FMath::Abs(DragStartRenderScale.X), 0.05) : 1.0,
		FMath::IsFinite(DragStartRenderScale.Y) ? FMath::Max(FMath::Abs(DragStartRenderScale.Y), 0.05) : 1.0);
	const FVector2D VisualDelta = ClampAndSnap(Delta, bSnap, EffectiveStep);
	const FVector2D UnscaledDelta(VisualDelta.X / SafeScale.X, VisualDelta.Y / SafeScale.Y);

	const double OldW = DragStartSize.X;
	const double OldH = DragStartSize.Y;
	FVector2D NewSize = DragStartSize;
	FVector2D NewOffset = DragStartOffset;
	const bool bLeft = (ActiveDragMode == EDragMode::ResizeNW || ActiveDragMode == EDragMode::ResizeW || ActiveDragMode == EDragMode::ResizeSW);
	const bool bRight = (ActiveDragMode == EDragMode::ResizeNE || ActiveDragMode == EDragMode::ResizeE || ActiveDragMode == EDragMode::ResizeSE);
	const bool bTop = (ActiveDragMode == EDragMode::ResizeNW || ActiveDragMode == EDragMode::ResizeN || ActiveDragMode == EDragMode::ResizeNE);
	const bool bBottom = (ActiveDragMode == EDragMode::ResizeSW || ActiveDragMode == EDragMode::ResizeS || ActiveDragMode == EDragMode::ResizeSE);

	if (bRight)  { NewSize.X = OldW + UnscaledDelta.X; }
	if (bBottom) { NewSize.Y = OldH + UnscaledDelta.Y; }
	if (bLeft)   { NewSize.X = OldW - UnscaledDelta.X; }
	if (bTop)    { NewSize.Y = OldH - UnscaledDelta.Y; }

	if (bSnap && EffectiveStep > 0.5f)
	{
		if (FMath::IsNearlyEqual(SafeScale.X, 1.0, 1e-3))
		{
			NewSize.X = FMath::GridSnap(NewSize.X, EffectiveStep);
		}
		if (FMath::IsNearlyEqual(SafeScale.Y, 1.0, 1e-3))
		{
			NewSize.Y = FMath::GridSnap(NewSize.Y, EffectiveStep);
		}
	}
	NewSize.X = FMath::IsFinite(NewSize.X) ? FMath::Clamp(NewSize.X, 8.0, 4096.0) : OldW;
	NewSize.Y = FMath::IsFinite(NewSize.Y) ? FMath::Clamp(NewSize.Y, 8.0, 4096.0) : OldH;
	CurrentKnownSize = NewSize;

	const double DW = FMath::IsFinite(NewSize.X - OldW) ? (NewSize.X - OldW) : 0.0;
	const double DH = FMath::IsFinite(NewSize.Y - OldH) ? (NewSize.Y - OldH) : 0.0;
	const FVector2D Align(
		FMath::Clamp(DragStartAlignment.X, 0.0, 1.0),
		FMath::Clamp(DragStartAlignment.Y, 0.0, 1.0));

	if (DragStartHasCanvasSlot)
	{
		// Exact opposite-edge pin math:
		// Left visual edge  = pos + (Pivot - Align) * W - Pivot * Scale * W = pos + (Pivot*(1 - Scale) - Align) * W
		// Right visual edge = Left visual edge + Scale * W = pos + (Pivot*(1 - Scale) + Scale - Align) * W
		const FVector2D Pivot(
			FMath::IsFinite(DragStartRenderPivot.X) ? FMath::Clamp(DragStartRenderPivot.X, 0.0, 1.0) : 0.5,
			FMath::IsFinite(DragStartRenderPivot.Y) ? FMath::Clamp(DragStartRenderPivot.Y, 0.0, 1.0) : 0.5);
		if (bRight)  { NewOffset.X = DragStartOffset.X + (Align.X + Pivot.X * (SafeScale.X - 1.0)) * DW; }
		if (bLeft)   { NewOffset.X = DragStartOffset.X + (Align.X - Pivot.X - SafeScale.X * (1.0 - Pivot.X)) * DW; }
		if (bBottom) { NewOffset.Y = DragStartOffset.Y + (Align.Y + Pivot.Y * (SafeScale.Y - 1.0)) * DH; }
		if (bTop)    { NewOffset.Y = DragStartOffset.Y + (Align.Y - Pivot.Y - SafeScale.Y * (1.0 - Pivot.Y)) * DH; }
	}
	NewOffset.X = FMath::IsFinite(NewOffset.X) ? FMath::Clamp(NewOffset.X, -4000.0, 4000.0) : DragStartOffset.X;
	NewOffset.Y = FMath::IsFinite(NewOffset.Y) ? FMath::Clamp(NewOffset.Y, -4000.0, 4000.0) : DragStartOffset.Y;

	const bool bEmitOffset = DragStartHasCanvasSlot && (
		!NewOffset.Equals(DragStartOffset, 1e-3)
		|| bLeft || bTop
		|| (bRight && (Align.X > KINDA_SMALL_NUMBER || !FMath::IsNearlyEqual(SafeScale.X, 1.0, 1e-3)))
		|| (bBottom && (Align.Y > KINDA_SMALL_NUMBER || !FMath::IsNearlyEqual(SafeScale.Y, 1.0, 1e-3))));
	if (bEmitOffset)
	{
		CurrentKnownOffset = NewOffset;
		OnOffsetChanged.ExecuteIfBound(DragElementName, NewOffset);
	}
	OnSizeChanged.ExecuteIfBound(DragElementName, NewSize);
	return FReply::Handled();
}

FReply SUIForgeCanvasOverlay::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (ActiveDragMode != EDragMode::None)
	{
		EndActiveDrag();
		return FReply::Handled().ReleaseMouseCapture();
	}
	return SCompoundWidget::OnMouseButtonUp(MyGeometry, MouseEvent);
}

void SUIForgeCanvasOverlay::OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
	EndActiveDrag();
	SCompoundWidget::OnMouseCaptureLost(CaptureLostEvent);
}

FReply SUIForgeCanvasOverlay::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (bPassThroughModeAttr.Get(false))
	{
		return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
	}
	if (!bAllowInteractionAttr.Get(true))
	{
		return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
	}
	if (FSlateApplication::IsInitialized())
	{
		if (TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetKeyboardFocusedWidget())
		{
			if (Focused->GetType().ToString().Contains(TEXT("EditableText")))
			{
				return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
			}
		}
	}

	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::H && ActiveDragMode == EDragMode::None
		&& !InKeyEvent.IsControlDown() && !InKeyEvent.IsAltDown() && !InKeyEvent.IsCommandDown())
	{
		OnToggleSelectionChrome.ExecuteIfBound();
		return FReply::Handled();
	}

	const FName Sel = SelectedElementAttr.Get(NAME_None);
	if (Sel.IsNone())
	{
		return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
	}

	const float Step = InKeyEvent.IsShiftDown() ? ((SnapStepPx > 1.0f) ? 1.0f : 8.0f) : SnapStepPx;
	FVector2D Delta = FVector2D::ZeroVector;
	if (Key == EKeys::F2)
	{
		OnRenameElement.ExecuteIfBound(Sel);
		return FReply::Handled();
	}
	if (Key == EKeys::Delete)
	{
		OnDeleteElement.ExecuteIfBound(Sel);
		return FReply::Handled();
	}
	if (Key == EKeys::Left)       { Delta.X = -Step; }
	else if (Key == EKeys::Right) { Delta.X = Step; }
	else if (Key == EKeys::Up)    { Delta.Y = -Step; }
	else if (Key == EKeys::Down)  { Delta.Y = Step; }
	else
	{
		return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
	}

	FScopedTransaction Tx(NSLOCTEXT("UIForgeStudio", "CanvasNudgeElement", "UI Forge: Nudge Element"));
	const FVector2D NewOffset(
		FMath::Clamp(CurrentKnownOffset.X + Delta.X, -4000.0f, 4000.0f),
		FMath::Clamp(CurrentKnownOffset.Y + Delta.Y, -4000.0f, 4000.0f));
	CurrentKnownOffset = NewOffset;
	OnOffsetChanged.ExecuteIfBound(Sel, NewOffset);
	OnDragEnded.ExecuteIfBound(Sel);
	return FReply::Handled();
}

FCursorReply SUIForgeCanvasOverlay::OnCursorQuery(const FGeometry& MyGeometry, const FPointerEvent& CursorEvent) const
{
	if (bPassThroughModeAttr.Get(false) || !bAllowInteractionAttr.Get(true))
	{
		return FCursorReply::Unhandled();
	}

	const FVector2D LocalPos = MyGeometry.AbsoluteToLocal(CursorEvent.GetScreenSpacePosition());
	if (ActiveDragMode == EDragMode::MoveVGuide)
	{
		return FCursorReply::Cursor(EMouseCursor::ResizeLeftRight);
	}
	if (ActiveDragMode == EDragMode::MoveHGuide)
	{
		return FCursorReply::Cursor(EMouseCursor::ResizeUpDown);
	}

	const FVector2D GeoSize = MyGeometry.GetLocalSize();
	if (ActiveDragMode == EDragMode::None && (LocalPos.X < 0.0 || LocalPos.Y < 0.0 || LocalPos.X > GeoSize.X || LocalPos.Y > GeoSize.Y))
	{
		return FCursorReply::Unhandled();
	}

	const FName Sel = SelectedElementAttr.Get(NAME_None);
	const bool bCtrlDown = CursorEvent.IsControlDown();
	const bool bAltDown = CursorEvent.IsAltDown();

	// Resize handles win over guide cursors (skip when selection chrome is hidden).
	const FUIForgeCanvasElementRect* SelRect = FindRect(Sel);
	if (SelRect && bShowSelectionChromeAttr.Get(true) && !bCtrlDown && !bAltDown)
	{
		const EDragMode HandleMode = (ActiveDragMode != EDragMode::None) ? ActiveDragMode : HitTestHandles(LocalPos, *SelRect);
		if (HandleMode != EDragMode::None && HandleMode != EDragMode::Move)
		{
			switch (HandleMode)
			{
			case EDragMode::ResizeE:
			case EDragMode::ResizeW:
				return FCursorReply::Cursor(EMouseCursor::ResizeLeftRight);
			case EDragMode::ResizeN:
			case EDragMode::ResizeS:
				return FCursorReply::Cursor(EMouseCursor::ResizeUpDown);
			case EDragMode::ResizeNW:
			case EDragMode::ResizeSE:
				return FCursorReply::Cursor(EMouseCursor::ResizeSouthEast);
			case EDragMode::ResizeNE:
			case EDragMode::ResizeSW:
				return FCursorReply::Cursor(EMouseCursor::ResizeSouthWest);
			default:
				break;
			}
		}
	}

	// Guide cursor feedback.
	if (ActiveDragMode == EDragMode::None)
	{
		bool bIsVertical = false;
		int32 GuideIdx = INDEX_NONE;
		if (HitTestGuides(LocalPos, bIsVertical, GuideIdx))
		{
			return FCursorReply::Cursor(bIsVertical ? EMouseCursor::ResizeLeftRight : EMouseCursor::ResizeUpDown);
		}
	}

	if (SelRect)
	{
		const EDragMode Mode = (ActiveDragMode != EDragMode::None) ? ActiveDragMode : HitTestHandles(LocalPos, *SelRect);
		if (Mode == EDragMode::Move)
		{
			if (ActiveDragMode == EDragMode::Move)
			{
				return FCursorReply::Cursor(EMouseCursor::CardinalCross);
			}
			if (bCtrlDown)
			{
				return FCursorReply::Unhandled();
			}
			if (bAltDown)
			{
				return FCursorReply::Cursor(EMouseCursor::CardinalCross);
			}
			const FName UnderCursor = HitTestElementBody(LocalPos, bCtrlDown);
			if (UnderCursor.IsNone() || UnderCursor == Sel)
			{
				return FCursorReply::Cursor(EMouseCursor::CardinalCross);
			}
			return FCursorReply::Unhandled();
		}
	}

	return FCursorReply::Unhandled();
}
