// Open-source under the MIT License. See LICENSE.

#include "UIForgePBChallengeWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateTypes.h"
#include "UIForgeBlueprintLibrary.h"
#include "UIForgeController.h"
#include "UIForgeThemeDataAsset.h"
#include "UObject/Package.h"
#include "Widgets/Layout/Anchors.h"
#include "Widgets/SNullWidget.h"

namespace UIForgePBChallengePrivate
{
	void ResolveAnchorPreset(EUIForgeAnchorPreset Preset, FAnchors& OutAnchors, FVector2D& OutAlignment)
	{
		switch (Preset)
		{
		case EUIForgeAnchorPreset::TopLeft:
			OutAnchors = FAnchors(0.0f, 0.0f, 0.0f, 0.0f);
			OutAlignment = FVector2D(0.0f, 0.0f);
			break;
		case EUIForgeAnchorPreset::TopCenter:
			OutAnchors = FAnchors(0.5f, 0.0f, 0.5f, 0.0f);
			OutAlignment = FVector2D(0.5f, 0.0f);
			break;
		case EUIForgeAnchorPreset::TopRight:
			OutAnchors = FAnchors(1.0f, 0.0f, 1.0f, 0.0f);
			OutAlignment = FVector2D(1.0f, 0.0f);
			break;
		case EUIForgeAnchorPreset::CenterLeft:
			OutAnchors = FAnchors(0.0f, 0.5f, 0.0f, 0.5f);
			OutAlignment = FVector2D(0.0f, 0.5f);
			break;
		case EUIForgeAnchorPreset::Center:
			OutAnchors = FAnchors(0.5f, 0.5f, 0.5f, 0.5f);
			OutAlignment = FVector2D(0.5f, 0.5f);
			break;
		case EUIForgeAnchorPreset::CenterRight:
			OutAnchors = FAnchors(1.0f, 0.5f, 1.0f, 0.5f);
			OutAlignment = FVector2D(1.0f, 0.5f);
			break;
		case EUIForgeAnchorPreset::BottomLeft:
			OutAnchors = FAnchors(0.0f, 1.0f, 0.0f, 1.0f);
			OutAlignment = FVector2D(0.0f, 1.0f);
			break;
		case EUIForgeAnchorPreset::BottomCenter:
			OutAnchors = FAnchors(0.5f, 1.0f, 0.5f, 1.0f);
			OutAlignment = FVector2D(0.5f, 1.0f);
			break;
		case EUIForgeAnchorPreset::BottomRight:
			OutAnchors = FAnchors(1.0f, 1.0f, 1.0f, 1.0f);
			OutAlignment = FVector2D(1.0f, 1.0f);
			break;
		case EUIForgeAnchorPreset::StretchFill:
			OutAnchors = FAnchors(0.0f, 0.0f, 1.0f, 1.0f);
			OutAlignment = FVector2D(0.0f, 0.0f);
			break;
		default:
			OutAnchors = FAnchors(0.0f, 0.0f, 0.0f, 0.0f);
			OutAlignment = FVector2D(0.0f, 0.0f);
			break;
		}
	}

	FLinearColor HexColor(uint8 R, uint8 G, uint8 B, uint8 A = 255)
	{
		return FLinearColor(FColor(R, G, B, A));
	}

	UTexture2D* LoadPBTexture(const TCHAR* AssetName)
	{
		if (!AssetName || AssetName[0] == TEXT('\0') || IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
		{
			return nullptr;
		}
		const FString ObjectPath = FString::Printf(TEXT("/UIForgeStudio/Textures/October2026/%s.%s"), AssetName, AssetName);
		return LoadObject<UTexture2D>(nullptr, *ObjectPath);
	}

	FSlateFontInfo MakePBFont(int32 Size, bool bBold, int32 OutlineSize = 1, const FLinearColor& OutlineColor = FLinearColor(0.01f, 0.015f, 0.03f, 0.96f))
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
		Font.OutlineSettings.OutlineSize = OutlineSize;
		Font.OutlineSettings.OutlineColor = OutlineColor;
		return Font;
	}

	FSlateBrush MakeRoundedBrush(const FLinearColor& FillColor, const FLinearColor& StrokeColor, float CornerRadius, float BorderWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(FillColor);
		Brush.OutlineSettings.CornerRadii = FVector4(CornerRadius, CornerRadius, CornerRadius, CornerRadius);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Brush.OutlineSettings.Width = BorderWidth;
		Brush.OutlineSettings.Color = FSlateColor(StrokeColor);
		return Brush;
	}

	FButtonStyle MakeBevelButtonStyle(const FLinearColor& Fill, const FLinearColor& Stroke, float Radius, float BorderWidth)
	{
		FButtonStyle Style;
		Style.SetNormal(MakeRoundedBrush(Fill, Stroke, Radius, BorderWidth));

		const FLinearColor HoverFill(
			FMath::Min(Fill.R * 1.24f + 0.05f, 1.0f),
			FMath::Min(Fill.G * 1.24f + 0.05f, 1.0f),
			FMath::Min(Fill.B * 1.24f + 0.05f, 1.0f),
			Fill.A);
		const FLinearColor HoverStroke(
			FMath::Min(Stroke.R * 1.20f + 0.08f, 1.0f),
			FMath::Min(Stroke.G * 1.20f + 0.08f, 1.0f),
			FMath::Min(Stroke.B * 1.20f + 0.08f, 1.0f),
			Stroke.A);
		Style.SetHovered(MakeRoundedBrush(HoverFill, HoverStroke, Radius, BorderWidth + 0.8f));

		const FLinearColor PressFill(Fill.R * 0.72f, Fill.G * 0.72f, Fill.B * 0.72f, Fill.A);
		Style.SetPressed(MakeRoundedBrush(PressFill, Stroke, Radius, BorderWidth));

		const FLinearColor DisabledFill(Fill.R * 0.45f, Fill.G * 0.45f, Fill.B * 0.45f, Fill.A * 0.75f);
		Style.SetDisabled(MakeRoundedBrush(DisabledFill, Stroke * 0.55f, Radius, BorderWidth));
		Style.SetNormalPadding(FMargin(0.0f));
		Style.SetPressedPadding(FMargin(0.0f));
		return Style;
	}

	UTextBlock* MakePBText(
		UWidgetTree* Tree,
		FName Name,
		const FString& Content,
		int32 FontSize,
		bool bBold,
		const FLinearColor& Color,
		ETextJustify::Type Justify = ETextJustify::Center,
		int32 OutlineSize = 1,
		const FVector2D& ShadowOffset = FVector2D(1.5f, 1.5f))
	{
		if (!IsValid(Tree))
		{
			return nullptr;
		}

		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		if (!IsValid(Text))
		{
			return nullptr;
		}

		Text->SetText(FText::FromString(Content));
		Text->SetFont(MakePBFont(FontSize, bBold, OutlineSize));
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetShadowOffset(ShadowOffset);
		Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.90f));
		Text->SetJustification(Justify);
		Text->SetAutoWrapText(false);
		Text->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Text;
	}

	UCanvasPanelSlot* PlaceOnCanvas(
		UCanvasPanel* Canvas,
		UWidget* Child,
		EUIForgeAnchorPreset Anchor,
		const FVector2D& Pos,
		const FVector2D& Size,
		int32 ZOrder,
		bool bDisableClip = false)
	{
		if (!IsValid(Canvas) || !IsValid(Child))
		{
			return nullptr;
		}

		if (bDisableClip)
		{
			Child->SetClipping(EWidgetClipping::Inherit);
		}

		UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(Child);
		if (CanvasSlot)
		{
			if (Anchor == EUIForgeAnchorPreset::StretchFill)
			{
				CanvasSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
				CanvasSlot->SetOffsets(FMargin(Pos.X, Pos.Y, Size.X, Size.Y));
			}
			else
			{
				FAnchors Anchors;
				FVector2D Alignment;
				ResolveAnchorPreset(Anchor, Anchors, Alignment);
				CanvasSlot->SetAnchors(Anchors);
				CanvasSlot->SetAlignment(Alignment);
				CanvasSlot->SetPosition(Pos);
				CanvasSlot->SetSize(Size);
				CanvasSlot->SetAutoSize(false);
			}
			CanvasSlot->SetZOrder(ZOrder);
		}
		return CanvasSlot;
	}

	UBorder* MakeStyledBorder(
		UWidgetTree* Tree,
		TArray<TObjectPtr<UWidget>>& OutBuilt,
		FName Name,
		const FLinearColor& Fill,
		const FLinearColor& Stroke,
		float Radius,
		float BorderWidth,
		bool bDisableClip = false)
	{
		UBorder* Border = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
		if (!IsValid(Border))
		{
			return nullptr;
		}
		OutBuilt.Add(Border);
		Border->SetBrush(MakeRoundedBrush(Fill, Stroke, Radius, BorderWidth));
		Border->SetBrushColor(FLinearColor::White);
		Border->SetPadding(FMargin(0.0f));
		Border->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (bDisableClip)
		{
			Border->SetClipping(EWidgetClipping::Inherit);
		}
		return Border;
	}

	UImage* MakeStyledImage(
		UWidgetTree* Tree,
		TArray<TObjectPtr<UWidget>>& OutBuilt,
		FName Name,
		const FLinearColor& Fill,
		const FLinearColor& Stroke,
		float Radius,
		float BorderWidth,
		bool bDisableClip = false)
	{
		UImage* Img = Tree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
		if (!IsValid(Img))
		{
			return nullptr;
		}
		OutBuilt.Add(Img);
		Img->SetBrush(MakeRoundedBrush(Fill, Stroke, Radius, BorderWidth));
		Img->SetColorAndOpacity(FLinearColor::White);
		Img->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (bDisableClip)
		{
			Img->SetClipping(EWidgetClipping::Inherit);
		}
		return Img;
	}
}

void UUIForgePBChallengeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (!bHasBuiltLayout || BuiltScreen != ActiveScreen || bBuiltTransparentStage != bTransparentStageFor3D)
	{
		BuildChallengeUI();
	}
}

void UUIForgePBChallengeWidget::NativeConstruct()
{
	Super::NativeConstruct();

	const bool bRebuilt = !bHasBuiltLayout || BuiltScreen != ActiveScreen || bBuiltTransparentStage != bTransparentStageFor3D || !IsValid(RootCanvas);
	if (bRebuilt)
	{
		BuildChallengeUI();
	}

	UUIForgeThemeDataAsset* ThemeToApply = IsValid(ActiveThemeCache) ? ActiveThemeCache.Get() : DefaultTheme.Get();
	if (IsValid(ThemeToApply) && (bRebuilt || !IsValid(Controller) || Controller->GetActiveTheme() != ThemeToApply))
	{
		ApplyChallengeTheme(ThemeToApply);
	}
}

void UUIForgePBChallengeWidget::NativeDestruct()
{
	CleanupController();
	Super::NativeDestruct();
}

void UUIForgePBChallengeWidget::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return;
	}

#if WITH_EDITOR
	if (IsDesignTime())
	{
		const bool bNeedsRebuild = !bHasBuiltLayout || BuiltScreen != ActiveScreen || bBuiltTransparentStage != bTransparentStageFor3D || !IsValid(RootCanvas);
		if (bNeedsRebuild)
		{
			BuildChallengeUI();
			InvalidateLayoutAndVolatility();
		}

		if (IsValid(DefaultTheme) && (!IsValid(Controller) || Controller->GetActiveTheme() != DefaultTheme || bNeedsRebuild))
		{
			ApplyChallengeTheme(DefaultTheme);
		}
	}
#endif
}

TSharedRef<SWidget> UUIForgePBChallengeWidget::RebuildWidget()
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return SNullWidget::NullWidget;
	}

	if (IsValid(WidgetTree) && (!bHasBuiltLayout || !WidgetTree->RootWidget || BuiltScreen != ActiveScreen || bBuiltTransparentStage != bTransparentStageFor3D))
	{
		BuildChallengeUI();
	}

	return Super::RebuildWidget();
}

void UUIForgePBChallengeWidget::SetChallengeScreen(EUIForgePBChallengeScreen NewScreen)
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return;
	}

	const bool bChanged = (ActiveScreen != NewScreen) || (BuiltScreen != NewScreen) || (bBuiltTransparentStage != bTransparentStageFor3D) || !bHasBuiltLayout || !IsValid(RootCanvas);
	ActiveScreen = NewScreen;
	if (!bChanged)
	{
		return;
	}

	UUIForgeThemeDataAsset* ThemeToReapply = (IsValid(Controller) && IsValid(Controller->GetActiveTheme()))
		? Controller->GetActiveTheme()
		: (IsValid(ActiveThemeCache) ? ActiveThemeCache.Get() : DefaultTheme.Get());

	CleanupController();
	BuildChallengeUI();

	if (IsValid(ThemeToReapply))
	{
		ApplyChallengeTheme(ThemeToReapply);
	}
}

void UUIForgePBChallengeWidget::ApplyChallengeTheme(UUIForgeThemeDataAsset* InTheme)
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return;
	}

	ActiveThemeCache = InTheme;

	if (!bHasBuiltLayout || !IsValid(RootCanvas) || BuiltScreen != ActiveScreen || bBuiltTransparentStage != bTransparentStageFor3D)
	{
		BuildChallengeUI();
	}

	CleanupController();

	if (!IsValid(InTheme))
	{
		ApplyDefaultBarProgress();
		UpdatePvPLockVisuals(bIsPvPLocked ? 1.0f : 0.0f);
		return;
	}

	Controller = UUIForgeBlueprintLibrary::ApplyUIForgeTheme(this, InTheme, false);
	if (IsValid(Controller))
	{
		RegisterBindingsAndApplyBars();
		Controller->SetElementLockedState(TEXT("PB_Btn_PvP"), bIsPvPLocked);
		Controller->SetElementLockedState(TEXT("PB_PvP_Padlock"), bIsPvPLocked);
		Controller->SetElementLockedState(TEXT("PB_PvP_Chains"), bIsPvPLocked);
	}

	UpdatePvPLockVisuals(bIsPvPLocked ? 1.0f : 0.0f);
}

