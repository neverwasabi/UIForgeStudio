// Open-source under the MIT License. See LICENSE.

#include "SUIForgeStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Framework/Text/TextLayout.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateColor.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace UIForgeStylePrivate
{
	FLinearColor Hex(const TCHAR* HexStr, float Alpha = 1.0f)
	{
		FColor C = FColor::FromHex(HexStr);
		FLinearColor LC(C);
		LC.A = Alpha;
		return LC;
	}

	static bool GbLightTheme = false;

	struct FPersistentStyleCache
	{
		FSlateRoundedBoxBrush Panel;
		FSlateRoundedBoxBrush Card;
		FSlateRoundedBoxBrush CardHighlight;
		FSlateRoundedBoxBrush DarkWell;
		FSlateRoundedBoxBrush Pill;

		FButtonStyle DefaultBtn;
		FButtonStyle CyanBtn;
		FButtonStyle AmberBtn;
		FButtonStyle GreenBtn;
		FButtonStyle DangerBtn;
		FButtonStyle TabBtn;
		FButtonStyle GhostBtn;

		FPersistentStyleCache()
			: Panel(Hex(TEXT("1B1B18")), 6.0f, Hex(TEXT("383832")), 1.0f)
			, Card(Hex(TEXT("232320")), 8.0f, Hex(TEXT("383832")), 1.0f)
			, CardHighlight(Hex(TEXT("2C2724")), 8.0f, Hex(TEXT("E85D3F"), 0.85f), 1.6f)
			, DarkWell(Hex(TEXT("161614")), 6.0f, Hex(TEXT("2C2C27")), 1.0f)
			, Pill(Hex(TEXT("232320")), 12.0f, Hex(TEXT("383832")), 1.0f)
		{
			Rebuild(GbLightTheme);
		}

		void Rebuild(bool bLight)
		{
			// Soft matte "Daylight Linen" light palette (zero pure-white glare) + warm "Obsidian Studio" dark palette.
			const FLinearColor PanelFill = bLight ? Hex(TEXT("DBD7CE")) : Hex(TEXT("1B1B18"));
			const FLinearColor CardFill  = bLight ? Hex(TEXT("E4E0D8")) : Hex(TEXT("232320"));
			const FLinearColor WellFill  = bLight ? Hex(TEXT("CEC9BF")) : Hex(TEXT("161614"));
			const FLinearColor BorderCol = bLight ? Hex(TEXT("A9A397")) : Hex(TEXT("383832"));
			const FLinearColor Vermilion = bLight ? Hex(TEXT("C4462D")) : Hex(TEXT("E85D3F"));
			const FLinearColor Brass     = bLight ? Hex(TEXT("9B6F1F")) : Hex(TEXT("D4A84F"));
			const FLinearColor Sage      = bLight ? Hex(TEXT("296E45")) : Hex(TEXT("5FA777"));
			const FLinearColor Danger    = bLight ? Hex(TEXT("B0312C")) : Hex(TEXT("DC4C46"));
			const FLinearColor CardHiBg  = bLight ? Hex(TEXT("E9DDD8")) : Hex(TEXT("2C2724"));
			const FLinearColor InkText   = Hex(TEXT("1F1D1A"));
			const FLinearColor OnAccent  = Hex(TEXT("FAF9F5"));

			// Mutate cached brushes in place so any existing raw pointers remain valid forever.
			Panel         = FSlateRoundedBoxBrush(PanelFill, 6.0f, BorderCol, 1.0f);
			Card          = FSlateRoundedBoxBrush(CardFill,  8.0f, BorderCol, 1.0f);
			CardHighlight = FSlateRoundedBoxBrush(CardHiBg,  8.0f, FLinearColor(Vermilion.R, Vermilion.G, Vermilion.B, 0.85f), 1.6f);
			DarkWell      = FSlateRoundedBoxBrush(WellFill,  6.0f, BorderCol, 1.0f);
			Pill          = FSlateRoundedBoxBrush(CardFill, 12.0f, BorderCol, 1.0f);

			auto InitBtn = [](FButtonStyle& OutStyle, const FLinearColor& Base, const FLinearColor& Hover, const FLinearColor& Press, const FLinearColor& Border, const FLinearColor& Fg, float Radius = 6.0f)
			{
				OutStyle = FAppStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
				OutStyle.SetNormal(FSlateRoundedBoxBrush(Base, Radius, Border, 1.0f));
				OutStyle.SetHovered(FSlateRoundedBoxBrush(Hover, Radius, FLinearColor(FMath::Clamp(Border.R * 1.15f, 0.0f, 1.0f), FMath::Clamp(Border.G * 1.15f, 0.0f, 1.0f), FMath::Clamp(Border.B * 1.15f, 0.0f, 1.0f), Border.A), 1.0f));
				OutStyle.SetPressed(FSlateRoundedBoxBrush(Press, Radius, Border, 1.0f));
				OutStyle.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(Base.R, Base.G, Base.B, Base.A * 0.45f), Radius, FLinearColor(Border.R, Border.G, Border.B, Border.A * 0.30f), 1.0f));
				OutStyle.SetNormalForeground(FSlateColor(Fg));
				OutStyle.SetHoveredForeground(FSlateColor(Fg));
				OutStyle.SetPressedForeground(FSlateColor(Fg));
				OutStyle.SetDisabledForeground(FSlateColor(FLinearColor(Fg.R, Fg.G, Fg.B, 0.45f)));
				OutStyle.SetNormalPadding(FMargin(10.0f, 5.0f));
				OutStyle.SetPressedPadding(FMargin(10.0f, 6.0f, 10.0f, 4.0f));
			};

			if (bLight)
			{
				InitBtn(DefaultBtn, Hex(TEXT("D3CEC3")), Hex(TEXT("C7C2B6")), Hex(TEXT("BBB5A8")), Hex(TEXT("9D978A")), InkText);
				InitBtn(CyanBtn,    Hex(TEXT("C4462D")), Hex(TEXT("D3563C")), Hex(TEXT("A93B25")), Hex(TEXT("9C3520"), 0.95f), OnAccent);
				InitBtn(AmberBtn,   Hex(TEXT("9B6F1F")), Hex(TEXT("B0802A")), Hex(TEXT("835D19")), Hex(TEXT("7B5717"), 0.95f), OnAccent);
				InitBtn(GreenBtn,   Hex(TEXT("296E45")), Hex(TEXT("328252")), Hex(TEXT("205937")), Hex(TEXT("1E5232"), 0.95f), OnAccent);
				InitBtn(DangerBtn,  Hex(TEXT("B0312C")), Hex(TEXT("C23E38")), Hex(TEXT("962824")), Hex(TEXT("8C2420"), 0.95f), OnAccent);
				InitBtn(TabBtn,     Hex(TEXT("DBD7CE"), 0.0f), Hex(TEXT("CFCBC2"), 0.90f), Hex(TEXT("E4E0D8"), 1.0f), Hex(TEXT("A9A397"), 0.0f), InkText, 4.0f);
				InitBtn(GhostBtn,   FLinearColor::Transparent, Hex(TEXT("CFCBC2"), 0.85f), Hex(TEXT("C2BDB2"), 0.90f), FLinearColor::Transparent, InkText, 5.0f);
			}
			else
			{
				const FLinearColor DarkFg = Hex(TEXT("ECEAE4"));
				InitBtn(DefaultBtn, Hex(TEXT("292924")), Hex(TEXT("34342E")), Hex(TEXT("1F1F1B")), Hex(TEXT("44443C")), DarkFg);
				InitBtn(CyanBtn,    Hex(TEXT("C44B32")), Hex(TEXT("E85D3F")), Hex(TEXT("A83D27")), FLinearColor(Vermilion.R, Vermilion.G, Vermilion.B, 0.92f), OnAccent);
				InitBtn(AmberBtn,   Hex(TEXT("B38A3B")), Hex(TEXT("D4A84F")), Hex(TEXT("96722E")), FLinearColor(Brass.R, Brass.G, Brass.B, 0.92f), OnAccent);
				InitBtn(GreenBtn,   Hex(TEXT("376949")), Hex(TEXT("47845D")), Hex(TEXT("2A5238")), FLinearColor(Sage.R, Sage.G, Sage.B, 0.88f), OnAccent);
				InitBtn(DangerBtn,  Hex(TEXT("7E2A27")), Hex(TEXT("A63632")), Hex(TEXT("61201D")), FLinearColor(Danger.R, Danger.G, Danger.B, 0.88f), OnAccent);
				InitBtn(TabBtn,     Hex(TEXT("1B1B18"), 0.0f), Hex(TEXT("2C2C27"), 0.90f), Hex(TEXT("232320"), 1.0f), Hex(TEXT("383832"), 0.0f), DarkFg, 4.0f);
				InitBtn(GhostBtn,   FLinearColor::Transparent, Hex(TEXT("2C2C27"), 0.85f), Hex(TEXT("1E1E1A"), 0.90f), FLinearColor::Transparent, DarkFg, 5.0f);
			}
		}
	};

	FPersistentStyleCache& GetCache()
	{
		static FPersistentStyleCache Cache;
		return Cache;
	}
}

