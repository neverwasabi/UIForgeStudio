// Open-source under the MIT License. See LICENSE.

#include "UIForgeTemplateWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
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

namespace UIForgeTemplatePrivate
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

	FSlateFontInfo MakeTemplateFont(int32 Size, bool bBold)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
		Font.OutlineSettings.OutlineSize = 1;
		Font.OutlineSettings.OutlineColor = FLinearColor(0.015f, 0.02f, 0.045f, 0.92f);
		return Font;
	}

	FSlateBrush MakeRoundedBrush(const FLinearColor& FillTint, const FLinearColor& BorderStroke, float Radius, float BorderWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(FillTint);
		Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Brush.OutlineSettings.Width = BorderWidth;
		Brush.OutlineSettings.Color = FSlateColor(BorderStroke);
		return Brush;
	}

	UTextBlock* MakeTemplateText(
		UWidgetTree* Tree,
		FName Name,
		const FString& Content,
		int32 FontSize,
		bool bBold,
		const FLinearColor& Color,
		ETextJustify::Type Justification)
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
		Text->SetFont(MakeTemplateFont(FontSize, bBold));
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetShadowOffset(FVector2D(1.5f, 1.5f));
		Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.88f));
		Text->SetJustification(Justification);
		Text->SetAutoWrapText(false);
		Text->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Text;
	}

	FLinearColor MakeStudioBackdropColor()
	{
		// #0A0E1A in linear approximation via FColor -> FLinearColor.
		return FLinearColor(FColor(0x0A, 0x0E, 0x1A, 0xFF));
	}
}

void UUIForgeTemplateWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (!bHasBuiltLayout || BuiltPreset != TemplatePreset)
	{
		BuildTemplateUI();
	}
}

void UUIForgeTemplateWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (!bHasBuiltLayout || BuiltPreset != TemplatePreset || !IsValid(RootCanvas))
	{
		BuildTemplateUI();
	}

	UUIForgeThemeDataAsset* ThemeToApply = IsValid(ActiveThemeCache) ? ActiveThemeCache.Get() : DefaultTheme.Get();
	if (IsValid(ThemeToApply))
	{
		ApplyTemplateTheme(ThemeToApply);
	}
}

void UUIForgeTemplateWidget::NativeDestruct()
{
	CleanupController();
	Super::NativeDestruct();
}

void UUIForgeTemplateWidget::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return;
	}

#if WITH_EDITOR
	if (IsDesignTime())
	{
		const bool bNeedsRebuild = !bHasBuiltLayout || BuiltPreset != TemplatePreset || !IsValid(RootCanvas);
		if (bNeedsRebuild)
		{
			BuildTemplateUI();
			InvalidateLayoutAndVolatility();
		}

		if (IsValid(DefaultTheme) && (!IsValid(Controller) || Controller->GetActiveTheme() != DefaultTheme || bNeedsRebuild))
		{
			ApplyTemplateTheme(DefaultTheme);
		}
	}
#endif
}

TSharedRef<SWidget> UUIForgeTemplateWidget::RebuildWidget()
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return SNullWidget::NullWidget;
	}

	if (IsValid(WidgetTree) && (!bHasBuiltLayout || !WidgetTree->RootWidget || BuiltPreset != TemplatePreset))
	{
		BuildTemplateUI();
	}

	return Super::RebuildWidget();
}

void UUIForgeTemplateWidget::ApplyTemplateTheme(UUIForgeThemeDataAsset* InTheme)
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return;
	}

	UUIForgeThemeDataAsset* DesiredTheme = InTheme;
	ActiveThemeCache = DesiredTheme;

	if (!bHasBuiltLayout || !IsValid(RootCanvas) || BuiltPreset != TemplatePreset)
	{
		BuildTemplateUI();
	}

	CleanupController();

	if (!IsValid(DesiredTheme))
	{
		ApplyDefaultBarProgress();
		return;
	}

	Controller = UUIForgeBlueprintLibrary::ApplyUIForgeTheme(this, DesiredTheme, false);
	if (IsValid(Controller))
	{
		RegisterBindingsAndApplyBars();
	}
}

void UUIForgeTemplateWidget::SetTemplatePreset(EUIForgeLayoutTemplate NewPreset)
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return;
	}

	const bool bPresetChanged = (TemplatePreset != NewPreset) || (BuiltPreset != NewPreset) || !bHasBuiltLayout;
	TemplatePreset = NewPreset;

	if (!bPresetChanged)
	{
		return;
	}

	UUIForgeThemeDataAsset* ThemeToReapply = IsValid(Controller) && IsValid(Controller->GetActiveTheme())
		? Controller->GetActiveTheme()
		: (IsValid(ActiveThemeCache) ? ActiveThemeCache.Get() : DefaultTheme.Get());

	CleanupController();
	BuildTemplateUI();

	if (IsValid(ThemeToReapply))
	{
		ApplyTemplateTheme(ThemeToReapply);
	}
}

void UUIForgeTemplateWidget::CleanupController()
{
	if (IsValid(Controller))
	{
		Controller->Unbind();
	}
	Controller = nullptr;
}

void UUIForgeTemplateWidget::ClearTemplateCanvasChildren()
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

		Widget->ReleaseSlateResources(true);
		if (IsValid(WidgetTree))
		{
			WidgetTree->RemoveWidget(Widget);
		}
		if (bCanRenameForGC)
		{
			Widget->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
			Widget->MarkAsGarbage();
		}
	}

	BuiltChildWidgets.Reset();
	ElementBindings.Reset();
	DefaultBarFillPercents.Reset();
}

void UUIForgeTemplateWidget::BuildTemplateUI()
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized() || !IsValid(WidgetTree))
	{
		return;
	}

	// Always unbind controller before tearing down existing canvas children so no dangling refs remain.
	CleanupController();

	if (!IsValid(RootCanvas))
	{
		RootCanvas = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	}

	if (!IsValid(RootCanvas))
	{
		RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TemplateRootCanvas"));
		if (!IsValid(RootCanvas))
		{
			return;
		}
		WidgetTree->RootWidget = RootCanvas;
	}

	ClearTemplateCanvasChildren();

	// Subtle dark studio backdrop (#0A0E1A) filling the 1600x900 virtual canvas at ZOrder -10.
	if (UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TemplateBackdrop")))
	{
		BuiltChildWidgets.Add(Backdrop);
		Backdrop->SetBrush(UIForgeTemplatePrivate::MakeRoundedBrush(
			UIForgeTemplatePrivate::MakeStudioBackdropColor(),
			FLinearColor(0.08f, 0.12f, 0.22f, 0.35f),
			0.0f,
			0.0f));
		Backdrop->SetBrushColor(FLinearColor::White);
		Backdrop->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

		if (UCanvasPanelSlot* BgSlot = RootCanvas->AddChildToCanvas(Backdrop))
		{
			BgSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			BgSlot->SetOffsets(FMargin(0.0f));
			BgSlot->SetZOrder(-10);
		}
	}

	switch (TemplatePreset)
	{
	case EUIForgeLayoutTemplate::ActionRPGHUD:
		BuildActionRPGHUD();
		break;
	case EUIForgeLayoutTemplate::MainMenu:
		BuildMainMenu();
		break;
	case EUIForgeLayoutTemplate::InventoryLoadout:
		BuildInventoryLoadout();
		break;
	case EUIForgeLayoutTemplate::VictoryLootModal:
		BuildVictoryLootModal();
		break;
	default:
		BuildActionRPGHUD();
		break;
	}

	BuiltPreset = TemplatePreset;
	bHasBuiltLayout = true;

	ApplyDefaultBarProgress();
}

