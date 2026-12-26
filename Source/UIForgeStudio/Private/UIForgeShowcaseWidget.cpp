// Open-source under the MIT License. See LICENSE.

#include "UIForgeShowcaseWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "UIForgeBlueprintLibrary.h"
#include "UIForgeController.h"
#include "UIForgeThemeDataAsset.h"

namespace UIForgeShowcasePrivate
{
	FSlateFontInfo MakeOutlinedFont(int32 Size, bool bBold = false, bool bWithInkOutline = true)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
		if (bWithInkOutline)
		{
			Font.OutlineSettings.OutlineSize = 2;
			Font.OutlineSettings.OutlineColor = FLinearColor(0.025f, 0.032f, 0.07f, 0.96f);
		}
		return Font;
	}

	UTextBlock* MakeText(
		UWidgetTree* Tree,
		FName Name,
		const FString& Content,
		int32 Size,
		bool bBold,
		const FLinearColor& Color,
		bool bWithInkOutline = true,
		bool bAutoWrap = false)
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
		Text->SetFont(MakeOutlinedFont(Size, bBold, bWithInkOutline));
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetShadowOffset(FVector2D(1.5f, 1.5f));
		Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f));
		Text->SetAutoWrapText(bAutoWrap);
		Text->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Text;
	}

	FSlateBrush MakeRoundedCardBrush(const FLinearColor& FillTint, const FLinearColor& BorderStroke, float Radius = 12.0f, float BorderWidth = 1.8f)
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

	/** Adds a child to a WrapBox without vertical fill-stretching across sibling items in the row. */
	UWrapBoxSlot* AddWrapChild(UWrapBox* Wrap, UWidget* Child, EVerticalAlignment VAlign = VAlign_Top)
	{
		if (!IsValid(Wrap) || !IsValid(Child))
		{
			return nullptr;
		}
		if (UWrapBoxSlot* WrapSlot = Wrap->AddChildToWrapBox(Child))
		{
			WrapSlot->SetVerticalAlignment(VAlign);
			WrapSlot->SetFillEmptySpace(false);
			return WrapSlot;
		}
		return nullptr;
	}

	static const FName TabButtonNames[5] =
	{
		TEXT("LabTab_Buttons"),
		TEXT("LabTab_Bars"),
		TEXT("LabTab_Cards"),
		TEXT("LabTab_Motion"),
		TEXT("LabTab_Layout")
	};

	static const FName ThemeButtonNames[7] =
	{
		TEXT("Btn_ThemeNeon"),
		TEXT("Btn_ThemeGlass"),
		TEXT("Btn_ThemeInferno"),
		TEXT("Btn_ThemeMythic"),
		TEXT("Btn_ThemeFantasy"),
		TEXT("Btn_ThemeArcade"),
		TEXT("Btn_ThemeSprites")
	};

	static const TCHAR* TabLabels[5] =
	{
		TEXT("2026 BUTTONS"),
		TEXT("LIQUID & ENERGY BARS"),
		TEXT("CARDS & RARITY"),
		TEXT("WAVE & MOTION FX"),
		TEXT("LIVE POSITIONING")
	};

	static const TCHAR* ThemeDisplayNames[7] =
	{
		TEXT("Neon Cyber 2026"),
		TEXT("Liquid Glass"),
		TEXT("Inferno Wave"),
		TEXT("Royal Mythic"),
		TEXT("Fantasy RPG"),
		TEXT("Arcade Fighter"),
		TEXT("Pure Sprites 9-Slice")
	};
}

TSharedRef<SWidget> UUIForgeShowcaseWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildShowcaseLayout();
	}

	return Super::RebuildWidget();
}

void UUIForgeShowcaseWidget::BuildShowcaseLayout()
{
	if (!IsValid(WidgetTree))
	{
		return;
	}

	BarWidgets.Empty();
	BarPercentTexts.Empty();
	RingWidgets.Empty();
	BarBaseColors.Empty();
	BarSimulatedFlashes.Empty();
	ThemeButtons.Empty();
	LabTabButtons.Empty();
	RegisteredLabNames.Empty();

	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ShowcaseBackdrop"));
	if (!IsValid(Backdrop))
	{
		return;
	}
	Backdrop->SetBrushColor(FLinearColor(0.025f, 0.032f, 0.06f, 1.0f));
	Backdrop->SetPadding(FMargin(20.0f));
	WidgetTree->RootWidget = Backdrop;

	UScrollBox* OuterScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("ShowcaseOuterScroll"));
	if (!IsValid(OuterScroll))
	{
		return;
	}
	OuterScroll->SetConsumeMouseWheel(EConsumeMouseWheel::Always);
	Backdrop->AddChild(OuterScroll);

	UVerticalBox* MainLayout = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ShowcaseMainLayout"));
	if (!IsValid(MainLayout))
	{
		return;
	}
	if (UScrollBoxSlot* ScrollSlot = Cast<UScrollBoxSlot>(OuterScroll->AddChild(MainLayout)))
	{
		ScrollSlot->SetPadding(FMargin(4.0f, 4.0f, 10.0f, 16.0f));
	}

	// Top Chrome Header Bar
	UBorder* TopBar = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ShowcaseTopBar"));
	if (IsValid(TopBar))
	{
		TopBar->SetBrush(UIForgeShowcasePrivate::MakeRoundedCardBrush(
			FLinearColor(0.055f, 0.07f, 0.125f, 0.96f),
			FLinearColor(0.18f, 0.34f, 0.62f, 0.75f),
			14.0f,
			1.5f));
		TopBar->SetPadding(FMargin(20.0f, 14.0f));
		if (UVerticalBoxSlot* TopSlot = MainLayout->AddChildToVerticalBox(TopBar))
		{
			TopSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 12.0f));
		}

		UHorizontalBox* TopBarRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Row_TopBar"));
		if (IsValid(TopBarRow))
		{
			TopBar->AddChild(TopBarRow);

			UVerticalBox* TitleCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Col_HeaderTitle"));
			if (IsValid(TitleCol))
			{
				if (UHorizontalBoxSlot* TitleSlot = TopBarRow->AddChildToHorizontalBox(TitleCol))
				{
					FSlateChildSize TitleFill(ESlateSizeRule::Fill);
					TitleFill.Value = 0.44f;
					TitleSlot->SetSize(TitleFill);
					TitleSlot->SetVerticalAlignment(VAlign_Center);
					TitleSlot->SetPadding(FMargin(0.0f, 0.0f, 16.0f, 0.0f));
				}

				if (UTextBlock* MainTitle = UIForgeShowcasePrivate::MakeText(
					WidgetTree,
					TEXT("Title_ShowcaseMain"),
					TEXT("UI FORGE STUDIO 2.0 — UI MATERIAL LAB"),
					22,
					true,
					FLinearColor(0.96f, 0.98f, 1.0f, 1.0f),
					true,
					true))
				{
					TitleCol->AddChildToVerticalBox(MainTitle);
				}

				ActiveThemeStatusText = UIForgeShowcasePrivate::MakeText(
					WidgetTree,
					TEXT("Subtitle_ActiveTheme"),
					TEXT("Active Theme: Neon Cyber 2026  |  Motion: 1.0x  |  Tab: 2026 BUTTONS"),
					12,
					false,
					FLinearColor(0.62f, 0.78f, 0.98f, 1.0f),
					true,
					true);
				if (IsValid(ActiveThemeStatusText))
				{
					if (UVerticalBoxSlot* SubSlot = TitleCol->AddChildToVerticalBox(ActiveThemeStatusText))
					{
						SubSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
					}
				}
			}

			UWrapBox* ThemePillsWrap = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(), TEXT("Wrap_ThemePills"));
			if (IsValid(ThemePillsWrap))
			{
				ThemePillsWrap->SetInnerSlotPadding(FVector2D(6.0f, 6.0f));
				if (UHorizontalBoxSlot* PillsSlot = TopBarRow->AddChildToHorizontalBox(ThemePillsWrap))
				{
					FSlateChildSize PillsFill(ESlateSizeRule::Fill);
					PillsFill.Value = 0.56f;
					PillsSlot->SetSize(PillsFill);
					PillsSlot->SetVerticalAlignment(VAlign_Center);
				}

				BtnThemeNeonRef    = CreateShowcaseButton(TEXT("Btn_ThemeNeon"),    TEXT("NEON"),    FVector2D(82.0f, 32.0f), FLinearColor(0.12f, 0.65f, 0.92f, 1.0f), 10);
				BtnThemeGlassRef   = CreateShowcaseButton(TEXT("Btn_ThemeGlass"),   TEXT("GLASS"),   FVector2D(82.0f, 32.0f), FLinearColor(0.26f, 0.42f, 0.74f, 1.0f), 10);
				BtnThemeInfernoRef = CreateShowcaseButton(TEXT("Btn_ThemeInferno"), TEXT("INFERNO"), FVector2D(82.0f, 32.0f), FLinearColor(0.88f, 0.28f, 0.16f, 1.0f), 10);
				BtnThemeMythicRef  = CreateShowcaseButton(TEXT("Btn_ThemeMythic"),  TEXT("MYTHIC"),  FVector2D(82.0f, 32.0f), FLinearColor(0.86f, 0.62f, 0.16f, 1.0f), 10);
				BtnThemeFantasyRef = CreateShowcaseButton(TEXT("Btn_ThemeFantasy"), TEXT("FANTASY"), FVector2D(82.0f, 32.0f), FLinearColor(0.28f, 0.68f, 0.34f, 1.0f), 10);
				BtnThemeArcadeRef  = CreateShowcaseButton(TEXT("Btn_ThemeArcade"),  TEXT("ARCADE"),  FVector2D(82.0f, 32.0f), FLinearColor(0.92f, 0.44f, 0.14f, 1.0f), 10);
				BtnThemeSpritesRef = CreateShowcaseButton(TEXT("Btn_ThemeSprites"), TEXT("SPRITES"), FVector2D(82.0f, 32.0f), FLinearColor(0.54f, 0.42f, 0.84f, 1.0f), 10);
				BtnGlobalSpeedRef  = CreateShowcaseButton(TEXT("Btn_GlobalSpeed"),  TEXT("SPEED: 1.0x"), FVector2D(108.0f, 32.0f), FLinearColor(0.22f, 0.28f, 0.40f, 1.0f), 10);

				ThemeButtons.Add(BtnThemeNeonRef);
				ThemeButtons.Add(BtnThemeGlassRef);
				ThemeButtons.Add(BtnThemeInfernoRef);
				ThemeButtons.Add(BtnThemeMythicRef);
				ThemeButtons.Add(BtnThemeFantasyRef);
				ThemeButtons.Add(BtnThemeArcadeRef);
				ThemeButtons.Add(BtnThemeSpritesRef);

				SpeedButtonLabel = IsValid(BtnGlobalSpeedRef) ? Cast<UTextBlock>(BtnGlobalSpeedRef->GetChildAt(0)) : nullptr;

				auto AddBtnParentToWrap = [ThemePillsWrap](UButton* Btn)
				{
					if (UWidget* Parent = IsValid(Btn) ? Btn->GetParent() : nullptr)
					{
						UIForgeShowcasePrivate::AddWrapChild(ThemePillsWrap, Parent, VAlign_Center);
					}
				};
				for (UButton* ThemeBtn : ThemeButtons)
				{
					AddBtnParentToWrap(ThemeBtn);
				}
				AddBtnParentToWrap(BtnGlobalSpeedRef);
			}
		}
	}

	// 5-Tab Navigation Strip
	UWrapBox* TabStrip = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(), TEXT("Wrap_TabNavigation"));
	if (IsValid(TabStrip))
	{
		TabStrip->SetInnerSlotPadding(FVector2D(10.0f, 8.0f));
		if (UVerticalBoxSlot* TabStripSlot = MainLayout->AddChildToVerticalBox(TabStrip))
		{
			TabStripSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 14.0f));
		}

		for (int32 Idx = 0; Idx < 5; ++Idx)
		{
			const FLinearColor InitialTint = (Idx == 0)
				? FLinearColor(0.16f, 0.62f, 0.94f, 1.0f)
				: FLinearColor(0.14f, 0.18f, 0.28f, 1.0f);
			UButton* TabBtn = CreateShowcaseButton(
				UIForgeShowcasePrivate::TabButtonNames[Idx],
				UIForgeShowcasePrivate::TabLabels[Idx],
				FVector2D(185.0f, 44.0f),
				InitialTint,
				12);
			LabTabButtons.Add(TabBtn);
			if (UWidget* TabParent = IsValid(TabBtn) ? TabBtn->GetParent() : nullptr)
			{
				UIForgeShowcasePrivate::AddWrapChild(TabStrip, TabParent, VAlign_Center);
			}
		}
	}

	// Main 5-Tab Widget Switcher
	ShowcaseTabSwitcher = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("ShowcaseTabSwitcher"));
	if (IsValid(ShowcaseTabSwitcher))
	{
		if (UVerticalBoxSlot* SwitcherSlot = MainLayout->AddChildToVerticalBox(ShowcaseTabSwitcher))
		{
			SwitcherSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		auto AddTabIfValid = [this](UWidget* TabWidget)
		{
			if (IsValid(TabWidget))
			{
				ShowcaseTabSwitcher->AddChild(TabWidget);
			}
		};
		AddTabIfValid(BuildTab0Buttons());
		AddTabIfValid(BuildTab1Bars());
		AddTabIfValid(BuildTab2CardsAndRarity());
		AddTabIfValid(BuildTab3WaveAndMotionFX());
		AddTabIfValid(BuildTab4PositioningLab());
		ShowcaseTabSwitcher->SetActiveWidgetIndex(0);
	}
}