void UUIForgePBChallengeWidget::SetPvPButtonLocked(bool bLocked)
{
	bIsPvPLocked = bLocked;

	if (IsValid(Controller))
	{
		Controller->ClearElementManualStates(TEXT("PB_Btn_PvP"));
		Controller->ClearElementManualStates(TEXT("PB_PvP_Padlock"));
		Controller->ClearElementManualStates(TEXT("PB_PvP_Chains"));
		Controller->SetElementLockedState(TEXT("PB_Btn_PvP"), bLocked);
		Controller->SetElementLockedState(TEXT("PB_PvP_Padlock"), bLocked);
		Controller->SetElementLockedState(TEXT("PB_PvP_Chains"), bLocked);
	}

	UpdatePvPLockVisuals(bLocked ? 1.0f : 0.0f);
}

void UUIForgePBChallengeWidget::SetModeButtonStatePreview(FName ElementName, float HoverAlpha, float PressAlpha, float LockAlpha, float SheenProgress)
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return;
	}

	const float SafePress = FMath::IsFinite(PressAlpha) ? FMath::Clamp(PressAlpha, 0.0f, 1.0f) : 0.0f;
	const float SafeLock = FMath::IsFinite(LockAlpha) ? FMath::Clamp(LockAlpha, 0.0f, 1.0f) : 0.0f;
	const FVector2D PressShift(0.0f, 3.0f * SafePress);

	if (IsValid(Controller))
	{
		Controller->SetElementManualStates(ElementName, HoverAlpha, SafePress, SafeLock, SheenProgress);
		if (ElementName == TEXT("PB_Btn_PvP"))
		{
			Controller->SetElementManualStates(TEXT("PB_PvP_Padlock"), HoverAlpha, SafePress, SafeLock, SheenProgress);
			Controller->SetElementManualStates(TEXT("PB_PvP_Chains"), HoverAlpha, SafePress, SafeLock, SheenProgress);
		}
	}

	if (ElementName == TEXT("PB_Btn_PvE"))
	{
		for (const TWeakObjectPtr<UWidget>& Inner : PvEInnerWidgets)
		{
			if (UWidget* WidgetPtr = Inner.Get())
			{
				WidgetPtr->SetRenderTranslation(PressShift);
			}
		}
	}
	else if (ElementName == TEXT("PB_Btn_PvP"))
	{
		for (const TWeakObjectPtr<UWidget>& Inner : PvPInnerWidgets)
		{
			if (UWidget* WidgetPtr = Inner.Get())
			{
				WidgetPtr->SetRenderTranslation(PressShift);
			}
		}
		UpdatePvPLockVisuals(SafeLock);
	}
}

void UUIForgePBChallengeWidget::TickPreviewController(float DeltaTime)
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return;
	}

	if (IsValid(Controller))
	{
		Controller->Tick(DeltaTime);
	}
}

void UUIForgePBChallengeWidget::UpdatePvPLockVisuals(float LockAlpha)
{
	const float SafeLock = FMath::IsFinite(LockAlpha) ? FMath::Clamp(LockAlpha, 0.0f, 1.0f) : 0.0f;
	const bool bShowLock = SafeLock > 0.01f;

	if (UImage* Chains = PvPChainsImage.Get())
	{
		Chains->SetVisibility(bShowLock ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Chains->SetRenderOpacity(SafeLock);
	}

	if (UImage* Padlock = PvPPadlockImage.Get())
	{
		Padlock->SetVisibility(bShowLock ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Padlock->SetRenderOpacity(SafeLock);
	}

	if (UWidget* Ribbon = PvPRibbonContainer.Get())
	{
		Ribbon->SetVisibility(bShowLock ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		Ribbon->SetRenderOpacity(SafeLock);
		if (UCanvasPanelSlot* RibbonSlot = Cast<UCanvasPanelSlot>(Ribbon->Slot))
		{
			const float OffsetX = FMath::Lerp(0.0f, 55.0f, SafeLock);
			RibbonSlot->SetPosition(FVector2D(OffsetX, -8.0f));
		}
	}

	if (UTextBlock* Label = PvPButtonLabel.Get())
	{
		if (UOverlaySlot* OvlSlot = Cast<UOverlaySlot>(Label->Slot))
		{
			const float LeftPad = FMath::Lerp(24.0f, 128.0f, SafeLock);
			OvlSlot->SetPadding(FMargin(LeftPad, 0.0f, 18.0f, 22.0f));
		}
	}
}

void UUIForgePBChallengeWidget::CleanupController()
{
	if (IsValid(Controller))
	{
		Controller->Unbind();
	}
	Controller = nullptr;
}

void UUIForgePBChallengeWidget::ClearChallengeCanvasChildren()
{
	TArray<UWidget*> WidgetsToRemove;

	if (IsValid(WidgetTree))
	{
		WidgetTree->ForEachWidget([this, &WidgetsToRemove](UWidget* Widget)
		{
			if (IsValid(Widget) && Widget != RootCanvas.Get())
			{
				WidgetsToRemove.AddUnique(Widget);
			}
		});
	}

	for (const TObjectPtr<UWidget>& BuiltWidget : BuiltChildWidgets)
	{
		if (IsValid(BuiltWidget) && BuiltWidget.Get() != RootCanvas.Get())
		{
			WidgetsToRemove.AddUnique(BuiltWidget.Get());
		}
	}

	for (UWidget* Widget : WidgetsToRemove)
	{
		if (UPanelWidget* Panel = Cast<UPanelWidget>(Widget))
		{
			Panel->ClearChildren();
		}
	}

	if (IsValid(RootCanvas))
	{
		RootCanvas->ClearChildren();
	}

	const bool bCanRenameForGC = !IsEngineExitRequested() && !IsGarbageCollecting() && UObjectInitialized();
	for (int32 Idx = WidgetsToRemove.Num() - 1; Idx >= 0; --Idx)
	{
		UWidget* Widget = WidgetsToRemove[Idx];
		if (!IsValid(Widget))
		{
			continue;
		}

		const bool bOwnedByWidgetTree = IsValid(WidgetTree) && (Widget->GetOuter() == WidgetTree.Get());
		Widget->ReleaseSlateResources(true);
		if (IsValid(WidgetTree))
		{
			WidgetTree->RemoveWidget(Widget);
		}
		if (bCanRenameForGC && bOwnedByWidgetTree)
		{
			Widget->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
			Widget->MarkAsGarbage();
		}
	}

	BuiltChildWidgets.Reset();
	ElementBindings.Reset();
	DefaultBarFillPercents.Reset();
	PvEButton.Reset();
	PvPButton.Reset();
	InventoryTabButton.Reset();
	PvPChainsImage.Reset();
	PvPPadlockImage.Reset();
	PvPRibbonContainer.Reset();
	PvPButtonLabel.Reset();
	PvEInnerWidgets.Reset();
	PvPInnerWidgets.Reset();
}

void UUIForgePBChallengeWidget::RegisterBinding(FName ElementName, UWidget* TransformWidget, UWidget* VisualWidget, USizeBox* SizeBoxWidget)
{
	if (ElementName.IsNone() || !IsValid(TransformWidget))
	{
		return;
	}

	FChallengeElementBinding Binding;
	Binding.ElementName = ElementName;
	Binding.TransformWidget = TransformWidget;
	Binding.VisualWidget = IsValid(VisualWidget) ? VisualWidget : TransformWidget;
	Binding.SizeBoxWidget = SizeBoxWidget;
	ElementBindings.Add(Binding);
}

void UUIForgePBChallengeWidget::RegisterBindingsAndApplyBars()
{
	if (!IsValid(Controller))
	{
		return;
	}

	for (const FChallengeElementBinding& Binding : ElementBindings)
	{
		if (Binding.TransformWidget.IsValid())
		{
			Controller->RegisterWidgetElement(
				Binding.ElementName,
				Binding.TransformWidget.Get(),
				Binding.VisualWidget.Get(),
				Binding.SizeBoxWidget.Get());
		}
	}

	Controller->RefreshAllElements();
	ApplyDefaultBarProgress();
}

void UUIForgePBChallengeWidget::ApplyDefaultBarProgress()
{
	for (const TPair<FName, float>& Pair : DefaultBarFillPercents)
	{
		if (IsValid(Controller))
		{
			Controller->SetBarProgress(Pair.Key, Pair.Value, 0.0f);
		}
		else
		{
			for (const FChallengeElementBinding& Binding : ElementBindings)
			{
				if (Binding.ElementName == Pair.Key)
				{
					if (UProgressBar* Bar = Cast<UProgressBar>(Binding.VisualWidget.Get()))
					{
						Bar->SetPercent(Pair.Value);
					}
					break;
				}
			}
		}
	}
}

void UUIForgePBChallengeWidget::BuildChallengeUI()
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized() || !IsValid(WidgetTree))
	{
		return;
	}

	CleanupController();

	if (!IsValid(RootCanvas))
	{
		RootCanvas = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	}

	if (!IsValid(RootCanvas))
	{
		RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PBChallengeRootCanvas"));
		if (!IsValid(RootCanvas))
		{
			return;
		}
		WidgetTree->RootWidget = RootCanvas;
	}

	RootCanvas->SetClipping(EWidgetClipping::Inherit);
	ClearChallengeCanvasChildren();

	if (!bTransparentStageFor3D)
	{
		BuildArenaBackdrop();
	}

	if (ActiveScreen == EUIForgePBChallengeScreen::MainScreen)
	{
		BuildMainScreen();
	}
	else
	{
		BuildInventoryStatsScreen();
	}

	BuiltScreen = ActiveScreen;
	bBuiltTransparentStage = bTransparentStageFor3D;
	bHasBuiltLayout = true;

	ApplyDefaultBarProgress();
	UpdatePvPLockVisuals(bIsPvPLocked ? 1.0f : 0.0f);
}

void UUIForgePBChallengeWidget::BuildArenaBackdrop()
{
	using namespace UIForgePBChallengePrivate;

	// Sleek dark arena backdrop (replaced automatically when bTransparentStageFor3D == true).
	if (UBorder* BaseBg = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Backdrop_Base"),
		HexColor(0x0A, 0x0E, 0x19, 0xFF), FLinearColor::Transparent, 0.0f, 0.0f))
	{
		PlaceOnCanvas(RootCanvas, BaseBg, EUIForgeAnchorPreset::StretchFill, FVector2D::ZeroVector, FVector2D::ZeroVector, -50);
	}

	// Thin subtle gym ring-floor horizon band
	if (UBorder* FloorBand = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Backdrop_FloorBand"),
		HexColor(0x1B, 0x26, 0x3B, 0xEA), FLinearColor::Transparent, 0.0f, 0.0f))
	{
		PlaceOnCanvas(RootCanvas, FloorBand, EUIForgeAnchorPreset::BottomCenter, FVector2D(0.0f, 0.0f), FVector2D(1640.0f, 140.0f), -45);
	}

	// Two thin subtle glowing neon accent lines near the floor
	if (UBorder* NeonLineCyan = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Backdrop_NeonLineCyan"),
		FLinearColor(0.16f, 0.72f, 0.91f, 0.35f), FLinearColor::Transparent, 0.0f, 0.0f))
	{
		PlaceOnCanvas(RootCanvas, NeonLineCyan, EUIForgeAnchorPreset::BottomCenter, FVector2D(0.0f, -140.0f), FVector2D(1640.0f, 2.0f), -44);
	}

	if (UBorder* NeonLineMagenta = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Backdrop_NeonLineMagenta"),
		FLinearColor(0.85f, 0.21f, 0.55f, 0.24f), FLinearColor::Transparent, 0.0f, 0.0f))
	{
		PlaceOnCanvas(RootCanvas, NeonLineMagenta, EUIForgeAnchorPreset::BottomCenter, FVector2D(0.0f, -114.0f), FVector2D(1640.0f, 1.5f), -44);
	}
}