void UUIForgeTemplateWidget::RegisterBindingsAndApplyBars()
{
	if (!IsValid(Controller))
	{
		return;
	}

	for (const FTemplateElementBinding& Binding : ElementBindings)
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

void UUIForgeTemplateWidget::ApplyDefaultBarProgress()
{
	for (const TPair<FName, float>& Pair : DefaultBarFillPercents)
	{
		if (IsValid(Controller))
		{
			Controller->SetBarProgress(Pair.Key, Pair.Value, 0.0f);
		}
		else
		{
			for (const FTemplateElementBinding& Binding : ElementBindings)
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

void UUIForgeTemplateWidget::AddTemplateBoxElement(const FTemplateBoxConfig& Config)
{
	if (!IsValid(WidgetTree) || !IsValid(RootCanvas) || Config.Name.IsNone())
	{
		return;
	}

	const FString BaseName = Config.Name.ToString();
	USizeBox* SizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*FString::Printf(TEXT("Size_%s"), *BaseName)));
	if (!IsValid(SizeBox))
	{
		return;
	}
	BuiltChildWidgets.Add(SizeBox);

	SizeBox->SetWidthOverride(Config.Size.X);
	SizeBox->SetHeightOverride(Config.Size.Y);

	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(SizeBox))
	{
		FAnchors Anchors;
		FVector2D Alignment;
		UIForgeTemplatePrivate::ResolveAnchorPreset(Config.Anchor, Anchors, Alignment);
		CanvasSlot->SetAnchors(Anchors);
		CanvasSlot->SetAlignment(Alignment);
		CanvasSlot->SetPosition(Config.Position);
		CanvasSlot->SetSize(Config.Size);
		CanvasSlot->SetAutoSize(false);
		CanvasSlot->SetZOrder(Config.ZOrder);
	}

	UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), FName(*FString::Printf(TEXT("Overlay_%s"), *BaseName)));
	if (!IsValid(Overlay))
	{
		return;
	}
	BuiltChildWidgets.Add(Overlay);

	if (USizeBoxSlot* SizeSlot = Cast<USizeBoxSlot>(SizeBox->AddChild(Overlay)))
	{
		SizeSlot->SetHorizontalAlignment(HAlign_Fill);
		SizeSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UWidget* VisualWidget = nullptr;

	switch (Config.Kind)
	{
	case ETemplateElementKind::Button:
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Config.Name);
		if (IsValid(Button))
		{
			FButtonStyle Style = Button->GetStyle();
			FSlateBrush NormalBrush = UIForgeTemplatePrivate::MakeRoundedBrush(Config.FallbackFill, Config.FallbackStroke, Config.CornerRadius, Config.BorderWidth);
			const FLinearColor HoveredFill(
				FMath::Min(Config.FallbackFill.R * 1.25f + 0.04f, 1.0f),
				FMath::Min(Config.FallbackFill.G * 1.25f + 0.04f, 1.0f),
				FMath::Min(Config.FallbackFill.B * 1.25f + 0.04f, 1.0f),
				Config.FallbackFill.A);
			const FLinearColor HoveredStroke(
				FMath::Min(Config.FallbackStroke.R * 1.20f + 0.04f, 1.0f),
				FMath::Min(Config.FallbackStroke.G * 1.20f + 0.04f, 1.0f),
				FMath::Min(Config.FallbackStroke.B * 1.20f + 0.04f, 1.0f),
				Config.FallbackStroke.A);
			const FLinearColor PressedFill(
				Config.FallbackFill.R * 0.76f,
				Config.FallbackFill.G * 0.76f,
				Config.FallbackFill.B * 0.76f,
				Config.FallbackFill.A);
			FSlateBrush HoveredBrush = UIForgeTemplatePrivate::MakeRoundedBrush(HoveredFill, HoveredStroke, Config.CornerRadius, Config.BorderWidth + 0.4f);
			FSlateBrush PressedBrush = UIForgeTemplatePrivate::MakeRoundedBrush(PressedFill, Config.FallbackStroke, Config.CornerRadius, Config.BorderWidth);
			Style.SetNormal(NormalBrush);
			Style.SetHovered(HoveredBrush);
			Style.SetPressed(PressedBrush);
			Style.SetNormalPadding(FMargin(0.0f));
			Style.SetPressedPadding(FMargin(0.0f));
			Button->SetStyle(Style);
			Button->SetBackgroundColor(FLinearColor::White);
			VisualWidget = Button;
		}
		break;
	}
	case ETemplateElementKind::ProgressBar:
	{
		UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), Config.Name);
		if (IsValid(Bar))
		{
			FProgressBarStyle BarStyle = Bar->GetWidgetStyle();
			BarStyle.SetBackgroundImage(UIForgeTemplatePrivate::MakeRoundedBrush(
				FLinearColor(0.03f, 0.045f, 0.09f, 0.92f),
				FLinearColor(0.22f, 0.36f, 0.58f, 0.75f),
				Config.CornerRadius,
				1.2f));
			BarStyle.SetFillImage(UIForgeTemplatePrivate::MakeRoundedBrush(
				Config.FallbackFill,
				Config.FallbackStroke,
				Config.CornerRadius,
				0.0f));
			Bar->SetWidgetStyle(BarStyle);
			Bar->SetFillColorAndOpacity(FLinearColor::White);
			Bar->SetPercent(Config.FillPercent >= 0.0f ? FMath::Clamp(Config.FillPercent, 0.0f, 1.0f) : 0.75f);
			VisualWidget = Bar;
		}
		break;
	}
	case ETemplateElementKind::Image:
	{
		UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Config.Name);
		if (IsValid(Image))
		{
			Image->SetBrush(UIForgeTemplatePrivate::MakeRoundedBrush(Config.FallbackFill, Config.FallbackStroke, Config.CornerRadius, Config.BorderWidth));
			Image->SetColorAndOpacity(FLinearColor::White);
			VisualWidget = Image;
		}
		break;
	}
	case ETemplateElementKind::Border:
	default:
	{
		UBorder* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), Config.Name);
		if (IsValid(Border))
		{
			Border->SetBrush(UIForgeTemplatePrivate::MakeRoundedBrush(Config.FallbackFill, Config.FallbackStroke, Config.CornerRadius, Config.BorderWidth));
			Border->SetBrushColor(FLinearColor::White);
			Border->SetPadding(FMargin(0.0f));
			VisualWidget = Border;
		}
		break;
	}
	}

	if (!IsValid(VisualWidget))
	{
		return;
	}
	BuiltChildWidgets.Add(VisualWidget);

	if (UOverlaySlot* VisualSlot = Overlay->AddChildToOverlay(VisualWidget))
	{
		VisualSlot->SetHorizontalAlignment(HAlign_Fill);
		VisualSlot->SetVerticalAlignment(VAlign_Fill);
	}

	if (!Config.LabelText.IsEmpty())
	{
		const ETextJustify::Type Justify = Config.bLeftAlignLabel ? ETextJustify::Left : ETextJustify::Center;
		if (UTextBlock* Label = UIForgeTemplatePrivate::MakeTemplateText(
			WidgetTree,
			FName(*FString::Printf(TEXT("Label_%s"), *BaseName)),
			Config.LabelText,
			Config.FontSize,
			Config.bBold,
			Config.TextColor,
			Justify))
		{
			BuiltChildWidgets.Add(Label);
			if (UOverlaySlot* LabelSlot = Overlay->AddChildToOverlay(Label))
			{
				LabelSlot->SetHorizontalAlignment(Config.bLeftAlignLabel ? HAlign_Left : HAlign_Center);
				LabelSlot->SetVerticalAlignment(Config.bTopAlignLabel ? VAlign_Top : VAlign_Center);
				LabelSlot->SetPadding(Config.LabelPadding);
			}
		}
	}

	if (!Config.BottomLabelText.IsEmpty())
	{
		if (UTextBlock* BottomLabel = UIForgeTemplatePrivate::MakeTemplateText(
			WidgetTree,
			FName(*FString::Printf(TEXT("BottomLabel_%s"), *BaseName)),
			Config.BottomLabelText,
			Config.BottomFontSize,
			true,
			Config.BottomTextColor,
			ETextJustify::Center))
		{
			BuiltChildWidgets.Add(BottomLabel);
			if (UOverlaySlot* BottomSlot = Overlay->AddChildToOverlay(BottomLabel))
			{
				BottomSlot->SetHorizontalAlignment(HAlign_Center);
				BottomSlot->SetVerticalAlignment(VAlign_Bottom);
				BottomSlot->SetPadding(Config.BottomLabelPadding);
			}
		}
	}

	if (Config.FillPercent >= 0.0f)
	{
		DefaultBarFillPercents.Add(Config.Name, FMath::Clamp(Config.FillPercent, 0.0f, 1.0f));
	}

	FTemplateElementBinding Binding;
	Binding.ElementName = Config.Name;
	Binding.TransformWidget = SizeBox;
	Binding.VisualWidget = VisualWidget;
	Binding.SizeBoxWidget = SizeBox;
	ElementBindings.Add(Binding);
}