UWidget* UUIForgeShowcaseWidget::BuildTab0Buttons()
{
	if (!IsValid(WidgetTree))
	{
		return nullptr;
	}

	UVerticalBox* TabRoot = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TabRoot_Buttons"));
	if (!IsValid(TabRoot))
	{
		return nullptr;
	}

	struct FBtnTileSpec
	{
		FName FrameName;
		FName BtnName;
		const TCHAR* ButtonText;
		const TCHAR* Title;
		const TCHAR* Params;
		FLinearColor Tint;
	};

	const FBtnTileSpec Specs[6] =
	{
		{ TEXT("Pedestal_WaveFlame"),      TEXT("Btn_WaveFlameCTA"),    TEXT("ENTER THE TOWER"), TEXT("Wave / Flame CTA"),   TEXT("HeatShimmerAmp, GlowIntensity"), FLinearColor(0.96f, 0.34f, 0.14f, 1.0f) },
		{ TEXT("Pedestal_LiquidGlass"),    TEXT("Btn_LiquidGlass"),     TEXT("PLAY NOW"),        TEXT("Liquid Glass"),       TEXT("Refraction, SpecularRim"),       FLinearColor(0.22f, 0.72f, 0.96f, 1.0f) },
		{ TEXT("Pedestal_HoloIridescent"), TEXT("Btn_HoloIridescent"),  TEXT("MYTHIC CLAIM"),    TEXT("Holo Prism"),         TEXT("Iridescence, FoilSheen"),        FLinearColor(0.76f, 0.32f, 0.94f, 1.0f) },
		{ TEXT("Pedestal_CyberScanline"),  TEXT("Btn_CyberScanline"),   TEXT("DEPLOY SQUAD"),    TEXT("Cyber Scanline"),     TEXT("ScanSpeed, GlitchAccent"),       FLinearColor(0.14f, 0.84f, 0.68f, 1.0f) },
		{ TEXT("Pedestal_TactileBevel"),   TEXT("Btn_TactileBevel"),    TEXT("UPGRADE GEAR"),    TEXT("3D Tactile Bevel"),   TEXT("Hover, Pressed, Elevation"),     FLinearColor(0.92f, 0.70f, 0.18f, 1.0f) },
		{ TEXT("Pedestal_WaveRipple"),     TEXT("Btn_WaveRipple"),      TEXT("PULSE STRIKE"),    TEXT("Wave Ripple"),        TEXT("WaveAmplitude, PulseFreq"),      FLinearColor(0.26f, 0.48f, 0.96f, 1.0f) }
	};

	for (int32 RowIdx = 0; RowIdx < 2; ++RowIdx)
	{
		const FString RowName = FString::Printf(TEXT("Row_ButtonsGrid_%d"), RowIdx);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), FName(*RowName));
		if (!IsValid(Row))
		{
			continue;
		}
		if (UVerticalBoxSlot* RowSlot = TabRoot->AddChildToVerticalBox(Row))
		{
			RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 16.0f));
		}

		for (int32 ColIdx = 0; ColIdx < 3; ++ColIdx)
		{
			const FBtnTileSpec& Spec = Specs[RowIdx * 3 + ColIdx];
			UButton* Btn = CreateShowcaseButton(Spec.BtnName, Spec.ButtonText, FVector2D(310.0f, 84.0f), Spec.Tint, 17);
			RegisteredLabNames.AddUnique(Spec.BtnName);

			UWidget* BtnParent = IsValid(Btn) ? Btn->GetParent() : nullptr;
			UBorder* Pedestal = CreatePedestalFrame(Spec.FrameName, Spec.Title, Spec.Params, BtnParent);
			if (IsValid(Pedestal))
			{
				if (UHorizontalBoxSlot* CellSlot = Row->AddChildToHorizontalBox(Pedestal))
				{
					CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
					CellSlot->SetVerticalAlignment(VAlign_Top);
					CellSlot->SetPadding(FMargin(ColIdx == 0 ? 0.0f : 8.0f, 0.0f, ColIdx == 2 ? 0.0f : 8.0f, 0.0f));
				}
			}
		}
	}

	return TabRoot;
}

UWidget* UUIForgeShowcaseWidget::BuildTab1Bars()
{
	if (!IsValid(WidgetTree))
	{
		return nullptr;
	}

	UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Cols_BarsTab"));
	if (!IsValid(Columns))
	{
		return nullptr;
	}

	// Left Column: 4 Animated Shader Bars
	UBorder* LeftCard = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Frame_BarsLeft"));
	if (IsValid(LeftCard))
	{
		LeftCard->SetBrush(UIForgeShowcasePrivate::MakeRoundedCardBrush(
			FLinearColor(0.045f, 0.058f, 0.105f, 0.94f),
			FLinearColor(0.16f, 0.28f, 0.50f, 0.7f)));
		LeftCard->SetPadding(FMargin(22.0f));
		if (UHorizontalBoxSlot* LeftSlot = Columns->AddChildToHorizontalBox(LeftCard))
		{
			FSlateChildSize LeftFill(ESlateSizeRule::Fill);
			LeftFill.Value = 0.62f;
			LeftSlot->SetSize(LeftFill);
			LeftSlot->SetPadding(FMargin(0.0f, 0.0f, 12.0f, 0.0f));
		}

		UVerticalBox* BarsCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Col_ShaderBars"));
		if (IsValid(BarsCol))
		{
			LeftCard->AddChild(BarsCol);

			if (UTextBlock* BarsHeading = UIForgeShowcasePrivate::MakeText(
				WidgetTree, TEXT("Heading_Bars"), TEXT("LIQUID & ENERGY STATUS BARS"), 15, true, FLinearColor(0.86f, 0.92f, 1.0f, 1.0f), true, true))
			{
				if (UVerticalBoxSlot* HeadSlot = BarsCol->AddChildToVerticalBox(BarsHeading))
				{
					HeadSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 18.0f));
				}
			}

			struct FBarSpec
			{
				FName Name;
				const TCHAR* Label;
				float Pct;
				FLinearColor Tint;
			};

			const FBarSpec BarSpecs[4] =
			{
				{ TEXT("Bar_LiquidHP"),     TEXT("LIQUID HP"),     LiquidHP,     FLinearColor(0.18f, 0.88f, 0.46f, 1.0f) },
				{ TEXT("Bar_ShieldEnergy"), TEXT("SHIELD ENERGY"), ShieldEnergy, FLinearColor(0.16f, 0.78f, 0.98f, 1.0f) },
				{ TEXT("Bar_PlasmaMana"),   TEXT("PLASMA MANA"),   PlasmaMana,   FLinearColor(0.38f, 0.48f, 0.98f, 1.0f) },
				{ TEXT("Bar_XPShimmer"),    TEXT("XP SHIMMER"),    XPShimmer,    FLinearColor(0.96f, 0.74f, 0.18f, 1.0f) }
			};

			for (const FBarSpec& Spec : BarSpecs)
			{
				RegisteredLabNames.AddUnique(Spec.Name);
				if (UWidget* BarRow = CreateLabeledBar(Spec.Name, Spec.Label, Spec.Pct, Spec.Tint))
				{
					if (UVerticalBoxSlot* RowSlot = BarsCol->AddChildToVerticalBox(BarRow))
					{
						RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 18.0f));
					}
				}
			}

			UHorizontalBox* BarActionRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Row_BarActions"));
			if (IsValid(BarActionRow))
			{
				if (UVerticalBoxSlot* ActSlot = BarsCol->AddChildToVerticalBox(BarActionRow))
				{
					ActSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
				}

				BtnTestDamageFlashRef = CreateShowcaseButton(TEXT("Btn_TestDamageFlash"), TEXT("TRIGGER DAMAGE FLASH"), FVector2D(230.0f, 48.0f), FLinearColor(0.88f, 0.22f, 0.24f, 1.0f), 12);
				BtnAnimateBarsRef = CreateShowcaseButton(TEXT("Btn_AnimateBars"), TEXT("CYCLE FILL LEVELS"), FVector2D(210.0f, 48.0f), FLinearColor(0.18f, 0.56f, 0.92f, 1.0f), 12);
				RegisteredLabNames.AddUnique(TEXT("Btn_TestDamageFlash"));
				RegisteredLabNames.AddUnique(TEXT("Btn_AnimateBars"));

				if (UWidget* FlashParent = IsValid(BtnTestDamageFlashRef) ? BtnTestDamageFlashRef->GetParent() : nullptr)
				{
					if (UHorizontalBoxSlot* S1 = BarActionRow->AddChildToHorizontalBox(FlashParent))
					{
						S1->SetVerticalAlignment(VAlign_Center);
						S1->SetPadding(FMargin(0.0f, 0.0f, 14.0f, 0.0f));
					}
				}
				if (UWidget* AnimParent = IsValid(BtnAnimateBarsRef) ? BtnAnimateBarsRef->GetParent() : nullptr)
				{
					if (UHorizontalBoxSlot* S2 = BarActionRow->AddChildToHorizontalBox(AnimParent))
					{
						S2->SetVerticalAlignment(VAlign_Center);
					}
				}
			}
		}
	}

	// Right Column: 2 Radial Shader Cooldown Rings
	UBorder* RightCard = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Frame_RingsRight"));
	if (IsValid(RightCard))
	{
		RightCard->SetBrush(UIForgeShowcasePrivate::MakeRoundedCardBrush(
			FLinearColor(0.045f, 0.058f, 0.105f, 0.94f),
			FLinearColor(0.16f, 0.28f, 0.50f, 0.7f)));
		RightCard->SetPadding(FMargin(22.0f));
		if (UHorizontalBoxSlot* RightSlot = Columns->AddChildToHorizontalBox(RightCard))
		{
			FSlateChildSize RightFill(ESlateSizeRule::Fill);
			RightFill.Value = 0.38f;
			RightSlot->SetSize(RightFill);
			RightSlot->SetPadding(FMargin(12.0f, 0.0f, 0.0f, 0.0f));
		}

		UVerticalBox* RingsCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Col_RadialRings"));
		if (IsValid(RingsCol))
		{
			RightCard->AddChild(RingsCol);

			if (UTextBlock* RingsHeading = UIForgeShowcasePrivate::MakeText(
				WidgetTree, TEXT("Heading_Rings"), TEXT("RADIAL COOLDOWN RINGS"), 15, true, FLinearColor(0.86f, 0.92f, 1.0f, 1.0f), true, true))
			{
				if (UVerticalBoxSlot* RHeadSlot = RingsCol->AddChildToVerticalBox(RingsHeading))
				{
					RHeadSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 16.0f));
				}
			}

			UWrapBox* RingsWrap = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(), TEXT("Wrap_RadialRings"));
			if (IsValid(RingsWrap))
			{
				RingsWrap->SetInnerSlotPadding(FVector2D(20.0f, 16.0f));
				RingsCol->AddChildToVerticalBox(RingsWrap);

				RegisteredLabNames.AddUnique(TEXT("Ring_UltimateCooldown"));
				RegisteredLabNames.AddUnique(TEXT("Ring_DashCooldown"));

				if (UWidget* UltRing = CreateCooldownRing(TEXT("Ring_UltimateCooldown"), TEXT("ULTIMATE"), UltimateCooldown, FLinearColor(0.95f, 0.62f, 0.14f, 1.0f)))
				{
					UIForgeShowcasePrivate::AddWrapChild(RingsWrap, UltRing, VAlign_Top);
				}
				if (UWidget* DashRing = CreateCooldownRing(TEXT("Ring_DashCooldown"), TEXT("DASH"), DashCooldown, FLinearColor(0.18f, 0.84f, 0.96f, 1.0f)))
				{
					UIForgeShowcasePrivate::AddWrapChild(RingsWrap, DashRing, VAlign_Top);
				}
			}
		}
	}

	return Columns;
}