void FUIForgeStyle::SetLightTheme(bool bInLight)
{
	ensure(IsInGameThread());
	UIForgeStylePrivate::GbLightTheme = bInLight;
	UIForgeStylePrivate::GetCache().Rebuild(bInLight);
}

bool FUIForgeStyle::IsLightTheme()
{
	return UIForgeStylePrivate::GbLightTheme;
}

FLinearColor FUIForgeStyle::BgDark()          { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("CFCBC2")) : UIForgeStylePrivate::Hex(TEXT("161614")); }
FLinearColor FUIForgeStyle::PanelBg()         { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("DBD7CE")) : UIForgeStylePrivate::Hex(TEXT("1B1B18")); }
FLinearColor FUIForgeStyle::CardBg()          { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("E4E0D8")) : UIForgeStylePrivate::Hex(TEXT("232320")); }
FLinearColor FUIForgeStyle::CardHover()       { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("EAE6DF")) : UIForgeStylePrivate::Hex(TEXT("2C2C27")); }
FLinearColor FUIForgeStyle::BorderSteel()     { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("A9A397")) : UIForgeStylePrivate::Hex(TEXT("383832")); }
FLinearColor FUIForgeStyle::AccentCyan()      { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("C4462D")) : UIForgeStylePrivate::Hex(TEXT("E85D3F")); }
FLinearColor FUIForgeStyle::AccentPrimary()   { return AccentCyan(); }
FLinearColor FUIForgeStyle::AccentAmber()     { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("9B6F1F")) : UIForgeStylePrivate::Hex(TEXT("D4A84F")); }
FLinearColor FUIForgeStyle::AccentSecondary() { return AccentAmber(); }
FLinearColor FUIForgeStyle::StatusGreen()     { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("296E45")) : UIForgeStylePrivate::Hex(TEXT("5FA777")); }
FLinearColor FUIForgeStyle::StatusWarn()      { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("9E670E")) : UIForgeStylePrivate::Hex(TEXT("D99B3A")); }
FLinearColor FUIForgeStyle::StatusDanger()    { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("B0312C")) : UIForgeStylePrivate::Hex(TEXT("DC4C46")); }
FLinearColor FUIForgeStyle::TextPrimary()     { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("1F1D1A")) : UIForgeStylePrivate::Hex(TEXT("ECEAE4")); }
FLinearColor FUIForgeStyle::TextMuted()       { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("4E4A42")) : UIForgeStylePrivate::Hex(TEXT("9E9A90")); }
FLinearColor FUIForgeStyle::TextOnAccent()    { return UIForgeStylePrivate::Hex(TEXT("FAF9F5")); }