void UUIForgeTemplateWidget::BuildActionRPGHUD()
{
	// 1. HUD_PortraitFrame
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("HUD_PortraitFrame");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::TopLeft;
		Cfg.Position = FVector2D(36.0f, 32.0f);
		Cfg.Size = FVector2D(96.0f, 96.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("LV 42");
		Cfg.FontSize = 14;
		Cfg.FallbackFill = FLinearColor(0.08f, 0.14f, 0.28f, 0.96f);
		Cfg.FallbackStroke = FLinearColor(0.95f, 0.74f, 0.26f, 0.95f);
		Cfg.TextColor = FLinearColor(1.0f, 0.88f, 0.45f, 1.0f);
		Cfg.CornerRadius = 16.0f;
		Cfg.BorderWidth = 2.4f;
		AddTemplateBoxElement(Cfg);
	}

	// 2. HUD_HealthBar
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("HUD_HealthBar");
		Cfg.Kind = ETemplateElementKind::ProgressBar;
		Cfg.Anchor = EUIForgeAnchorPreset::TopLeft;
		Cfg.Position = FVector2D(144.0f, 38.0f);
		Cfg.Size = FVector2D(330.0f, 30.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("HP  2,480 / 2,800");
		Cfg.FontSize = 12;
		Cfg.FallbackFill = FLinearColor(0.86f, 0.16f, 0.24f, 0.98f);
		Cfg.FallbackStroke = FLinearColor(1.0f, 0.42f, 0.48f, 0.9f);
		Cfg.FillPercent = 0.88f;
		Cfg.CornerRadius = 7.0f;
		AddTemplateBoxElement(Cfg);
	}

	// 3. HUD_ManaBar
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("HUD_ManaBar");
		Cfg.Kind = ETemplateElementKind::ProgressBar;
		Cfg.Anchor = EUIForgeAnchorPreset::TopLeft;
		Cfg.Position = FVector2D(144.0f, 74.0f);
		Cfg.Size = FVector2D(280.0f, 24.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("MP  640 / 800");
		Cfg.FontSize = 10;
		Cfg.FallbackFill = FLinearColor(0.14f, 0.48f, 0.96f, 0.98f);
		Cfg.FallbackStroke = FLinearColor(0.45f, 0.78f, 1.0f, 0.9f);
		Cfg.FillPercent = 0.80f;
		Cfg.CornerRadius = 6.0f;
		AddTemplateBoxElement(Cfg);
	}

	// 4. HUD_StaminaBar
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("HUD_StaminaBar");
		Cfg.Kind = ETemplateElementKind::ProgressBar;
		Cfg.Anchor = EUIForgeAnchorPreset::TopLeft;
		Cfg.Position = FVector2D(144.0f, 104.0f);
		Cfg.Size = FVector2D(220.0f, 22.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("SHIELD");
		Cfg.FontSize = 9;
		Cfg.FallbackFill = FLinearColor(0.18f, 0.82f, 0.66f, 0.96f);
		Cfg.FallbackStroke = FLinearColor(0.48f, 1.0f, 0.86f, 0.9f);
		Cfg.FillPercent = 0.68f;
		Cfg.CornerRadius = 5.0f;
		Cfg.LabelPadding = FMargin(4.0f, 0.0f);
		AddTemplateBoxElement(Cfg);
	}

	// 5. HUD_TopCompassBanner
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("HUD_TopCompassBanner");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::TopCenter;
		Cfg.Position = FVector2D(0.0f, 26.0f);
		Cfg.Size = FVector2D(470.0f, 54.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("CITADEL OF ASHES  \u2022  WAVE 07");
		Cfg.FontSize = 15;
		Cfg.FallbackFill = FLinearColor(0.05f, 0.08f, 0.16f, 0.92f);
		Cfg.FallbackStroke = FLinearColor(0.28f, 0.72f, 1.0f, 0.85f);
		Cfg.TextColor = FLinearColor(0.98f, 0.92f, 0.68f, 1.0f);
		AddTemplateBoxElement(Cfg);
	}

	// 6. HUD_MinimapFrame
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("HUD_MinimapFrame");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::TopRight;
		Cfg.Position = FVector2D(-36.0f, 32.0f);
		Cfg.Size = FVector2D(168.0f, 168.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("");
		Cfg.FallbackFill = FLinearColor(0.04f, 0.08f, 0.15f, 0.94f);
		Cfg.FallbackStroke = FLinearColor(0.18f, 0.84f, 0.92f, 0.90f);
		Cfg.CornerRadius = 18.0f;
		Cfg.BorderWidth = 2.0f;
		AddTemplateBoxElement(Cfg);

		if (UTextBlock* RadarCaption = UIForgeTemplatePrivate::MakeTemplateText(
			WidgetTree,
			TEXT("Caption_HUD_MinimapRadar"),
			TEXT("RADAR"),
			11,
			true,
			FLinearColor(FColor(0x7E, 0xE8, 0xFF, 0xFF)),
			ETextJustify::Center))
		{
			BuiltChildWidgets.Add(RadarCaption);
			if (UCanvasPanelSlot* CaptionSlot = RootCanvas->AddChildToCanvas(RadarCaption))
			{
				CaptionSlot->SetAnchors(FAnchors(1.0f, 0.0f, 1.0f, 0.0f));
				CaptionSlot->SetAlignment(FVector2D(1.0f, 0.0f));
				CaptionSlot->SetPosition(FVector2D(-36.0f, 206.0f));
				CaptionSlot->SetSize(FVector2D(168.0f, 20.0f));
				CaptionSlot->SetAutoSize(false);
				CaptionSlot->SetZOrder(3);
			}
		}
	}

	// 7. HUD_QuestTracker
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("HUD_QuestTracker");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::CenterRight;
		Cfg.Position = FVector2D(-36.0f, -60.0f);
		Cfg.Size = FVector2D(285.0f, 148.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("ACTIVE QUEST\n\u2022 Slay the Iron Warden (2/3)\n\u2022 Claim Mythic Relic");
		Cfg.FontSize = 12;
		Cfg.bTopAlignLabel = true;
		Cfg.bLeftAlignLabel = true;
		Cfg.LabelPadding = FMargin(22.0f, 20.0f);
		Cfg.FallbackFill = FLinearColor(0.05f, 0.08f, 0.16f, 0.90f);
		Cfg.FallbackStroke = FLinearColor(0.92f, 0.72f, 0.28f, 0.80f);
		AddTemplateBoxElement(Cfg);
	}

	// 8. HUD_ChatPanel
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("HUD_ChatPanel");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::BottomLeft;
		Cfg.Position = FVector2D(36.0f, -36.0f);
		Cfg.Size = FVector2D(335.0f, 130.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("[COMBAT] Crit Strike 1,420!\n[LOOT] Solar Edge dropped!\n[PARTY] Ready for Boss");
		Cfg.FontSize = 12;
		Cfg.bBold = false;
		Cfg.bLeftAlignLabel = true;
		Cfg.LabelPadding = FMargin(24.0f, 18.0f);
		Cfg.FallbackFill = FLinearColor(0.04f, 0.06f, 0.12f, 0.88f);
		Cfg.FallbackStroke = FLinearColor(0.24f, 0.44f, 0.72f, 0.72f);
		AddTemplateBoxElement(Cfg);
	}

	// 9. HUD_XPBar
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("HUD_XPBar");
		Cfg.Kind = ETemplateElementKind::ProgressBar;
		Cfg.Anchor = EUIForgeAnchorPreset::BottomCenter;
		Cfg.Position = FVector2D(0.0f, -18.0f);
		Cfg.Size = FVector2D(660.0f, 26.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("LVL 42  \u2022  78% XP");
		Cfg.FontSize = 10;
		Cfg.FallbackFill = FLinearColor(0.92f, 0.70f, 0.18f, 0.96f);
		Cfg.FallbackStroke = FLinearColor(1.0f, 0.88f, 0.46f, 0.9f);
		Cfg.FillPercent = 0.78f;
		Cfg.CornerRadius = 6.0f;
		Cfg.LabelPadding = FMargin(4.0f, 0.0f);
		AddTemplateBoxElement(Cfg);
	}

	// 10-13. HUD_SkillSlot_1..4
	const TCHAR* SkillNames[4] = { TEXT("HUD_SkillSlot_1"), TEXT("HUD_SkillSlot_2"), TEXT("HUD_SkillSlot_3"), TEXT("HUD_SkillSlot_4") };
	const TCHAR* SkillKeys[4]  = { TEXT("Q"), TEXT("E"), TEXT("R"), TEXT("F") };
	const float SkillPosX[4]   = { -132.0f, -44.0f, 44.0f, 132.0f };
	const FLinearColor SkillColors[4] =
	{
		FLinearColor(0.14f, 0.56f, 0.90f, 0.96f),
		FLinearColor(0.18f, 0.76f, 0.62f, 0.96f),
		FLinearColor(0.68f, 0.30f, 0.90f, 0.96f),
		FLinearColor(0.92f, 0.44f, 0.18f, 0.96f)
	};

	for (int32 Idx = 0; Idx < 4; ++Idx)
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = SkillNames[Idx];
		Cfg.Kind = ETemplateElementKind::Button;
		Cfg.Anchor = EUIForgeAnchorPreset::BottomCenter;
		Cfg.Position = FVector2D(SkillPosX[Idx], -58.0f);
		Cfg.Size = FVector2D(76.0f, 76.0f);
		Cfg.ZOrder = 3;
		Cfg.LabelText = SkillKeys[Idx];
		Cfg.FontSize = 22;
		Cfg.FallbackFill = SkillColors[Idx] * 0.28f;
		Cfg.FallbackFill.A = 0.95f;
		Cfg.FallbackStroke = SkillColors[Idx];
		Cfg.CornerRadius = 12.0f;
		Cfg.BorderWidth = 2.0f;
		AddTemplateBoxElement(Cfg);
	}

	// 14. HUD_UltimateOrb
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("HUD_UltimateOrb");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::BottomRight;
		Cfg.Position = FVector2D(-44.0f, -36.0f);
		Cfg.Size = FVector2D(116.0f, 116.0f);
		Cfg.ZOrder = 3;
		Cfg.LabelText = TEXT("ULT\n92%");
		Cfg.FontSize = 18;
		Cfg.FallbackFill = FLinearColor(0.46f, 0.14f, 0.78f, 0.95f);
		Cfg.FallbackStroke = FLinearColor(1.0f, 0.76f, 0.28f, 0.98f);
		Cfg.TextColor = FLinearColor(1.0f, 0.95f, 0.72f, 1.0f);
		Cfg.FillPercent = 0.92f;
		Cfg.CornerRadius = 58.0f;
		Cfg.BorderWidth = 2.8f;
		AddTemplateBoxElement(Cfg);
	}
}