UWidget* UUIForgeShowcaseWidget::BuildTab2CardsAndRarity()
{
	if (!IsValid(WidgetTree))
	{
		return nullptr;
	}

	UVerticalBox* TabRoot = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TabRoot_CardsRarity"));
	if (!IsValid(TabRoot))
	{
		return nullptr;
	}

	if (UTextBlock* TopTitle = UIForgeShowcasePrivate::MakeText(
		WidgetTree, TEXT("Heading_GlassCards"), TEXT("FROSTED GLASS PANELS, HEX BADGES & STAR NODES"), 15, true, FLinearColor(0.86f, 0.92f, 1.0f, 1.0f), true, true))
	{
		if (UVerticalBoxSlot* TSlot = TabRoot->AddChildToVerticalBox(TopTitle))
		{
			TSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 12.0f));
		}
	}

	UWrapBox* TopWrap = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(), TEXT("Wrap_TopCards"));
	if (IsValid(TopWrap))
	{
		TopWrap->SetInnerSlotPadding(FVector2D(16.0f, 14.0f));
		if (UVerticalBoxSlot* TopWrapSlot = TabRoot->AddChildToVerticalBox(TopWrap))
		{
			TopWrapSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 20.0f));
		}

		RegisteredLabNames.AddUnique(TEXT("Card_LiquidGlass"));
		RegisteredLabNames.AddUnique(TEXT("Card_CyberPanel"));
		RegisteredLabNames.AddUnique(TEXT("Badge_Hex"));
		RegisteredLabNames.AddUnique(TEXT("Node_Star"));

		auto AddCardToWrap = [](UWrapBox* TargetWrap, UBorder* Card)
		{
			if (UWidget* Parent = IsValid(Card) ? Card->GetParent() : nullptr)
			{
				UIForgeShowcasePrivate::AddWrapChild(TargetWrap, Parent, VAlign_Top);
			}
		};

		AddCardToWrap(TopWrap, CreateShowcaseCard(TEXT("Card_LiquidGlass"), TEXT("LIQUID GLASS CARD"), TEXT("Frosted Refraction & Specular Rim"), FVector2D(320.0f, 174.0f), FLinearColor(0.14f, 0.24f, 0.42f, 1.0f)));
		AddCardToWrap(TopWrap, CreateShowcaseCard(TEXT("Card_CyberPanel"), TEXT("CYBER MODAL PANEL"), TEXT("Corner Brackets & Scanline Overlay"), FVector2D(320.0f, 174.0f), FLinearColor(0.09f, 0.14f, 0.24f, 1.0f)));

		auto MakeCrestPedestal = [this](FName FrameName, FName ImageName, const FString& TitleText, const FString& SubtitleText, const FLinearColor& DefaultTint) -> UBorder*
		{
			const FString SizeName = FString::Printf(TEXT("Size_%s"), *ImageName.ToString());
			USizeBox* CrestSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*SizeName));
			if (!IsValid(CrestSizeBox))
			{
				return nullptr;
			}
			CrestSizeBox->SetWidthOverride(124.0f);
			CrestSizeBox->SetHeightOverride(124.0f);

			UImage* CrestImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), ImageName);
			if (IsValid(CrestImage))
			{
				CrestImage->SetColorAndOpacity(DefaultTint);
				if (USizeBoxSlot* CrestSlot = Cast<USizeBoxSlot>(CrestSizeBox->AddChild(CrestImage)))
				{
					CrestSlot->SetHorizontalAlignment(HAlign_Fill);
					CrestSlot->SetVerticalAlignment(VAlign_Fill);
				}
			}

			return CreatePedestalFrame(FrameName, TitleText, SubtitleText, CrestSizeBox);
		};

		if (UBorder* HexPedestal = MakeCrestPedestal(
			TEXT("Pedestal_BadgeHex"), TEXT("Badge_Hex"), TEXT("HEX RANK BADGE"), TEXT("Procedural 6-Sided Crest"), FLinearColor(0.14f, 0.72f, 0.86f, 1.0f)))
		{
			UIForgeShowcasePrivate::AddWrapChild(TopWrap, HexPedestal, VAlign_Top);
		}
		if (UBorder* StarPedestal = MakeCrestPedestal(
			TEXT("Pedestal_NodeStar"), TEXT("Node_Star"), TEXT("STAR SKILL NODE"), TEXT("Animated 5-Point Crest"), FLinearColor(0.95f, 0.78f, 0.22f, 1.0f)))
		{
			UIForgeShowcasePrivate::AddWrapChild(TopWrap, StarPedestal, VAlign_Top);
		}
	}

	if (UTextBlock* RarityTitle = UIForgeShowcasePrivate::MakeText(
		WidgetTree, TEXT("Heading_RarityGallery"), TEXT("5-TIER RPG RARITY GALLERY"), 15, true, FLinearColor(0.86f, 0.92f, 1.0f, 1.0f), true, true))
	{
		if (UVerticalBoxSlot* RSlot = TabRoot->AddChildToVerticalBox(RarityTitle))
		{
			RSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 12.0f));
		}
	}

	UWrapBox* RarityWrap = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(), TEXT("Wrap_RarityGallery"));
	if (IsValid(RarityWrap))
	{
		RarityWrap->SetInnerSlotPadding(FVector2D(16.0f, 14.0f));
		TabRoot->AddChildToVerticalBox(RarityWrap);

		struct FRaritySpec
		{
			FName Name;
			const TCHAR* Title;
			const TCHAR* Sub;
			FLinearColor Tint;
		};

		const FRaritySpec RaritySpecs[5] =
		{
			{ TEXT("Rarity_Gray"),   TEXT("COMMON"),   TEXT("Tier I  • Iron"),     FLinearColor(0.42f, 0.46f, 0.54f, 1.0f) },
			{ TEXT("Rarity_Green"),  TEXT("UNCOMMON"), TEXT("Tier II • Emerald"),  FLinearColor(0.18f, 0.78f, 0.42f, 1.0f) },
			{ TEXT("Rarity_Blue"),   TEXT("RARE"),     TEXT("Tier III • Cobalt"),  FLinearColor(0.20f, 0.54f, 0.96f, 1.0f) },
			{ TEXT("Rarity_Purple"), TEXT("EPIC"),     TEXT("Tier IV • Arcane"),   FLinearColor(0.64f, 0.28f, 0.94f, 1.0f) },
			{ TEXT("Rarity_Mythic"), TEXT("MYTHIC"),   TEXT("Tier V • Solar"),     FLinearColor(0.98f, 0.64f, 0.14f, 1.0f) }
		};

		for (const FRaritySpec& Spec : RaritySpecs)
		{
			RegisteredLabNames.AddUnique(Spec.Name);
			if (UBorder* RarityCard = CreateShowcaseCard(Spec.Name, Spec.Title, Spec.Sub, FVector2D(224.0f, 174.0f), Spec.Tint))
			{
				if (UWidget* CardParent = RarityCard->GetParent())
				{
					UIForgeShowcasePrivate::AddWrapChild(RarityWrap, CardParent, VAlign_Top);
				}
			}
		}
	}

	return TabRoot;
}