FLinearColor FUIForgeStyle::CanvasBackdrop()  { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("BDB8AD")) : UIForgeStylePrivate::Hex(TEXT("10100E")); }
FLinearColor FUIForgeStyle::GridLineColor()   { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("A9A397"), 0.72f) : UIForgeStylePrivate::Hex(TEXT("383832"), 0.55f); }
FLinearColor FUIForgeStyle::RulerBgColor()    { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("D2CEC4")) : UIForgeStylePrivate::Hex(TEXT("131311")); }
FLinearColor FUIForgeStyle::GuideVColor()     { return AccentPrimary(); }
FLinearColor FUIForgeStyle::GuideHColor()     { return AccentSecondary(); }

const FSlateBrush* FUIForgeStyle::PanelBrush()         { return &UIForgeStylePrivate::GetCache().Panel; }
const FSlateBrush* FUIForgeStyle::CardBrush()          { return &UIForgeStylePrivate::GetCache().Card; }
const FSlateBrush* FUIForgeStyle::CardHighlightBrush() { return &UIForgeStylePrivate::GetCache().CardHighlight; }
const FSlateBrush* FUIForgeStyle::DarkWellBrush()      { return &UIForgeStylePrivate::GetCache().DarkWell; }
const FSlateBrush* FUIForgeStyle::PillBrush()          { return &UIForgeStylePrivate::GetCache().Pill; }
const FSlateBrush* FUIForgeStyle::SolidWhiteBrush()    { return FCoreStyle::Get().GetBrush("GenericWhiteBox"); }

const FButtonStyle& FUIForgeStyle::DefaultButtonStyle() { return UIForgeStylePrivate::GetCache().DefaultBtn; }
const FButtonStyle& FUIForgeStyle::CyanButtonStyle()    { return UIForgeStylePrivate::GetCache().CyanBtn; }
const FButtonStyle& FUIForgeStyle::AmberButtonStyle()   { return UIForgeStylePrivate::GetCache().AmberBtn; }
const FButtonStyle& FUIForgeStyle::GreenButtonStyle()   { return UIForgeStylePrivate::GetCache().GreenBtn; }
const FButtonStyle& FUIForgeStyle::DangerButtonStyle()  { return UIForgeStylePrivate::GetCache().DangerBtn; }
const FButtonStyle& FUIForgeStyle::TabButtonStyle()     { return UIForgeStylePrivate::GetCache().TabBtn; }
const FButtonStyle& FUIForgeStyle::GhostButtonStyle()   { return UIForgeStylePrivate::GetCache().GhostBtn; }