void UUIForgeTemplateWidget::BuildMainMenu()
{
	// 1. Menu_TitleBanner
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Menu_TitleBanner");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::TopCenter;
		Cfg.Position = FVector2D(0.0f, 42.0f);
		Cfg.Size = FVector2D(700.0f, 88.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("UI FORGE LEGENDS");
		Cfg.FontSize = 22;
		Cfg.FallbackFill = FLinearColor(0.05f, 0.09f, 0.19f, 0.94f);
		Cfg.FallbackStroke = FLinearColor(0.24f, 0.78f, 1.0f, 0.92f);
		Cfg.TextColor = FLinearColor(0.98f, 0.94f, 0.76f, 1.0f);
		Cfg.CornerRadius = 14.0f;
		Cfg.BorderWidth = 2.2f;
		AddTemplateBoxElement(Cfg);

		if (UTextBlock* SeasonSubtitle = UIForgeTemplatePrivate::MakeTemplateText(
			WidgetTree,
			TEXT("Caption_Menu_SeasonSubtitle"),
			TEXT("SEASON IV  \u2022  NEON DAWN"),
			13,
			true,
			FLinearColor(FColor(0x9B, 0xE7, 0xFF, 0xFF)),
			ETextJustify::Center))
		{
			BuiltChildWidgets.Add(SeasonSubtitle);
			if (UCanvasPanelSlot* SubtitleSlot = RootCanvas->AddChildToCanvas(SeasonSubtitle))
			{
				SubtitleSlot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
				SubtitleSlot->SetAlignment(FVector2D(0.5f, 0.0f));
				SubtitleSlot->SetPosition(FVector2D(0.0f, 136.0f));
				SubtitleSlot->SetSize(FVector2D(480.0f, 26.0f));
				SubtitleSlot->SetAutoSize(false);
				SubtitleSlot->SetZOrder(3);
			}
		}
	}

	// 2. Menu_ProfileBadge
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Menu_ProfileBadge");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::TopRight;
		Cfg.Position = FVector2D(-36.0f, 44.0f);
		Cfg.Size = FVector2D(270.0f, 74.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("COMMANDER\nLVL 50  \u2022  MYTHIC RANK");
		Cfg.FontSize = 12;
		Cfg.LabelPadding = FMargin(18.0f, 14.0f);
		Cfg.FallbackFill = FLinearColor(0.07f, 0.09f, 0.18f, 0.94f);
		Cfg.FallbackStroke = FLinearColor(0.96f, 0.74f, 0.24f, 0.92f);
		Cfg.TextColor = FLinearColor(1.0f, 0.90f, 0.56f, 1.0f);
		AddTemplateBoxElement(Cfg);
	}

	// 3-7. Menu Buttons
	struct FMenuBtnDef
	{
		const TCHAR* Name;
		const TCHAR* Label;
		float PosY;
		FVector2D Size;
		int32 FontSize;
		FLinearColor Fill;
		FLinearColor Stroke;
	};

	const FMenuBtnDef MenuButtons[5] =
	{
		{ TEXT("Menu_Btn_Play"),     TEXT("PLAY CAMPAIGN"), -120.0f, FVector2D(340.0f, 76.0f), 19, FLinearColor(0.10f, 0.44f, 0.84f, 0.96f), FLinearColor(0.32f, 0.86f, 1.0f, 0.98f) },
		{ TEXT("Menu_Btn_Continue"), TEXT("CONTINUE RUN"),   -32.0f, FVector2D(316.0f, 62.0f), 16, FLinearColor(0.08f, 0.18f, 0.34f, 0.94f), FLinearColor(0.28f, 0.64f, 0.95f, 0.90f) },
		{ TEXT("Menu_Btn_Loadout"),  TEXT("HERO LOADOUT"),    42.0f, FVector2D(316.0f, 62.0f), 16, FLinearColor(0.08f, 0.18f, 0.34f, 0.94f), FLinearColor(0.72f, 0.44f, 0.96f, 0.90f) },
		{ TEXT("Menu_Btn_Settings"), TEXT("SETTINGS"),       116.0f, FVector2D(316.0f, 58.0f), 15, FLinearColor(0.07f, 0.12f, 0.24f, 0.92f), FLinearColor(0.36f, 0.56f, 0.82f, 0.85f) },
		{ TEXT("Menu_Btn_Quit"),     TEXT("QUIT GAME"),      188.0f, FVector2D(246.0f, 52.0f), 14, FLinearColor(0.22f, 0.08f, 0.12f, 0.92f), FLinearColor(0.92f, 0.32f, 0.38f, 0.88f) }
	};

	for (const FMenuBtnDef& Def : MenuButtons)
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = Def.Name;
		Cfg.Kind = ETemplateElementKind::Button;
		Cfg.Anchor = EUIForgeAnchorPreset::CenterLeft;
		Cfg.Position = FVector2D(96.0f, Def.PosY);
		Cfg.Size = Def.Size;
		Cfg.ZOrder = 3;
		Cfg.LabelText = Def.Label;
		Cfg.FontSize = Def.FontSize;
		Cfg.FallbackFill = Def.Fill;
		Cfg.FallbackStroke = Def.Stroke;
		Cfg.CornerRadius = 12.0f;
		Cfg.BorderWidth = 2.0f;
		AddTemplateBoxElement(Cfg);
	}

	// 8. Menu_NewsCard
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Menu_NewsCard");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::CenterRight;
		Cfg.Position = FVector2D(-76.0f, 20.0f);
		Cfg.Size = FVector2D(450.0f, 320.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("PATCH 2.0 HIGHLIGHTS\n\n\u2022 17 Procedural MD_UI Shaders\n\u2022 Live Split-Pane UI Studio\n\u2022 4 Ready-to-Use Templates\n\u2022 Zero Blueprint Wiring Needed");
		Cfg.FontSize = 13;
		Cfg.bLeftAlignLabel = true;
		Cfg.LabelPadding = FMargin(46.0f, 38.0f);
		Cfg.FallbackFill = FLinearColor(0.05f, 0.08f, 0.17f, 0.94f);
		Cfg.FallbackStroke = FLinearColor(0.26f, 0.62f, 0.96f, 0.85f);
		Cfg.CornerRadius = 16.0f;
		Cfg.BorderWidth = 2.0f;
		AddTemplateBoxElement(Cfg);
	}

	// 9. Menu_FooterBar
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Menu_FooterBar");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::BottomCenter;
		Cfg.Position = FVector2D(0.0f, -28.0f);
		Cfg.Size = FVector2D(600.0f, 40.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("UI FORGE STUDIO  \u2022  SERVER ONLINE  \u2022  12ms");
		Cfg.FontSize = 12;
		Cfg.FallbackFill = FLinearColor(0.04f, 0.07f, 0.14f, 0.90f);
		Cfg.FallbackStroke = FLinearColor(0.22f, 0.54f, 0.78f, 0.72f);
		Cfg.TextColor = FLinearColor(0.68f, 0.90f, 1.0f, 1.0f);
		AddTemplateBoxElement(Cfg);
	}
}