UWidget* UUIForgeShowcaseWidget::BuildTab3WaveAndMotionFX()
{
	if (!IsValid(WidgetTree))
	{
		return nullptr;
	}

	UVerticalBox* TabRoot = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TabRoot_WaveMotion"));
	if (!IsValid(TabRoot))
	{
		return nullptr;
	}

	// Speed Control Strip
	UWrapBox* SpeedStrip = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(), TEXT("Wrap_MotionControls"));
	if (IsValid(SpeedStrip))
	{
		SpeedStrip->SetInnerSlotPadding(FVector2D(12.0f, 8.0f));
		if (UVerticalBoxSlot* SpeedSlot = TabRoot->AddChildToVerticalBox(SpeedStrip))
		{
			SpeedSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 16.0f));
		}

		BtnMotionSlowRef = CreateShowcaseButton(TEXT("Btn_MotionSlow"), TEXT("0.5x SLOW"), FVector2D(140.0f, 44.0f), FLinearColor(0.20f, 0.32f, 0.54f, 1.0f), 12);
		BtnMotionNormalRef = CreateShowcaseButton(TEXT("Btn_MotionNormal"), TEXT("1.0x NORMAL"), FVector2D(150.0f, 44.0f), FLinearColor(0.16f, 0.62f, 0.92f, 1.0f), 12);
		BtnMotionFastRef = CreateShowcaseButton(TEXT("Btn_MotionFast"), TEXT("2.0x FAST"), FVector2D(140.0f, 44.0f), FLinearColor(0.86f, 0.42f, 0.16f, 1.0f), 12);
		BtnMotionPauseRef = CreateShowcaseButton(TEXT("Btn_MotionPause"), TEXT("PAUSE FX"), FVector2D(140.0f, 44.0f), FLinearColor(0.45f, 0.22f, 0.30f, 1.0f), 12);

		auto AddMotionBtn = [SpeedStrip](UButton* Btn)
		{
			if (UWidget* Parent = IsValid(Btn) ? Btn->GetParent() : nullptr)
			{
				UIForgeShowcasePrivate::AddWrapChild(SpeedStrip, Parent, VAlign_Center);
			}
		};
		AddMotionBtn(BtnMotionSlowRef);
		AddMotionBtn(BtnMotionNormalRef);
		AddMotionBtn(BtnMotionFastRef);
		AddMotionBtn(BtnMotionPauseRef);
	}

	struct FWaveTileSpec
	{
		FName FrameName;
		FName TileName;
		const TCHAR* Title;
		const TCHAR* Legend;
		FLinearColor Tint;
		FVector2D Size;
	};

	const FWaveTileSpec Specs[4] =
	{
		{ TEXT("Pedestal_FXWaveFlame"),  TEXT("FX_WaveFlame"),  TEXT("CYBER HUD RETICLE & SPINNER"),   TEXT("MF_UI_PolarCoords • MF_UI_Rotate • AnimSpeed"),   FLinearColor(0.16f, 0.88f, 1.00f, 1.0f), FVector2D(156.0f, 156.0f) },
		{ TEXT("Pedestal_FXLiquidWave"), TEXT("FX_LiquidWave"), TEXT("LIVING DUAL-WAVE PLASMA ORB"),   TEXT("MF_UI_SDF_Circle • WaveAmplitude • FillPercent"), FLinearColor(0.18f, 0.90f, 0.62f, 1.0f), FVector2D(156.0f, 156.0f) },
		{ TEXT("Pedestal_FXWaveRipple"), TEXT("FX_WaveRipple"), TEXT("PROCEDURAL HALFTONE TECH WIPE"), TEXT("MF_UI_PingPong • MF_UI_DiagonalStripes • Glow"),  FLinearColor(0.26f, 0.62f, 1.00f, 1.0f), FVector2D(292.0f, 118.0f) },
		{ TEXT("Pedestal_FXHoloPrism"),  TEXT("FX_HoloPrism"),  TEXT("ORBITING BORDER TRACE & GLINT"), TEXT("MF_UI_SDF_RoundedBox • OrbitSpeed • FoilSheen"),  FLinearColor(0.82f, 0.34f, 0.98f, 1.0f), FVector2D(292.0f, 118.0f) }
	};

	for (int32 RowIdx = 0; RowIdx < 2; ++RowIdx)
	{
		const FString RowName = FString::Printf(TEXT("Row_MotionGrid_%d"), RowIdx);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), FName(*RowName));
		if (!IsValid(Row))
		{
			continue;
		}
		if (UVerticalBoxSlot* RowSlot = TabRoot->AddChildToVerticalBox(Row))
		{
			RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 16.0f));
		}

		for (int32 ColIdx = 0; ColIdx < 2; ++ColIdx)
		{
			const FWaveTileSpec& Spec = Specs[RowIdx * 2 + ColIdx];
			RegisteredLabNames.AddUnique(Spec.TileName);

			const FString SizeName = FString::Printf(TEXT("Size_%s"), *Spec.TileName.ToString());
			USizeBox* TileBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*SizeName));
			if (!IsValid(TileBox))
			{
				continue;
			}
			TileBox->SetWidthOverride(Spec.Size.X);
			TileBox->SetHeightOverride(Spec.Size.Y);

			UImage* TileImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Spec.TileName);
			if (IsValid(TileImg))
			{
				TileImg->SetColorAndOpacity(Spec.Tint);
				if (USizeBoxSlot* TileSlot = Cast<USizeBoxSlot>(TileBox->AddChild(TileImg)))
				{
					TileSlot->SetHorizontalAlignment(HAlign_Fill);
					TileSlot->SetVerticalAlignment(VAlign_Fill);
				}
			}

			UBorder* Pedestal = CreatePedestalFrame(Spec.FrameName, Spec.Title, Spec.Legend, TileBox);
			if (IsValid(Pedestal))
			{
				if (UHorizontalBoxSlot* CellSlot = Row->AddChildToHorizontalBox(Pedestal))
				{
					CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
					CellSlot->SetVerticalAlignment(VAlign_Top);
					CellSlot->SetPadding(FMargin(ColIdx == 0 ? 0.0f : 8.0f, 0.0f, ColIdx == 1 ? 0.0f : 8.0f, 0.0f));
				}
			}
		}
	}

	return TabRoot;
}

UWidget* UUIForgeShowcaseWidget::BuildTab4PositioningLab()
{
	if (!IsValid(WidgetTree))
	{
		return nullptr;
	}

	UBorder* StageFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PositionStage_Frame"));
	if (!IsValid(StageFrame))
	{
		return nullptr;
	}
	StageFrame->SetBrush(UIForgeShowcasePrivate::MakeRoundedCardBrush(
		FLinearColor(0.035f, 0.045f, 0.085f, 0.98f),
		FLinearColor(0.22f, 0.42f, 0.78f, 0.8f),
		14.0f,
		2.0f));
	StageFrame->SetPadding(FMargin(6.0f));

	USizeBox* StageSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("StageSize_Positioning"));
	if (!IsValid(StageSize))
	{
		return StageFrame;
	}
	StageSize->SetMinDesiredHeight(520.0f);
	StageFrame->AddChild(StageSize);

	UCanvasPanel* CanvasStage = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PositionStage_Canvas"));
	if (!IsValid(CanvasStage))
	{
		return StageFrame;
	}
	StageSize->AddChild(CanvasStage);

	UTextBlock* GridHint = UIForgeShowcasePrivate::MakeText(
		WidgetTree,
		TEXT("Label_PositionStageHint"),
		TEXT("LIVE CANVAS STAGE — Open any DA_UIF_Theme_* -> Positioning Lab to tweak AnchorPreset, PositionOffset, SizeOverride, Scale2D, RotationAngle & ZOrder live in PIE"),
		11,
		false,
		FLinearColor(0.55f, 0.68f, 0.88f, 0.85f),
		true,
		true);
	if (IsValid(GridHint))
	{
		if (UCanvasPanelSlot* HintSlot = CanvasStage->AddChildToCanvas(GridHint))
		{
			HintSlot->SetAnchors(FAnchors(0.0f, 1.0f, 0.0f, 1.0f));
			HintSlot->SetAlignment(FVector2D(0.0f, 1.0f));
			HintSlot->SetPosition(FVector2D(20.0f, -14.0f));
			HintSlot->SetAutoSize(false);
			HintSlot->SetSize(FVector2D(660.0f, 34.0f));
		}
	}

	// 1. HUD_TopBanner (UBorder, direct Canvas child)
	UBorder* TopBanner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HUD_TopBanner"));
	if (IsValid(TopBanner))
	{
		TopBanner->SetBrush(UIForgeShowcasePrivate::MakeRoundedCardBrush(FLinearColor::White, FLinearColor(0.25f, 0.75f, 0.98f, 0.95f), 10.0f, 2.0f));
		TopBanner->SetBrushColor(FLinearColor(0.10f, 0.18f, 0.34f, 0.95f));
		TopBanner->SetPadding(FMargin(16.0f, 10.0f));
		TopBanner->SetHorizontalAlignment(HAlign_Center);
		TopBanner->SetVerticalAlignment(VAlign_Center);
		if (UTextBlock* TopBannerLabel = UIForgeShowcasePrivate::MakeText(
			WidgetTree, TEXT("Label_HUD_TopBanner"), TEXT("HUD_TopBanner  •  TOP-CENTER ANCHOR"), 13, true, FLinearColor::White, true, false))
		{
			TopBannerLabel->SetJustification(ETextJustify::Center);
			TopBanner->AddChild(TopBannerLabel);
		}
		if (UCanvasPanelSlot* S = CanvasStage->AddChildToCanvas(TopBanner))
		{
			S->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
			S->SetAlignment(FVector2D(0.5f, 0.0f));
			S->SetPosition(FVector2D(0.0f, 24.0f));
			S->SetSize(FVector2D(520.0f, 58.0f));
		}
		RegisteredLabNames.AddUnique(TEXT("HUD_TopBanner"));
	}

	// 2. HUD_HealthBar (UProgressBar, direct Canvas child)
	UProgressBar* HealthBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("HUD_HealthBar"));
	if (IsValid(HealthBar))
	{
		HealthBar->SetPercent(0.78f);
		HealthBar->SetFillColorAndOpacity(FLinearColor(0.20f, 0.88f, 0.46f, 1.0f));
		if (UCanvasPanelSlot* S = CanvasStage->AddChildToCanvas(HealthBar))
		{
			S->SetAnchors(FAnchors(0.0f, 0.0f, 0.0f, 0.0f));
			S->SetAlignment(FVector2D(0.0f, 0.0f));
			S->SetPosition(FVector2D(32.0f, 126.0f));
			S->SetSize(FVector2D(340.0f, 32.0f));
		}
		RegisteredLabNames.AddUnique(TEXT("HUD_HealthBar"));
	}

	UBorder* HealthBarPill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LabelSize_HealthBarCaption"));
	if (IsValid(HealthBarPill))
	{
		HealthBarPill->SetBrush(UIForgeShowcasePrivate::MakeRoundedCardBrush(
			FLinearColor(0.05f, 0.08f, 0.16f, 0.92f),
			FLinearColor(0.24f, 0.65f, 0.95f, 0.85f),
			8.0f,
			1.5f));
		HealthBarPill->SetPadding(FMargin(10.0f, 3.0f));
		if (UTextBlock* HealthBarCaption = UIForgeShowcasePrivate::MakeText(
			WidgetTree, TEXT("Label_HUD_HealthBar"), TEXT("HUD_HealthBar • TOP-LEFT"), 11, true, FLinearColor(0.78f, 0.86f, 0.96f, 1.0f), true, false))
		{
			HealthBarPill->AddChild(HealthBarCaption);
		}
		if (UCanvasPanelSlot* S = CanvasStage->AddChildToCanvas(HealthBarPill))
		{
			S->SetPosition(FVector2D(32.0f, 94.0f));
			S->SetAutoSize(true);
		}
	}

	// 3. HUD_LootCard (UBorder, direct Canvas child)
	UBorder* LootCard = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HUD_LootCard"));
	if (IsValid(LootCard))
	{
		LootCard->SetBrush(UIForgeShowcasePrivate::MakeRoundedCardBrush(FLinearColor::White, FLinearColor(0.75f, 0.42f, 0.98f, 0.95f), 12.0f, 2.0f));
		LootCard->SetBrushColor(FLinearColor(0.22f, 0.14f, 0.36f, 0.95f));
		LootCard->SetPadding(FMargin(28.0f, 34.0f, 26.0f, 22.0f));
		if (UTextBlock* LootLabel = UIForgeShowcasePrivate::MakeText(
			WidgetTree, TEXT("Label_HUD_LootCard"), TEXT("HUD_LootCard\nCenter-Right\nDraggable & Rotatable"), 12, true, FLinearColor::White, true, true))
		{
			LootCard->AddChild(LootLabel);
		}
		if (UCanvasPanelSlot* S = CanvasStage->AddChildToCanvas(LootCard))
		{
			S->SetAnchors(FAnchors(1.0f, 0.5f, 1.0f, 0.5f));
			S->SetAlignment(FVector2D(1.0f, 0.5f));
			S->SetPosition(FVector2D(-36.0f, -10.0f));
			S->SetSize(FVector2D(265.0f, 160.0f));
		}
		RegisteredLabNames.AddUnique(TEXT("HUD_LootCard"));
	}

	// 4. HUD_HeroWaveCTA (UButton, direct Canvas child)
	UButton* HeroCTA = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("HUD_HeroWaveCTA"));
	if (IsValid(HeroCTA))
	{
		HeroCTA->SetBackgroundColor(FLinearColor(0.95f, 0.36f, 0.14f, 1.0f));
		if (UTextBlock* HeroLabel = UIForgeShowcasePrivate::MakeText(
			WidgetTree, TEXT("Label_HUD_HeroWaveCTA"), TEXT("HUD_HeroWaveCTA"), 16, true, FLinearColor::White, true, false))
		{
			HeroLabel->SetJustification(ETextJustify::Center);
			HeroCTA->AddChild(HeroLabel);
		}
		if (UCanvasPanelSlot* S = CanvasStage->AddChildToCanvas(HeroCTA))
		{
			S->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
			S->SetAlignment(FVector2D(0.5f, 1.0f));
			S->SetPosition(FVector2D(0.0f, -64.0f));
			S->SetSize(FVector2D(315.0f, 76.0f));
		}
		RegisteredLabNames.AddUnique(TEXT("HUD_HeroWaveCTA"));
	}

	// 5. HUD_StatusHex (UImage, direct Canvas child)
	UImage* StatusHex = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("HUD_StatusHex"));
	if (IsValid(StatusHex))
	{
		StatusHex->SetColorAndOpacity(FLinearColor(0.16f, 0.80f, 0.94f, 1.0f));
		if (UCanvasPanelSlot* S = CanvasStage->AddChildToCanvas(StatusHex))
		{
			S->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
			S->SetAlignment(FVector2D(1.0f, 1.0f));
			S->SetPosition(FVector2D(-36.0f, -44.0f));
			S->SetSize(FVector2D(112.0f, 112.0f));
		}
		RegisteredLabNames.AddUnique(TEXT("HUD_StatusHex"));
	}

	return StageFrame;
}