void UUIForgePBChallengeWidget::BuildMainScreen()
{
	using namespace UIForgePBChallengePrivate;

	// ---- TOP BAR (74px tall) ----
	if (UBorder* TopBar = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Top_Bar"),
		HexColor(0x0B, 0x0F, 0x1C, 0xEC), HexColor(0x2B, 0x45, 0x6E, 0xA8), 0.0f, 1.8f, true))
	{
		PlaceOnCanvas(RootCanvas, TopBar, EUIForgeAnchorPreset::TopCenter, FVector2D(0.0f, 0.0f), FVector2D(1604.0f, 74.0f), 10, true);
		RegisterBinding(TEXT("PB_Top_Bar"), TopBar, TopBar);
	}

	// PB_Top_Logo (TopLeft (20, 6), 210x62)
	{
		USizeBox* LogoBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Size_PB_Top_Logo"));
		BuiltChildWidgets.Add(LogoBox);
		LogoBox->SetWidthOverride(210.0f);
		LogoBox->SetHeightOverride(62.0f);
		LogoBox->SetClipping(EWidgetClipping::Inherit);
		PlaceOnCanvas(RootCanvas, LogoBox, EUIForgeAnchorPreset::TopLeft, FVector2D(20.0f, 6.0f), FVector2D(210.0f, 62.0f), 15, true);

		UOverlay* LogoOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Ovl_PB_Top_Logo"));
		BuiltChildWidgets.Add(LogoOverlay);
		LogoOverlay->SetClipping(EWidgetClipping::Inherit);
		LogoBox->AddChild(LogoOverlay);

		UTexture2D* LogoTex = LoadPBTexture(TEXT("T_PB_Logo_PunchBags"));
		if (UImage* LogoImg = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_Top_Logo"),
			FLinearColor(0.08f, 0.11f, 0.20f, 0.0f), FLinearColor::Transparent, 0.0f, 0.0f, true))
		{
			if (IsValid(LogoTex))
			{
				FSlateBrush LogoBrush;
				LogoBrush.SetResourceObject(LogoTex);
				LogoBrush.SetImageSize(FVector2D(210.0f, 62.0f));
				LogoBrush.DrawAs = ESlateBrushDrawType::Image;
				LogoBrush.TintColor = FSlateColor(FLinearColor::White);
				LogoImg->SetBrush(LogoBrush);
			}
			if (UOverlaySlot* OvlSlot = LogoOverlay->AddChildToOverlay(LogoImg))
			{
				OvlSlot->SetHorizontalAlignment(HAlign_Fill);
				OvlSlot->SetVerticalAlignment(VAlign_Fill);
			}
			RegisterBinding(TEXT("PB_Top_Logo"), LogoBox, LogoImg, LogoBox);
		}

		if (!IsValid(LogoTex))
		{
			if (UTextBlock* LogoText = MakePBText(WidgetTree, TEXT("Text_PB_Top_Logo"), TEXT("PUNCHBAGS"), 26, true, FLinearColor::White, ETextJustify::Left, 2))
			{
				BuiltChildWidgets.Add(LogoText);
				if (UOverlaySlot* OvlSlot = LogoOverlay->AddChildToOverlay(LogoText))
				{
					OvlSlot->SetHorizontalAlignment(HAlign_Left);
					OvlSlot->SetVerticalAlignment(VAlign_Center);
					OvlSlot->SetPadding(FMargin(4.0f, 0.0f, 0.0f, 0.0f));
				}
			}
		}
	}

	// 4 Nav Tabs (TopCenter (-120, 10), (8, 10), (136, 10), (264, 10), 122x52 each)
	struct FNavTabDef
	{
		FName Name;
		FString Label;
		float PosX;
		bool bActive;
	};
	const FNavTabDef Tabs[4] =
	{
		{ TEXT("PB_Tab_Fight"), TEXT("FIGHT"), -120.0f, true },
		{ TEXT("PB_Tab_Inventory"), TEXT("INVENTORY"), 8.0f, false },
		{ TEXT("PB_Tab_Shop"), TEXT("SHOP"), 136.0f, false },
		{ TEXT("PB_Tab_Skills"), TEXT("SKILLS"), 264.0f, false }
	};

	for (const FNavTabDef& Tab : Tabs)
	{
		USizeBox* TabBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*FString::Printf(TEXT("Size_%s"), *Tab.Name.ToString())));
		BuiltChildWidgets.Add(TabBox);
		TabBox->SetWidthOverride(122.0f);
		TabBox->SetHeightOverride(52.0f);
		TabBox->SetClipping(EWidgetClipping::Inherit);
		PlaceOnCanvas(RootCanvas, TabBox, EUIForgeAnchorPreset::TopCenter, FVector2D(Tab.PosX, 10.0f), FVector2D(122.0f, 52.0f), 14, true);

		UButton* TabBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Tab.Name);
		BuiltChildWidgets.Add(TabBtn);
		TabBtn->SetClipping(EWidgetClipping::Inherit);
		const FLinearColor TabFill = Tab.bActive ? HexColor(0xD8, 0x5A, 0x16, 0xF6) : HexColor(0x2D, 0x35, 0x45, 0xEE);
		const FLinearColor TabStroke = Tab.bActive ? HexColor(0xFF, 0xC2, 0x47, 0xFF) : HexColor(0x69, 0x7A, 0x94, 0xC8);
		TabBtn->SetStyle(MakeBevelButtonStyle(TabFill, TabStroke, 10.0f, Tab.bActive ? 2.6f : 1.6f));
		TabBtn->SetBackgroundColor(FLinearColor::White);
		TabBox->AddChild(TabBtn);

		if (UTextBlock* TabLbl = MakePBText(WidgetTree, FName(*FString::Printf(TEXT("Label_%s"), *Tab.Name.ToString())),
			Tab.Label, 15, true, Tab.bActive ? FLinearColor::White : HexColor(0xC7, 0xD2, 0xE2), ETextJustify::Center, 1))
		{
			BuiltChildWidgets.Add(TabLbl);
			TabBtn->AddChild(TabLbl);
		}

		if (Tab.Name == TEXT("PB_Tab_Inventory"))
		{
			InventoryTabButton = TabBtn;
		}
		RegisterBinding(Tab.Name, TabBox, TabBtn, TabBox);
	}

	// TopRight Currency Pills: PB_Top_Energy (-188, 12) & PB_Top_Gold (-20, 12) with overhanging icons
	auto AddCurrencyPill = [this](FName PillName, FName IconName, const FString& Title, const FString& Value, const FVector2D& Pos, const FLinearColor& IconFill, const FLinearColor& IconStroke, const FLinearColor& AccentColor, const FString& Glyph)
	{
		USizeBox* PillBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*FString::Printf(TEXT("Size_%s"), *PillName.ToString())));
		BuiltChildWidgets.Add(PillBox);
		PillBox->SetWidthOverride(186.0f);
		PillBox->SetHeightOverride(48.0f);
		PillBox->SetClipping(EWidgetClipping::Inherit);
		PlaceOnCanvas(RootCanvas, PillBox, EUIForgeAnchorPreset::TopRight, Pos, FVector2D(186.0f, 48.0f), 14, true);

		UOverlay* PillOvl = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), FName(*FString::Printf(TEXT("Ovl_%s"), *PillName.ToString())));
		BuiltChildWidgets.Add(PillOvl);
		PillOvl->SetClipping(EWidgetClipping::Inherit);
		PillBox->AddChild(PillOvl);

		if (UBorder* PillBg = MakeStyledBorder(WidgetTree, BuiltChildWidgets, PillName,
			HexColor(0x11, 0x1A, 0x2E, 0xEE), AccentColor * 0.72f, 12.0f, 1.8f, true))
		{
			if (UOverlaySlot* BgSlot = PillOvl->AddChildToOverlay(PillBg))
			{
				BgSlot->SetHorizontalAlignment(HAlign_Fill);
				BgSlot->SetVerticalAlignment(VAlign_Fill);
			}
			RegisterBinding(PillName, PillBox, PillBg, PillBox);
		}

		if (UTextBlock* TitleTxt = MakePBText(WidgetTree, FName(*FString::Printf(TEXT("Title_%s"), *PillName.ToString())), Title, 10, true, AccentColor, ETextJustify::Left, 1))
		{
			BuiltChildWidgets.Add(TitleTxt);
			if (UOverlaySlot* TSlot = PillOvl->AddChildToOverlay(TitleTxt))
			{
				TSlot->SetHorizontalAlignment(HAlign_Left);
				TSlot->SetVerticalAlignment(VAlign_Top);
				TSlot->SetPadding(FMargin(78.0f, 5.0f, 8.0f, 0.0f));
			}
		}

		if (UTextBlock* ValTxt = MakePBText(WidgetTree, FName(*FString::Printf(TEXT("Val_%s"), *PillName.ToString())), Value, 17, true, FLinearColor::White, ETextJustify::Left, 1))
		{
			BuiltChildWidgets.Add(ValTxt);
			if (UOverlaySlot* VSlot = PillOvl->AddChildToOverlay(ValTxt))
			{
				VSlot->SetHorizontalAlignment(HAlign_Left);
				VSlot->SetVerticalAlignment(VAlign_Bottom);
				VSlot->SetPadding(FMargin(78.0f, 0.0f, 8.0f, 4.0f));
			}
		}

		// Overhanging icon badge on left edge
		UCanvasPanel* IconAnchor = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), FName(*FString::Printf(TEXT("Anchor_%s"), *IconName.ToString())));
		BuiltChildWidgets.Add(IconAnchor);
		IconAnchor->SetClipping(EWidgetClipping::Inherit);
		if (UOverlaySlot* ASlot = PillOvl->AddChildToOverlay(IconAnchor))
		{
			ASlot->SetHorizontalAlignment(HAlign_Fill);
			ASlot->SetVerticalAlignment(VAlign_Fill);
		}

		UImage* IconImg = MakeStyledImage(WidgetTree, BuiltChildWidgets, IconName, IconFill, IconStroke, 24.0f, 2.4f, true);
		if (IsValid(IconImg))
		{
			PlaceOnCanvas(IconAnchor, IconImg, EUIForgeAnchorPreset::CenterLeft, FVector2D(-14.0f, 0.0f), FVector2D(50.0f, 50.0f), 20, true);
			RegisterBinding(IconName, IconImg, IconImg);
		}
		if (UTextBlock* GlyphTxt = MakePBText(WidgetTree, FName(*FString::Printf(TEXT("Glyph_%s"), *IconName.ToString())), Glyph, 20, true, FLinearColor::White, ETextJustify::Center, 1))
		{
			BuiltChildWidgets.Add(GlyphTxt);
			PlaceOnCanvas(IconAnchor, GlyphTxt, EUIForgeAnchorPreset::CenterLeft, FVector2D(-7.0f, 0.0f), FVector2D(36.0f, 30.0f), 21, true);
		}
	};

	AddCurrencyPill(TEXT("PB_Top_Energy"), TEXT("PB_Top_EnergyIcon"), TEXT("ENERGY"), TEXT("20/20"),
		FVector2D(-228.0f, 12.0f), HexColor(0x16, 0x7A, 0xE6), HexColor(0x6D, 0xE4, 0xFF), HexColor(0x52, 0xE2, 0xFF), TEXT("E"));
	AddCurrencyPill(TEXT("PB_Top_Gold"), TEXT("PB_Top_GoldIcon"), TEXT("GOLD"), TEXT("5,420"),
		FVector2D(-20.0f, 12.0f), HexColor(0xD8, 0x9B, 0x16), HexColor(0xFF, 0xE0, 0x6B), HexColor(0xFF, 0xCE, 0x45), TEXT("$"));

	// ---- LEFT FIGHT CARD (PB_Main_FightCard, CenterLeft (42, 16), 456x470) ----
	UCanvasPanel* CardCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas_PB_Main_FightCard"));
	BuiltChildWidgets.Add(CardCanvas);
	CardCanvas->SetClipping(EWidgetClipping::Inherit);
	PlaceOnCanvas(RootCanvas, CardCanvas, EUIForgeAnchorPreset::CenterLeft, FVector2D(42.0f, 16.0f), FVector2D(456.0f, 470.0f), 12, true);

	if (UBorder* FightCardBg = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Main_FightCard"),
		HexColor(0x14, 0x18, 0x26, 0xDC), HexColor(0x60, 0x74, 0x96, 0x8A), 22.0f, 2.0f, true))
	{
		PlaceOnCanvas(CardCanvas, FightCardBg, EUIForgeAnchorPreset::StretchFill, FVector2D::ZeroVector, FVector2D::ZeroVector, 1, true);
		RegisterBinding(TEXT("PB_Main_FightCard"), CardCanvas, FightCardBg);
	}

	if (UTextBlock* CardTitle = MakePBText(WidgetTree, TEXT("Text_PB_FighterName"), TEXT("Naked Newbie"), 26, true, FLinearColor::White, ETextJustify::Center, 2))
	{
		BuiltChildWidgets.Add(CardTitle);
		PlaceOnCanvas(CardCanvas, CardTitle, EUIForgeAnchorPreset::TopCenter, FVector2D(0.0f, 44.0f), FVector2D(416.0f, 38.0f), 5);
	}
	if (UTextBlock* CardSub = MakePBText(WidgetTree, TEXT("Text_PB_FighterSub"), TEXT("Level 1  |  FIGHT"), 14, true, HexColor(0x9E, 0xE8, 0xFF), ETextJustify::Center, 1))
	{
		BuiltChildWidgets.Add(CardSub);
		PlaceOnCanvas(CardCanvas, CardSub, EUIForgeAnchorPreset::TopCenter, FVector2D(0.0f, 82.0f), FVector2D(416.0f, 24.0f), 5);
	}

	// ---- LAYERED START PVE BUTTON (Center (0, -40), 392x122, unclipped overhang) ----
	{
		UCanvasPanel* PvEWrap = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Wrap_PB_Btn_PvE"));
		BuiltChildWidgets.Add(PvEWrap);
		PvEWrap->SetClipping(EWidgetClipping::Inherit);
		PlaceOnCanvas(CardCanvas, PvEWrap, EUIForgeAnchorPreset::Center, FVector2D(0.0f, -40.0f), FVector2D(392.0f, 122.0f), 8, true);

		USizeBox* PvESize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Size_PB_Btn_PvE"));
		BuiltChildWidgets.Add(PvESize);
		PvESize->SetWidthOverride(392.0f);
		PvESize->SetHeightOverride(122.0f);
		PvESize->SetClipping(EWidgetClipping::Inherit);
		PlaceOnCanvas(PvEWrap, PvESize, EUIForgeAnchorPreset::StretchFill, FVector2D::ZeroVector, FVector2D::ZeroVector, 1, true);

		UOverlay* PvEOvl = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Ovl_PB_Btn_PvE"));
		BuiltChildWidgets.Add(PvEOvl);
		PvEOvl->SetClipping(EWidgetClipping::Inherit);
		PvESize->AddChild(PvEOvl);

		UButton* BtnPvE = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("PB_Btn_PvE"));
		BuiltChildWidgets.Add(BtnPvE);
		BtnPvE->SetClipping(EWidgetClipping::Inherit);
		BtnPvE->SetStyle(MakeBevelButtonStyle(HexColor(0x0E, 0x9F, 0x62, 0xFC), HexColor(0x6D, 0xFF, 0x9E, 0xFF), 18.0f, 3.6f));
		BtnPvE->SetBackgroundColor(FLinearColor::White);
		PvEButton = BtnPvE;
		if (UOverlaySlot* BSlot = PvEOvl->AddChildToOverlay(BtnPvE))
		{
			BSlot->SetHorizontalAlignment(HAlign_Fill);
			BSlot->SetVerticalAlignment(VAlign_Fill);
		}
		RegisterBinding(TEXT("PB_Btn_PvE"), PvESize, BtnPvE, PvESize);

		// Dynamic outlined label offset right to clear robot mascot
		if (UTextBlock* PvETitle = MakePBText(WidgetTree, TEXT("Text_PB_Btn_PvE_Title"), TEXT("START PVE"), 24, true, FLinearColor::White, ETextJustify::Center, 2))
		{
			BuiltChildWidgets.Add(PvETitle);
			PvEInnerWidgets.Add(PvETitle);
			if (UOverlaySlot* TSlot = PvEOvl->AddChildToOverlay(PvETitle))
			{
				TSlot->SetHorizontalAlignment(HAlign_Center);
				TSlot->SetVerticalAlignment(VAlign_Top);
				TSlot->SetPadding(FMargin(88.0f, 18.0f, 18.0f, 0.0f));
			}
		}
		if (UTextBlock* PvESub = MakePBText(WidgetTree, TEXT("Text_PB_Btn_PvE_Sub"), TEXT("(Vs AI BRAWL)"), 14, true, HexColor(0xDC, 0xFF, 0xE6), ETextJustify::Center, 1))
		{
			BuiltChildWidgets.Add(PvESub);
			PvEInnerWidgets.Add(PvESub);
			if (UOverlaySlot* SSlot = PvEOvl->AddChildToOverlay(PvESub))
			{
				SSlot->SetHorizontalAlignment(HAlign_Center);
				SSlot->SetVerticalAlignment(VAlign_Center);
				SSlot->SetPadding(FMargin(88.0f, 12.0f, 18.0f, 0.0f));
			}
		}

		// Lime ribbon PB_Ribbon_PvE_PlaySolo
		UOverlay* RibbonOvl = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Ovl_PB_Ribbon_PvE"));
		BuiltChildWidgets.Add(RibbonOvl);
		PvEInnerWidgets.Add(RibbonOvl);
		RibbonOvl->SetClipping(EWidgetClipping::Inherit);
		PlaceOnCanvas(PvEWrap, RibbonOvl, EUIForgeAnchorPreset::BottomCenter, FVector2D(36.0f, -8.0f), FVector2D(186.0f, 28.0f), 4, true);

		if (UImage* RibbonImg = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_Ribbon_PvE_PlaySolo"),
			HexColor(0x98, 0xF5, 0x42, 0xFF), HexColor(0x0B, 0x4B, 0x20, 0xFF), 8.0f, 1.8f, true))
		{
			if (UOverlaySlot* RSlot = RibbonOvl->AddChildToOverlay(RibbonImg))
			{
				RSlot->SetHorizontalAlignment(HAlign_Fill);
				RSlot->SetVerticalAlignment(VAlign_Fill);
			}
			RegisterBinding(TEXT("PB_Ribbon_PvE_PlaySolo"), RibbonImg, RibbonImg);
		}
		if (UTextBlock* RibbonTxt = MakePBText(WidgetTree, TEXT("Text_PB_Ribbon_PvE"), TEXT("PLAY SOLO"), 12, true, HexColor(0x08, 0x3D, 0x1A), ETextJustify::Center, 0, FVector2D::ZeroVector))
		{
			BuiltChildWidgets.Add(RibbonTxt);
			if (UOverlaySlot* RTSlot = RibbonOvl->AddChildToOverlay(RibbonTxt))
			{
				RTSlot->SetHorizontalAlignment(HAlign_Center);
				RTSlot->SetVerticalAlignment(VAlign_Center);
			}
		}

		// Overhanging robot mascot PB_Icon_PvE_Robot (112x112 overhanging left/top slightly)
		if (UImage* RobotImg = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_Icon_PvE_Robot"),
			HexColor(0x16, 0xE6, 0x9C, 0xF2), HexColor(0xE0, 0xFF, 0xEB, 0xFF), 26.0f, 3.0f, true))
		{
			PvEInnerWidgets.Add(RobotImg);
			PlaceOnCanvas(PvEWrap, RobotImg, EUIForgeAnchorPreset::CenterLeft, FVector2D(-16.0f, -6.0f), FVector2D(112.0f, 112.0f), 10, true);
			RegisterBinding(TEXT("PB_Icon_PvE_Robot"), RobotImg, RobotImg);
		}
		if (UTextBlock* BotGlyph = MakePBText(WidgetTree, TEXT("Glyph_PB_Robot"), TEXT("BOT"), 22, true, HexColor(0x07, 0x3A, 0x26), ETextJustify::Center, 0, FVector2D::ZeroVector))
		{
			BuiltChildWidgets.Add(BotGlyph);
			PvEInnerWidgets.Add(BotGlyph);
			PlaceOnCanvas(PvEWrap, BotGlyph, EUIForgeAnchorPreset::CenterLeft, FVector2D(-2.0f, -6.0f), FVector2D(84.0f, 34.0f), 11, true);
		}
	}

	// ---- LAYERED 1v1 ONLINE PVP ARENA BUTTON (Center (0, 108), 392x122, unclipped overhang) ----
	{
		UCanvasPanel* PvPWrap = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Wrap_PB_Btn_PvP"));
		BuiltChildWidgets.Add(PvPWrap);
		PvPWrap->SetClipping(EWidgetClipping::Inherit);
		PlaceOnCanvas(CardCanvas, PvPWrap, EUIForgeAnchorPreset::Center, FVector2D(0.0f, 108.0f), FVector2D(392.0f, 122.0f), 9, true);

		USizeBox* PvPSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Size_PB_Btn_PvP"));
		BuiltChildWidgets.Add(PvPSize);
		PvPSize->SetWidthOverride(392.0f);
		PvPSize->SetHeightOverride(122.0f);
		PvPSize->SetClipping(EWidgetClipping::Inherit);
		PlaceOnCanvas(PvPWrap, PvPSize, EUIForgeAnchorPreset::StretchFill, FVector2D::ZeroVector, FVector2D::ZeroVector, 1, true);

		UOverlay* PvPOvl = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Ovl_PB_Btn_PvP"));
		BuiltChildWidgets.Add(PvPOvl);
		PvPOvl->SetClipping(EWidgetClipping::Inherit);
		PvPSize->AddChild(PvPOvl);

		UButton* BtnPvP = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("PB_Btn_PvP"));
		BuiltChildWidgets.Add(BtnPvP);
		BtnPvP->SetClipping(EWidgetClipping::Inherit);
		BtnPvP->SetStyle(MakeBevelButtonStyle(HexColor(0xDC, 0x52, 0x28, 0xFC), HexColor(0xFF, 0xA2, 0x5B, 0xFF), 18.0f, 3.6f));
		BtnPvP->SetBackgroundColor(FLinearColor::White);
		PvPButton = BtnPvP;
		if (UOverlaySlot* BSlot = PvPOvl->AddChildToOverlay(BtnPvP))
		{
			BSlot->SetHorizontalAlignment(HAlign_Fill);
			BSlot->SetVerticalAlignment(VAlign_Fill);
		}
		RegisterBinding(TEXT("PB_Btn_PvP"), PvPSize, BtnPvP, PvPSize);

		// Dynamic outlined label (padding shifts smoothly when locked vs unlocked)
		if (UTextBlock* PvPTitle = MakePBText(WidgetTree, TEXT("Text_PB_Btn_PvP_Title"), TEXT("1v1 ONLINE\nPVP ARENA"), 18, true, FLinearColor::White, ETextJustify::Center, 2))
		{
			BuiltChildWidgets.Add(PvPTitle);
			PvPButtonLabel = PvPTitle;
			PvPInnerWidgets.Add(PvPTitle);
			if (UOverlaySlot* TSlot = PvPOvl->AddChildToOverlay(PvPTitle))
			{
				TSlot->SetHorizontalAlignment(HAlign_Center);
				TSlot->SetVerticalAlignment(VAlign_Center);
				TSlot->SetPadding(FMargin(128.0f, 0.0f, 18.0f, 22.0f));
			}
		}

		// Bronze unlock ribbon PB_Ribbon_PvP_Unlock (ZOrder 14: above chains 12, below padlock 16)
		UOverlay* UnlockRibbonOvl = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Ovl_PB_Ribbon_PvP"));
		BuiltChildWidgets.Add(UnlockRibbonOvl);
		UnlockRibbonOvl->SetClipping(EWidgetClipping::Inherit);
		PvPRibbonContainer = UnlockRibbonOvl;
		PvPInnerWidgets.Add(UnlockRibbonOvl);
		PlaceOnCanvas(PvPWrap, UnlockRibbonOvl, EUIForgeAnchorPreset::BottomCenter, FVector2D(55.0f, -8.0f), FVector2D(206.0f, 28.0f), 14, true);

		if (UImage* UnlockImg = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_Ribbon_PvP_Unlock"),
			HexColor(0x52, 0x26, 0x16, 0xFA), HexColor(0xC9, 0x8A, 0x50, 0xFF), 8.0f, 1.8f, true))
		{
			if (UOverlaySlot* RSlot = UnlockRibbonOvl->AddChildToOverlay(UnlockImg))
			{
				RSlot->SetHorizontalAlignment(HAlign_Fill);
				RSlot->SetVerticalAlignment(VAlign_Fill);
			}
			RegisterBinding(TEXT("PB_Ribbon_PvP_Unlock"), UnlockImg, UnlockImg);
		}
		if (UTextBlock* UnlockTxt = MakePBText(WidgetTree, TEXT("Text_PB_Ribbon_PvP"), TEXT("(UNLOCKS AT LV 5)"), 11, true, FLinearColor::White, ETextJustify::Center, 1))
		{
			BuiltChildWidgets.Add(UnlockTxt);
			if (UOverlaySlot* RTSlot = UnlockRibbonOvl->AddChildToOverlay(UnlockTxt))
			{
				RTSlot->SetHorizontalAlignment(HAlign_Center);
				RTSlot->SetVerticalAlignment(VAlign_Center);
			}
		}

		// PB_PvP_Chains (ZOrder OVER frame & text, 416x138 overhanging!)
		if (UImage* ChainsImg = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_PvP_Chains"),
			FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), HexColor(0x8E, 0x98, 0xAC, 0xC8), 20.0f, 4.0f, true))
		{
			PvPChainsImage = ChainsImg;
			PvPInnerWidgets.Add(ChainsImg);
			PlaceOnCanvas(PvPWrap, ChainsImg, EUIForgeAnchorPreset::Center, FVector2D(0.0f, 0.0f), FVector2D(416.0f, 138.0f), 12, true);
			RegisterBinding(TEXT("PB_PvP_Chains"), ChainsImg, ChainsImg);
		}

		// PB_PvP_Padlock (ZOrder OVER chains, left-center anchored 108x122 overhanging!)
		if (UImage* PadlockImg = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_PvP_Padlock"),
			HexColor(0x2E, 0x33, 0x3E, 0xF8), HexColor(0xFF, 0x52, 0x42, 0xFF), 22.0f, 3.6f, true))
		{
			PvPPadlockImage = PadlockImg;
			PvPInnerWidgets.Add(PadlockImg);
			PlaceOnCanvas(PvPWrap, PadlockImg, EUIForgeAnchorPreset::CenterLeft, FVector2D(-10.0f, 0.0f), FVector2D(108.0f, 122.0f), 16, true);
			RegisterBinding(TEXT("PB_PvP_Padlock"), PadlockImg, PadlockImg);
		}
	}

	// Bottom-left arena label pill
	if (UBorder* ArenaPill = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Main_ArenaLabel"),
		HexColor(0x0D, 0x13, 0x22, 0xE6), HexColor(0x3F, 0xB8, 0xFF, 0xAA), 12.0f, 1.5f))
	{
		ArenaPill->SetHorizontalAlignment(HAlign_Center);
		ArenaPill->SetVerticalAlignment(VAlign_Center);
		PlaceOnCanvas(RootCanvas, ArenaPill, EUIForgeAnchorPreset::BottomLeft, FVector2D(42.0f, -26.0f), FVector2D(312.0f, 38.0f), 12);
		if (UTextBlock* ArenaTxt = MakePBText(WidgetTree, TEXT("Text_PB_ArenaLabel"), TEXT("ARENA: CITY GYM  •  1v1 RANKED"), 12, true, HexColor(0xB8, 0xE8, 0xFF), ETextJustify::Center, 1))
		{
			BuiltChildWidgets.Add(ArenaTxt);
			ArenaPill->AddChild(ArenaTxt);
		}
		RegisterBinding(TEXT("PB_Main_ArenaLabel"), ArenaPill, ArenaPill);
	}
}