void UUIForgeTemplateWidget::BuildInventoryLoadout()
{
	// 1. Inv_HeaderBanner
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Inv_HeaderBanner");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::TopCenter;
		Cfg.Position = FVector2D(0.0f, 26.0f);
		Cfg.Size = FVector2D(580.0f, 62.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("EQUIPMENT & INVENTORY");
		Cfg.FontSize = 20;
		Cfg.FallbackFill = FLinearColor(0.06f, 0.09f, 0.19f, 0.95f);
		Cfg.FallbackStroke = FLinearColor(0.95f, 0.74f, 0.28f, 0.90f);
		Cfg.TextColor = FLinearColor(1.0f, 0.92f, 0.62f, 1.0f);
		AddTemplateBoxElement(Cfg);
	}

	// 2. Inv_Btn_Close
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Inv_Btn_Close");
		Cfg.Kind = ETemplateElementKind::Button;
		Cfg.Anchor = EUIForgeAnchorPreset::TopRight;
		Cfg.Position = FVector2D(-36.0f, 30.0f);
		Cfg.Size = FVector2D(56.0f, 56.0f);
		Cfg.ZOrder = 4;
		Cfg.LabelText = TEXT("X");
		Cfg.FontSize = 20;
		Cfg.FallbackFill = FLinearColor(0.36f, 0.10f, 0.16f, 0.95f);
		Cfg.FallbackStroke = FLinearColor(1.0f, 0.36f, 0.44f, 0.95f);
		Cfg.CornerRadius = 12.0f;
		Cfg.BorderWidth = 2.0f;
		AddTemplateBoxElement(Cfg);
	}

	// 3. Inv_CharacterPanel (header top, stats bottom so equip slots never overlap text)
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Inv_CharacterPanel");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::CenterLeft;
		Cfg.Position = FVector2D(44.0f, 24.0f);
		Cfg.Size = FVector2D(330.0f, 560.0f);
		Cfg.ZOrder = 1;
		Cfg.LabelText = TEXT("HERO LOADOUT");
		Cfg.BottomLabelText = TEXT("ATK  420   \u2022   DEF  310\nCRIT 38%   \u2022   SPD  1.4x");
		Cfg.FontSize = 14;
		Cfg.BottomFontSize = 12;
		Cfg.bTopAlignLabel = true;
		Cfg.LabelPadding = FMargin(16.0f, 36.0f);
		Cfg.BottomLabelPadding = FMargin(16.0f, 0.0f, 16.0f, 36.0f);
		Cfg.FallbackFill = FLinearColor(0.05f, 0.08f, 0.16f, 0.93f);
		Cfg.FallbackStroke = FLinearColor(0.26f, 0.56f, 0.92f, 0.85f);
		Cfg.TextColor = FLinearColor(0.98f, 0.90f, 0.62f, 1.0f);
		Cfg.CornerRadius = 14.0f;
		AddTemplateBoxElement(Cfg);
	}

	// 4-7. Equipment Slots
	struct FSlotDef { const TCHAR* Name; const TCHAR* Label; FVector2D Pos; FLinearColor Stroke; };
	const FSlotDef EquipSlots[4] =
	{
		{ TEXT("Inv_EquipSlot_Weapon"), TEXT("WEAPON"), FVector2D(84.0f, -68.0f),  FLinearColor(0.96f, 0.56f, 0.22f, 0.95f) },
		{ TEXT("Inv_EquipSlot_Armor"),  TEXT("ARMOR"),  FVector2D(216.0f, -68.0f), FLinearColor(0.32f, 0.72f, 1.0f, 0.95f) },
		{ TEXT("Inv_EquipSlot_Helm"),   TEXT("HELM"),   FVector2D(84.0f, 62.0f),   FLinearColor(0.96f, 0.78f, 0.28f, 0.95f) },
		{ TEXT("Inv_EquipSlot_Relic"),  TEXT("RELIC"),  FVector2D(216.0f, 62.0f),  FLinearColor(0.76f, 0.40f, 0.98f, 0.95f) }
	};
	for (const FSlotDef& SlotDef : EquipSlots)
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = SlotDef.Name;
		Cfg.Kind = ETemplateElementKind::Button;
		Cfg.Anchor = EUIForgeAnchorPreset::CenterLeft;
		Cfg.Position = SlotDef.Pos;
		Cfg.Size = FVector2D(104.0f, 104.0f);
		Cfg.ZOrder = 3;
		Cfg.LabelText = SlotDef.Label;
		Cfg.FontSize = 13;
		Cfg.FallbackFill = FLinearColor(0.08f, 0.12f, 0.24f, 0.96f);
		Cfg.FallbackStroke = SlotDef.Stroke;
		Cfg.CornerRadius = 12.0f;
		Cfg.BorderWidth = 2.2f;
		AddTemplateBoxElement(Cfg);
	}

	// 8. Inv_GridPanel (top-aligned header so loot cards don't overlap)
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Inv_GridPanel");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::Center;
		Cfg.Position = FVector2D(-12.0f, 24.0f);
		Cfg.Size = FVector2D(520.0f, 580.0f);
		Cfg.ZOrder = 1;
		Cfg.LabelText = TEXT("BACKPACK  (16 / 24)");
		Cfg.FontSize = 14;
		Cfg.bTopAlignLabel = true;
		Cfg.LabelPadding = FMargin(20.0f, 38.0f);
		Cfg.FallbackFill = FLinearColor(0.05f, 0.08f, 0.16f, 0.93f);
		Cfg.FallbackStroke = FLinearColor(0.24f, 0.56f, 0.92f, 0.85f);
		Cfg.TextColor = FLinearColor(0.84f, 0.94f, 1.0f, 1.0f);
		Cfg.CornerRadius = 14.0f;
		AddTemplateBoxElement(Cfg);
	}

	// 9-12. Loot Item Cards
	struct FLootDef { const TCHAR* Name; const TCHAR* Label; FVector2D Pos; FLinearColor Fill; FLinearColor Stroke; FLinearColor Text; };
	const FLootDef LootItems[4] =
	{
		{ TEXT("Inv_LootItem_Common"), TEXT("IRON SHIELD\nCOMMON  \u2022  +45 DEF"),  FVector2D(-118.0f, -36.0f), FLinearColor(0.10f, 0.13f, 0.18f, 0.96f), FLinearColor(0.58f, 0.64f, 0.72f, 0.90f), FLinearColor(0.90f, 0.93f, 0.96f, 1.0f) },
		{ TEXT("Inv_LootItem_Rare"),   TEXT("COBALT BLADE\nRARE  \u2022  +92 ATK"),   FVector2D(94.0f, -36.0f),   FLinearColor(0.06f, 0.16f, 0.34f, 0.96f), FLinearColor(0.22f, 0.68f, 1.0f, 0.95f),  FLinearColor(0.76f, 0.92f, 1.0f, 1.0f) },
		{ TEXT("Inv_LootItem_Epic"),   TEXT("ARCANE SEAL\nEPIC  \u2022  +22% MP"),    FVector2D(-118.0f, 148.0f), FLinearColor(0.18f, 0.08f, 0.30f, 0.96f), FLinearColor(0.78f, 0.36f, 1.0f, 0.95f),  FLinearColor(0.92f, 0.80f, 1.0f, 1.0f) },
		{ TEXT("Inv_LootItem_Mythic"), TEXT("SOLAR EDGE\nMYTHIC  \u2022  +165 DMG"), FVector2D(94.0f, 148.0f),   FLinearColor(0.28f, 0.18f, 0.05f, 0.96f), FLinearColor(1.0f, 0.76f, 0.22f, 0.98f),  FLinearColor(1.0f, 0.92f, 0.64f, 1.0f) }
	};
	for (const FLootDef& Item : LootItems)
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = Item.Name;
		Cfg.Kind = ETemplateElementKind::Button;
		Cfg.Anchor = EUIForgeAnchorPreset::Center;
		Cfg.Position = Item.Pos;
		Cfg.Size = FVector2D(200.0f, 168.0f);
		Cfg.ZOrder = 3;
		Cfg.LabelText = Item.Label;
		Cfg.FontSize = 11;
		Cfg.LabelPadding = FMargin(18.0f, 14.0f);
		Cfg.FallbackFill = Item.Fill;
		Cfg.FallbackStroke = Item.Stroke;
		Cfg.TextColor = Item.Text;
		Cfg.CornerRadius = 14.0f;
		Cfg.BorderWidth = 2.2f;
		AddTemplateBoxElement(Cfg);
	}

	// 13. Inv_TooltipCard
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Inv_TooltipCard");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::CenterRight;
		Cfg.Position = FVector2D(-44.0f, -20.0f);
		Cfg.Size = FVector2D(316.0f, 390.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("SOLAR EDGE (MYTHIC)\n\n+165 Base Damage\n+18% Flame Wave Crit\nSocket: Prismatic Core\n\nPassive: Ignites targets\nfor 3s on Power Strike.");
		Cfg.FontSize = 13;
		Cfg.bTopAlignLabel = true;
		Cfg.bLeftAlignLabel = true;
		Cfg.LabelPadding = FMargin(28.0f, 38.0f);
		Cfg.FallbackFill = FLinearColor(0.08f, 0.07f, 0.14f, 0.95f);
		Cfg.FallbackStroke = FLinearColor(1.0f, 0.76f, 0.24f, 0.92f);
		Cfg.TextColor = FLinearColor(1.0f, 0.94f, 0.76f, 1.0f);
		Cfg.CornerRadius = 14.0f;
		Cfg.BorderWidth = 2.2f;
		AddTemplateBoxElement(Cfg);
	}

	// 14. Inv_Btn_Equip
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Inv_Btn_Equip");
		Cfg.Kind = ETemplateElementKind::Button;
		Cfg.Anchor = EUIForgeAnchorPreset::BottomRight;
		Cfg.Position = FVector2D(-62.0f, -76.0f);
		Cfg.Size = FVector2D(280.0f, 68.0f);
		Cfg.ZOrder = 3;
		Cfg.LabelText = TEXT("EQUIP ITEM");
		Cfg.FontSize = 17;
		Cfg.FallbackFill = FLinearColor(0.84f, 0.56f, 0.12f, 0.96f);
		Cfg.FallbackStroke = FLinearColor(1.0f, 0.88f, 0.42f, 0.98f);
		Cfg.CornerRadius = 12.0f;
		Cfg.BorderWidth = 2.2f;
		AddTemplateBoxElement(Cfg);
	}
}

