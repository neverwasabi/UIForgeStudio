// Open-source under the MIT License. See LICENSE.

#include "SUIForgeStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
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
			const FLinearColor PanelFill = bLight ? Hex(TEXT("F4F2EC")) : Hex(TEXT("1B1B18"));
			const FLinearColor CardFill  = bLight ? Hex(TEXT("FFFFFF")) : Hex(TEXT("232320"));
			const FLinearColor WellFill  = bLight ? Hex(TEXT("E9E6DE")) : Hex(TEXT("161614"));
			const FLinearColor BorderCol = bLight ? Hex(TEXT("CFCAC0")) : Hex(TEXT("383832"));
			const FLinearColor Vermilion = bLight ? Hex(TEXT("D94E32")) : Hex(TEXT("E85D3F"));
			const FLinearColor Brass     = bLight ? Hex(TEXT("B4842B")) : Hex(TEXT("D4A84F"));
			const FLinearColor Sage      = bLight ? Hex(TEXT("2E7D4F")) : Hex(TEXT("5FA777"));
			const FLinearColor Danger    = bLight ? Hex(TEXT("C63732")) : Hex(TEXT("DC4C46"));
			const FLinearColor CardHiBg  = bLight ? Hex(TEXT("FDF4F1")) : Hex(TEXT("2C2724"));

			// Mutate cached brushes in place so any existing raw pointers remain valid forever.
			Panel         = FSlateRoundedBoxBrush(PanelFill, 6.0f, BorderCol, 1.0f);
			Card          = FSlateRoundedBoxBrush(CardFill,  8.0f, BorderCol, 1.0f);
			CardHighlight = FSlateRoundedBoxBrush(CardHiBg,  8.0f, FLinearColor(Vermilion.R, Vermilion.G, Vermilion.B, 0.85f), 1.6f);
			DarkWell      = FSlateRoundedBoxBrush(WellFill,  6.0f, BorderCol, 1.0f);
			Pill          = FSlateRoundedBoxBrush(CardFill, 12.0f, BorderCol, 1.0f);

			auto InitBtn = [](FButtonStyle& OutStyle, const FLinearColor& Base, const FLinearColor& Hover, const FLinearColor& Press, const FLinearColor& Border, float Radius = 6.0f)
			{
				OutStyle = FAppStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
				OutStyle.SetNormal(FSlateRoundedBoxBrush(Base, Radius, Border, 1.0f));
				OutStyle.SetHovered(FSlateRoundedBoxBrush(Hover, Radius, FLinearColor(FMath::Clamp(Border.R * 1.15f, 0.0f, 1.0f), FMath::Clamp(Border.G * 1.15f, 0.0f, 1.0f), FMath::Clamp(Border.B * 1.15f, 0.0f, 1.0f), Border.A), 1.0f));
				OutStyle.SetPressed(FSlateRoundedBoxBrush(Press, Radius, Border, 1.0f));
				OutStyle.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(Base.R, Base.G, Base.B, Base.A * 0.45f), Radius, FLinearColor(Border.R, Border.G, Border.B, Border.A * 0.30f), 1.0f));
				OutStyle.SetNormalPadding(FMargin(10.0f, 5.0f));
				OutStyle.SetPressedPadding(FMargin(10.0f, 6.0f, 10.0f, 4.0f));
			};

			if (bLight)
			{
				InitBtn(DefaultBtn, Hex(TEXT("EAE7DF")), Hex(TEXT("DFDCD2")), Hex(TEXT("D5D1C6")), Hex(TEXT("C3BEB2")));
				InitBtn(CyanBtn,    Hex(TEXT("D94E32")), Hex(TEXT("E26146")), Hex(TEXT("BE4229")), Hex(TEXT("B93E25"), 0.95f));
				InitBtn(AmberBtn,   Hex(TEXT("B4842B")), Hex(TEXT("C5953A")), Hex(TEXT("996F22")), Hex(TEXT("946B1E"), 0.95f));
				InitBtn(GreenBtn,   Hex(TEXT("2E7D4F")), Hex(TEXT("38915D")), Hex(TEXT("256640")), Hex(TEXT("23603C"), 0.95f));
				InitBtn(DangerBtn,  Hex(TEXT("C63732")), Hex(TEXT("D64540")), Hex(TEXT("A92E2A")), Hex(TEXT("9E2A26"), 0.95f));
				InitBtn(TabBtn,     Hex(TEXT("F4F2EC"), 0.0f), Hex(TEXT("E7E3D9"), 0.90f), Hex(TEXT("FFFFFF"), 1.0f), Hex(TEXT("CFCAC0"), 0.0f), 4.0f);
				InitBtn(GhostBtn,   FLinearColor::Transparent, Hex(TEXT("E7E3D9"), 0.85f), Hex(TEXT("DAD5C9"), 0.90f), FLinearColor::Transparent, 5.0f);
			}
			else
			{
				InitBtn(DefaultBtn, Hex(TEXT("292924")), Hex(TEXT("34342E")), Hex(TEXT("1F1F1B")), Hex(TEXT("44443C")));
				InitBtn(CyanBtn,    Hex(TEXT("C44B32")), Hex(TEXT("E85D3F")), Hex(TEXT("A83D27")), FLinearColor(Vermilion.R, Vermilion.G, Vermilion.B, 0.92f));
				InitBtn(AmberBtn,   Hex(TEXT("B38A3B")), Hex(TEXT("D4A84F")), Hex(TEXT("96722E")), FLinearColor(Brass.R, Brass.G, Brass.B, 0.92f));
				InitBtn(GreenBtn,   Hex(TEXT("376949")), Hex(TEXT("47845D")), Hex(TEXT("2A5238")), FLinearColor(Sage.R, Sage.G, Sage.B, 0.88f));
				InitBtn(DangerBtn,  Hex(TEXT("7E2A27")), Hex(TEXT("A63632")), Hex(TEXT("61201D")), FLinearColor(Danger.R, Danger.G, Danger.B, 0.88f));
				InitBtn(TabBtn,     Hex(TEXT("1B1B18"), 0.0f), Hex(TEXT("2C2C27"), 0.90f), Hex(TEXT("232320"), 1.0f), Hex(TEXT("383832"), 0.0f), 4.0f);
				InitBtn(GhostBtn,   FLinearColor::Transparent, Hex(TEXT("2C2C27"), 0.85f), Hex(TEXT("1E1E1A"), 0.90f), FLinearColor::Transparent, 5.0f);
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

FLinearColor FUIForgeStyle::BgDark()          { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("E9E6DE")) : UIForgeStylePrivate::Hex(TEXT("161614")); }
FLinearColor FUIForgeStyle::PanelBg()         { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("F4F2EC")) : UIForgeStylePrivate::Hex(TEXT("1B1B18")); }
FLinearColor FUIForgeStyle::CardBg()          { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("FFFFFF")) : UIForgeStylePrivate::Hex(TEXT("232320")); }
FLinearColor FUIForgeStyle::CardHover()       { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("EFECE4")) : UIForgeStylePrivate::Hex(TEXT("2C2C27")); }
FLinearColor FUIForgeStyle::BorderSteel()     { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("CFCAC0")) : UIForgeStylePrivate::Hex(TEXT("383832")); }
FLinearColor FUIForgeStyle::AccentCyan()      { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("D94E32")) : UIForgeStylePrivate::Hex(TEXT("E85D3F")); }
FLinearColor FUIForgeStyle::AccentPrimary()   { return AccentCyan(); }
FLinearColor FUIForgeStyle::AccentAmber()     { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("B4842B")) : UIForgeStylePrivate::Hex(TEXT("D4A84F")); }
FLinearColor FUIForgeStyle::AccentSecondary() { return AccentAmber(); }
FLinearColor FUIForgeStyle::StatusGreen()     { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("2E7D4F")) : UIForgeStylePrivate::Hex(TEXT("5FA777")); }
FLinearColor FUIForgeStyle::StatusWarn()      { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("B87A14")) : UIForgeStylePrivate::Hex(TEXT("D99B3A")); }
FLinearColor FUIForgeStyle::StatusDanger()    { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("C63732")) : UIForgeStylePrivate::Hex(TEXT("DC4C46")); }
FLinearColor FUIForgeStyle::TextPrimary()     { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("1C1B18")) : UIForgeStylePrivate::Hex(TEXT("ECEAE4")); }
FLinearColor FUIForgeStyle::TextMuted()       { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("656159")) : UIForgeStylePrivate::Hex(TEXT("9E9A90")); }
FLinearColor FUIForgeStyle::TextOnAccent()    { return UIForgeStylePrivate::Hex(TEXT("FAF9F5")); }

FLinearColor FUIForgeStyle::CanvasBackdrop()  { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("DCD8CE")) : UIForgeStylePrivate::Hex(TEXT("10100E")); }
FLinearColor FUIForgeStyle::GridLineColor()   { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("CFCAC0"), 0.72f) : UIForgeStylePrivate::Hex(TEXT("383832"), 0.55f); }
FLinearColor FUIForgeStyle::RulerBgColor()    { return UIForgeStylePrivate::GbLightTheme ? UIForgeStylePrivate::Hex(TEXT("E3E0D7")) : UIForgeStylePrivate::Hex(TEXT("131311")); }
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