UButton* UUIForgeShowcaseWidget::CreateShowcaseButton(FName WidgetName, const FString& LabelText, const FVector2D& MinSize, const FLinearColor& DefaultTint, int32 FontSize)
{
	if (!IsValid(WidgetTree))
	{
		return nullptr;
	}

	const FString SizeNameStr = FString::Printf(TEXT("Size_%s"), *WidgetName.ToString());
	USizeBox* SizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*SizeNameStr));
	if (!IsValid(SizeBox))
	{
		return nullptr;
	}
	SizeBox->SetMinDesiredWidth(MinSize.X);
	SizeBox->SetMinDesiredHeight(MinSize.Y);

	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), WidgetName);
	if (!IsValid(Button))
	{
		return nullptr;
	}
	Button->SetBackgroundColor(DefaultTint);
	SizeBox->AddChild(Button);

	const FString LabelNameStr = FString::Printf(TEXT("Label_%s"), *WidgetName.ToString());
	if (UTextBlock* Label = UIForgeShowcasePrivate::MakeText(WidgetTree, FName(*LabelNameStr), LabelText, FontSize, true, FLinearColor::White, true, false))
	{
		Label->SetJustification(ETextJustify::Center);
		Button->AddChild(Label);
	}

	return Button;
}

UWidget* UUIForgeShowcaseWidget::CreateLabeledBar(FName BarName, const FString& LabelText, float InitialPercent, const FLinearColor& DefaultColor)
{
	if (!IsValid(WidgetTree))
	{
		return nullptr;
	}

	const FString RowName = FString::Printf(TEXT("Row_%s"), *BarName.ToString());
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), FName(*RowName));
	if (!IsValid(Row))
	{
		return nullptr;
	}

	const FString LabelSizeName = FString::Printf(TEXT("LabelSize_%s"), *BarName.ToString());
	USizeBox* LabelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*LabelSizeName));
	if (IsValid(LabelSize))
	{
		LabelSize->SetWidthOverride(148.0f);
		if (UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(LabelSize))
		{
			LabelSlot->SetVerticalAlignment(VAlign_Center);
			LabelSlot->SetPadding(FMargin(0.0f, 0.0f, 12.0f, 0.0f));
		}

		const FString LabelName = FString::Printf(TEXT("Label_%s"), *BarName.ToString());
		if (UTextBlock* Label = UIForgeShowcasePrivate::MakeText(
			WidgetTree, FName(*LabelName), LabelText, 12, true, FLinearColor(0.88f, 0.94f, 1.0f, 1.0f), true, false))
		{
			LabelSize->AddChild(Label);
		}
	}

	const FString BarSizeName = FString::Printf(TEXT("Size_%s"), *BarName.ToString());
	USizeBox* BarSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*BarSizeName));
	UProgressBar* ProgressBar = nullptr;
	if (IsValid(BarSize))
	{
		BarSize->SetHeightOverride(32.0f);
		if (UHorizontalBoxSlot* BarSlot = Row->AddChildToHorizontalBox(BarSize))
		{
			BarSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			BarSlot->SetVerticalAlignment(VAlign_Center);
		}

		ProgressBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), BarName);
		if (IsValid(ProgressBar))
		{
			ProgressBar->SetPercent(InitialPercent);
			ProgressBar->SetFillColorAndOpacity(DefaultColor);
			BarSize->AddChild(ProgressBar);
		}
	}

	const FString PercentSizeName = FString::Printf(TEXT("PercentSize_%s"), *BarName.ToString());
	USizeBox* PercentSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*PercentSizeName));
	UTextBlock* PercentText = nullptr;
	if (IsValid(PercentSize))
	{
		PercentSize->SetWidthOverride(64.0f);
		if (UHorizontalBoxSlot* PctSlot = Row->AddChildToHorizontalBox(PercentSize))
		{
			PctSlot->SetVerticalAlignment(VAlign_Center);
			PctSlot->SetPadding(FMargin(12.0f, 0.0f, 0.0f, 0.0f));
		}

		const FString PercentName = FString::Printf(TEXT("PercentText_%s"), *BarName.ToString());
		const FString PercentStr = FString::Printf(TEXT("%d%%"), FMath::RoundToInt(InitialPercent * 100.0f));
		PercentText = UIForgeShowcasePrivate::MakeText(
			WidgetTree, FName(*PercentName), PercentStr, 12, true, FLinearColor(0.95f, 0.98f, 1.0f, 1.0f), true, false);
		if (IsValid(PercentText))
		{
			PercentText->SetJustification(ETextJustify::Right);
			PercentSize->AddChild(PercentText);
		}
	}

	if (IsValid(ProgressBar))
	{
		BarWidgets.Add(BarName, ProgressBar);
	}
	if (IsValid(PercentText))
	{
		BarPercentTexts.Add(BarName, PercentText);
	}
	BarBaseColors.Add(BarName, DefaultColor);
	BarSimulatedFlashes.Add(BarName, 0.0f);

	return Row;
}

UWidget* UUIForgeShowcaseWidget::CreateCooldownRing(FName RingName, const FString& LabelText, float InitialPercent, const FLinearColor& DefaultColor)
{
	if (!IsValid(WidgetTree))
	{
		return nullptr;
	}

	const FString ColName = FString::Printf(TEXT("Col_%s"), *RingName.ToString());
	UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), FName(*ColName));
	if (!IsValid(Col))
	{
		return nullptr;
	}

	const FString SizeName = FString::Printf(TEXT("Size_%s"), *RingName.ToString());
	USizeBox* RingBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*SizeName));
	UImage* RingImg = nullptr;
	UTextBlock* PctText = nullptr;
	if (IsValid(RingBox))
	{
		RingBox->SetWidthOverride(160.0f);
		RingBox->SetHeightOverride(160.0f);
		Col->AddChildToVerticalBox(RingBox);

		const FString OverlayName = FString::Printf(TEXT("Overlay_%s"), *RingName.ToString());
		UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), FName(*OverlayName));
		if (IsValid(Overlay))
		{
			RingBox->AddChild(Overlay);

			RingImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), RingName);
			if (IsValid(RingImg))
			{
				RingImg->SetColorAndOpacity(DefaultColor);
				if (UOverlaySlot* ImgSlot = Overlay->AddChildToOverlay(RingImg))
				{
					ImgSlot->SetHorizontalAlignment(HAlign_Fill);
					ImgSlot->SetVerticalAlignment(VAlign_Fill);
				}
			}

			const FString PctName = FString::Printf(TEXT("PercentText_%s"), *RingName.ToString());
			const FString PctStr = FString::Printf(TEXT("%d%%"), FMath::RoundToInt(InitialPercent * 100.0f));
			PctText = UIForgeShowcasePrivate::MakeText(
				WidgetTree, FName(*PctName), PctStr, 20, true, FLinearColor::White, true, false);
			if (IsValid(PctText))
			{
				PctText->SetJustification(ETextJustify::Center);
				if (UOverlaySlot* TxtSlot = Overlay->AddChildToOverlay(PctText))
				{
					TxtSlot->SetHorizontalAlignment(HAlign_Center);
					TxtSlot->SetVerticalAlignment(VAlign_Center);
				}
			}
		}
	}

	const FString TitleName = FString::Printf(TEXT("Label_%s"), *RingName.ToString());
	if (UTextBlock* Title = UIForgeShowcasePrivate::MakeText(
		WidgetTree, FName(*TitleName), LabelText, 12, true, FLinearColor(0.84f, 0.90f, 0.98f, 1.0f), true, false))
	{
		Title->SetJustification(ETextJustify::Center);
		if (UVerticalBoxSlot* TitleSlot = Col->AddChildToVerticalBox(Title))
		{
			TitleSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
			TitleSlot->SetHorizontalAlignment(HAlign_Center);
		}
	}

	if (IsValid(RingImg))
	{
		RingWidgets.Add(RingName, RingImg);
	}
	if (IsValid(PctText))
	{
		BarPercentTexts.Add(RingName, PctText);
	}
	return Col;
}