void UUIForgePBChallengeWidget::BuildInventoryStatsScreen()
{
	using namespace UIForgePBChallengePrivate;

	// ---- TOP BAR (64px tall) ----
	if (UBorder* TopBar = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_TopBar"),
		HexColor(0x0A, 0x0E, 0x1B, 0xF2), HexColor(0xD9, 0xA4, 0x38, 0xC8), 0.0f, 2.2f, true))
	{
		PlaceOnCanvas(RootCanvas, TopBar, EUIForgeAnchorPreset::TopCenter, FVector2D(0.0f, 0.0f), FVector2D(1604.0f, 64.0f), 12, true);
		RegisterBinding(TEXT("PB_Inv_TopBar"), TopBar, TopBar);
	}

	// Left: PB_Inv_Logo (190x56)
	{
		USizeBox* LogoBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Size_PB_Inv_Logo"));
		BuiltChildWidgets.Add(LogoBox);
		LogoBox->SetWidthOverride(190.0f);
		LogoBox->SetHeightOverride(56.0f);
		LogoBox->SetClipping(EWidgetClipping::Inherit);
		PlaceOnCanvas(RootCanvas, LogoBox, EUIForgeAnchorPreset::TopLeft, FVector2D(24.0f, 4.0f), FVector2D(190.0f, 56.0f), 16, true);

		UOverlay* LogoOvl = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Ovl_PB_Inv_Logo"));
		BuiltChildWidgets.Add(LogoOvl);
		LogoOvl->SetClipping(EWidgetClipping::Inherit);
		LogoBox->AddChild(LogoOvl);

		UTexture2D* InvLogoTex = LoadPBTexture(TEXT("T_PB_Logo_PunchBags"));
		if (UImage* LogoImg = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_Logo"),
			FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), FLinearColor::Transparent, 0.0f, 0.0f, true))
		{
			if (IsValid(InvLogoTex))
			{
				FSlateBrush LogoBrush;
				LogoBrush.SetResourceObject(InvLogoTex);
				LogoBrush.SetImageSize(FVector2D(190.0f, 56.0f));
				LogoBrush.DrawAs = ESlateBrushDrawType::Image;
				LogoBrush.TintColor = FSlateColor(FLinearColor::White);
				LogoImg->SetBrush(LogoBrush);
			}
			if (UOverlaySlot* LSlot = LogoOvl->AddChildToOverlay(LogoImg))
			{
				LSlot->SetHorizontalAlignment(HAlign_Fill);
				LSlot->SetVerticalAlignment(VAlign_Fill);
			}
			RegisterBinding(TEXT("PB_Inv_Logo"), LogoBox, LogoImg, LogoBox);
		}
		if (!IsValid(InvLogoTex))
		{
			if (UTextBlock* LogoTxt = MakePBText(WidgetTree, TEXT("Text_PB_Inv_Logo"), TEXT("PUNCHBAGS"), 22, true, FLinearColor::White, ETextJustify::Left, 2))
			{
				BuiltChildWidgets.Add(LogoTxt);
				if (UOverlaySlot* LTSlot = LogoOvl->AddChildToOverlay(LogoTxt))
				{
					LTSlot->SetHorizontalAlignment(HAlign_Left);
					LTSlot->SetVerticalAlignment(VAlign_Center);
				}
			}
		}
	}

	// Center-Left header: "INVENTORY & STATS"
	if (UTextBlock* HeaderTxt = MakePBText(WidgetTree, TEXT("Text_PB_Inv_Header"), TEXT("INVENTORY & STATS"), 24, true, HexColor(0x6C, 0xF0, 0xFF), ETextJustify::Left, 2))
	{
		BuiltChildWidgets.Add(HeaderTxt);
		PlaceOnCanvas(RootCanvas, HeaderTxt, EUIForgeAnchorPreset::TopLeft, FVector2D(246.0f, 16.0f), FVector2D(360.0f, 34.0f), 16, true);
	}

	// Gold-trimmed dark slate wing accent strips flanking PB_Inv_TopCrest (matching Inventory.png!)
	if (UBorder* TopWingLeft = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_TopWingLeft"),
		HexColor(0x12, 0x1A, 0x2A, 0xF5), HexColor(0xE5, 0xB0, 0x3B, 0xEC), 4.0f, 2.0f, true))
	{
		PlaceOnCanvas(RootCanvas, TopWingLeft, EUIForgeAnchorPreset::TopCenter, FVector2D(-140.0f, 0.0f), FVector2D(200.0f, 56.0f), 13, true);
		RegisterBinding(TEXT("PB_Inv_TopWingLeft"), TopWingLeft, TopWingLeft);
	}
	if (UBorder* TopWingRight = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_TopWingRight"),
		HexColor(0x12, 0x1A, 0x2A, 0xF5), HexColor(0xE5, 0xB0, 0x3B, 0xEC), 4.0f, 2.0f, true))
	{
		PlaceOnCanvas(RootCanvas, TopWingRight, EUIForgeAnchorPreset::TopCenter, FVector2D(140.0f, 0.0f), FVector2D(200.0f, 56.0f), 13, true);
		RegisterBinding(TEXT("PB_Inv_TopWingRight"), TopWingRight, TopWingRight);
	}

	// Center overhanging gold shield crest: PB_Inv_TopCrest (ClipToBounds=false)
	if (UImage* TopCrest = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_TopCrest"),
		HexColor(0xEA, 0xB3, 0x26, 0xFF), HexColor(0xFF, 0xEE, 0x99, 0xFF), 26.0f, 3.0f, true))
	{
		PlaceOnCanvas(RootCanvas, TopCrest, EUIForgeAnchorPreset::TopCenter, FVector2D(0.0f, 10.0f), FVector2D(94.0f, 94.0f), 28, true);
		RegisterBinding(TEXT("PB_Inv_TopCrest"), TopCrest, TopCrest);
	}

	// Top-Right Close X: PB_Inv_Btn_CloseX (48x48)
	{
		USizeBox* CloseBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Size_PB_Inv_Btn_CloseX"));
		BuiltChildWidgets.Add(CloseBox);
		CloseBox->SetWidthOverride(48.0f);
		CloseBox->SetHeightOverride(48.0f);
		PlaceOnCanvas(RootCanvas, CloseBox, EUIForgeAnchorPreset::TopRight, FVector2D(-20.0f, 8.0f), FVector2D(48.0f, 48.0f), 20);

		UButton* CloseBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("PB_Inv_Btn_CloseX"));
		BuiltChildWidgets.Add(CloseBtn);
		CloseBtn->SetStyle(MakeBevelButtonStyle(HexColor(0x36, 0x18, 0x20, 0xEB), HexColor(0xFF, 0x5A, 0x62, 0xE8), 12.0f, 2.0f));
		CloseBtn->SetBackgroundColor(FLinearColor::White);
		CloseBox->AddChild(CloseBtn);
		if (UTextBlock* CloseTxt = MakePBText(WidgetTree, TEXT("Text_PB_Inv_CloseX"), TEXT("X"), 20, true, FLinearColor::White, ETextJustify::Center, 1))
		{
			BuiltChildWidgets.Add(CloseTxt);
			CloseBtn->AddChild(CloseTxt);
		}
		RegisterBinding(TEXT("PB_Inv_Btn_CloseX"), CloseBox, CloseBtn, CloseBox);
	}

	// ---- LEFT COLUMN: ALWAYS-VISIBLE STATS CARD (TopLeft (34, 86), 400x770) ----
	{
		UCanvasPanel* StatsCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas_PB_Inv_StatsCard"));
		BuiltChildWidgets.Add(StatsCanvas);
		StatsCanvas->SetClipping(EWidgetClipping::Inherit);
		PlaceOnCanvas(RootCanvas, StatsCanvas, EUIForgeAnchorPreset::TopLeft, FVector2D(34.0f, 86.0f), FVector2D(400.0f, 770.0f), 15, true);

		if (UBorder* StatsBg = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_StatsCard"),
			HexColor(0x0E, 0x15, 0x24, 0xE0), HexColor(0x46, 0xD0, 0xFF, 0x9C), 20.0f, 2.2f, true))
		{
			PlaceOnCanvas(StatsCanvas, StatsBg, EUIForgeAnchorPreset::StretchFill, FVector2D::ZeroVector, FVector2D::ZeroVector, 1, true);
			RegisterBinding(TEXT("PB_Inv_StatsCard"), StatsCanvas, StatsBg);
		}

		// Overhanging crest: PB_Inv_StatsCrest (84x84, Y=-32, ClipToBounds=false)
		if (UImage* StatsCrest = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_StatsCrest"),
			HexColor(0xEA, 0xB3, 0x26, 0xFF), HexColor(0xFF, 0xEE, 0x99, 0xFF), 24.0f, 3.0f, true))
		{
			PlaceOnCanvas(StatsCanvas, StatsCrest, EUIForgeAnchorPreset::TopCenter, FVector2D(0.0f, -32.0f), FVector2D(84.0f, 84.0f), 20, true);
			RegisterBinding(TEXT("PB_Inv_StatsCrest"), StatsCrest, StatsCrest);
		}

		// LEVEL 24
		if (UTextBlock* LvTxt = MakePBText(WidgetTree, TEXT("Text_PB_Inv_Level"), TEXT("LEVEL 24"), 22, true, FLinearColor::White, ETextJustify::Center, 2))
		{
			BuiltChildWidgets.Add(LvTxt);
			PlaceOnCanvas(StatsCanvas, LvTxt, EUIForgeAnchorPreset::TopCenter, FVector2D(0.0f, 56.0f), FVector2D(326.0f, 32.0f), 5);
		}

		// Animated XP Bar: PB_Inv_XPBar rendered as UImage so M_UIF_PB_XPBar cyan striped shader shows crisply!
		{
			USizeBox* XPSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Size_PB_Inv_XPBar"));
			BuiltChildWidgets.Add(XPSize);
			XPSize->SetWidthOverride(326.0f);
			XPSize->SetHeightOverride(26.0f);
			PlaceOnCanvas(StatsCanvas, XPSize, EUIForgeAnchorPreset::TopCenter, FVector2D(0.0f, 94.0f), FVector2D(326.0f, 26.0f), 5);

			UOverlay* XPOvl = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Ovl_PB_Inv_XPBar"));
			BuiltChildWidgets.Add(XPOvl);
			XPSize->AddChild(XPOvl);

			if (UImage* XPBarImg = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_XPBar"),
				HexColor(0x16, 0xA8, 0xD8, 0xFF), HexColor(0x52, 0xEC, 0xFF, 0xE8), 9.0f, 1.8f))
			{
				if (UOverlaySlot* BSlot = XPOvl->AddChildToOverlay(XPBarImg))
				{
					BSlot->SetHorizontalAlignment(HAlign_Fill);
					BSlot->SetVerticalAlignment(VAlign_Fill);
				}
				DefaultBarFillPercents.Add(TEXT("PB_Inv_XPBar"), 0.65f);
				RegisterBinding(TEXT("PB_Inv_XPBar"), XPSize, XPBarImg, XPSize);
			}

			if (UTextBlock* XPTxt = MakePBText(WidgetTree, TEXT("Text_PB_Inv_XP"), TEXT("65% XP"), 11, true, FLinearColor::White, ETextJustify::Center, 2, FVector2D(1.5f, 1.5f)))
			{
				BuiltChildWidgets.Add(XPTxt);
				if (UOverlaySlot* XTSlot = XPOvl->AddChildToOverlay(XPTxt))
				{
					XTSlot->SetHorizontalAlignment(HAlign_Center);
					XTSlot->SetVerticalAlignment(VAlign_Center);
				}
			}
		}

		// Primary STATS header (15pt gold)
		if (UTextBlock* StatsHdr = MakePBText(WidgetTree, TEXT("Text_PB_StatsHdr"), TEXT("STATS"), 15, true, HexColor(0xFF, 0xCF, 0x52), ETextJustify::Left, 1))
		{
			BuiltChildWidgets.Add(StatsHdr);
			PlaceOnCanvas(StatsCanvas, StatsHdr, EUIForgeAnchorPreset::TopLeft, FVector2D(36.0f, 140.0f), FVector2D(328.0f, 24.0f), 5);
		}

		AddStatRow(StatsCanvas, TEXT("PB_StatIcon_STR"), HexColor(0xC9, 0x61, 0x20), HexColor(0xFF, 0xBA, 0x6B), TEXT("Strength"), TEXT("78"), HexColor(0x70, 0xF2, 0xFF), FVector2D(34.0f, 174.0f), 332.0f, 44.0f);
		AddStatRow(StatsCanvas, TEXT("PB_StatIcon_AGI"), HexColor(0x22, 0x9C, 0x66), HexColor(0x8E, 0xFF, 0xBC), TEXT("Agility"), TEXT("55"), HexColor(0x70, 0xF2, 0xFF), FVector2D(34.0f, 224.0f), 332.0f, 44.0f);
		AddStatRow(StatsCanvas, TEXT("PB_StatIcon_VIT"), HexColor(0xC4, 0x29, 0x42), HexColor(0xFF, 0x8E, 0xA2), TEXT("Vitality"), TEXT("92"), HexColor(0x70, 0xF2, 0xFF), FVector2D(34.0f, 274.0f), 332.0f, 44.0f);
		AddStatRow(StatsCanvas, TEXT("PB_StatIcon_INT"), HexColor(0x28, 0x70, 0xD8), HexColor(0x8C, 0xCE, 0xFF), TEXT("Intellect"), TEXT("31"), HexColor(0x70, 0xF2, 0xFF), FVector2D(34.0f, 324.0f), 332.0f, 44.0f);

		// Subtle cyan divider line
		if (UBorder* Divider = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_StatsDivider"),
			HexColor(0x3D, 0xD6, 0xFF, 0x88), FLinearColor::Transparent, 2.0f, 0.0f))
		{
			PlaceOnCanvas(StatsCanvas, Divider, EUIForgeAnchorPreset::TopCenter, FVector2D(0.0f, 390.0f), FVector2D(332.0f, 2.0f), 5);
		}

		// Secondary header (15pt cyan)
		if (UTextBlock* SecHdr = MakePBText(WidgetTree, TEXT("Text_PB_SecHdr"), TEXT("SECONDARY"), 15, true, HexColor(0x52, 0xE6, 0xFF), ETextJustify::Left, 1))
		{
			BuiltChildWidgets.Add(SecHdr);
			PlaceOnCanvas(StatsCanvas, SecHdr, EUIForgeAnchorPreset::TopLeft, FVector2D(36.0f, 412.0f), FVector2D(328.0f, 24.0f), 5);
		}

		AddStatRow(StatsCanvas, TEXT("PB_StatIcon_CRIT"), HexColor(0xB8, 0x38, 0x86), HexColor(0xFF, 0x99, 0xD6), TEXT("Crit Chance"), TEXT("12%"), FLinearColor::White, FVector2D(34.0f, 446.0f), 332.0f, 42.0f);
		AddStatRow(StatsCanvas, TEXT("PB_StatIcon_DODGE"), HexColor(0x28, 0x8F, 0x99), HexColor(0x88, 0xFA, 0xFF), TEXT("Dodge"), TEXT("8%"), FLinearColor::White, FVector2D(34.0f, 494.0f), 332.0f, 42.0f);
		AddStatRow(StatsCanvas, TEXT("PB_StatIcon_STAM"), HexColor(0xB8, 0x8B, 0x1E), HexColor(0xFF, 0xE2, 0x80), TEXT("Stamina"), TEXT("145"), FLinearColor::White, FVector2D(34.0f, 542.0f), 332.0f, 42.0f);
		AddStatRow(StatsCanvas, TEXT("PB_StatIcon_DMGRED"), HexColor(0x46, 0x5E, 0x8C), HexColor(0xA6, 0xC8, 0xFF), TEXT("Dmg. Red."), TEXT("20%"), FLinearColor::White, FVector2D(34.0f, 590.0f), 332.0f, 42.0f);

		// Bottom Gear Power summary pill
		if (UBorder* GearPowerPill = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_GearPowerPill"),
			HexColor(0x16, 0x22, 0x38, 0xF0), HexColor(0xE8, 0xB8, 0x42, 0xD6), 12.0f, 1.8f))
		{
			GearPowerPill->SetHorizontalAlignment(HAlign_Center);
			GearPowerPill->SetVerticalAlignment(VAlign_Center);
			PlaceOnCanvas(StatsCanvas, GearPowerPill, EUIForgeAnchorPreset::BottomCenter, FVector2D(0.0f, -26.0f), FVector2D(344.0f, 48.0f), 6);
			if (UTextBlock* GPTxt = MakePBText(WidgetTree, TEXT("Text_PB_GearPower"), TEXT("GEAR POWER: 1,240   •   SCRAP: 380"), 13, true, HexColor(0xFF, 0xDE, 0x7A), ETextJustify::Center, 1))
			{
				BuiltChildWidgets.Add(GPTxt);
				GearPowerPill->AddChild(GPTxt);
			}
			RegisterBinding(TEXT("PB_Inv_GearPowerPill"), GearPowerPill, GearPowerPill);
		}
	}

	// ---- CENTER COLUMN: LIVE 3D STAGE (SK_MuscleMan window, shifted left -142px so DiffTooltip sits in wide open gap) ----
	{
		// Floor pedestal: PB_Inv_FloorPedestal (BottomCenter (-142, -138), 430x138)
		if (UImage* Pedestal = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_FloorPedestal"),
			FLinearColor(0.08f, 0.34f, 0.48f, 0.42f), HexColor(0x45, 0xEC, 0xFF, 0xD8), 69.0f, 3.2f, true))
		{
			PlaceOnCanvas(RootCanvas, Pedestal, EUIForgeAnchorPreset::BottomCenter, FVector2D(-142.0f, -138.0f), FVector2D(430.0f, 138.0f), 2, true);
			RegisterBinding(TEXT("PB_Inv_FloorPedestal"), Pedestal, Pedestal);
		}

		// Stage 1 preview hero hologram (hidden when bTransparentStageFor3D == true so live 3D SK_MuscleMan shows!)
		if (!bTransparentStageFor3D)
		{
			if (UImage* HeroPreview = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_CenterHeroPreview"),
				FLinearColor(0.12f, 0.44f, 0.62f, 0.24f), HexColor(0x62, 0xEC, 0xFF, 0x7A), 110.0f, 2.0f, true))
			{
				PlaceOnCanvas(RootCanvas, HeroPreview, EUIForgeAnchorPreset::BottomCenter, FVector2D(-142.0f, -172.0f), FVector2D(220.0f, 500.0f), 4, true);
				RegisterBinding(TEXT("PB_Inv_CenterHeroPreview"), HeroPreview, HeroPreview);
			}
		}

		// Bottom center action pills: PB_Inv_Btn_AutoEquip (gold) & PB_Inv_Btn_LevelUp (cyan), centered under hero (-142)
		auto AddStagePillBtn = [this](FName BtnName, const FString& Label, const FVector2D& Pos, const FLinearColor& Fill, const FLinearColor& Stroke)
		{
			USizeBox* BtnBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*FString::Printf(TEXT("Size_%s"), *BtnName.ToString())));
			BuiltChildWidgets.Add(BtnBox);
			BtnBox->SetWidthOverride(192.0f);
			BtnBox->SetHeightOverride(56.0f);
			PlaceOnCanvas(RootCanvas, BtnBox, EUIForgeAnchorPreset::BottomCenter, Pos, FVector2D(192.0f, 56.0f), 14);

			UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), BtnName);
			BuiltChildWidgets.Add(Btn);
			Btn->SetStyle(MakeBevelButtonStyle(Fill, Stroke, 14.0f, 2.6f));
			Btn->SetBackgroundColor(FLinearColor::White);
			BtnBox->AddChild(Btn);

			if (UTextBlock* Txt = MakePBText(WidgetTree, FName(*FString::Printf(TEXT("Label_%s"), *BtnName.ToString())), Label, 16, true, FLinearColor::White, ETextJustify::Center, 1))
			{
				BuiltChildWidgets.Add(Txt);
				Btn->AddChild(Txt);
			}
			RegisterBinding(BtnName, BtnBox, Btn, BtnBox);
		};

		AddStagePillBtn(TEXT("PB_Inv_Btn_AutoEquip"), TEXT("AUTO EQUIP"), FVector2D(-246.0f, -34.0f),
			HexColor(0x9E, 0x6B, 0x16, 0xF0), HexColor(0xFF, 0xD2, 0x5A, 0xFF));
		AddStagePillBtn(TEXT("PB_Inv_Btn_LevelUp"), TEXT("LEVEL UP"), FVector2D(-38.0f, -34.0f),
			HexColor(0x0F, 0x6D, 0x91, 0xF0), HexColor(0x52, 0xEE, 0xFF, 0xFF));
	}

	// ---- SIDE-BY-SIDE STAT DIFF TOOLTIP (Center (76, -40), 248x206, ZOrder 25 — clear of hero, crest & 4-row paperdoll!) ----
	{
		UCanvasPanel* TipCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas_PB_Inv_DiffTooltip"));
		BuiltChildWidgets.Add(TipCanvas);
		TipCanvas->SetClipping(EWidgetClipping::Inherit);
		PlaceOnCanvas(RootCanvas, TipCanvas, EUIForgeAnchorPreset::Center, FVector2D(76.0f, -40.0f), FVector2D(248.0f, 206.0f), 25, true);

		if (UBorder* TipBg = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_DiffTooltip"),
			HexColor(0x07, 0x0D, 0x19, 0xF2), HexColor(0x2E, 0xD8, 0xFF, 0xFA), 14.0f, 2.2f, true))
		{
			PlaceOnCanvas(TipCanvas, TipBg, EUIForgeAnchorPreset::StretchFill, FVector2D::ZeroVector, FVector2D::ZeroVector, 1, true);
			RegisterBinding(TEXT("PB_Inv_DiffTooltip"), TipCanvas, TipBg);
		}

		if (UTextBlock* TTitle = MakePBText(WidgetTree, TEXT("Text_PB_Tip_Title"), TEXT("SPIKED BAT (RARE)"), 14, true, HexColor(0x6E, 0xDC, 0xFF), ETextJustify::Left, 2))
		{
			BuiltChildWidgets.Add(TTitle);
			PlaceOnCanvas(TipCanvas, TTitle, EUIForgeAnchorPreset::TopLeft, FVector2D(18.0f, 16.0f), FVector2D(212.0f, 24.0f), 4);
		}
		if (UTextBlock* TVs = MakePBText(WidgetTree, TEXT("Text_PB_Tip_Vs"), TEXT("vs. Empty Weapon Slot"), 12, false, HexColor(0xC2, 0xD4, 0xEA), ETextJustify::Left, 1))
		{
			BuiltChildWidgets.Add(TVs);
			PlaceOnCanvas(TipCanvas, TVs, EUIForgeAnchorPreset::TopLeft, FVector2D(18.0f, 44.0f), FVector2D(212.0f, 20.0f), 4);
		}
		if (UBorder* TipDiv = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Tip_Div"),
			HexColor(0x2E, 0xD8, 0xFF, 0x80), FLinearColor::Transparent, 1.0f, 0.0f))
		{
			PlaceOnCanvas(TipCanvas, TipDiv, EUIForgeAnchorPreset::TopCenter, FVector2D(0.0f, 72.0f), FVector2D(212.0f, 1.5f), 4);
		}
		if (UTextBlock* TAtk = MakePBText(WidgetTree, TEXT("Text_PB_Tip_Atk"), TEXT("+42 ATK"), 18, true, HexColor(0x52, 0xFF, 0x8E), ETextJustify::Left, 2))
		{
			BuiltChildWidgets.Add(TAtk);
			PlaceOnCanvas(TipCanvas, TAtk, EUIForgeAnchorPreset::TopLeft, FVector2D(18.0f, 88.0f), FVector2D(212.0f, 28.0f), 4);
		}
		if (UTextBlock* TCrit = MakePBText(WidgetTree, TEXT("Text_PB_Tip_Crit"), TEXT("+8% CRIT"), 18, true, HexColor(0x52, 0xFF, 0x8E), ETextJustify::Left, 2))
		{
			BuiltChildWidgets.Add(TCrit);
			PlaceOnCanvas(TipCanvas, TCrit, EUIForgeAnchorPreset::TopLeft, FVector2D(18.0f, 122.0f), FVector2D(212.0f, 28.0f), 4);
		}
		if (UTextBlock* TFoot = MakePBText(WidgetTree, TEXT("Text_PB_Tip_Foot"), TEXT("iLv 26  •  Click to Equip"), 12, true, HexColor(0xFF, 0xDF, 0x76), ETextJustify::Left, 2))
		{
			BuiltChildWidgets.Add(TFoot);
			PlaceOnCanvas(TipCanvas, TFoot, EUIForgeAnchorPreset::BottomLeft, FVector2D(18.0f, -16.0f), FVector2D(212.0f, 22.0f), 4);
		}
	}

	// ---- RIGHT COLUMN: 4-ROW PAPERDOLL MATCHING Inventory.png (TopRight (-30, 82), 560x412) ----
	{
		UCanvasPanel* DollCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas_PB_Inv_Paperdoll"));
		BuiltChildWidgets.Add(DollCanvas);
		DollCanvas->SetClipping(EWidgetClipping::Inherit);
		PlaceOnCanvas(RootCanvas, DollCanvas, EUIForgeAnchorPreset::TopRight, FVector2D(-30.0f, 82.0f), FVector2D(560.0f, 412.0f), 10, true);

		// Center mannequin silhouette spanning rows 1-2 cleanly between Weapon (top) and Boots (bottom)
		if (UImage* Mannequin = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_Mannequin"),
			HexColor(0x1C, 0x26, 0x3A, 0x88), HexColor(0x5A, 0x9E, 0xC8, 0x64), 44.0f, 1.8f, true))
		{
			PlaceOnCanvas(DollCanvas, Mannequin, EUIForgeAnchorPreset::TopCenter, FVector2D(0.0f, 102.0f), FVector2D(148.0f, 190.0f), 1, true);
			RegisterBinding(TEXT("PB_Inv_Mannequin"), Mannequin, Mannequin);
		}

		// Left 4x1 vertical column: Head (0), Hands/Shoulder (1), Body (2), Legs (3)
		AddPaperdollSlot(DollCanvas, TEXT("PB_Slot_Head"), FVector2D(48.0f, 12.0f), FVector2D(82.0f, 82.0f),
			HexColor(0x28, 0x30, 0x42, 0xEC), HexColor(0xEB, 0xF0, 0xFA, 0xFF), 2.8f, TEXT("HEAD"), TEXT("+2"), false, false, false, false, 6, TEXT("T_PB_Item_Helm"));
		AddPaperdollSlot(DollCanvas, TEXT("PB_Slot_Hands"), FVector2D(48.0f, 108.0f), FVector2D(82.0f, 82.0f),
			HexColor(0x12, 0x28, 0x4A, 0xEC), HexColor(0x42, 0xA8, 0xFF, 0xFF), 3.0f, TEXT("HANDS"), TEXT("+3"), false, false, false, false, 6, TEXT("T_PB_Item_Gloves"));
		AddPaperdollSlot(DollCanvas, TEXT("PB_Slot_Body"), FVector2D(48.0f, 204.0f), FVector2D(82.0f, 82.0f),
			HexColor(0x2A, 0x16, 0x42, 0xEC), HexColor(0xC6, 0x52, 0xFF, 0xFF), 3.0f, TEXT("BODY"), TEXT("+5"), false, false, false, false, 6, TEXT("T_PB_Item_Armor"));
		AddPaperdollSlot(DollCanvas, TEXT("PB_Slot_Legs"), FVector2D(48.0f, 300.0f), FVector2D(82.0f, 82.0f),
			HexColor(0x14, 0x32, 0x22, 0xEC), HexColor(0x48, 0xE6, 0x6E, 0xFF), 3.0f, TEXT("LEGS"), TEXT("+1"), false, false, false, false, 6, TEXT("T_PB_Item_Shorts"));

		// Center column top: Weapon (Row 0, empty silhouette demo)
		AddPaperdollSlot(DollCanvas, TEXT("PB_Slot_Weapon"), FVector2D(239.0f, 12.0f), FVector2D(82.0f, 82.0f),
			HexColor(0x18, 0x1E, 0x2A, 0xCC), HexColor(0x5A, 0x66, 0x7A, 0xA8), 2.2f, TEXT("WEAPON"), TEXT(""), false, false, false, true, 6, TEXT("T_PB_Glyph_Weapon"));

		// Center column bottom: Boots (Row 3, ActiveCyan glowing notch)
		AddPaperdollSlot(DollCanvas, TEXT("PB_Slot_Boots"), FVector2D(235.0f, 296.0f), FVector2D(90.0f, 90.0f),
			HexColor(0x0C, 0x34, 0x4C, 0xF6), HexColor(0x45, 0xF2, 0xFF, 0xFF), 4.0f, TEXT("BOOTS"), TEXT("+3"), true, true, false, false, 10, TEXT("T_PB_Item_Boots"));

		// Right 4x1 vertical column: Trinket (8), Ring (6), Neck (5), decorative Mythic Slot notch (Row 3)
		AddPaperdollSlot(DollCanvas, TEXT("PB_Slot_Trinket"), FVector2D(430.0f, 12.0f), FVector2D(82.0f, 82.0f),
			HexColor(0x36, 0x24, 0x10, 0xF2), HexColor(0xFF, 0xC4, 0x38, 0xFF), 3.2f, TEXT("TRINKET"), TEXT("+5"), true, false, true, false, 8, TEXT("T_PB_Item_FirePack"));
		AddPaperdollSlot(DollCanvas, TEXT("PB_Slot_Ring"), FVector2D(430.0f, 108.0f), FVector2D(82.0f, 82.0f),
			HexColor(0x2A, 0x16, 0x42, 0xEC), HexColor(0xC6, 0x52, 0xFF, 0xFF), 3.0f, TEXT("RING"), TEXT("+4"), false, false, false, false, 6, TEXT("T_PB_Item_Ring"));
		AddPaperdollSlot(DollCanvas, TEXT("PB_Slot_Neck"), FVector2D(430.0f, 204.0f), FVector2D(82.0f, 82.0f),
			HexColor(0x14, 0x32, 0x22, 0xEC), HexColor(0x48, 0xE6, 0x6E, 0xFF), 3.0f, TEXT("NECK"), TEXT("+2"), false, false, false, false, 6, TEXT("T_PB_Item_Necklace"));

		// Decorative 4th right-row Mythic Slot notch frame (matches Inventory.png visual; non-interactive!)
		UCanvasPanel* MythicWrap = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Wrap_PB_Slot_MythicSlot"));
		BuiltChildWidgets.Add(MythicWrap);
		MythicWrap->SetClipping(EWidgetClipping::Inherit);
		MythicWrap->SetVisibility(ESlateVisibility::HitTestInvisible);
		PlaceOnCanvas(DollCanvas, MythicWrap, EUIForgeAnchorPreset::TopLeft, FVector2D(430.0f, 300.0f), FVector2D(82.0f, 82.0f), 8, true);

		UTexture2D* MythicTex = LoadPBTexture(TEXT("T_PB_Slot_MythicNotch"));
		if (UImage* MythicBg = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_Slot_MythicSlot"),
			HexColor(0x2A, 0x1E, 0x0C, 0xE8), HexColor(0xFF, 0xC4, 0x38, 0xFF), 12.0f, 2.8f, true))
		{
			if (IsValid(MythicTex))
			{
				FSlateBrush MythicBrush;
				MythicBrush.SetResourceObject(MythicTex);
				MythicBrush.SetImageSize(FVector2D(82.0f, 82.0f));
				MythicBrush.DrawAs = ESlateBrushDrawType::Image;
				MythicBrush.TintColor = FSlateColor(FLinearColor::White);
				MythicBg->SetBrush(MythicBrush);
			}
			PlaceOnCanvas(MythicWrap, MythicBg, EUIForgeAnchorPreset::StretchFill, FVector2D::ZeroVector, FVector2D::ZeroVector, 1, true);
			RegisterBinding(TEXT("PB_Slot_MythicSlot"), MythicWrap, MythicBg);
		}
		if (UTextBlock* MythicLbl = MakePBText(WidgetTree, TEXT("Lbl_PB_Slot_MythicSlot"), TEXT("MYTHIC\nSLOT"), 10, true, HexColor(0xFF, 0xD8, 0x6A), ETextJustify::Center, 1))
		{
			BuiltChildWidgets.Add(MythicLbl);
			PlaceOnCanvas(MythicWrap, MythicLbl, EUIForgeAnchorPreset::Center, FVector2D::ZeroVector, FVector2D(72.0f, 34.0f), 3);
		}
		if (UBorder* MythicNotch = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("Notch_PB_Slot_MythicSlot"),
			HexColor(0xFF, 0xC4, 0x38), HexColor(0x0B, 0x10, 0x1C), 5.0f, 1.4f, true))
		{
			PlaceOnCanvas(MythicWrap, MythicNotch, EUIForgeAnchorPreset::BottomCenter, FVector2D(0.0f, 6.0f), FVector2D(26.0f, 14.0f), 5, true);
		}
	}

	// ---- COMPACT MICRO-TOOLBAR (TopRight (-30, 502), 560x36) ----
	{
		UCanvasPanel* ToolCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas_PB_Inv_MicroToolbar"));
		BuiltChildWidgets.Add(ToolCanvas);
		PlaceOnCanvas(RootCanvas, ToolCanvas, EUIForgeAnchorPreset::TopRight, FVector2D(-30.0f, 502.0f), FVector2D(560.0f, 36.0f), 14);

		auto AddMiniBtn = [this, ToolCanvas](FName Name, const FString& Label, const FVector2D& Pos, float Width, bool bActive)
		{
			USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*FString::Printf(TEXT("Size_%s"), *Name.ToString())));
			BuiltChildWidgets.Add(Box);
			Box->SetWidthOverride(Width);
			Box->SetHeightOverride(32.0f);
			PlaceOnCanvas(ToolCanvas, Box, EUIForgeAnchorPreset::CenterLeft, Pos, FVector2D(Width, 32.0f), 4);

			UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
			BuiltChildWidgets.Add(Btn);
			const FLinearColor Fill = bActive ? HexColor(0x10, 0x6D, 0x8F, 0xF5) : HexColor(0x14, 0x1E, 0x30, 0xE6);
			const FLinearColor Stroke = bActive ? HexColor(0x4F, 0xEE, 0xFF, 0xFF) : HexColor(0x4A, 0x5E, 0x82, 0xB8);
			Btn->SetStyle(MakeBevelButtonStyle(Fill, Stroke, 8.0f, bActive ? 2.0f : 1.4f));
			Btn->SetBackgroundColor(FLinearColor::White);
			Box->AddChild(Btn);

			if (UTextBlock* Txt = MakePBText(WidgetTree, FName(*FString::Printf(TEXT("Lbl_%s"), *Name.ToString())), Label, 11, true, bActive ? FLinearColor::White : HexColor(0xB8, 0xCA, 0xE2), ETextJustify::Center, 1))
			{
				BuiltChildWidgets.Add(Txt);
				Btn->AddChild(Txt);
			}
			RegisterBinding(Name, Box, Btn, Box);
		};

		AddMiniBtn(TEXT("PB_Inv_Filter_All"), TEXT("ALL"), FVector2D(0.0f, 0.0f), 62.0f, true);
		AddMiniBtn(TEXT("PB_Inv_Filter_Gear"), TEXT("GEAR"), FVector2D(68.0f, 0.0f), 70.0f, false);
		AddMiniBtn(TEXT("PB_Inv_Filter_Mats"), TEXT("MATS"), FVector2D(144.0f, 0.0f), 70.0f, false);

		// Page stepper < 1/15 >
		if (UBorder* PagePill = MakeStyledBorder(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_PageStepper"),
			HexColor(0x10, 0x18, 0x2A, 0xEB), HexColor(0x42, 0x68, 0x8E, 0xA8), 8.0f, 1.2f))
		{
			PagePill->SetHorizontalAlignment(HAlign_Center);
			PagePill->SetVerticalAlignment(VAlign_Center);
			PlaceOnCanvas(ToolCanvas, PagePill, EUIForgeAnchorPreset::CenterLeft, FVector2D(262.0f, 0.0f), FVector2D(98.0f, 32.0f), 4);
			if (UTextBlock* PageTxt = MakePBText(WidgetTree, TEXT("Text_PB_Inv_Page"), TEXT("<  1 / 15  >"), 11, true, HexColor(0xD8, 0xEC, 0xFF), ETextJustify::Center, 1))
			{
				BuiltChildWidgets.Add(PageTxt);
				PagePill->AddChild(PageTxt);
			}
			RegisterBinding(TEXT("PB_Inv_PageStepper"), PagePill, PagePill);
		}

		AddMiniBtn(TEXT("PB_Inv_Btn_Sort"), TEXT("SORT"), FVector2D(398.0f, 0.0f), 70.0f, false);
		AddMiniBtn(TEXT("PB_Inv_Btn_Salvage"), TEXT("SALVAGE"), FVector2D(474.0f, 0.0f), 86.0f, false);
	}

	// ---- 2x5 CYAN-RIMMED BACKPACK GRID (PB_Inv_BackpackTray, TopRight (-30, 544), 560x246) ----
	{
		UCanvasPanel* TrayCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas_PB_Inv_BackpackTray"));
		BuiltChildWidgets.Add(TrayCanvas);
		PlaceOnCanvas(RootCanvas, TrayCanvas, EUIForgeAnchorPreset::TopRight, FVector2D(-30.0f, 544.0f), FVector2D(560.0f, 246.0f), 10);

		if (UImage* TrayBg = MakeStyledImage(WidgetTree, BuiltChildWidgets, TEXT("PB_Inv_BackpackTray"),
			HexColor(0x0B, 0x16, 0x2A, 0xEB), HexColor(0x3B, 0xE2, 0xFF, 0xEE), 18.0f, 2.8f))
		{
			PlaceOnCanvas(TrayCanvas, TrayBg, EUIForgeAnchorPreset::StretchFill, FVector2D::ZeroVector, FVector2D::ZeroVector, 1);
			RegisterBinding(TEXT("PB_Inv_BackpackTray"), TrayCanvas, TrayBg);
		}

		struct FBagCellSpec
		{
			const TCHAR* Label;
			const TCHAR* Badge;
			FLinearColor Stroke;
			bool bEmpty;
			const TCHAR* TextureName;
		};
		const FBagCellSpec BagSpecs[10] =
		{
			{ TEXT("BAT"), TEXT("+2"), HexColor(0x42, 0xA8, 0xFF), false, TEXT("T_PB_Item_Bat") },
			{ TEXT("FIRE"), TEXT(""), HexColor(0xC6, 0x52, 0xFF), false, TEXT("T_PB_Item_FirePack") },
			{ TEXT("BAG"), TEXT(""), HexColor(0x42, 0xA8, 0xFF), false, TEXT("T_PB_Item_BagBlue") },
			{ TEXT("PROT"), TEXT("x3"), HexColor(0x48, 0xE6, 0xFF), false, TEXT("T_PB_Item_ProteinJar") },
			{ TEXT("GREN"), TEXT("x2"), HexColor(0x48, 0xE6, 0x6E), false, TEXT("T_PB_Item_GrenadeGreen") },
			{ TEXT("PACK"), TEXT(""), HexColor(0xC6, 0x52, 0xFF), false, TEXT("T_PB_Item_BagPurple") },
			{ TEXT("PACK"), TEXT(""), HexColor(0xFF, 0x9C, 0x38), false, TEXT("T_PB_Item_BagOrange") },
			{ TEXT("PACK"), TEXT(""), HexColor(0x48, 0xE6, 0x6E), false, TEXT("T_PB_Item_BagGreen") },
			{ TEXT("VIAL"), TEXT("x4"), HexColor(0x42, 0xC8, 0xFF), false, TEXT("T_PB_Item_VialBlue") },
			{ TEXT("RELIC"), TEXT(""), HexColor(0x46, 0x58, 0x72), true, TEXT("T_PB_Glyph_Relic") }
		};

		const float StartX = 24.0f;
		const float StartY = 21.0f;
		const float CellSize = 96.0f;
		const float GapX = 8.0f;
		const float GapY = 12.0f;

		for (int32 Idx = 0; Idx < 10; ++Idx)
		{
			const int32 Row = Idx / 5;
			const int32 Col = Idx % 5;
			const FVector2D CellPos(StartX + Col * (CellSize + GapX), StartY + Row * (CellSize + GapY));
			const FBagCellSpec& Spec = BagSpecs[Idx];
			const FLinearColor CellFill = Spec.bEmpty ? HexColor(0x12, 0x1A, 0x2A, 0xBC) : HexColor(0x16, 0x22, 0x38, 0xF0);
			AddBackpackCell(TrayCanvas, Idx, CellPos, FVector2D(CellSize, CellSize), CellFill, Spec.Stroke, Spec.Label, Spec.Badge, Spec.bEmpty, Spec.TextureName);
		}
	}

	// ---- BOTTOM-RIGHT EXIT PILL: PB_Inv_Btn_Exit (176x54, red pill) ----
	{
		USizeBox* ExitBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Size_PB_Inv_Btn_Exit"));
		BuiltChildWidgets.Add(ExitBox);
		ExitBox->SetWidthOverride(176.0f);
		ExitBox->SetHeightOverride(54.0f);
		PlaceOnCanvas(RootCanvas, ExitBox, EUIForgeAnchorPreset::BottomRight, FVector2D(-30.0f, -34.0f), FVector2D(176.0f, 54.0f), 14);

		UButton* ExitBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("PB_Inv_Btn_Exit"));
		BuiltChildWidgets.Add(ExitBtn);
		ExitBtn->SetStyle(MakeBevelButtonStyle(HexColor(0x6E, 0x1C, 0x24, 0xF2), HexColor(0xFF, 0x56, 0x5E, 0xFF), 14.0f, 2.6f));
		ExitBtn->SetBackgroundColor(FLinearColor::White);
		ExitBox->AddChild(ExitBtn);

		if (UTextBlock* ExitTxt = MakePBText(WidgetTree, TEXT("Label_PB_Inv_Btn_Exit"), TEXT("EXIT"), 17, true, FLinearColor::White, ETextJustify::Center, 1))
		{
			BuiltChildWidgets.Add(ExitTxt);
			ExitBtn->AddChild(ExitTxt);
		}
		RegisterBinding(TEXT("PB_Inv_Btn_Exit"), ExitBox, ExitBtn, ExitBox);
	}
}