void UUIForgeTemplateWidget::BuildVictoryLootModal()
{
	// 1. Modal_BackdropCard
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Modal_BackdropCard");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::Center;
		Cfg.Position = FVector2D(0.0f, 24.0f);
		Cfg.Size = FVector2D(880.0f, 620.0f);
		Cfg.ZOrder = 0;
		Cfg.FallbackFill = FLinearColor(0.05f, 0.08f, 0.17f, 0.95f);
		Cfg.FallbackStroke = FLinearColor(0.95f, 0.74f, 0.26f, 0.90f);
		Cfg.CornerRadius = 20.0f;
		Cfg.BorderWidth = 2.4f;
		AddTemplateBoxElement(Cfg);
	}

	// 2. Modal_VictoryBanner
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Modal_VictoryBanner");
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::TopCenter;
		Cfg.Position = FVector2D(0.0f, 54.0f);
		Cfg.Size = FVector2D(580.0f, 94.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("VICTORY!");
		Cfg.FontSize = 32;
		Cfg.FallbackFill = FLinearColor(0.28f, 0.18f, 0.05f, 0.96f);
		Cfg.FallbackStroke = FLinearColor(1.0f, 0.80f, 0.26f, 0.98f);
		Cfg.TextColor = FLinearColor(1.0f, 0.92f, 0.56f, 1.0f);
		Cfg.CornerRadius = 16.0f;
		Cfg.BorderWidth = 2.6f;
		AddTemplateBoxElement(Cfg);
	}

	// 3-5. Stars
	const TCHAR* StarNames[3] = { TEXT("Modal_Star_1"), TEXT("Modal_Star_2"), TEXT("Modal_Star_3") };
	const FVector2D StarPos[3] = { FVector2D(-108.0f, 186.0f), FVector2D(0.0f, 172.0f), FVector2D(108.0f, 186.0f) };
	const FVector2D StarSize[3] = { FVector2D(78.0f, 78.0f), FVector2D(94.0f, 94.0f), FVector2D(78.0f, 78.0f) };
	for (int32 Idx = 0; Idx < 3; ++Idx)
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = StarNames[Idx];
		Cfg.Kind = ETemplateElementKind::Border;
		Cfg.Anchor = EUIForgeAnchorPreset::TopCenter;
		Cfg.Position = StarPos[Idx];
		Cfg.Size = StarSize[Idx];
		Cfg.ZOrder = 3;
		Cfg.FallbackFill = FLinearColor(0.95f, 0.72f, 0.18f, 0.96f);
		Cfg.FallbackStroke = FLinearColor(1.0f, 0.92f, 0.55f, 0.98f);
		Cfg.CornerRadius = StarSize[Idx].X * 0.5f;
		Cfg.BorderWidth = 2.4f;
		AddTemplateBoxElement(Cfg);
	}

	// 6-8. Reward Cards
	struct FRewardDef { const TCHAR* Name; const TCHAR* Label; FVector2D Pos; FVector2D Size; FLinearColor Fill; FLinearColor Stroke; FLinearColor Text; };
	const FRewardDef Rewards[3] =
	{
		{ TEXT("Modal_Reward_1"), TEXT("COBALT BLADE\nRARE WEAPON"),  FVector2D(-250.0f, 38.0f), FVector2D(214.0f, 196.0f), FLinearColor(0.06f, 0.16f, 0.34f, 0.96f), FLinearColor(0.24f, 0.70f, 1.0f, 0.96f),  FLinearColor(0.80f, 0.94f, 1.0f, 1.0f) },
		{ TEXT("Modal_Reward_2"), TEXT("PHOENIX CROWN\nMYTHIC HELM"), FVector2D(0.0f, 30.0f),    FVector2D(238.0f, 218.0f), FLinearColor(0.28f, 0.18f, 0.05f, 0.96f), FLinearColor(1.0f, 0.78f, 0.24f, 0.98f),  FLinearColor(1.0f, 0.92f, 0.62f, 1.0f) },
		{ TEXT("Modal_Reward_3"), TEXT("ARCANE SEAL\nEPIC RELIC"),    FVector2D(250.0f, 38.0f),  FVector2D(214.0f, 196.0f), FLinearColor(0.18f, 0.08f, 0.30f, 0.96f), FLinearColor(0.78f, 0.36f, 1.0f, 0.96f),  FLinearColor(0.92f, 0.80f, 1.0f, 1.0f) }
	};
	for (const FRewardDef& Reward : Rewards)
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = Reward.Name;
		Cfg.Kind = ETemplateElementKind::Button;
		Cfg.Anchor = EUIForgeAnchorPreset::Center;
		Cfg.Position = Reward.Pos;
		Cfg.Size = Reward.Size;
		Cfg.ZOrder = 2;
		Cfg.LabelText = Reward.Label;
		Cfg.FontSize = 12;
		Cfg.LabelPadding = FMargin(22.0f, 16.0f);
		Cfg.FallbackFill = Reward.Fill;
		Cfg.FallbackStroke = Reward.Stroke;
		Cfg.TextColor = Reward.Text;
		Cfg.CornerRadius = 14.0f;
		Cfg.BorderWidth = 2.4f;
		AddTemplateBoxElement(Cfg);
	}

	// 9. Modal_XPBar
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Modal_XPBar");
		Cfg.Kind = ETemplateElementKind::ProgressBar;
		Cfg.Anchor = EUIForgeAnchorPreset::BottomCenter;
		Cfg.Position = FVector2D(0.0f, -214.0f);
		Cfg.Size = FVector2D(560.0f, 30.0f);
		Cfg.ZOrder = 2;
		Cfg.LabelText = TEXT("+4,250 XP  \u2022  LEVEL UP!");
		Cfg.FontSize = 11;
		Cfg.FallbackFill = FLinearColor(0.92f, 0.72f, 0.16f, 0.98f);
		Cfg.FallbackStroke = FLinearColor(1.0f, 0.88f, 0.45f, 0.95f);
		Cfg.FillPercent = 0.86f;
		Cfg.CornerRadius = 8.0f;
		Cfg.LabelPadding = FMargin(4.0f, 0.0f);
		AddTemplateBoxElement(Cfg);
	}

	// 10. Modal_Btn_Claim
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Modal_Btn_Claim");
		Cfg.Kind = ETemplateElementKind::Button;
		Cfg.Anchor = EUIForgeAnchorPreset::BottomCenter;
		Cfg.Position = FVector2D(-136.0f, -138.0f);
		Cfg.Size = FVector2D(280.0f, 64.0f);
		Cfg.ZOrder = 3;
		Cfg.LabelText = TEXT("CLAIM REWARDS");
		Cfg.FontSize = 17;
		Cfg.FallbackFill = FLinearColor(0.84f, 0.56f, 0.12f, 0.96f);
		Cfg.FallbackStroke = FLinearColor(1.0f, 0.88f, 0.42f, 0.98f);
		Cfg.CornerRadius = 12.0f;
		Cfg.BorderWidth = 2.2f;
		AddTemplateBoxElement(Cfg);
	}

	// 11. Modal_Btn_Replay
	{
		FTemplateBoxConfig Cfg;
		Cfg.Name = TEXT("Modal_Btn_Replay");
		Cfg.Kind = ETemplateElementKind::Button;
		Cfg.Anchor = EUIForgeAnchorPreset::BottomCenter;
		Cfg.Position = FVector2D(150.0f, -138.0f);
		Cfg.Size = FVector2D(220.0f, 64.0f);
		Cfg.ZOrder = 3;
		Cfg.LabelText = TEXT("PLAY AGAIN");
		Cfg.FontSize = 16;
		Cfg.FallbackFill = FLinearColor(0.10f, 0.36f, 0.72f, 0.96f);
		Cfg.FallbackStroke = FLinearColor(0.36f, 0.82f, 1.0f, 0.95f);
		Cfg.CornerRadius = 12.0f;
		Cfg.BorderWidth = 2.0f;
		AddTemplateBoxElement(Cfg);
	}
}