UBorder* UUIForgeShowcaseWidget::CreateShowcaseCard(FName CardName, const FString& TitleText, const FString& BodyText, const FVector2D& CardSize, const FLinearColor& DefaultTint)
{
	if (!IsValid(WidgetTree))
	{
		return nullptr;
	}

	const FString SizeName = FString::Printf(TEXT("Size_%s"), *CardName.ToString());
	USizeBox* SizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*SizeName));
	if (!IsValid(SizeBox))
	{
		return nullptr;
	}
	SizeBox->SetWidthOverride(CardSize.X);
	SizeBox->SetHeightOverride(CardSize.Y);

	UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), CardName);
	if (!IsValid(Card))
	{
		return nullptr;
	}
	const FLinearColor StrokeColor(
		FMath::Clamp(DefaultTint.R * 1.45f + 0.14f, 0.0f, 1.0f),
		FMath::Clamp(DefaultTint.G * 1.45f + 0.14f, 0.0f, 1.0f),
		FMath::Clamp(DefaultTint.B * 1.45f + 0.14f, 0.0f, 1.0f),
		0.95f);
	Card->SetBrush(UIForgeShowcasePrivate::MakeRoundedCardBrush(FLinearColor::White, StrokeColor));
	Card->SetBrushColor(DefaultTint);
	Card->SetPadding(FMargin(28.0f, 36.0f, 26.0f, 20.0f));
	SizeBox->AddChild(Card);

	const FString ColName = FString::Printf(TEXT("Col_%s"), *CardName.ToString());
	UVerticalBox* CardCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), FName(*ColName));
	if (!IsValid(CardCol))
	{
		return Card;
	}
	Card->AddChild(CardCol);

	const FString TitleName = FString::Printf(TEXT("Title_%s"), *CardName.ToString());
	if (UTextBlock* Title = UIForgeShowcasePrivate::MakeText(WidgetTree, FName(*TitleName), TitleText, 13, true, FLinearColor::White, true, true))
	{
		CardCol->AddChildToVerticalBox(Title);
	}

	const FString BodyName = FString::Printf(TEXT("Body_%s"), *CardName.ToString());
	if (UTextBlock* Body = UIForgeShowcasePrivate::MakeText(
		WidgetTree, FName(*BodyName), BodyText, 11, false, FLinearColor(0.86f, 0.91f, 0.98f, 1.0f), true, true))
	{
		if (UVerticalBoxSlot* BodySlot = CardCol->AddChildToVerticalBox(Body))
		{
			BodySlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
		}
	}

	const FString DividerSizeName = FString::Printf(TEXT("LabelSize_Divider_%s"), *CardName.ToString());
	USizeBox* DividerSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*DividerSizeName));
	if (IsValid(DividerSize))
	{
		DividerSize->SetHeightOverride(1.5f);
		if (UVerticalBoxSlot* DivSlot = CardCol->AddChildToVerticalBox(DividerSize))
		{
			DivSlot->SetPadding(FMargin(0.0f, 10.0f, 0.0f, 0.0f));
		}

		const FString DividerName = FString::Printf(TEXT("Size_Divider_%s"), *CardName.ToString());
		if (UBorder* Divider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), FName(*DividerName)))
		{
			Divider->SetBrushColor(FLinearColor(StrokeColor.R, StrokeColor.G, StrokeColor.B, 0.55f));
			DividerSize->AddChild(Divider);
		}
	}

	const FString SpacerName = FString::Printf(TEXT("Spacer_%s"), *CardName.ToString());
	if (USpacer* CardSpacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass(), FName(*SpacerName)))
	{
		CardSpacer->SetSize(FVector2D::ZeroVector);
		if (UVerticalBoxSlot* SpacerSlot = CardCol->AddChildToVerticalBox(CardSpacer))
		{
			SpacerSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
	}

	const FString FooterPillName = FString::Printf(TEXT("LabelSize_FooterPill_%s"), *CardName.ToString());
	UBorder* FooterPill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), FName(*FooterPillName));
	if (IsValid(FooterPill))
	{
		FooterPill->SetBrush(UIForgeShowcasePrivate::MakeRoundedCardBrush(
			FLinearColor(0.03f, 0.045f, 0.09f, 0.90f),
			FLinearColor(StrokeColor.R, StrokeColor.G, StrokeColor.B, 0.72f),
			6.0f,
			1.0f));
		FooterPill->SetPadding(FMargin(8.0f, 3.0f));
		if (UVerticalBoxSlot* PillSlot = CardCol->AddChildToVerticalBox(FooterPill))
		{
			PillSlot->SetHorizontalAlignment(HAlign_Left);
			PillSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
		}

		const TCHAR* FooterText = TEXT("RARITY • LIVE FX");
		if (CardName == TEXT("Card_LiquidGlass"))
		{
			FooterText = TEXT("FROSTED + 9-SLICE");
		}
		else if (CardName == TEXT("Card_CyberPanel"))
		{
			FooterText = TEXT("BRACKETS + SCAN");
		}

		const FString FooterLabelName = FString::Printf(TEXT("LabelSize_FooterTxt_%s"), *CardName.ToString());
		if (UTextBlock* PillText = UIForgeShowcasePrivate::MakeText(
			WidgetTree, FName(*FooterLabelName), FooterText, 9, true, FLinearColor(0.88f, 0.94f, 1.0f, 1.0f), true, false))
		{
			FooterPill->AddChild(PillText);
		}
	}

	return Card;
}

UBorder* UUIForgeShowcaseWidget::CreatePedestalFrame(FName FrameName, const FString& TitleText, const FString& SubtitleText, UWidget* InnerContent)
{
	if (!IsValid(WidgetTree))
	{
		return nullptr;
	}

	UBorder* Pedestal = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), FrameName);
	if (!IsValid(Pedestal))
	{
		return nullptr;
	}
	Pedestal->SetBrush(UIForgeShowcasePrivate::MakeRoundedCardBrush(
		FLinearColor(0.048f, 0.062f, 0.112f, 0.94f),
		FLinearColor(0.18f, 0.30f, 0.54f, 0.72f),
		14.0f,
		1.5f));
	Pedestal->SetPadding(FMargin(20.0f));

	const FString ColName = FString::Printf(TEXT("Col_%s"), *FrameName.ToString());
	UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), FName(*ColName));
	if (!IsValid(Col))
	{
		return Pedestal;
	}
	Pedestal->AddChild(Col);

	if (IsValid(InnerContent))
	{
		if (UVerticalBoxSlot* InnerSlot = Col->AddChildToVerticalBox(InnerContent))
		{
			InnerSlot->SetHorizontalAlignment(HAlign_Center);
			InnerSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 14.0f));
		}
	}

	const FString TitleName = FString::Printf(TEXT("Title_%s"), *FrameName.ToString());
	if (UTextBlock* Title = UIForgeShowcasePrivate::MakeText(WidgetTree, FName(*TitleName), TitleText, 13, true, FLinearColor::White, true, true))
	{
		Title->SetJustification(ETextJustify::Center);
		if (UVerticalBoxSlot* TitleSlot = Col->AddChildToVerticalBox(Title))
		{
			TitleSlot->SetHorizontalAlignment(HAlign_Center);
		}
	}

	const FString SubName = FString::Printf(TEXT("Sub_%s"), *FrameName.ToString());
	if (UTextBlock* Sub = UIForgeShowcasePrivate::MakeText(
		WidgetTree, FName(*SubName), SubtitleText, 11, false, FLinearColor(0.62f, 0.76f, 0.96f, 1.0f), true, true))
	{
		Sub->SetJustification(ETextJustify::Center);
		if (UVerticalBoxSlot* SubSlot = Col->AddChildToVerticalBox(Sub))
		{
			SubSlot->SetHorizontalAlignment(HAlign_Center);
			SubSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
		}
	}

	return Pedestal;
}

#if WITH_EDITOR
void UUIForgeShowcaseWidget::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	if (IsDesignTime() && IsValid(PrimaryTheme) && !IsValid(Controller))
	{
		if (WidgetTree && !WidgetTree->RootWidget)
		{
			BuildShowcaseLayout();
		}
		ApplyPreviewTheme(PrimaryTheme);
	}
}
#endif

void UUIForgeShowcaseWidget::EnsureShowcaseBindings()
{
	if (IsValid(BtnThemeNeonRef))    { BtnThemeNeonRef->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleThemeNeonClicked); }
	if (IsValid(BtnThemeGlassRef))   { BtnThemeGlassRef->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleThemeGlassClicked); }
	if (IsValid(BtnThemeInfernoRef)) { BtnThemeInfernoRef->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleThemeInfernoClicked); }
	if (IsValid(BtnThemeMythicRef))  { BtnThemeMythicRef->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleThemeMythicClicked); }
	if (IsValid(BtnThemeFantasyRef)) { BtnThemeFantasyRef->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleThemeFantasyClicked); }
	if (IsValid(BtnThemeArcadeRef))  { BtnThemeArcadeRef->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleThemeArcadeClicked); }
	if (IsValid(BtnThemeSpritesRef)) { BtnThemeSpritesRef->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleThemeSpritesClicked); }
	if (IsValid(BtnGlobalSpeedRef))  { BtnGlobalSpeedRef->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleGlobalSpeedClicked); }

	if (LabTabButtons.IsValidIndex(0) && IsValid(LabTabButtons[0])) { LabTabButtons[0]->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleLabTabButtonsClicked); }
	if (LabTabButtons.IsValidIndex(1) && IsValid(LabTabButtons[1])) { LabTabButtons[1]->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleLabTabBarsClicked); }
	if (LabTabButtons.IsValidIndex(2) && IsValid(LabTabButtons[2])) { LabTabButtons[2]->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleLabTabCardsClicked); }
	if (LabTabButtons.IsValidIndex(3) && IsValid(LabTabButtons[3])) { LabTabButtons[3]->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleLabTabMotionClicked); }
	if (LabTabButtons.IsValidIndex(4) && IsValid(LabTabButtons[4])) { LabTabButtons[4]->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleLabTabLayoutClicked); }

	if (IsValid(BtnTestDamageFlashRef)) { BtnTestDamageFlashRef->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleTestDamageClicked); }
	if (IsValid(BtnAnimateBarsRef))     { BtnAnimateBarsRef->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleAnimateBarsClicked); }
	if (IsValid(BtnMotionSlowRef))      { BtnMotionSlowRef->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleMotionSlowClicked); }
	if (IsValid(BtnMotionNormalRef))    { BtnMotionNormalRef->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleMotionNormalClicked); }
	if (IsValid(BtnMotionFastRef))      { BtnMotionFastRef->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleMotionFastClicked); }
	if (IsValid(BtnMotionPauseRef))     { BtnMotionPauseRef->OnClicked.AddUniqueDynamic(this, &UUIForgeShowcaseWidget::HandleMotionPauseClicked); }
}