void UUIForgePBChallengeWidget::AddStatRow(
	UCanvasPanel* ParentCanvas,
	FName IconElementName,
	const FLinearColor& IconBg,
	const FLinearColor& IconStroke,
	const FString& Label,
	const FString& Value,
	const FLinearColor& ValueColor,
	const FVector2D& Pos,
	float Width,
	float RowHeight)
{
	using namespace UIForgePBChallengePrivate;

	UCanvasPanel* RowCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), FName(*FString::Printf(TEXT("Row_%s"), *IconElementName.ToString())));
	BuiltChildWidgets.Add(RowCanvas);
	PlaceOnCanvas(ParentCanvas, RowCanvas, EUIForgeAnchorPreset::TopLeft, Pos, FVector2D(Width, RowHeight), 5);

	// 34x34 stat icon slot (clean icon texture with no fallback letter drawn over it)
	UOverlay* IconOvl = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), FName(*FString::Printf(TEXT("Ovl_%s"), *IconElementName.ToString())));
	BuiltChildWidgets.Add(IconOvl);
	PlaceOnCanvas(RowCanvas, IconOvl, EUIForgeAnchorPreset::CenterLeft, FVector2D(0.0f, 0.0f), FVector2D(34.0f, 34.0f), 2);

	if (UImage* IconImg = MakeStyledImage(WidgetTree, BuiltChildWidgets, IconElementName, IconBg, IconStroke, 8.0f, 1.8f))
	{
		if (UOverlaySlot* ISlot = IconOvl->AddChildToOverlay(IconImg))
		{
			ISlot->SetHorizontalAlignment(HAlign_Fill);
			ISlot->SetVerticalAlignment(VAlign_Fill);
		}
		RegisterBinding(IconElementName, IconImg, IconImg);
	}

	if (UTextBlock* LblTxt = MakePBText(WidgetTree, FName(*FString::Printf(TEXT("Lbl_%s"), *IconElementName.ToString())), Label, 16, true, HexColor(0xE8, 0xF0, 0xFC), ETextJustify::Left, 1))
	{
		BuiltChildWidgets.Add(LblTxt);
		PlaceOnCanvas(RowCanvas, LblTxt, EUIForgeAnchorPreset::CenterLeft, FVector2D(46.0f, 0.0f), FVector2D(196.0f, 26.0f), 3);
	}

	if (UTextBlock* ValTxt = MakePBText(WidgetTree, FName(*FString::Printf(TEXT("Val_%s"), *IconElementName.ToString())), Value, 18, true, ValueColor, ETextJustify::Right, 1))
	{
		BuiltChildWidgets.Add(ValTxt);
		PlaceOnCanvas(RowCanvas, ValTxt, EUIForgeAnchorPreset::CenterRight, FVector2D(-2.0f, 0.0f), FVector2D(90.0f, 28.0f), 3);
	}
}