TSharedRef<SWidget> FUIForgeStyle::MakeBadgePill(
	const FText& Label,
	const FLinearColor& BgColor,
	const FLinearColor& TextColor,
	const FLinearColor& BorderColor,
	int32 FontSize)
{
	return SNew(SBorder)
		.BorderImage(SolidWhiteBrush())
		.BorderBackgroundColor(FSlateColor(BorderColor))
		.Padding(FMargin(1.0f))
		[
			SNew(SBorder)
			.BorderImage(SolidWhiteBrush())
			.BorderBackgroundColor(FSlateColor(BgColor))
			.Padding(FMargin(7.0f, 3.0f))
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", FMath::Clamp(FontSize, 9, 16)))
				.ColorAndOpacity(FSlateColor(TextColor))
			]
		];
}

TSharedRef<SWidget> FUIForgeStyle::MakeCard(
	TSharedRef<SWidget> Content,
	FMargin Padding,
	bool bHighlighted)
{
	return SNew(SBorder)
		.BorderImage(bHighlighted ? CardHighlightBrush() : CardBrush())
		.ForegroundColor(FSlateColor(TextPrimary()))
		.Padding(Padding)
		[
			Content
		];
}

TSharedRef<SWidget> FUIForgeStyle::MakeSectionTitle(const FText& Title, const FLinearColor& AccentColor, int32 FontSize)
{
	const bool bUseDefaultAccent = (AccentColor.R < 0.0f);
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(0.0f, 0.0f, 7.0f, 0.0f)
		[
			SNew(SBox)
			.WidthOverride(3.5f)
			.HeightOverride(14.0f)
			[
				SNew(SBorder)
				.BorderImage(SolidWhiteBrush())
				.BorderBackgroundColor_Lambda([bUseDefaultAccent, AccentColor]()
				{
					return FSlateColor(bUseDefaultAccent ? AccentPrimary() : AccentColor);
				})
			]
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(Title)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", FMath::Clamp(FontSize, 10, 16)))
			.ColorAndOpacity_Lambda([]()
			{
				return FSlateColor(TextPrimary());
			})
		];
}

TSharedRef<SWidget> FUIForgeStyle::MakeActionButton(
	const FText& Label,
	const FButtonStyle& Style,
	const FLinearColor& TextColor,
	FOnClicked OnClicked,
	TAttribute<bool> IsEnabled,
	FMargin Padding,
	int32 FontSize,
	const FText& ToolTipText)
{
	return SNew(SButton)
		.ButtonStyle(&Style)
		.ContentPadding(Padding)
		.IsEnabled(IsEnabled)
		.ToolTipText(ToolTipText)
		.OnClicked(OnClicked)
		[
			SNew(STextBlock)
			.Text(Label)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", FMath::Clamp(FontSize, 9, 16)))
			.ColorAndOpacity(FSlateColor(TextColor))
		];
}

TSharedRef<SWidget> FUIForgeStyle::MakeDrawerTabButton(
	const FText& Label,
	TAttribute<bool> IsActive,
	FOnClicked OnClicked)
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(SButton)
			.ButtonStyle(&TabButtonStyle())
			.ContentPadding(FMargin(6.0f, 7.0f, 6.0f, 5.0f))
			.OnClicked(OnClicked)
			.HAlign(HAlign_Center)
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity_Lambda([IsActive]()
				{
					return FSlateColor(IsActive.Get() ? AccentCyan() : TextMuted());
				})
			]
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(SBox)
			.HeightOverride(2.5f)
			[
				SNew(SBorder)
				.BorderImage(SolidWhiteBrush())
				.BorderBackgroundColor_Lambda([IsActive]()
				{
					return FSlateColor(IsActive.Get() ? AccentCyan() : FLinearColor::Transparent);
				})
			]
		];
}

TSharedRef<SWidget> FUIForgeStyle::MakeInfoBadge(const FText& ToolTipText)
{
	return SNew(SBox)
		.WidthOverride(16.0f)
		.HeightOverride(16.0f)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.ToolTipText(ToolTipText)
		[
			SNew(SBorder)
			.BorderImage(PillBrush())
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.Padding(FMargin(0.0f))
			[
				SNew(STextBlock)
				.Text(FText::FromString(TEXT("i")))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.Justification(ETextJustify::Center)
				.ColorAndOpacity_Lambda([]()
				{
					return FSlateColor(TextMuted());
				})
			]
		];
}