int32 UUIForgeShowcaseWidget::ResolveThemeIndex(const UUIForgeThemeDataAsset* InTheme) const
{
	if (!IsValid(InTheme))
	{
		return -1;
	}

	const FString ThemeName = InTheme->GetName();
	if (ThemeName.Contains(TEXT("Neon"))) { return 0; }
	if (ThemeName.Contains(TEXT("LiquidGlass"))) { return 1; }
	if (ThemeName.Contains(TEXT("Inferno"))) { return 2; }
	if (ThemeName.Contains(TEXT("Royal")) || ThemeName.Contains(TEXT("Mythic"))) { return 3; }
	if (ThemeName.Contains(TEXT("Fantasy"))) { return 4; }
	if (ThemeName.Contains(TEXT("Arcade"))) { return 5; }
	if (ThemeName.Contains(TEXT("PureSprites")) || ThemeName.Contains(TEXT("9Slice"))) { return 6; }

	if (InTheme == AlternateTheme.Get()) { return 1; }
	if (InTheme == ThemeInfernoWave.Get()) { return 2; }
	if (InTheme == ThemeRoyalMythic.Get()) { return 3; }
	if (InTheme == ThemeFantasyRPG.Get()) { return 4; }
	if (InTheme == ThemeArcadeFighter.Get()) { return 5; }
	if (InTheme == ThemePureSprites9Slice.Get()) { return 6; }
	return -1;
}

void UUIForgeShowcaseWidget::SyncControllerToShowcaseState()
{
	if (IsValid(Controller))
	{
		Controller->SetBarProgress(TEXT("Bar_LiquidHP"), LiquidHP, 0.0f);
		Controller->SetBarProgress(TEXT("Bar_ShieldEnergy"), ShieldEnergy, 0.0f);
		Controller->SetBarProgress(TEXT("Bar_PlasmaMana"), PlasmaMana, 0.0f);
		Controller->SetBarProgress(TEXT("Bar_XPShimmer"), XPShimmer, 0.0f);
		Controller->SetBarProgress(TEXT("HUD_HealthBar"), LiquidHP, 0.0f);
		Controller->SetBarProgress(TEXT("Ring_UltimateCooldown"), UltimateCooldown, 0.0f);
		Controller->SetBarProgress(TEXT("Ring_DashCooldown"), DashCooldown, 0.0f);
		Controller->SetBarProgress(TEXT("FX_LiquidWave"), 0.65f, 0.0f);

		for (int32 Idx = 0; Idx < UE_ARRAY_COUNT(UIForgeShowcasePrivate::ThemeButtonNames); ++Idx)
		{
			Controller->SetElementActiveState(UIForgeShowcasePrivate::ThemeButtonNames[Idx], ActiveThemeIndex == Idx);
		}
	}

	SelectShowcaseTab(ActiveTabIndex);
	ApplyGlobalMotionSpeed(CurrentMotionSpeed, !bMotionPaused);
	UpdateAllBarReadouts();
	RefreshHeaderReadouts();
}

void UUIForgeShowcaseWidget::ApplyPreviewTheme(UUIForgeThemeDataAsset* InTheme)
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildShowcaseLayout();
	}

	EnsureShowcaseBindings();

	if (IsValid(InTheme))
	{
		if (IsValid(Controller))
		{
			Controller->SwapTheme(InTheme);
		}
		else
		{
			Controller = UUIForgeBlueprintLibrary::ApplyUIForgeTheme(this, InTheme, true);
		}

		ActiveThemeIndex = ResolveThemeIndex(InTheme);
	}
	else
	{
		if (IsValid(Controller))
		{
			Controller->SwapTheme(nullptr);
		}

		ActiveThemeIndex = INDEX_NONE;
	}

	SyncControllerToShowcaseState();
}

void UUIForgeShowcaseWidget::NativeConstruct()
{
	Super::NativeConstruct();

	ActiveTabIndex = 0;
	ActiveThemeIndex = 0;
	CurrentMotionSpeed = 1.0f;
	bMotionPaused = false;

	UUIForgeThemeDataAsset* InitialTheme = nullptr;
	UUIForgeThemeDataAsset* ThemeSlots[7] =
	{
		PrimaryTheme.Get(),
		AlternateTheme.Get(),
		ThemeInfernoWave.Get(),
		ThemeRoyalMythic.Get(),
		ThemeFantasyRPG.Get(),
		ThemeArcadeFighter.Get(),
		ThemePureSprites9Slice.Get()
	};
	for (UUIForgeThemeDataAsset* Candidate : ThemeSlots)
	{
		if (IsValid(Candidate))
		{
			InitialTheme = Candidate;
			break;
		}
	}

	if (IsValid(Controller))
	{
		Controller->Unbind();
		Controller = nullptr;
	}

	EnsureShowcaseBindings();

	if (IsValid(InitialTheme))
	{
		ApplyPreviewTheme(InitialTheme);
	}
	else
	{
		SelectShowcaseTab(0);
		UpdateAllBarReadouts();
		RefreshHeaderReadouts();
	}
}

void UUIForgeShowcaseWidget::NativeDestruct()
{
	if (IsValid(BtnThemeNeonRef))    { BtnThemeNeonRef->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleThemeNeonClicked); }
	if (IsValid(BtnThemeGlassRef))   { BtnThemeGlassRef->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleThemeGlassClicked); }
	if (IsValid(BtnThemeInfernoRef)) { BtnThemeInfernoRef->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleThemeInfernoClicked); }
	if (IsValid(BtnThemeMythicRef))  { BtnThemeMythicRef->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleThemeMythicClicked); }
	if (IsValid(BtnThemeFantasyRef)) { BtnThemeFantasyRef->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleThemeFantasyClicked); }
	if (IsValid(BtnThemeArcadeRef))  { BtnThemeArcadeRef->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleThemeArcadeClicked); }
	if (IsValid(BtnThemeSpritesRef)) { BtnThemeSpritesRef->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleThemeSpritesClicked); }
	if (IsValid(BtnGlobalSpeedRef))  { BtnGlobalSpeedRef->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleGlobalSpeedClicked); }

	if (LabTabButtons.IsValidIndex(0) && IsValid(LabTabButtons[0])) { LabTabButtons[0]->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleLabTabButtonsClicked); }
	if (LabTabButtons.IsValidIndex(1) && IsValid(LabTabButtons[1])) { LabTabButtons[1]->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleLabTabBarsClicked); }
	if (LabTabButtons.IsValidIndex(2) && IsValid(LabTabButtons[2])) { LabTabButtons[2]->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleLabTabCardsClicked); }
	if (LabTabButtons.IsValidIndex(3) && IsValid(LabTabButtons[3])) { LabTabButtons[3]->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleLabTabMotionClicked); }
	if (LabTabButtons.IsValidIndex(4) && IsValid(LabTabButtons[4])) { LabTabButtons[4]->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleLabTabLayoutClicked); }

	if (IsValid(BtnTestDamageFlashRef)) { BtnTestDamageFlashRef->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleTestDamageClicked); }
	if (IsValid(BtnAnimateBarsRef)) { BtnAnimateBarsRef->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleAnimateBarsClicked); }
	if (IsValid(BtnMotionSlowRef)) { BtnMotionSlowRef->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleMotionSlowClicked); }
	if (IsValid(BtnMotionNormalRef)) { BtnMotionNormalRef->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleMotionNormalClicked); }
	if (IsValid(BtnMotionFastRef)) { BtnMotionFastRef->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleMotionFastClicked); }
	if (IsValid(BtnMotionPauseRef)) { BtnMotionPauseRef->OnClicked.RemoveDynamic(this, &UUIForgeShowcaseWidget::HandleMotionPauseClicked); }

	if (IsValid(Controller))
	{
		Controller->Unbind();
		Controller = nullptr;
	}

	for (TPair<FName, float>& FlashPair : BarSimulatedFlashes)
	{
		FlashPair.Value = 0.0f;
	}

	Super::NativeDestruct();
}

void UUIForgeShowcaseWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const float ClampedDelta = FMath::Clamp(InDeltaTime, 0.0f, 0.05f);
	const bool bHasActiveTheme = IsValid(Controller) && IsValid(Controller->GetActiveTheme());

	for (TPair<FName, float>& FlashPair : BarSimulatedFlashes)
	{
		if (FlashPair.Value <= KINDA_SMALL_NUMBER)
		{
			continue;
		}

		FlashPair.Value = FMath::FInterpTo(FlashPair.Value, 0.0f, ClampedDelta, 6.0f);
		if (FlashPair.Value < 0.005f)
		{
			FlashPair.Value = 0.0f;
		}

		if (!bHasActiveTheme)
		{
			if (TObjectPtr<UProgressBar>* BarPtr = BarWidgets.Find(FlashPair.Key))
			{
				if (IsValid(*BarPtr))
				{
					const FLinearColor BaseColor = BarBaseColors.FindRef(FlashPair.Key);
					const FLinearColor FlashColor(1.0f, 0.95f, 0.85f, 1.0f);
					(*BarPtr)->SetFillColorAndOpacity(FMath::Lerp(BaseColor, FlashColor, FMath::Clamp(FlashPair.Value, 0.0f, 1.0f)));
				}
			}
		}
	}
}