void UUIForgePBChallengeWidget::AddPaperdollSlot(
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
	const TCHAR* ItemTextureName)
{
	using namespace UIForgePBChallengePrivate;

	UCanvasPanel* SlotWrap = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), FName(*FString::Printf(TEXT("Wrap_%s"), *SlotName.ToString())));
	BuiltChildWidgets.Add(SlotWrap);
	if (bAllowOverhang)
	{
		SlotWrap->SetClipping(EWidgetClipping::Inherit);
	}
	PlaceOnCanvas(ParentCanvas, SlotWrap, EUIForgeAnchorPreset::TopLeft, Pos, Size, ZOrder, bAllowOverhang);

	USizeBox* SlotBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*FString::Printf(TEXT("Size_%s"), *SlotName.ToString())));
	BuiltChildWidgets.Add(SlotBox);
	SlotBox->SetWidthOverride(Size.X);
	SlotBox->SetHeightOverride(Size.Y);
	if (bAllowOverhang)
	{
		SlotBox->SetClipping(EWidgetClipping::Inherit);
	}
	PlaceOnCanvas(SlotWrap, SlotBox, EUIForgeAnchorPreset::StretchFill, FVector2D::ZeroVector, FVector2D::ZeroVector, 1, bAllowOverhang);

	UButton* SlotBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), SlotName);
	BuiltChildWidgets.Add(SlotBtn);
	if (bAllowOverhang)
	{
		SlotBtn->SetClipping(EWidgetClipping::Inherit);
	}
	SlotBtn->SetStyle(MakeBevelButtonStyle(FrameFill, FrameStroke, bActiveGlow ? 16.0f : 12.0f, BorderWidth));
	SlotBtn->SetBackgroundColor(FLinearColor::White);
	SlotBox->AddChild(SlotBtn);
	RegisterBinding(SlotName, SlotBox, SlotBtn, SlotBox);

	UTexture2D* ItemTex = LoadPBTexture(ItemTextureName);
	const bool bHasItemTex = IsValid(ItemTex);
	const FName IconName(*FString::Printf(TEXT("%s_Icon"), *SlotName.ToString()));
	if (UImage* IconImg = MakeStyledImage(WidgetTree, BuiltChildWidgets, IconName,
		FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), FLinearColor::Transparent, 8.0f, 0.0f, bAllowOverhang))
	{
		if (bHasItemTex)
		{
			FSlateBrush ItemBrush;
			ItemBrush.SetResourceObject(ItemTex);
			ItemBrush.SetImageSize(FVector2D(62.0f, 62.0f));
			ItemBrush.DrawAs = ESlateBrushDrawType::Image;
			ItemBrush.TintColor = FSlateColor(bEmptySlot ? FLinearColor(0.68f, 0.76f, 0.88f, 0.72f) : FLinearColor::White);
			IconImg->SetBrush(ItemBrush);
		}
		PlaceOnCanvas(SlotWrap, IconImg, EUIForgeAnchorPreset::Center, FVector2D::ZeroVector, FVector2D(62.0f, 62.0f), 4, bAllowOverhang);
		RegisterBinding(IconName, IconImg, IconImg);
	}

	if (!bHasItemTex && !FallbackLabel.IsEmpty())
	{
		const FLinearColor LblColor = bEmptySlot ? HexColor(0x76, 0x86, 0x9C) : FLinearColor::White;
		if (UTextBlock* LblTxt = MakePBText(WidgetTree, FName(*FString::Printf(TEXT("Lbl_%s"), *SlotName.ToString())), FallbackLabel, bEmptySlot ? 10 : 11, true, LblColor, ETextJustify::Center, 1))
		{
			BuiltChildWidgets.Add(LblTxt);
			PlaceOnCanvas(SlotWrap, LblTxt, EUIForgeAnchorPreset::Center, FVector2D::ZeroVector, FVector2D(Size.X - 8.0f, 22.0f), 3);
		}
	}

	// Mythic/Active bottom notch triangle-pill indicator
	if (bMythicNotch || bActiveGlow)
	{
		const FLinearColor NotchColor = bActiveGlow ? HexColor(0x45, 0xF2, 0xFF) : HexColor(0xFF, 0xC4, 0x38);
		if (UBorder* Notch = MakeStyledBorder(WidgetTree, BuiltChildWidgets, FName(*FString::Printf(TEXT("Notch_%s"), *SlotName.ToString())),
			NotchColor, HexColor(0x0B, 0x10, 0x1C), 5.0f, 1.4f, true))
		{
			PlaceOnCanvas(SlotWrap, Notch, EUIForgeAnchorPreset::BottomCenter, FVector2D(0.0f, 6.0f), FVector2D(26.0f, 14.0f), 5, true);
		}
	}

	// Crisp top-right corner +N infuse badge
	if (!BadgeText.IsEmpty())
	{
		const FLinearColor BadgeFill = bActiveGlow ? HexColor(0x10, 0x7A, 0x98, 0xF8) : HexColor(0x9E, 0x6A, 0x12, 0xF8);
		const FLinearColor BadgeStroke = bActiveGlow ? HexColor(0x70, 0xFA, 0xFF) : HexColor(0xFF, 0xDE, 0x68);
		if (UBorder* Badge = MakeStyledBorder(WidgetTree, BuiltChildWidgets, FName(*FString::Printf(TEXT("Badge_%s"), *SlotName.ToString())),
			BadgeFill, BadgeStroke, 7.0f, 1.4f, true))
		{
			Badge->SetHorizontalAlignment(HAlign_Center);
			Badge->SetVerticalAlignment(VAlign_Center);
			PlaceOnCanvas(SlotWrap, Badge, EUIForgeAnchorPreset::TopRight, FVector2D(4.0f, -4.0f), FVector2D(30.0f, 20.0f), 6, true);
			if (UTextBlock* BTxt = MakePBText(WidgetTree, FName(*FString::Printf(TEXT("BadgeTxt_%s"), *SlotName.ToString())), BadgeText, 10, true, FLinearColor::White, ETextJustify::Center, 1))
			{
				BuiltChildWidgets.Add(BTxt);
				Badge->AddChild(BTxt);
			}
		}
	}
}

