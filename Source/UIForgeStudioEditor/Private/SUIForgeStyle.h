// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Framework/SlateDelegates.h"
#include "Layout/Margin.h"
#include "Math/Color.h"
#include "Misc/Attribute.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SWidget.h"

/**
 * Centralized UI Forge Studio v2.9.0 visual style palette and reusable Slate widget builders.
 * Hardware/editorial drafting palette with live Dark ("Obsidian Studio") / Light ("Drafting Paper") switching.
 */
struct FUIForgeStyle
{
	// Theme mode switching (rebuilds cached brushes/styles in place — pointers stay valid)
	static void SetLightTheme(bool bInLight);
	static bool IsLightTheme();

	// Palette
	static FLinearColor BgDark();          // #161614 dark / #E9E6DE light
	static FLinearColor PanelBg();         // #1B1B18 dark / #F4F2EC light
	static FLinearColor CardBg();          // #232320 dark / #FFFFFF light
	static FLinearColor CardHover();       // #2C2C27 dark / #EFECE4 light
	static FLinearColor BorderSteel();     // #383832 dark / #CFCAC0 light
	static FLinearColor AccentCyan();      // Signal Vermilion #E85D3F dark / #D94E32 light
	static FLinearColor AccentPrimary();   // Alias for AccentCyan()
	static FLinearColor AccentAmber();     // Burnished Brass #D4A84F dark / #B4842B light
	static FLinearColor AccentSecondary(); // Alias for AccentAmber()
	static FLinearColor StatusGreen();     // #5FA777 dark / #2E7D4F light
	static FLinearColor StatusWarn();      // #D99B3A dark / #B87A14 light
	static FLinearColor StatusDanger();    // #DC4C46 dark / #C63732 light
	static FLinearColor TextPrimary();     // #ECEAE4 dark / #1C1B18 light
	static FLinearColor TextMuted();       // #9E9A90 dark / #656159 light
	static FLinearColor TextOnAccent();    // #FAF9F5 on vermilion

	// Canvas overlay & drafting surface colors
	static FLinearColor CanvasBackdrop();  // #10100E dark / #DCD8CE light
	static FLinearColor GridLineColor();
	static FLinearColor RulerBgColor();
	static FLinearColor GuideVColor();
	static FLinearColor GuideHColor();

	// Persistent rounded box brushes (never return dangling stack pointers)
	static const FSlateBrush* PanelBrush();
	static const FSlateBrush* CardBrush();
	static const FSlateBrush* CardHighlightBrush();
	static const FSlateBrush* DarkWellBrush();
	static const FSlateBrush* PillBrush();
	static const FSlateBrush* SolidWhiteBrush();

	// Persistent button styles
	static const FButtonStyle& DefaultButtonStyle();
	static const FButtonStyle& CyanButtonStyle();
	static const FButtonStyle& AmberButtonStyle();
	static const FButtonStyle& GreenButtonStyle();
	static const FButtonStyle& DangerButtonStyle();
	static const FButtonStyle& TabButtonStyle();
	static const FButtonStyle& GhostButtonStyle();

	// Helper widget builders (minimum 9pt bold badges, 10pt body, 12pt section titles)
	static TSharedRef<SWidget> MakeBadgePill(
		const FText& Label,
		const FLinearColor& BgColor,
		const FLinearColor& TextColor,
		const FLinearColor& BorderColor = FLinearColor(1.0f, 1.0f, 1.0f, 0.16f),
		int32 FontSize = 9);

	static TSharedRef<SWidget> MakeCard(
		TSharedRef<SWidget> Content,
		FMargin Padding = FMargin(12.0f, 10.0f),
		bool bHighlighted = false);

	static TSharedRef<SWidget> MakeSectionTitle(
		const FText& Title,
		const FLinearColor& AccentColor = FLinearColor(-1.0f, 0.0f, 0.0f, 0.0f),
		int32 FontSize = 11);

	static TSharedRef<SWidget> MakeActionButton(
		const FText& Label,
		const FButtonStyle& Style,
		const FLinearColor& TextColor,
		FOnClicked OnClicked,
		TAttribute<bool> IsEnabled = true,
		FMargin Padding = FMargin(10.0f, 6.0f),
		int32 FontSize = 10,
		const FText& ToolTipText = FText::GetEmpty());

	static TSharedRef<SWidget> MakeDrawerTabButton(
		const FText& Label,
		TAttribute<bool> IsActive,
		FOnClicked OnClicked);

	/** Compact 16x16 hover help badge ("i") displaying an actionable tooltip in both Dark and Light modes. */
	static TSharedRef<SWidget> MakeInfoBadge(const FText& ToolTipText);
};