void UUIForgeShowcaseWidget::SelectShowcaseTab(int32 TabIndex)
{
	ActiveTabIndex = FMath::Clamp(TabIndex, 0, 4);

	if (IsValid(ShowcaseTabSwitcher))
	{
		ShowcaseTabSwitcher->SetActiveWidgetIndex(ActiveTabIndex);
	}

	const bool bHasActiveTheme = IsValid(Controller) && IsValid(Controller->GetActiveTheme());
	for (int32 Idx = 0; Idx < 5; ++Idx)
	{
		const bool bIsActive = (Idx == ActiveTabIndex);
		if (IsValid(Controller))
		{
			Controller->SetElementActiveState(UIForgeShowcasePrivate::TabButtonNames[Idx], bIsActive);
		}

		if (!bHasActiveTheme && LabTabButtons.IsValidIndex(Idx) && IsValid(LabTabButtons[Idx]))
		{
			LabTabButtons[Idx]->SetBackgroundColor(bIsActive
				? FLinearColor(0.16f, 0.62f, 0.94f, 1.0f)
				: FLinearColor(0.14f, 0.18f, 0.28f, 1.0f));
		}
	}

	RefreshHeaderReadouts();
}

void UUIForgeShowcaseWidget::SelectThemeByIndex(int32 ThemeIndex)
{
	ActiveThemeIndex = FMath::Clamp(ThemeIndex, 0, 6);

	UUIForgeThemeDataAsset* SelectedTheme = nullptr;
	switch (ActiveThemeIndex)
	{
	case 0: SelectedTheme = PrimaryTheme.Get(); break;
	case 1: SelectedTheme = AlternateTheme.Get(); break;
	case 2: SelectedTheme = ThemeInfernoWave.Get(); break;
	case 3: SelectedTheme = ThemeRoyalMythic.Get(); break;
	case 4: SelectedTheme = ThemeFantasyRPG.Get(); break;
	case 5: SelectedTheme = ThemeArcadeFighter.Get(); break;
	case 6: SelectedTheme = ThemePureSprites9Slice.Get(); break;
	default: SelectedTheme = PrimaryTheme.Get(); break;
	}

	if (IsValid(Controller))
	{
		Controller->SwapTheme(SelectedTheme);
	}
	else if (IsValid(SelectedTheme))
	{
		Controller = UUIForgeBlueprintLibrary::ApplyUIForgeTheme(this, SelectedTheme, true);
	}

	SyncControllerToShowcaseState();
}

void UUIForgeShowcaseWidget::UpdateAllBarReadouts()
{
	struct FBarValue
	{
		FName Name;
		float Value;
	};

	const FBarValue Values[6] =
	{
		{ TEXT("Bar_LiquidHP"),          LiquidHP },
		{ TEXT("Bar_ShieldEnergy"),      ShieldEnergy },
		{ TEXT("Bar_PlasmaMana"),        PlasmaMana },
		{ TEXT("Bar_XPShimmer"),         XPShimmer },
		{ TEXT("Ring_UltimateCooldown"), UltimateCooldown },
		{ TEXT("Ring_DashCooldown"),     DashCooldown }
	};

	for (const FBarValue& Entry : Values)
	{
		if (TObjectPtr<UTextBlock>* PctTextPtr = BarPercentTexts.Find(Entry.Name))
		{
			if (IsValid(*PctTextPtr))
			{
				(*PctTextPtr)->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Entry.Value * 100.0f))));
			}
		}
	}
}

void UUIForgeShowcaseWidget::ApplyGlobalMotionSpeed(float SpeedMultiplier, bool bEnableAnim)
{
	CurrentMotionSpeed = FMath::Clamp(SpeedMultiplier, 0.0f, 4.0f);
	bMotionPaused = !bEnableAnim;

	if (IsValid(Controller))
	{
		const float EffectiveSpeed = bMotionPaused ? 0.0f : CurrentMotionSpeed;
		const float AnimFlag = bMotionPaused ? 0.0f : 1.0f;
		for (const FName& ElemName : RegisteredLabNames)
		{
			Controller->SetElementMaterialScalar(ElemName, TEXT("AnimSpeed"), EffectiveSpeed);
			Controller->SetElementMaterialScalar(ElemName, TEXT("bEnableAnim"), AnimFlag);
		}
	}

	if (IsValid(SpeedButtonLabel))
	{
		const FString LabelStr = bMotionPaused
			? TEXT("SPEED: PAUSED")
			: FString::Printf(TEXT("SPEED: %.1fx"), CurrentMotionSpeed);
		SpeedButtonLabel->SetText(FText::FromString(LabelStr));
	}

	RefreshHeaderReadouts();
}

void UUIForgeShowcaseWidget::RefreshHeaderReadouts()
{
	if (!IsValid(ActiveThemeStatusText))
	{
		return;
	}

	const UUIForgeThemeDataAsset* ActiveThemeObj = IsValid(Controller) ? Controller->GetActiveTheme() : nullptr;
	const FString FallbackName = (ActiveThemeIndex >= 0 && ActiveThemeIndex < UE_ARRAY_COUNT(UIForgeShowcasePrivate::ThemeDisplayNames))
		? FString::Printf(TEXT("%s (Preview)"), UIForgeShowcasePrivate::ThemeDisplayNames[ActiveThemeIndex])
		: FString(TEXT("None"));
	const FString ThemeName = IsValid(ActiveThemeObj)
		? ActiveThemeObj->GetName()
		: FallbackName;

	const FString SpeedStr = bMotionPaused
		? TEXT("PAUSED")
		: FString::Printf(TEXT("%.1fx"), CurrentMotionSpeed);

	ActiveThemeStatusText->SetText(FText::FromString(FString::Printf(
		TEXT("Active Theme: %s  |  Motion: %s  |  Tab: %s"),
		*ThemeName,
		*SpeedStr,
		UIForgeShowcasePrivate::TabLabels[ActiveTabIndex])));
}

void UUIForgeShowcaseWidget::HandleThemeNeonClicked()    { SelectThemeByIndex(0); }
void UUIForgeShowcaseWidget::HandleThemeGlassClicked()   { SelectThemeByIndex(1); }
void UUIForgeShowcaseWidget::HandleThemeInfernoClicked() { SelectThemeByIndex(2); }
void UUIForgeShowcaseWidget::HandleThemeMythicClicked()  { SelectThemeByIndex(3); }
void UUIForgeShowcaseWidget::HandleThemeFantasyClicked() { SelectThemeByIndex(4); }
void UUIForgeShowcaseWidget::HandleThemeArcadeClicked()  { SelectThemeByIndex(5); }
void UUIForgeShowcaseWidget::HandleThemeSpritesClicked() { SelectThemeByIndex(6); }

void UUIForgeShowcaseWidget::HandleGlobalSpeedClicked()
{
	if (bMotionPaused || CurrentMotionSpeed < 0.75f)
	{
		ApplyGlobalMotionSpeed(1.0f, true);
	}
	else if (CurrentMotionSpeed < 1.5f)
	{
		ApplyGlobalMotionSpeed(2.0f, true);
	}
	else
	{
		ApplyGlobalMotionSpeed(0.5f, true);
	}
}

void UUIForgeShowcaseWidget::HandleLabTabButtonsClicked() { SelectShowcaseTab(0); }
void UUIForgeShowcaseWidget::HandleLabTabBarsClicked()    { SelectShowcaseTab(1); }
void UUIForgeShowcaseWidget::HandleLabTabCardsClicked()   { SelectShowcaseTab(2); }
void UUIForgeShowcaseWidget::HandleLabTabMotionClicked()  { SelectShowcaseTab(3); }
void UUIForgeShowcaseWidget::HandleLabTabLayoutClicked()  { SelectShowcaseTab(4); }

void UUIForgeShowcaseWidget::HandleTestDamageClicked()
{
	LiquidHP = LiquidHP > 0.24f ? LiquidHP - 0.18f : 1.0f;
	ShieldEnergy = ShieldEnergy > 0.20f ? ShieldEnergy - 0.22f : 1.0f;

	if (IsValid(Controller))
	{
		Controller->SetBarProgress(TEXT("Bar_LiquidHP"), LiquidHP, 1.0f);
		Controller->SetBarProgress(TEXT("Bar_ShieldEnergy"), ShieldEnergy, 1.0f);
		Controller->SetBarProgress(TEXT("HUD_HealthBar"), LiquidHP, 1.0f);
	}

	BarSimulatedFlashes.FindOrAdd(TEXT("Bar_LiquidHP")) = 1.0f;
	BarSimulatedFlashes.FindOrAdd(TEXT("Bar_ShieldEnergy")) = 1.0f;
	UpdateAllBarReadouts();
}

void UUIForgeShowcaseWidget::HandleAnimateBarsClicked()
{
	LiquidHP = LiquidHP < 0.90f ? LiquidHP + 0.14f : 0.28f;
	ShieldEnergy = ShieldEnergy < 0.88f ? ShieldEnergy + 0.18f : 0.22f;
	PlasmaMana = PlasmaMana > 0.25f ? PlasmaMana - 0.16f : 0.96f;
	XPShimmer = XPShimmer < 0.86f ? XPShimmer + 0.19f : 0.15f;
	UltimateCooldown = UltimateCooldown < 0.88f ? UltimateCooldown + 0.15f : 0.20f;
	DashCooldown = DashCooldown < 0.85f ? DashCooldown + 0.21f : 0.18f;

	if (IsValid(Controller))
	{
		Controller->SetBarProgress(TEXT("Bar_LiquidHP"), LiquidHP, 0.0f);
		Controller->SetBarProgress(TEXT("Bar_ShieldEnergy"), ShieldEnergy, 0.0f);
		Controller->SetBarProgress(TEXT("Bar_PlasmaMana"), PlasmaMana, 0.0f);
		Controller->SetBarProgress(TEXT("Bar_XPShimmer"), XPShimmer, 0.0f);
		Controller->SetBarProgress(TEXT("HUD_HealthBar"), LiquidHP, 0.0f);
		Controller->SetBarProgress(TEXT("Ring_UltimateCooldown"), UltimateCooldown, 0.0f);
		Controller->SetBarProgress(TEXT("Ring_DashCooldown"), DashCooldown, 0.0f);
		Controller->SetBarProgress(TEXT("FX_LiquidWave"), 0.65f, 0.0f);
		for (int32 Idx = 0; Idx < UE_ARRAY_COUNT(UIForgeShowcasePrivate::ThemeButtonNames); ++Idx)
		{
			Controller->SetElementActiveState(UIForgeShowcasePrivate::ThemeButtonNames[Idx], ActiveThemeIndex == Idx);
		}
	}

	UpdateAllBarReadouts();
}

void UUIForgeShowcaseWidget::HandleMotionSlowClicked()   { ApplyGlobalMotionSpeed(0.5f, true); }
void UUIForgeShowcaseWidget::HandleMotionNormalClicked() { ApplyGlobalMotionSpeed(1.0f, true); }
void UUIForgeShowcaseWidget::HandleMotionFastClicked()   { ApplyGlobalMotionSpeed(2.0f, true); }
void UUIForgeShowcaseWidget::HandleMotionPauseClicked()  { ApplyGlobalMotionSpeed(CurrentMotionSpeed, false); }