void UUIForgePBChallengeWidget::AddBackpackCell(
	UCanvasPanel* ParentCanvas,
	int32 CellIndex,
	const FVector2D& Pos,
	const FVector2D& Size,
	const FLinearColor& FrameFill,
	const FLinearColor& FrameStroke,
	const FString& FallbackLabel,
	const FString& BadgeText,
	bool bEmptyCell,
	const TCHAR* ItemTextureName)
{
	using namespace UIForgePBChallengePrivate;

	const FName CellName(*FString::Printf(TEXT("PB_Bag_%d"), CellIndex));

	UCanvasPanel* CellWrap = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), FName(*FString::Printf(TEXT("Wrap_%s"), *CellName.ToString())));
	BuiltChildWidgets.Add(CellWrap);
	PlaceOnCanvas(ParentCanvas, CellWrap, EUIForgeAnchorPreset::TopLeft, Pos, Size, 4);

	USizeBox* CellBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*FString::Printf(TEXT("Size_%s"), *CellName.ToString())));
	BuiltChildWidgets.Add(CellBox);
	CellBox->SetWidthOverride(Size.X);
	CellBox->SetHeightOverride(Size.Y);
	PlaceOnCanvas(CellWrap, CellBox, EUIForgeAnchorPreset::StretchFill, FVector2D::ZeroVector, FVector2D::ZeroVector, 1);

	UButton* CellBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), CellName);
	BuiltChildWidgets.Add(CellBtn);
	CellBtn->SetStyle(MakeBevelButtonStyle(FrameFill, FrameStroke, 12.0f, 2.4f));
	CellBtn->SetBackgroundColor(FLinearColor::White);
	CellBox->AddChild(CellBtn);
	RegisterBinding(CellName, CellBox, CellBtn, CellBox);

	UTexture2D* ItemTex = LoadPBTexture(ItemTextureName);
	const bool bHasItemTex = IsValid(ItemTex);
	const FName IconName(*FString::Printf(TEXT("PB_Bag_%d_Icon"), CellIndex));
	if (UImage* IconImg = MakeStyledImage(WidgetTree, BuiltChildWidgets, IconName,
		FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), FLinearColor::Transparent, 8.0f, 0.0f))
	{
		if (bHasItemTex)
		{
			FSlateBrush ItemBrush;
			ItemBrush.SetResourceObject(ItemTex);
			ItemBrush.SetImageSize(FVector2D(66.0f, 66.0f));
			ItemBrush.DrawAs = ESlateBrushDrawType::Image;
			ItemBrush.TintColor = FSlateColor(bEmptyCell ? FLinearColor(0.62f, 0.72f, 0.86f, 0.58f) : FLinearColor::White);
			IconImg->SetBrush(ItemBrush);
		}
		PlaceOnCanvas(CellWrap, IconImg, EUIForgeAnchorPreset::Center, FVector2D::ZeroVector, FVector2D(66.0f, 66.0f), 4);
		RegisterBinding(IconName, IconImg, IconImg);
	}

	if (!bHasItemTex && !FallbackLabel.IsEmpty())
	{
		if (UTextBlock* LblTxt = MakePBText(WidgetTree, FName(*FString::Printf(TEXT("Lbl_%s"), *CellName.ToString())), FallbackLabel, bEmptyCell ? 10 : 12, true,
			bEmptyCell ? HexColor(0x64, 0x76, 0x8E) : FLinearColor::White, ETextJustify::Center, 1))
		{
			BuiltChildWidgets.Add(LblTxt);
			PlaceOnCanvas(CellWrap, LblTxt, EUIForgeAnchorPreset::Center, FVector2D::ZeroVector, FVector2D(Size.X - 10.0f, 22.0f), 3);
		}
	}

	if (!BadgeText.IsEmpty())
	{
		if (UBorder* Badge = MakeStyledBorder(WidgetTree, BuiltChildWidgets, FName(*FString::Printf(TEXT("Badge_%s"), *CellName.ToString())),
			HexColor(0x10, 0x20, 0x38, 0xF2), FrameStroke, 6.0f, 1.2f))
		{
			Badge->SetHorizontalAlignment(HAlign_Center);
			Badge->SetVerticalAlignment(VAlign_Center);
			PlaceOnCanvas(CellWrap, Badge, EUIForgeAnchorPreset::TopRight, FVector2D(-4.0f, 4.0f), FVector2D(28.0f, 18.0f), 5);
			if (UTextBlock* BTxt = MakePBText(WidgetTree, FName(*FString::Printf(TEXT("BadgeTxt_%s"), *CellName.ToString())), BadgeText, 10, true, FLinearColor::White, ETextJustify::Center, 1))
			{
				BuiltChildWidgets.Add(BTxt);
				Badge->AddChild(BTxt);
			}
		}
	}
}
