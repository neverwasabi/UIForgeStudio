// Open-source under the MIT License. See LICENSE.

#include "SUIForgeThemePreviewTab.h"
#include "AssetImportTask.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/AudioComponent.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableText.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/MultiLineEditableText.h"
#include "Components/MultiLineEditableTextBox.h"
#include "Components/Overlay.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/SafeZone.h"
#include "Components/SafeZoneSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/SpinBox.h"
#include "Components/TextBlock.h"
#include "Components/TextWidgetTypes.h"
#include "Components/VerticalBox.h"
#include "DesktopPlatformModule.h"
#include "DetailsViewArgs.h"
#include "Dom/JsonObject.h"
#include "Editor.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Factories/DataAssetFactory.h"
#include "Factories/FontFactory.h"
#include "Factories/TextureFactory.h"
#include "FileHelpers.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Commands/UIAction.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Framework/Notifications/NotificationManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "IAssetTools.h"
#include "IDesktopPlatform.h"
#include "IDetailsView.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/MessageDialog.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ObjectTools.h"
#include "PropertyCustomizationHelpers.h"
#include "PropertyEditorDelegates.h"
#include "PropertyEditorModule.h"
#include "Runtime/Launch/Resources/Version.h"
#include "ScopedTransaction.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Sound/SoundBase.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateTypes.h"
#include "SUIForgeStyle.h"
#include "Templates/UnrealTemplate.h"
#include "UIForgeBlueprintLibrary.h"
#include "UIForgeController.h"
#include "UIForgeEditorSettings.h"
#include "UIForgeMCPEditorSubsystem.h"
#include "UIForgePreviewCaptureLibrary.h"
#include "UIForgeShowcaseWidget.h"
#include "UIForgeTemplateWidget.h"
#include "UIForgeThemeDataAsset.h"
#include "UIForgeWidgetTreeHelper.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintFactory.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Widgets/Colors/SColorWheel.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SUIForgeThemePreviewTab"

namespace SUIForgeStudioPrivate
{
	struct FPromptChipIdea
	{
		const TCHAR* Label;
		const TCHAR* Prompt;
	};

	static const FPromptChipIdea MotionIdeaBank[] = {
		{ TEXT("Flag in Wind"),           TEXT("a Flag in the wind waving motion") },
		{ TEXT("Jelly Squish Pop"),       TEXT("a playful jelly squish and stretch pop") },
		{ TEXT("Neon Micro-Glitch"),      TEXT("a crisp neon micro-glitch jitter flicker") },
		{ TEXT("RPG Loot Levitate"),      TEXT("a gentle mythic RPG loot levitate shimmer bob") },
		{ TEXT("Boss Warning Slam"),      TEXT("a heavy boss warning slam impact shake") },
		{ TEXT("Vinyl Spin-In"),          TEXT("a retro vinyl record spin-in entrance") },
		{ TEXT("Wind-Chime Sway"),        TEXT("a delicate wind-chime pendulum sway") },
		{ TEXT("Zero-G Orbit"),           TEXT("a smooth zero-gravity floating orbit drift") },
		{ TEXT("Comic Impact Recoil"),    TEXT("a punchy comic book impact recoil snap") },
		{ TEXT("Slime Wobble"),           TEXT("a gooey slime wobble jiggle bounce") },
		{ TEXT("Arcade Coin Bounce"),     TEXT("a bright arcade coin bounce hop") },
		{ TEXT("Hologram Drop-In"),       TEXT("a sci-fi hologram drop-in scan settle") },
		{ TEXT("Elastic Rubber Snap"),    TEXT("an elastic rubber band snap spring") },
		{ TEXT("Cozy Breathing Card"),    TEXT("a cozy slow breathing card idle pulse") },
		{ TEXT("Heart-Pounding Alert"),   TEXT("an urgent heart-pounding double-beat alert pulse") },
		{ TEXT("Pirate Ship Rock"),       TEXT("a rolling pirate ship ocean wave rock") },
		{ TEXT("Buzzer Shake"),           TEXT("a rapid wrong-answer buzzer horizontal shake") },
		{ TEXT("Springy Tab Hop"),        TEXT("a springy UI tab hop settle animation") },
		{ TEXT("Ghostly Drift"),          TEXT("an eerie ghostly ethereal float drift") },
		{ TEXT("Laser Charge Hum"),       TEXT("a vibrating high-energy laser charge hum") },
		{ TEXT("Trophy Fanfare Pop"),     TEXT("a celebratory trophy fanfare triumph pop") },
		{ TEXT("Typewriter Nudge"),       TEXT("a crisp mechanical typewriter key nudge") },
		{ TEXT("Card Flip Tease"),        TEXT("a playful deck card flip tilt tease") },
		{ TEXT("5 Random Trendy Motions"),TEXT("5 random trendy UI motions for buttons and cards") }
	};

	static const FPromptChipIdea OverlayIdeaBank[] = {
		{ TEXT("Solar God Rays"),             TEXT("golden solar god rays aura radiating behind the widget") },
		{ TEXT("Winter Snowfall"),            TEXT("gentle winter snowfall frost shimmer border") },
		{ TEXT("Toxic Acid Pulse"),           TEXT("glowing toxic acid neon green pulse aura") },
		{ TEXT("Arcane Hex Shield"),          TEXT("mystical arcane violet hex shield energy barrier") },
		{ TEXT("Cyber Scanline Wipe"),        TEXT("cyberpunk cyan scanline wipe holographic sweep") },
		{ TEXT("Mythic Gold Halo"),           TEXT("radiant mythic gold championship halo glow") },
		{ TEXT("Comic Halftone Pop"),         TEXT("retro comic halftone dot burst overlay pop") },
		{ TEXT("Emerald Level-Up Ring"),      TEXT("vibrant emerald level-up energy ring pulse") },
		{ TEXT("Lava Ember Glow"),            TEXT("molten lava ember glowing heat aura") },
		{ TEXT("Hologram Wave Warp"),         TEXT("futuristic hologram wave warp scan shimmer") },
		{ TEXT("Frost Crystal Shimmer"),      TEXT("icy frost crystal sparkle edge shimmer") },
		{ TEXT("Arcade Checker Flash"),       TEXT("retro arcade racing checker flash sweep") },
		{ TEXT("Royal Velvet Shine"),         TEXT("regal royal purple velvet silk sheen sweep") },
		{ TEXT("Boss Danger Crimson"),        TEXT("ominous boss danger crimson warning pulse aura") },
		{ TEXT("Electric Mana Surge"),        TEXT("crackling electric blue mana surge energy rays") },
		{ TEXT("Starlight Dust Fall"),        TEXT("dreamy celestial starlight dust falling shimmer") },
		{ TEXT("Poison Radar Ping"),          TEXT("tactical poison emerald sonar radar ping ring") },
		{ TEXT("Holographic Prism Sweep"),    TEXT("iridescent holographic rainbow prism light sweep") },
		{ TEXT("Dungeon Torch Aura"),         TEXT("warm flickering dungeon torch amber glow aura") },
		{ TEXT("Cyberpunk Glitch Grid"),      TEXT("neon cyberpunk glitch digital grid overlay") },
		{ TEXT("Fairy Meadow Sparkle"),       TEXT("whimsical fairy meadow pastel sparkle dust") },
		{ TEXT("Championship Trophy Rays"),   TEXT("heroic championship gold trophy victory rays") },
		{ TEXT("Stealth Smoke Pulse"),        TEXT("subtle shadow stealth dark smoke pulse aura") },
		{ TEXT("5 Random Creative Overlays"), TEXT("5 random creative UI overlays and auras for buttons and panels") }
	};

	class SUIForgeEscapeCloseWrapper : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SUIForgeEscapeCloseWrapper) {}
			SLATE_DEFAULT_SLOT(FArguments, Content)
			SLATE_EVENT(FSimpleDelegate, OnEscape)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			OnEscape = InArgs._OnEscape;
			ChildSlot
			[
				InArgs._Content.Widget
			];
		}

		virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override
		{
			if (InKeyEvent.GetKey() == EKeys::Escape)
			{
				OnEscape.ExecuteIfBound();
				return FReply::Handled();
			}
			return SCompoundWidget::OnPreviewKeyDown(MyGeometry, InKeyEvent);
		}

	private:
		FSimpleDelegate OnEscape;
	};

	inline FString BuildAgentQueueNudgePrompt(const UUIForgeMCPEditorSubsystem* Sub)
	{
		const int32 Port = (Sub && Sub->GetBoundPort() > 0) ? Sub->GetBoundPort() : 19880;
		return FString::Printf(
			TEXT("Check my UI Forge Studio queue on 127.0.0.1:%d (uiforge_get_pending_requests) and generate matching motion & overlay presets for every queued widget."),
			Port);
	}

	static const TCHAR* DefaultShowcaseThemePath = TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_NeonCyber2026.DA_UIF_Theme_NeonCyber2026");
	static const TCHAR* DefaultShowcaseWidgetPath = TEXT("/UIForgeStudio/Demo/WBP_UIF_Showcase.WBP_UIF_Showcase_C");

	inline void SyncMissingWidgetGuids(UWidgetBlueprint* WBP)
	{
		FUIForgeWidgetTreeHelper::SyncMissingWidgetGuids(WBP);
	}

	inline void NotifyWidgetRemoved(UWidgetBlueprint* WBP, FName OldName)
	{
		FUIForgeWidgetTreeHelper::NotifyWidgetRemoved(WBP, OldName);
	}

	inline void NotifyWidgetRenamed(UWidgetBlueprint* WBP, FName OldName, FName NewName)
	{
		FUIForgeWidgetTreeHelper::NotifyWidgetRenamed(WBP, OldName, NewName);
	}

	struct FThemePresetDescriptor
	{
		const TCHAR* Name;
		const TCHAR* Path;
		EUIForgeGenrePack Genre;
		const TCHAR* Badge;
		FLinearColor Accent;
		bool bIsGameThemeAsset;
		bool bHasLinkedScreen;
		EUIForgeStudioMode LinkedScreenMode;
	};

	static const FThemePresetDescriptor AllThemes[] = {
		// Demo Swatches (11) — swap directly onto the active live canvas (read-only plugin demos)
		{ TEXT("Dark Fantasy Flame"),  TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_DarkFantasy_Flame.DA_UIF_Theme_DarkFantasy_Flame"), EUIForgeGenrePack::ActionRPG,     TEXT("MYTHIC"), FLinearColor(0.98f, 0.68f, 0.22f, 1.0f), false, false, EUIForgeStudioMode::MaterialLab },
		{ TEXT("Dark Fantasy Frost"),  TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_DarkFantasy_Frost.DA_UIF_Theme_DarkFantasy_Frost"), EUIForgeGenrePack::ActionRPG,     TEXT("EPIC"),   FLinearColor(0.36f, 0.85f, 1.0f, 1.0f),  false, false, EUIForgeStudioMode::MaterialLab },
		{ TEXT("Dark Fantasy Void"),   TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_DarkFantasy_Void.DA_UIF_Theme_DarkFantasy_Void"),   EUIForgeGenrePack::ActionRPG,     TEXT("MYTHIC"), FLinearColor(0.76f, 0.36f, 1.0f, 1.0f),  false, false, EUIForgeStudioMode::MaterialLab },
		{ TEXT("Neon Cyber 2026"),     TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_NeonCyber2026.DA_UIF_Theme_NeonCyber2026"),         EUIForgeGenrePack::SciFiHUD,      TEXT("EPIC"),   FLinearColor(0.13f, 0.83f, 0.93f, 1.0f), false, false, EUIForgeStudioMode::MaterialLab },
		{ TEXT("Liquid Glass"),        TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_LiquidGlass.DA_UIF_Theme_LiquidGlass"),             EUIForgeGenrePack::CozyInventory, TEXT("RARE"),   FLinearColor(0.42f, 0.78f, 1.0f, 1.0f),  false, false, EUIForgeStudioMode::MaterialLab },
		{ TEXT("Inferno Wave"),        TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_InfernoWave.DA_UIF_Theme_InfernoWave"),             EUIForgeGenrePack::ArcadeBrawler, TEXT("MYTHIC"), FLinearColor(0.96f, 0.45f, 0.09f, 1.0f), false, false, EUIForgeStudioMode::MaterialLab },
		{ TEXT("Royal Mythic"),        TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_RoyalMythic.DA_UIF_Theme_RoyalMythic"),             EUIForgeGenrePack::ActionRPG,     TEXT("MYTHIC"), FLinearColor(0.98f, 0.78f, 0.24f, 1.0f), false, false, EUIForgeStudioMode::MaterialLab },
		{ TEXT("Fantasy RPG"),         TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_FantasyRPG.DA_UIF_Theme_FantasyRPG"),               EUIForgeGenrePack::ActionRPG,     TEXT("EPIC"),   FLinearColor(0.90f, 0.65f, 0.16f, 1.0f), false, false, EUIForgeStudioMode::MaterialLab },
		{ TEXT("Arcade Fighter"),      TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_ArcadeFighter.DA_UIF_Theme_ArcadeFighter"),         EUIForgeGenrePack::ArcadeBrawler, TEXT("EPIC"),   FLinearColor(0.94f, 0.27f, 0.27f, 1.0f), false, false, EUIForgeStudioMode::MaterialLab },
		{ TEXT("Pure Sprites 9S"),     TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_PureSprites9Slice.DA_UIF_Theme_PureSprites9Slice"), EUIForgeGenrePack::CozyInventory, TEXT("RARE"),   FLinearColor(0.13f, 0.77f, 0.37f, 1.0f), false, false, EUIForgeStudioMode::MaterialLab },
		{ TEXT("QuickStart Simple"),   TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_QuickStart_Simple.DA_UIF_Theme_QuickStart_Simple"), EUIForgeGenrePack::General,       TEXT("COMMON"), FLinearColor(0.65f, 0.74f, 0.85f, 1.0f), false, false, EUIForgeStudioMode::MaterialLab }
	};

	bool IsValidUserWidgetClass(const UClass* Candidate)
	{
		return IsValid(Candidate)
			&& Candidate->IsChildOf(UUserWidget::StaticClass())
			&& !Candidate->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists);
	}

	bool IsSafeObjects()
	{
		return !IsEngineExitRequested() && !IsGarbageCollecting() && UObjectInitialized();
	}

	UUIForgeMCPEditorSubsystem* GetBridgeSubsystem()
	{
		if (GEditor && IsSafeObjects())
		{
			return GEditor->GetEditorSubsystem<UUIForgeMCPEditorSubsystem>();
		}
		return nullptr;
	}

	EUIForgeSafeAreaGuide ParseSafeAreaOption(const FString& Label)
	{
		if (Label.Contains(TEXT("16:9")))   { return EUIForgeSafeAreaGuide::TV_16_9; }
		if (Label.Contains(TEXT("20:9")))   { return EUIForgeSafeAreaGuide::Ultrawide_20_9; }
		if (Label.Contains(TEXT("Phone")))  { return EUIForgeSafeAreaGuide::PhoneNotch; }
		if (Label.Contains(TEXT("Tablet"))) { return EUIForgeSafeAreaGuide::Tablet_4_3; }
		return EUIForgeSafeAreaGuide::None;
	}

	FVector2D ParseAspectPresetDims(const FString& Label)
	{
		if (Label.Contains(TEXT("9:16"))) { return FVector2D(900.0f, 1600.0f); }
		if (Label.Contains(TEXT("20:9"))) { return FVector2D(1920.0f, 888.0f); }
		if (Label.Contains(TEXT("4:3")))  { return FVector2D(1200.0f, 900.0f); }
		return FVector2D(1600.0f, 900.0f);
	}

	EUIForgeColorblindMode ParseColorblindOption(const FString& Label)
	{
		if (Label.Contains(TEXT("Deuteranopia"))) { return EUIForgeColorblindMode::Deuteranopia; }
		if (Label.Contains(TEXT("Protanopia")))   { return EUIForgeColorblindMode::Protanopia; }
		if (Label.Contains(TEXT("Tritanopia")))   { return EUIForgeColorblindMode::Tritanopia; }
		return EUIForgeColorblindMode::Normal;
	}

	EUIForgeStudioMode ParseScreenOption(const FString& Label)
	{
		if (Label.Contains(TEXT("Showcase")))   { return EUIForgeStudioMode::MaterialLab; }
		if (Label.Contains(TEXT("Action RPG"))) { return EUIForgeStudioMode::ActionRPGHUD; }
		if (Label.Contains(TEXT("Main Menu")))  { return EUIForgeStudioMode::MainMenu; }
		if (Label.Contains(TEXT("Inventory")))  { return EUIForgeStudioMode::InventoryLoadout; }
		if (Label.Contains(TEXT("Victory")))    { return EUIForgeStudioMode::VictoryLootModal; }
		return EUIForgeStudioMode::ActionRPGHUD;
	}

	int32 FindOverlayLayerIndexByName(const FUIForgeElementStyle* Style, FName LayerName)
	{
		if (!Style || LayerName.IsNone()) { return INDEX_NONE; }
		for (int32 Idx = 0; Idx < Style->FXLayers.Num(); ++Idx)
		{
			if (Style->FXLayers[Idx].bIsOverlayEffect && Style->FXLayers[Idx].LayerName == LayerName)
			{
				return Idx;
			}
		}
		return INDEX_NONE;
	}

	/**
	 * Lightweight viewport wrapper scoping Ctrl+Wheel zoom and Middle-Mouse / Space+Left-Drag pan
	 * strictly to the center canvas pane so scrolling left/right drawers is never hijacked.
	 */
	class SUIForgeCanvasViewport : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SUIForgeCanvasViewport) {}
			SLATE_DEFAULT_SLOT(FArguments, Content)
			SLATE_EVENT(FSimpleDelegate, OnZoomIn)
			SLATE_EVENT(FSimpleDelegate, OnZoomOut)
			SLATE_ARGUMENT(TFunction<void(const FVector2D&)>, OnPanDelta)
			SLATE_ARGUMENT(TFunction<bool()>, IsTestMode)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			OnZoomIn = InArgs._OnZoomIn;
			OnZoomOut = InArgs._OnZoomOut;
			OnPanDelta = InArgs._OnPanDelta;
			IsTestMode = InArgs._IsTestMode;
			SetClipping(EWidgetClipping::ClipToBoundsAlways);
			ChildSlot
			[
				InArgs._Content.Widget
			];
		}

		virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
		{
			if (MouseEvent.IsControlDown())
			{
				if (MouseEvent.GetWheelDelta() > 0.0f) { OnZoomIn.ExecuteIfBound(); }
				else if (MouseEvent.GetWheelDelta() < 0.0f) { OnZoomOut.ExecuteIfBound(); }
				return FReply::Handled();
			}
			return SCompoundWidget::OnMouseWheel(MyGeometry, MouseEvent);
		}

		virtual FReply OnPreviewMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
		{
			const FKey Button = MouseEvent.GetEffectingButton();
			const bool bSpaceHeld = bSpaceDown && !(IsTestMode && IsTestMode());
			if (Button == EKeys::MiddleMouseButton || (Button == EKeys::LeftMouseButton && bSpaceHeld))
			{
				bIsPanning = true;
				LastMousePos = MouseEvent.GetScreenSpacePosition();
				return FReply::Handled().CaptureMouse(SharedThis(this));
			}
			return SCompoundWidget::OnPreviewMouseButtonDown(MyGeometry, MouseEvent);
		}

		virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
		{
			if (bIsPanning)
			{
				const FVector2D CurPos = MouseEvent.GetScreenSpacePosition();
				const FVector2D Delta = CurPos - LastMousePos;
				LastMousePos = CurPos;
				if (OnPanDelta) { OnPanDelta(Delta); }
				return FReply::Handled();
			}
			return SCompoundWidget::OnMouseMove(MyGeometry, MouseEvent);
		}

		virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
		{
			if (bIsPanning)
			{
				bIsPanning = false;
				return FReply::Handled().ReleaseMouseCapture();
			}
			return SCompoundWidget::OnMouseButtonUp(MyGeometry, MouseEvent);
		}

		virtual void OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override
		{
			bIsPanning = false;
			SCompoundWidget::OnMouseCaptureLost(CaptureLostEvent);
		}

		virtual void OnFocusLost(const FFocusEvent& InFocusEvent) override
		{
			bSpaceDown = false;
			bIsPanning = false;
			SCompoundWidget::OnFocusLost(InFocusEvent);
		}

		virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override
		{
			if (!bIsPanning)
			{
				bSpaceDown = false;
			}
			SCompoundWidget::OnMouseLeave(MouseEvent);
		}

		virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override
		{
			if (InKeyEvent.GetKey() == EKeys::SpaceBar)
			{
				if (IsTestMode && IsTestMode())
				{
					bSpaceDown = false;
					return SCompoundWidget::OnPreviewKeyDown(MyGeometry, InKeyEvent);
				}
				if (FSlateApplication::IsInitialized())
				{
					if (TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetKeyboardFocusedWidget())
					{
						if (Focused->GetTypeAsString().Contains(TEXT("EditableText")))
						{
							bSpaceDown = false;
							return SCompoundWidget::OnPreviewKeyDown(MyGeometry, InKeyEvent);
						}
					}
				}
				bSpaceDown = true;
				return FReply::Handled();
			}
			return SCompoundWidget::OnPreviewKeyDown(MyGeometry, InKeyEvent);
		}

		virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override
		{
			if (InKeyEvent.GetKey() == EKeys::SpaceBar)
			{
				bSpaceDown = false;
				return FReply::Handled();
			}
			return SCompoundWidget::OnKeyUp(MyGeometry, InKeyEvent);
		}

		virtual FCursorReply OnCursorQuery(const FGeometry& MyGeometry, const FPointerEvent& CursorEvent) const override
		{
			if (bIsPanning || bSpaceDown)
			{
				return FCursorReply::Cursor(EMouseCursor::GrabHand);
			}
			return FCursorReply::Unhandled();
		}

	private:
		FSimpleDelegate OnZoomIn;
		FSimpleDelegate OnZoomOut;
		TFunction<void(const FVector2D&)> OnPanDelta;
		TFunction<bool()> IsTestMode;
		bool bIsPanning = false;
		bool bSpaceDown = false;
		FVector2D LastMousePos = FVector2D::ZeroVector;
	};

	void PopulateStarterWidgetTree(UWidgetBlueprint* NewWBP, const FString& ScreenTitle, const FString& StarterType)
	{
		if (!IsValid(NewWBP) || !IsValid(NewWBP->WidgetTree))
		{
			return;
		}

		UWidgetTree* Tree = NewWBP->WidgetTree;
		USafeZone* RootSafeZone = Tree->ConstructWidget<USafeZone>(USafeZone::StaticClass(), TEXT("RootSafeZone"));
		UCanvasPanel* RootCanvas = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		RootSafeZone->SetContent(RootCanvas);
		if (USafeZoneSlot* SZSlot = Cast<USafeZoneSlot>(RootCanvas->Slot))
		{
			SZSlot->SetHorizontalAlignment(HAlign_Fill);
			SZSlot->SetVerticalAlignment(VAlign_Fill);
		}
		Tree->RootWidget = RootSafeZone;

		auto AddCanvasPanel = [Tree, RootCanvas](FName Name, FAnchors Anchors, FVector2D Alignment, FVector2D Pos, FVector2D Size, FLinearColor Color, int32 ZOrder) -> UBorder*
		{
			UBorder* Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
			Panel->SetBrushColor(Color);
			if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(Panel))
			{
				CanvasSlot->SetAnchors(Anchors);
				CanvasSlot->SetAlignment(Alignment);
				CanvasSlot->SetPosition(Pos);
				CanvasSlot->SetSize(Size);
				CanvasSlot->SetZOrder(ZOrder);
			}
			return Panel;
		};

		auto AddCanvasText = [Tree, RootCanvas](FName Name, const FString& TextStr, int32 FontSize, FLinearColor Color, FAnchors Anchors, FVector2D Alignment, FVector2D Pos, FVector2D Size, ETextJustify::Type Justify, int32 ZOrder) -> UTextBlock*
		{
			UTextBlock* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
			Label->SetText(FText::FromString(TextStr));
			Label->SetColorAndOpacity(FSlateColor(Color));
			Label->SetJustification(Justify);
			FSlateFontInfo FontInfo = Label->GetFont();
			FontInfo.Size = static_cast<float>(FontSize);
			Label->SetFont(FontInfo);
			if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(Label))
			{
				CanvasSlot->SetAnchors(Anchors);
				CanvasSlot->SetAlignment(Alignment);
				CanvasSlot->SetPosition(Pos);
				CanvasSlot->SetSize(Size);
				CanvasSlot->SetZOrder(ZOrder);
			}
			return Label;
		};

		auto AddCanvasButton = [Tree, RootCanvas](FName BtnName, FName TxtName, const FString& LabelStr, FAnchors Anchors, FVector2D Alignment, FVector2D Pos, FVector2D Size, FLinearColor Tint, int32 ZOrder) -> UButton*
		{
			UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass(), BtnName);
			Btn->SetBackgroundColor(Tint);
			UTextBlock* BtnText = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TxtName);
			BtnText->SetText(FText::FromString(LabelStr));
			BtnText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
			BtnText->SetJustification(ETextJustify::Center);
			FSlateFontInfo FontInfo = BtnText->GetFont();
			FontInfo.Size = 18.0f;
			BtnText->SetFont(FontInfo);
			Btn->SetContent(BtnText);
			if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(Btn))
			{
				CanvasSlot->SetAnchors(Anchors);
				CanvasSlot->SetAlignment(Alignment);
				CanvasSlot->SetPosition(Pos);
				CanvasSlot->SetSize(Size);
				CanvasSlot->SetZOrder(ZOrder);
			}
			return Btn;
		};

		auto AddCanvasBar = [Tree, RootCanvas](FName Name, float Percent, FLinearColor FillColor, FAnchors Anchors, FVector2D Alignment, FVector2D Pos, FVector2D Size, int32 ZOrder) -> UProgressBar*
		{
			UProgressBar* Bar = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), Name);
			Bar->SetPercent(Percent);
			Bar->SetFillColorAndOpacity(FillColor);
			if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(Bar))
			{
				CanvasSlot->SetAnchors(Anchors);
				CanvasSlot->SetAlignment(Alignment);
				CanvasSlot->SetPosition(Pos);
				CanvasSlot->SetSize(Size);
				CanvasSlot->SetZOrder(ZOrder);
			}
			return Bar;
		};

		const FLinearColor DarkCard(0.05f, 0.08f, 0.14f, 0.92f);
		const FLinearColor AccentCyan(0.10f, 0.72f, 0.96f, 1.0f);
		const FLinearColor AccentGold(0.95f, 0.72f, 0.18f, 1.0f);
		const FLinearColor AccentRed(0.90f, 0.22f, 0.22f, 1.0f);

		if (StarterType == TEXT("HUD"))
		{
			AddCanvasPanel(TEXT("Panel_TopLeft"), FAnchors(0, 0, 0, 0), FVector2D(0, 0), FVector2D(28, 24), FVector2D(420, 118), DarkCard, 1);
			AddCanvasText(TEXT("Txt_PlayerName"), ScreenTitle.ToUpper(), 22, FLinearColor::White, FAnchors(0, 0, 0, 0), FVector2D(0, 0), FVector2D(48, 36), FVector2D(360, 32), ETextJustify::Left, 2);
			AddCanvasBar(TEXT("Bar_PlayerHP"), 0.82f, FLinearColor(0.15f, 0.85f, 0.35f, 1.0f), FAnchors(0, 0, 0, 0), FVector2D(0, 0), FVector2D(48, 76), FVector2D(360, 22), 2);
			AddCanvasBar(TEXT("Bar_PlayerEnergy"), 0.65f, AccentCyan, FAnchors(0, 0, 0, 0), FVector2D(0, 0), FVector2D(48, 106), FVector2D(280, 16), 2);
			AddCanvasPanel(TEXT("Panel_ActionBar"), FAnchors(0.5f, 1, 0.5f, 1), FVector2D(0.5f, 1), FVector2D(0, -24), FVector2D(620, 96), DarkCard, 1);
			AddCanvasButton(TEXT("Btn_PrimaryAction"), TEXT("Txt_PrimaryAction"), TEXT("ATTACK"), FAnchors(0.5f, 1, 0.5f, 1), FVector2D(0.5f, 1), FVector2D(-170, -40), FVector2D(240, 62), AccentRed, 2);
			AddCanvasButton(TEXT("Btn_SecondaryAction"), TEXT("Txt_SecondaryAction"), TEXT("SKILL"), FAnchors(0.5f, 1, 0.5f, 1), FVector2D(0.5f, 1), FVector2D(170, -40), FVector2D(240, 62), AccentCyan, 2);
		}
		else if (StarterType == TEXT("Menu"))
		{
			AddCanvasPanel(TEXT("Panel_MenuCard"), FAnchors(0, 0.5f, 0, 0.5f), FVector2D(0, 0.5f), FVector2D(64, 0), FVector2D(460, 520), DarkCard, 1);
			AddCanvasText(TEXT("Txt_MenuTitle"), ScreenTitle.ToUpper(), 30, FLinearColor::White, FAnchors(0, 0.5f, 0, 0.5f), FVector2D(0, 0.5f), FVector2D(96, -180), FVector2D(396, 48), ETextJustify::Center, 2);
			AddCanvasButton(TEXT("Btn_Play"), TEXT("Txt_Play"), TEXT("PLAY"), FAnchors(0, 0.5f, 0, 0.5f), FVector2D(0, 0.5f), FVector2D(104, -60), FVector2D(380, 74), AccentGold, 2);
			AddCanvasButton(TEXT("Btn_Loadout"), TEXT("Txt_Loadout"), TEXT("LOADOUT"), FAnchors(0, 0.5f, 0, 0.5f), FVector2D(0, 0.5f), FVector2D(104, 34), FVector2D(380, 66), AccentCyan, 2);
			AddCanvasButton(TEXT("Btn_Quit"), TEXT("Txt_Quit"), TEXT("EXIT"), FAnchors(0, 0.5f, 0, 0.5f), FVector2D(0, 0.5f), FVector2D(104, 122), FVector2D(380, 62), AccentRed, 2);
		}
		else if (StarterType == TEXT("Inventory"))
		{
			AddCanvasPanel(TEXT("Panel_StatsLeft"), FAnchors(0, 0.5f, 0, 0.5f), FVector2D(0, 0.5f), FVector2D(36, 20), FVector2D(390, 740), DarkCard, 1);
			AddCanvasText(TEXT("Txt_ScreenTitle"), ScreenTitle.ToUpper(), 24, AccentCyan, FAnchors(0, 0, 0, 0), FVector2D(0, 0), FVector2D(40, 22), FVector2D(460, 40), ETextJustify::Left, 2);
			AddCanvasBar(TEXT("Bar_XP"), 0.55f, AccentCyan, FAnchors(0, 0.5f, 0, 0.5f), FVector2D(0, 0.5f), FVector2D(66, -270), FVector2D(330, 24), 2);
			AddCanvasPanel(TEXT("Panel_BackpackRight"), FAnchors(1, 1, 1, 1), FVector2D(1, 1), FVector2D(-36, -90), FVector2D(560, 240), DarkCard, 1);
			AddCanvasButton(TEXT("Btn_AutoEquip"), TEXT("Txt_AutoEquip"), TEXT("AUTO EQUIP"), FAnchors(0.5f, 1, 0.5f, 1), FVector2D(0.5f, 1), FVector2D(-110, -28), FVector2D(196, 54), AccentGold, 2);
			AddCanvasButton(TEXT("Btn_Exit"), TEXT("Txt_Exit"), TEXT("EXIT"), FAnchors(1, 1, 1, 1), FVector2D(1, 1), FVector2D(-36, -24), FVector2D(176, 52), AccentRed, 2);
		}
		else if (StarterType == TEXT("Modal"))
		{
			if (UBorder* Backdrop = AddCanvasPanel(TEXT("Panel_ModalBackdrop"), FAnchors(0, 0, 1, 1), FVector2D(0, 0), FVector2D(0, 0), FVector2D(0, 0), FLinearColor(0.01f, 0.015f, 0.03f, 0.72f), 0))
			{
				Backdrop->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
			AddCanvasPanel(TEXT("Panel_ModalCard"), FAnchors(0.5f, 0.5f, 0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(0, 0), FVector2D(640, 420), DarkCard, 1);
			AddCanvasText(TEXT("Txt_ModalTitle"), ScreenTitle.ToUpper(), 30, AccentGold, FAnchors(0.5f, 0.5f, 0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(0, -140), FVector2D(560, 46), ETextJustify::Center, 2);
			AddCanvasText(TEXT("Txt_ModalBody"), TEXT("Edit this text, colors, and sizes live in UI Forge Studio v2.9.0."), 16, FLinearColor(0.86f, 0.92f, 1.0f, 1.0f), FAnchors(0.5f, 0.5f, 0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(0, -40), FVector2D(520, 64), ETextJustify::Center, 2);
			AddCanvasButton(TEXT("Btn_Confirm"), TEXT("Txt_Confirm"), TEXT("CONFIRM"), FAnchors(0.5f, 0.5f, 0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(-125, 118), FVector2D(210, 60), AccentGold, 2);
			AddCanvasButton(TEXT("Btn_Close"), TEXT("Txt_Close"), TEXT("CLOSE"), FAnchors(0.5f, 0.5f, 0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(125, 118), FVector2D(210, 60), AccentRed, 2);
		}
		else
		{
			AddCanvasPanel(TEXT("Panel_MainCard"), FAnchors(0.5f, 0.5f, 0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(0, 0), FVector2D(680, 420), DarkCard, 1);
			AddCanvasText(TEXT("Txt_ScreenTitle"), ScreenTitle.ToUpper(), 30, FLinearColor::White, FAnchors(0.5f, 0.5f, 0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(0, -110), FVector2D(580, 48), ETextJustify::Center, 2);
			AddCanvasButton(TEXT("Btn_Action"), TEXT("Txt_Action"), TEXT("CLICK ME"), FAnchors(0.5f, 0.5f, 0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(0, 75), FVector2D(280, 68), AccentCyan, 2);
		}
	}
}

void SUIForgeThemePreviewTab::Construct(const FArguments& InArgs)
{
	LoadCanvasSettingsFromConfig();
	ReloadCustomMotionPresets();
	ReloadCustomOverlayPresets();

	PreviewTheme = InArgs._InitialTheme;
	if (!IsValid(PreviewTheme))
	{
		TryRestoreLastSession();
	}
	if (!IsValid(PreviewTheme))
	{
		PreviewTheme = LoadObject<UUIForgeThemeDataAsset>(nullptr, SUIForgeStudioPrivate::DefaultShowcaseThemePath);
		ActiveMode = EUIForgeStudioMode::MaterialLab;
	}

	// Persistent ComboBox option arrays (member-owned so pointers never dangle)
	ScreenPickerOptions = {
		MakeShared<FString>(TEXT("Action RPG HUD")),
		MakeShared<FString>(TEXT("Showcase Lab")),
		MakeShared<FString>(TEXT("Main Menu")),
		MakeShared<FString>(TEXT("Inventory Loadout")),
		MakeShared<FString>(TEXT("Victory Loot Modal"))
	};
	SelectedScreenPickerOption = ScreenPickerOptions[0];

	AnchorPresetOptions = {
		MakeShared<FString>(TEXT("Top Left")),
		MakeShared<FString>(TEXT("Top Center")),
		MakeShared<FString>(TEXT("Top Right")),
		MakeShared<FString>(TEXT("Center Left")),
		MakeShared<FString>(TEXT("Center")),
		MakeShared<FString>(TEXT("Center Right")),
		MakeShared<FString>(TEXT("Bottom Left")),
		MakeShared<FString>(TEXT("Bottom Center")),
		MakeShared<FString>(TEXT("Bottom Right")),
		MakeShared<FString>(TEXT("Stretch Fill"))
	};
	AnchorPresetLabelMap = {
		{ TEXT("Top Left"), EUIForgeAnchorPreset::TopLeft },
		{ TEXT("Top Center"), EUIForgeAnchorPreset::TopCenter },
		{ TEXT("Top Right"), EUIForgeAnchorPreset::TopRight },
		{ TEXT("Center Left"), EUIForgeAnchorPreset::CenterLeft },
		{ TEXT("Center"), EUIForgeAnchorPreset::Center },
		{ TEXT("Center Right"), EUIForgeAnchorPreset::CenterRight },
		{ TEXT("Bottom Left"), EUIForgeAnchorPreset::BottomLeft },
		{ TEXT("Bottom Center"), EUIForgeAnchorPreset::BottomCenter },
		{ TEXT("Bottom Right"), EUIForgeAnchorPreset::BottomRight },
		{ TEXT("Stretch Fill"), EUIForgeAnchorPreset::StretchFill }
	};

	SafeAreaOptions = {
		MakeShared<FString>(TEXT("Safe Area: None")),
		MakeShared<FString>(TEXT("TV 16:9 Safe")),
		MakeShared<FString>(TEXT("Ultrawide 20:9")),
		MakeShared<FString>(TEXT("Phone Notch")),
		MakeShared<FString>(TEXT("Tablet 4:3"))
	};
	SelectedSafeAreaOption = SafeAreaOptions[0];

	QuickPresetOptions.Reset();
	QuickPresetLabelToId.Reset();
	for (const FUIForgeQuickPreset& P : FUIForgePresetCatalog::GetQuickPresets())
	{
		const FString LabelStr = P.DisplayName.ToString();
		QuickPresetOptions.Add(MakeShared<FString>(LabelStr));
		QuickPresetLabelToId.Add(LabelStr, P.PresetId);
		if (P.PresetId == TEXT("IdlePulse"))
		{
			SelectedQuickPresetOption = QuickPresetOptions.Last();
		}
	}
	if (!SelectedQuickPresetOption.IsValid() && QuickPresetOptions.Num() > 0)
	{
		SelectedQuickPresetOption = QuickPresetOptions[0];
	}

	AspectPresetOptions = {
		MakeShared<FString>(TEXT("16:9 Landscape")),
		MakeShared<FString>(TEXT("Portrait 9:16")),
		MakeShared<FString>(TEXT("20:9 Ultrawide")),
		MakeShared<FString>(TEXT("4:3 Tablet"))
	};
	SelectedAspectPresetOption = AspectPresetOptions[0];

	ColorblindOptions = {
		MakeShared<FString>(TEXT("CB: Normal")),
		MakeShared<FString>(TEXT("Deuteranopia")),
		MakeShared<FString>(TEXT("Protanopia")),
		MakeShared<FString>(TEXT("Tritanopia"))
	};
	SelectedColorblindOption = ColorblindOptions[0];

	// Create embedded IDetailsView (kept detached & collapsed until user expands "Raw UE Properties")
	FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	FDetailsViewArgs DetailsArgs;
	DetailsArgs.bAllowSearch = true;
	DetailsArgs.bHideSelectionTip = true;
	DetailsArgs.bUpdatesFromSelection = false;
	DetailsArgs.bLockable = false;
	DetailsArgs.bShowOptions = false;
	DetailsArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	ThemeDetailsView = PropertyModule.CreateDetailView(DetailsArgs);
	if (ThemeDetailsView.IsValid())
	{
		ThemeDetailsView->SetIsPropertyVisibleDelegate(
			FIsPropertyVisible::CreateSP(this, &SUIForgeThemePreviewTab::ShouldShowDetailsProperty));
	}

	// Smart startup experience:
	// - If no prior user session was restored and no InitialTheme override was passed,
	//   open the first /Game/UI/* project with screens OR the built-in read-only Sample Project
	//   (DarkFantasyShowcase) so fresh installs immediately show a live 7-screen hierarchy & skins!
	if (!IsValid(InArgs._InitialTheme))
	{
		TArray<FUIForgeProjectInfo> StartupProjects;
		FUIForgePresetCatalog::ListUIProjects(StartupProjects);

		bool bCustomWBPInsideProject = false;
		if (IsValid(CustomWidgetBlueprint))
		{
			const FString WBPPath = CustomWidgetBlueprint->GetPathName();
			if (!ActiveUIProjectPath.IsEmpty() && WBPPath.StartsWith(ActiveUIProjectPath + TEXT("/"), ESearchCase::IgnoreCase))
			{
				bCustomWBPInsideProject = true;
			}
			else
			{
				for (const FUIForgeProjectInfo& Proj : StartupProjects)
				{
					if (!Proj.RootPath.IsEmpty() && WBPPath.StartsWith(Proj.RootPath + TEXT("/"), ESearchCase::IgnoreCase))
					{
						bCustomWBPInsideProject = true;
						break;
					}
				}
			}
		}

		// Fresh open with no custom /Game/ screen restored -> auto-load user project or Built-In Sample Project!
		if (!IsValid(CustomWidgetBlueprint) && StartupProjects.Num() > 0)
		{
			const FUIForgeProjectInfo* ChosenProj = nullptr;
			// Prefer a real /Game/UI/* project that already has screens.
			for (const FUIForgeProjectInfo& Proj : StartupProjects)
			{
				if (!Proj.bIsBuiltInSample && Proj.ScreenWBPs.Num() > 0)
				{
					ChosenProj = &Proj;
					break;
				}
			}
			// Fallback to the Built-In Sample Project (DarkFantasyShowcase) on fresh installs.
			if (!ChosenProj)
			{
				for (const FUIForgeProjectInfo& Proj : StartupProjects)
				{
					if (Proj.bIsBuiltInSample && Proj.ScreenWBPs.Num() > 0)
					{
						ChosenProj = &Proj;
						break;
					}
				}
			}

			if (ChosenProj)
			{
				ActiveUIProjectPath = ChosenProj->RootPath;
				ActiveProjectVariantName.Reset();

				// Prefer WBP_DF_SkillTree when opening the Built-In Sample Project.
				FString StartupWBPPath = ChosenProj->ScreenWBPs[0];
				for (const FString& CandidateWBP : ChosenProj->ScreenWBPs)
				{
					if (FSoftObjectPath(CandidateWBP).GetAssetName().Equals(TEXT("WBP_DF_SkillTree"), ESearchCase::IgnoreCase))
					{
						StartupWBPPath = CandidateWBP;
						break;
					}
				}
				if (UWidgetBlueprint* LoadedWBP = LoadObject<UWidgetBlueprint>(nullptr, *StartupWBPPath))
				{
					UClass* GenClass = Cast<UClass>(LoadedWBP->GeneratedClass);
					if (SUIForgeStudioPrivate::IsValidUserWidgetClass(GenClass))
					{
						CustomWidgetBlueprint = LoadedWBP;
						CustomWidgetClass = GenClass;
						bCustomWBPInsideProject = true;

						const FString WBPName = LoadedWBP->GetName();
						const FString Suffix = (WBPName.StartsWith(TEXT("WBP_")) && WBPName.Len() > 4) ? WBPName.Mid(4) : WBPName;
						const FString TargetThemeName = TEXT("DA_UIF_Theme_") + Suffix;
						TArray<FString> DefThemes;
						FUIForgePresetCatalog::ListProjectThemes(ChosenProj->RootPath, FString(), DefThemes);
						for (const FString& TP : DefThemes)
						{
							if (FSoftObjectPath(TP).GetAssetName().Equals(TargetThemeName, ESearchCase::IgnoreCase))
							{
								if (UUIForgeThemeDataAsset* LoadedTheme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *TP))
								{
									PreviewTheme = LoadedTheme;
								}
								break;
							}
						}
					}
				}
			}
		}

		bool bOpenProjectsDrawerOnStart = false;
		if (!bCustomWBPInsideProject)
		{
			bOpenProjectsDrawerOnStart = true;
		}
		else if (const UUIForgeEditorSettings* StartupSettings = GetDefault<UUIForgeEditorSettings>())
		{
			// Always reveal the PROJECTS hierarchy on start until the user dismisses the Start Guide.
			if (!StartupSettings->bStartGuideDismissed)
			{
				bOpenProjectsDrawerOnStart = true;
			}
		}
		if (!ActiveUIProjectPath.IsEmpty() && UUIForgeEditorSettings::IsBuiltInSampleProjectPath(ActiveUIProjectPath))
		{
			bOpenProjectsDrawerOnStart = true;
		}

		if (bOpenProjectsDrawerOnStart)
		{
			ActiveDrawer = EUIForgeDrawerTab::Themes;
		}
	}

	// Permanent Always-Live 3-Pane Workspace (Center Canvas NEVER disappears!)
	RebuildWorkspaceRoot();

	WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddSP(this, &SUIForgeThemePreviewTab::HandleWorldCleanup);
	MapOpenedHandle = FEditorDelegates::OnMapOpened.AddSP(this, &SUIForgeThemePreviewTab::HandleMapOpened);
	if (UUIForgeMCPEditorSubsystem* Bridge = SUIForgeStudioPrivate::GetBridgeSubsystem())
	{
		BridgeStateChangedHandle = Bridge->OnBridgeStateChanged.AddSP(this, &SUIForgeThemePreviewTab::HandleBridgeStateChanged);
		CustomMotionPresetsChangedHandle = Bridge->OnCustomMotionPresetsChanged.AddSP(this, &SUIForgeThemePreviewTab::HandleCustomMotionPresetsChanged);
		CustomOverlayPresetsChangedHandle = Bridge->OnCustomOverlayPresetsChanged.AddSP(this, &SUIForgeThemePreviewTab::HandleCustomOverlayPresetsChanged);
		TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
		WidgetTreeMutatedHandle = Bridge->OnWidgetTreeMutated.AddLambda([WeakSelf](UWidgetBlueprint* ChangedBP)
		{
			auto S = WeakSelf.Pin();
			if (!S.IsValid() || !SUIForgeStudioPrivate::IsSafeObjects())
			{
				return;
			}
			if (IsValid(ChangedBP) && ChangedBP == S->CustomWidgetBlueprint.Get())
			{
				S->ResetPendingTransactions();
				if (S->bShowBeforeSnapshot)
				{
					S->ClearBeforeToggleBackup();
				}
				S->RebuildPreviewWidget();
			}
		});
	}

	if (CanvasOverlay.IsValid())
	{
		CanvasOverlay->SetSnapStep(ActivePixelStep);
		CanvasOverlay->SetGuides(CachedVerticalGuides, CachedHorizontalGuides);
	}

	RebuildActiveDrawer();
	RebuildPreviewWidget();
	CaptureSessionSnapshot();
	SelectFirstElementOfType(true, true, true);
}

SUIForgeThemePreviewTab::~SUIForgeThemePreviewTab()
{
	if (WorldCleanupHandle.IsValid())
	{
		FWorldDelegates::OnWorldCleanup.Remove(WorldCleanupHandle);
		WorldCleanupHandle.Reset();
	}
	if (MapOpenedHandle.IsValid())
	{
		FEditorDelegates::OnMapOpened.Remove(MapOpenedHandle);
		MapOpenedHandle.Reset();
	}
	if (UUIForgeMCPEditorSubsystem* Bridge = SUIForgeStudioPrivate::GetBridgeSubsystem())
	{
		if (BridgeStateChangedHandle.IsValid())
		{
			Bridge->OnBridgeStateChanged.Remove(BridgeStateChangedHandle);
		}
		if (CustomMotionPresetsChangedHandle.IsValid())
		{
			Bridge->OnCustomMotionPresetsChanged.Remove(CustomMotionPresetsChangedHandle);
		}
		if (CustomOverlayPresetsChangedHandle.IsValid())
		{
			Bridge->OnCustomOverlayPresetsChanged.Remove(CustomOverlayPresetsChangedHandle);
		}
		if (WidgetTreeMutatedHandle.IsValid())
		{
			Bridge->OnWidgetTreeMutated.Remove(WidgetTreeMutatedHandle);
		}
	}
	BridgeStateChangedHandle.Reset();
	CustomMotionPresetsChangedHandle.Reset();
	CustomOverlayPresetsChangedHandle.Reset();
	WidgetTreeMutatedHandle.Reset();

	ResetPendingTransactions();
	StopStudioMusicPreview();
	if (FSlateApplication::IsInitialized())
	{
		if (TSharedPtr<SWindow> PickerWin = ActiveColorPickerWindow.Pin())
		{
			PickerWin->RequestDestroyWindow();
		}
		if (TSharedPtr<SWindow> MotionWin = ActiveMotionModalWindow.Pin())
		{
			MotionWin->RequestDestroyWindow();
		}
		if (TSharedPtr<SWindow> OverlayWin = ActiveOverlayModalWindow.Pin())
		{
			OverlayWin->RequestDestroyWindow();
		}
		if (TSharedPtr<SWindow> SavePresetWin = ActiveSavePresetModalWindow.Pin())
		{
			SavePresetWin->RequestDestroyWindow();
		}
		if (TSharedPtr<SWindow> LinkScreenWin = ActiveLinkScreenModalWindow.Pin())
		{
			LinkScreenWin->RequestDestroyWindow();
		}
		if (TSharedPtr<SWindow> DupVarWin = ActiveDuplicateVariantModalWindow.Pin())
		{
			DupVarWin->RequestDestroyWindow();
		}
	}
	ActiveColorPickerWindow.Reset();
	ActiveMotionModalWindow.Reset();
	ActiveOverlayModalWindow.Reset();
	ActiveSavePresetModalWindow.Reset();
	ActiveLinkScreenModalWindow.Reset();
	ActiveDuplicateVariantModalWindow.Reset();
	bComparingDefaultSkin = false;
	SavedVariantThemeBeforeCompare = nullptr;
	ActiveCompareDefaultTheme = nullptr;

	UnbindObservedTheme();
	if (FSlateApplication::IsInitialized())
	{
		if (MaterialSwatchGrid.IsValid())
		{
			MaterialSwatchGrid->ClearChildren();
		}
		if (SelectedElementCardsContainer.IsValid())
		{
			SelectedElementCardsContainer->ClearChildren();
		}
		if (LeftDrawerHost.IsValid())
		{
			LeftDrawerHost->SetContent(SNullWidget::NullWidget);
		}
		if (ThemeSheetOverlayHost.IsValid())
		{
			ThemeSheetOverlayHost->SetContent(SNullWidget::NullWidget);
		}
	}
	ClearPreviewWidget();
	ClearMaterialCarouselResources();
	ButtonStateSlotBrushes.Reset();
	PreviewSheetTheme = nullptr;
	SavedLiveThemeBeforeSheet = nullptr;

	if (ThemeDetailsView.IsValid())
	{
		if (SUIForgeStudioPrivate::IsSafeObjects() && !bIsSyncingDetailsView)
		{
			TGuardValue<bool> SyncGuard(bIsSyncingDetailsView, true);
			ThemeDetailsView->SetObject(nullptr);
		}
		ThemeDetailsView.Reset();
	}
}

void SUIForgeThemePreviewTab::AddReferencedObjects(FReferenceCollector& Collector)
{
	Collector.AddReferencedObject(PreviewWidget);
	Collector.AddReferencedObject(CustomWidgetController);
	Collector.AddReferencedObject(ActiveController);
	Collector.AddReferencedObject(PreviewTheme);
	Collector.AddReferencedObject(PreviewSheetTheme);
	Collector.AddReferencedObject(SavedLiveThemeBeforeSheet);
	Collector.AddReferencedObject(SavedVariantThemeBeforeCompare);
	Collector.AddReferencedObject(ActiveCompareDefaultTheme);
	Collector.AddReferencedObject(CustomWidgetClass);
	Collector.AddReferencedObject(CustomWidgetBlueprint);
	Collector.AddReferencedObjects(ThemeBoardMIDs);
	Collector.AddReferencedObjects(MaterialCarouselMIDs);

	auto TraceBrushes = [&Collector](TArray<TSharedPtr<FSlateBrush>>& Brushes)
	{
		for (TSharedPtr<FSlateBrush>& Brush : Brushes)
		{
			if (Brush.IsValid())
			{
				Brush->AddReferencedObjects(Collector);
			}
		}
	};
	TraceBrushes(ThemeBoardBrushes);
	TraceBrushes(MaterialCarouselBrushes);
	TraceBrushes(ButtonStateSlotBrushes);

	auto TraceStyleRefs = [&Collector](FUIForgeElementStyle& S)
	{
		Collector.AddReferencedObject(S.IdleSprite);
		Collector.AddReferencedObject(S.HoveredSprite);
		Collector.AddReferencedObject(S.PressedSprite);
		Collector.AddReferencedObject(S.DisabledSprite);
		Collector.AddReferencedObject(S.ActiveSprite);
		Collector.AddReferencedObject(S.ActiveHoveredSprite);
		Collector.AddReferencedObject(S.ActivePressedSprite);
		Collector.AddReferencedObject(S.ActiveDisabledSprite);
		Collector.AddReferencedObject(S.IdleMaterial);
		Collector.AddReferencedObject(S.HoveredMaterial);
		Collector.AddReferencedObject(S.PressedMaterial);
		Collector.AddReferencedObject(S.ActiveMaterial);
		Collector.AddReferencedObject(S.HoveredSound);
		Collector.AddReferencedObject(S.PressedSound);
		Collector.AddReferencedObject(S.LockedClickSound);
		for (FUIForgeFXLayer& Layer : S.FXLayers)
		{
			Collector.AddReferencedObject(Layer.Material);
			Collector.AddReferencedObject(Layer.Sprite);
		}
	};
	auto TraceSnapshot = [&TraceStyleRefs](FUIForgeSessionSnapshot& Snap)
	{
		for (TPair<FName, FUIForgeElementStyle>& Pair : Snap.Elements)
		{
			TraceStyleRefs(Pair.Value);
		}
		for (FUIForgeElementGroup& Group : Snap.FullGroups)
		{
			for (TPair<FName, FUIForgeElementStyle>& Pair : Group.Elements)
			{
				TraceStyleRefs(Pair.Value);
			}
		}
	};
	TraceSnapshot(SessionSnapshot);
	TraceSnapshot(BeforeToggleBackup);
}

bool SUIForgeThemePreviewTab::ShouldShowDetailsProperty(const FPropertyAndParent& PropertyAndParent) const
{
	if (bAdvancedFXMode)
	{
		return true;
	}
	const FName PropName = PropertyAndParent.Property.GetFName();
	if (PropName == TEXT("WaveAmplitude")
		|| PropName == TEXT("GlowIntensity")
		|| PropName == TEXT("bOverrideShaderFX")
		|| PropName == TEXT("SliceMargin")
		|| PropName == TEXT("bUseGlobalSliceMargin")
		|| PropName == TEXT("AnimSpeedMultiplier"))
	{
		return false;
	}
	return true;
}

// ============================================================================
// Permanent 3-Pane Workspace Builders
// ============================================================================

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildTopBar()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	return SNew(SBorder)
		.BorderImage(FUIForgeStyle::SolidWhiteBrush())
		.BorderBackgroundColor(FSlateColor(FUIForgeStyle::PanelBg()))
		.Padding(FMargin(12.0f, 7.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SWrapBox)
				.UseAllottedSize(true)
				.InnerSlotPadding(FVector2D(8.0f, 5.0f))

				// Brand Title
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("BrandTitle", "UI FORGE STUDIO"))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
					[
						FUIForgeStyle::MakeBadgePill(
							LOCTEXT("BrandVer", "v2.9.0"),
							FUIForgeStyle::AccentCyan() * FLinearColor(1, 1, 1, 0.18f),
							FUIForgeStyle::AccentCyan(),
							FUIForgeStyle::AccentCyan() * FLinearColor(1, 1, 1, 0.45f),
							9)
					]
				]

				// Unified Visual Context Chain: [ Project Pill ] ▸ [ Screen Dropdown ▾ ] ▸ [ SKIN: <Default | Variant> ▾ ] [ + Event ]
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)

					// Project Pill (clickable -> opens PROJECTS drawer)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SButton)
						.Visibility_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && !S->ActiveUIProjectPath.IsEmpty()) ? EVisibility::Visible : EVisibility::Collapsed; })
						.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
						.ContentPadding(FMargin(0.0f))
						.ToolTipText(LOCTEXT("ActiveProjPillTip", "Active UI Project — click to manage shared screens & swappable skins."))
						.OnClicked_Lambda([WeakSelf]()
						{
							if (auto S = WeakSelf.Pin())
							{
								S->SwitchLeftDrawerTab(0);
							}
							return FReply::Handled();
						})
						[
							SNew(SBorder)
							.BorderImage(FUIForgeStyle::PillBrush())
							.Padding(FMargin(8.0f, 4.0f))
							[
								SNew(STextBlock)
								.Text_Lambda([WeakSelf]()
								{
									auto S = WeakSelf.Pin();
									if (!S.IsValid() || S->ActiveUIProjectPath.IsEmpty()) { return FText::GetEmpty(); }
									return FText::FromString(FPaths::GetCleanFilename(S->ActiveUIProjectPath));
								})
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
							]
						]
					]

					// Chevron ▸
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0)
					[
						SNew(STextBlock)
						.Visibility_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && !S->ActiveUIProjectPath.IsEmpty()) ? EVisibility::Visible : EVisibility::Collapsed; })
						.Text(FText::FromString(TEXT("▸")))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]

					// Screen Dropdown (Shared Layout WBP_* + Built-in Templates + Custom WBP Browser)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SComboButton)
						.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
						.ContentPadding(FMargin(9.0f, 4.0f))
						.ToolTipText(LOCTEXT("ScreenChainTip", "Active Screen (shared WBP_* layout). Click to switch project screens, built-in templates, or browse any custom WBP_*."))
						.OnGetMenuContent(FOnGetContent::CreateSP(this, &SUIForgeThemePreviewTab::BuildScreenContextMenuContent))
						.ButtonContent()
						[
							SNew(STextBlock)
							.Text_Lambda([WeakSelf]()
							{
								if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
								{
									return FText::FromString(Self->GetScreenDisplayLabel(Self->ActiveMode));
								}
								return FText::GetEmpty();
							})
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
						]
					]

					// Chevron ▸
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("▸")))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]

					// Skin Dropdown Pill (Cyan = Default, Amber = Event/Variant, Muted = Read-Only Demo)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SComboButton)
						.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
						.ContentPadding(FMargin(9.0f, 4.0f))
						.ToolTipText(LOCTEXT("SkinChainTip", "Active Skin (swappable DA_UIF_Theme_*). Click to swap Default/Event skins or browse any Theme asset."))
						.OnGetMenuContent(FOnGetContent::CreateSP(this, &SUIForgeThemePreviewTab::BuildSkinContextMenuContent))
						.ButtonContent()
						[
							SNew(STextBlock)
							.Text_Lambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								if (!S.IsValid()) { return FText::GetEmpty(); }
								if (S->IsDemoThemeAsset())
								{
									return FText::FromString(FString::Printf(TEXT("SKIN: DEMO (%s)"), IsValid(S->PreviewTheme) ? *S->PreviewTheme->GetName().Replace(TEXT("DA_UIF_Theme_"), TEXT("")) : TEXT("None")));
								}
								if (S->bComparingDefaultSkin)
								{
									return LOCTEXT("SkinPreviewDefaultPill", "PREVIEW: DEFAULT");
								}
								if (!S->ActiveProjectVariantName.IsEmpty())
								{
									return FText::FromString(FString::Printf(TEXT("SKIN: %s"), *S->ActiveProjectVariantName));
								}
								if (!S->ActiveUIProjectPath.IsEmpty())
								{
									return LOCTEXT("SkinDefaultPill", "SKIN: Default");
								}
								return FText::FromString(IsValid(S->PreviewTheme) ? FString::Printf(TEXT("SKIN: %s"), *S->PreviewTheme->GetName().Replace(TEXT("DA_UIF_Theme_"), TEXT(""))) : TEXT("SKIN: None"));
							})
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity_Lambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								if (!S.IsValid() || S->IsDemoThemeAsset())
								{
									return FSlateColor(FUIForgeStyle::TextMuted());
								}
								if (S->bComparingDefaultSkin)
								{
									return FSlateColor(FUIForgeStyle::AccentCyan());
								}
								return FSlateColor(!S->ActiveProjectVariantName.IsEmpty() ? FUIForgeStyle::AccentAmber() : FUIForgeStyle::AccentCyan());
							})
						]
					]

					// Inline [ + Event ] Trigger
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("TopBarPlusEventBtn", "+ Event"),
							FUIForgeStyle::AmberButtonStyle(),
							FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateLambda([WeakSelf]()
							{
								if (auto S = WeakSelf.Pin())
								{
									S->OpenDuplicateVariantModal(S->ActiveUIProjectPath);
								}
								return FReply::Handled();
							}),
							TAttribute<bool>::CreateLambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								return S.IsValid() && !S->ActiveUIProjectPath.IsEmpty() && !S->bComparingDefaultSkin;
							}),
							FMargin(8.0f, 4.0f), 9,
							LOCTEXT("TopBarPlusEventTip", "Create a new Event / Variant Skin (e.g. Winter, Halloween) without altering Default or any Blueprint layout."))
					]
				]

				// Primary Action Buttons + Condensing "Theme ▾" menu
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeActionButton(
						LOCTEXT("NewScreenCTA", "+ NEW SCREEN"),
						FUIForgeStyle::GreenButtonStyle(),
						FUIForgeStyle::TextOnAccent(),
						FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleNewScreenClicked),
						true, FMargin(10.0f, 6.0f), 9)
				]
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(SComboButton)
					.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
					.ContentPadding(FMargin(10.0f, 5.0f))
					.ToolTipText(LOCTEXT("ThemeMenuTip", "Sync Widgets, Copy & Rename, Build From Theme, and Export JSON."))
					.OnGetMenuContent(FOnGetContent::CreateSP(this, &SUIForgeThemePreviewTab::BuildThemeActionsMenuContent))
					.ButtonContent()
					[
						SNew(STextBlock)
						.Text(LOCTEXT("ThemeMenuLbl", "Theme"))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
					]
				]
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBox)
						.Visibility_Lambda([WeakSelf]()
						{
							auto S = WeakSelf.Pin();
							if (S.IsValid() && IsValid(S->CustomWidgetBlueprint))
							{
								const UPackage* Pkg = S->CustomWidgetBlueprint->GetOutermost();
								if (Pkg && Pkg != GetTransientPackage() && !Pkg->HasAnyFlags(RF_Transient))
								{
									const FString PkgName = Pkg->GetName();
									if (PkgName.StartsWith(TEXT("/Game/"), ESearchCase::CaseSensitive)
										&& (S->ActiveUIProjectPath.IsEmpty() || !PkgName.StartsWith(S->ActiveUIProjectPath + TEXT("/"), ESearchCase::IgnoreCase)))
									{
										return EVisibility::Visible;
									}
								}
							}
							return EVisibility::Collapsed;
						})
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("ToProjectCTAAmber", "To Project…"),
								FUIForgeStyle::AmberButtonStyle(),
								FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateLambda([WeakSelf]()
								{
									if (auto S = WeakSelf.Pin())
									{
										S->OpenSaveScreenToProjectModal(S->ActiveUIProjectPath);
									}
									return FReply::Handled();
								}),
								true, FMargin(9.0f, 5.0f), 9,
								LOCTEXT("ToProjectTipAmber", "This /Game/ screen is outside the active UI project. Click to safely duplicate it into a /Game/UI/<Project> folder (original untouched)."))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBox)
						.Visibility_Lambda([WeakSelf]()
						{
							auto S = WeakSelf.Pin();
							if (S.IsValid() && IsValid(S->CustomWidgetBlueprint))
							{
								const UPackage* Pkg = S->CustomWidgetBlueprint->GetOutermost();
								if (Pkg && Pkg != GetTransientPackage() && !Pkg->HasAnyFlags(RF_Transient))
								{
									const FString PkgName = Pkg->GetName();
									if (PkgName.StartsWith(TEXT("/Game/"), ESearchCase::CaseSensitive)
										&& (S->ActiveUIProjectPath.IsEmpty() || !PkgName.StartsWith(S->ActiveUIProjectPath + TEXT("/"), ESearchCase::IgnoreCase)))
									{
										return EVisibility::Collapsed;
									}
								}
							}
							return EVisibility::Visible;
						})
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("ToProjectCTADefault", "To Project…"),
								FUIForgeStyle::DefaultButtonStyle(),
								FUIForgeStyle::TextPrimary(),
								FOnClicked::CreateLambda([WeakSelf]()
								{
									if (auto S = WeakSelf.Pin())
									{
										S->OpenSaveScreenToProjectModal(S->ActiveUIProjectPath);
									}
									return FReply::Handled();
								}),
								TAttribute<bool>::CreateLambda([WeakSelf]()
								{
									auto S = WeakSelf.Pin();
									return S.IsValid() && (IsValid(S->CustomWidgetBlueprint) || IsValid(S->PreviewTheme));
								}),
								FMargin(9.0f, 5.0f), 9,
								LOCTEXT("ToProjectTip", "Safely duplicate the open screen & theme into a /Game/UI/<Project> folder (original asset is left untouched)."))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3, 0, 0, 0)
					[
						FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoToProject", "To Project: Safely duplicates the currently open screen and its Theme Data Asset into a /Game/UI/<Project>/ folder without touching the original file. Turns amber when editing an external /Game/ screen."))
					]
				]
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("SaveCTA", "SAVE"),
							FUIForgeStyle::CyanButtonStyle(),
							FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleSaveThemeClicked),
							TAttribute<bool>::CreateLambda([WeakSelf]()
							{
								TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
								return Self.IsValid() && IsValid(Self->PreviewTheme) && !Self->bShowBeforeSnapshot && !Self->bComparingDefaultSkin && !Self->bShowingThemeSheetOverlay;
							}),
							FMargin(11.0f, 6.0f), 9)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3, 0, 0, 0)
					[
						FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoSave", "SAVE: Compiles and writes changes in the active Theme Data Asset and custom Widget Blueprint (WBP_*) to disk. Exit BEFORE/after comparison or Theme Sheet Preview before saving."))
					]
				]
				// Compact Dark / Light Studio Theme Toggle
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeActionButton(
						bLightTheme ? LOCTEXT("DarkModeBtn", "Dark") : LOCTEXT("LightModeBtn", "Light"),
						FUIForgeStyle::DefaultButtonStyle(),
						FUIForgeStyle::TextPrimary(),
						FOnClicked::CreateLambda([WeakSelf]()
						{
							if (auto Self = WeakSelf.Pin())
							{
								Self->ToggleLightDarkTheme();
							}
							return FReply::Handled();
						}),
						true, FMargin(9.0f, 6.0f), 9,
						LOCTEXT("ThemeToggleTip", "Switch UI Forge Studio between Obsidian Studio (Dark) and Drafting Paper (Light)."))
				]

				// Compact Green AI Status Pill (jumps left drawer to AI)
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(SButton)
					.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
					.ContentPadding(FMargin(2.0f))
					.ToolTipText(LOCTEXT("AIPillTip", "Open AI Bridge drawer (status, logs & dry-run batch preview). The MCP Bridge is opt-in under Project Settings -> UI Forge Studio."))
					.OnClicked_Lambda([WeakSelf]()
					{
						if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
						{
							Self->SetActiveDrawer(EUIForgeDrawerTab::AI);
						}
						return FReply::Handled();
					})
					[
						SNew(SBorder)
						.BorderImage(FUIForgeStyle::PillBrush())
						.Padding(FMargin(10.0f, 5.0f))
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
							[
								SNew(SBox).WidthOverride(8.0f).HeightOverride(8.0f)
								[
									SNew(SBorder)
									.BorderImage(FUIForgeStyle::SolidWhiteBrush())
									.BorderBackgroundColor(this, &SUIForgeThemePreviewTab::GetBridgeStatusColor)
								]
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Text(this, &SUIForgeThemePreviewTab::GetBridgeStatusText)
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(this, &SUIForgeThemePreviewTab::GetBridgeStatusColor)
							]
						]
					]
				]

				// Compact Amber AI Queue Nudge Pill (visible ONLY when queued AI requests > 0)
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(SButton)
					.ButtonStyle(&FUIForgeStyle::AmberButtonStyle())
					.ContentPadding(FMargin(10.0f, 5.0f))
					.Visibility_Lambda([]()
					{
						UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem();
						return (Sub && Sub->GetTotalPendingAgentRequestCount() > 0) ? EVisibility::Visible : EVisibility::Collapsed;
					})
					.ToolTipText(LOCTEXT("TopBarAIQueueTip", "You have queued AI animation/overlay requests waiting on 127.0.0.1:19880. Click to copy the 1-line chat prompt for your AI agent (Claude Code / Cursor / Antigravity)."))
					.OnClicked_Lambda([WeakSelf]()
					{
						UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem();
						const FString NudgeText = SUIForgeStudioPrivate::BuildAgentQueueNudgePrompt(Sub);
						FPlatformApplicationMisc::ClipboardCopy(*NudgeText);
						if (auto S = WeakSelf.Pin())
						{
							const int32 Total = Sub ? Sub->GetTotalPendingAgentRequestCount() : 0;
							S->ShowStudioToast(
								FText::Format(LOCTEXT("TopBarCopiedNudgeFmt", "Copied! Paste into your AI chat to fulfill all {0} queued request(s)."), FText::AsNumber(Total)),
								true);
						}
						return FReply::Handled();
					})
					[
						SNew(STextBlock)
						.Text_Lambda([]()
						{
							UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem();
							const int32 Total = Sub ? Sub->GetTotalPendingAgentRequestCount() : 0;
							return FText::Format(LOCTEXT("TopBarAIQueueBtnFmt", "AI Queue ({0})"), FText::AsNumber(Total));
						})
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextOnAccent()))
					]
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 6, 0, 0)
			[
				SNew(SBox).HeightOverride(1.0f)
				[
					SNew(SBorder)
					.BorderImage(FUIForgeStyle::SolidWhiteBrush())
					.BorderBackgroundColor(FSlateColor(FUIForgeStyle::BorderSteel()))
				]
			]
		];
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildLeftDrawerPane()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	return SNew(SBorder)
		.BorderImage(FUIForgeStyle::SolidWhiteBrush())
		.BorderBackgroundColor(FSlateColor(FUIForgeStyle::PanelBg()))
		.Padding(FMargin(6.0f, 6.0f, 6.0f, 8.0f))
		[
			SNew(SVerticalBox)

			// 5-Tab Left Drawer Switcher (swaps ONLY LeftDrawerHost; center canvas NEVER disappears!)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 0, 0, 6)
			[
				SNew(SBorder)
				.BorderImage(FUIForgeStyle::DarkWellBrush())
				.Padding(FMargin(2.0f, 2.0f, 2.0f, 0.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.05f)
					[
						FUIForgeStyle::MakeDrawerTabButton(LOCTEXT("DrThemes", "PROJECTS"),
							TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->ActiveDrawer == EUIForgeDrawerTab::Themes; }),
							FOnClicked::CreateLambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->SetActiveDrawer(EUIForgeDrawerTab::Themes); } return FReply::Handled(); }))
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						FUIForgeStyle::MakeDrawerTabButton(LOCTEXT("DrElements", "ELEMENTS"),
							TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->ActiveDrawer == EUIForgeDrawerTab::Elements; }),
							FOnClicked::CreateLambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->SetActiveDrawer(EUIForgeDrawerTab::Elements); } return FReply::Handled(); }))
					]
					+ SHorizontalBox::Slot().FillWidth(0.9f)
					[
						FUIForgeStyle::MakeDrawerTabButton(LOCTEXT("DrMaterials", "ASSETS"),
							TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->ActiveDrawer == EUIForgeDrawerTab::Materials; }),
							FOnClicked::CreateLambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->SetActiveDrawer(EUIForgeDrawerTab::Materials); } return FReply::Handled(); }))
					]
					+ SHorizontalBox::Slot().FillWidth(0.95f)
					[
						FUIForgeStyle::MakeDrawerTabButton(LOCTEXT("DrPresets", "PRESETS"),
							TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->ActiveDrawer == EUIForgeDrawerTab::Presets; }),
							FOnClicked::CreateLambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->SetActiveDrawer(EUIForgeDrawerTab::Presets); } return FReply::Handled(); }))
					]
					+ SHorizontalBox::Slot().FillWidth(0.65f)
					[
						FUIForgeStyle::MakeDrawerTabButton(LOCTEXT("DrAI", "AI"),
							TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->ActiveDrawer == EUIForgeDrawerTab::AI; }),
							FOnClicked::CreateLambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->SetActiveDrawer(EUIForgeDrawerTab::AI); } return FReply::Handled(); }))
					]
				]
			]

			// Active Drawer Content
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			[
				SAssignNew(LeftDrawerHost, SBox)
			]
		];
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildCenterCanvasPane()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	auto MakeToggleChip = [WeakSelf](const FText& Label, TFunction<bool()> Getter, TFunction<void()> Toggler, const FText& ToolTip = FText::GetEmpty()) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
			.ContentPadding(FMargin(10.0f, 5.0f))
			.ToolTipText(ToolTip)
			.OnClicked_Lambda([WeakSelf, Toggler = MoveTemp(Toggler)]()
			{
				if (WeakSelf.IsValid()) { Toggler(); }
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity_Lambda([WeakSelf, Getter = MoveTemp(Getter)]()
				{
					return FSlateColor((WeakSelf.IsValid() && Getter()) ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextMuted());
				})
			];
	};

	return SNew(SVerticalBox)

		// Compact v2.9.0 Canvas Toolbar: [EDIT | TEST] [Grid] [Snap] [Guides ▾] [16:9 ▾] [- Fit 100% +] [QA ▾] [Before/After] [Refresh]
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(SBorder)
			.BorderImage(FUIForgeStyle::SolidWhiteBrush())
			.BorderBackgroundColor(FSlateColor(FUIForgeStyle::CardBg()))
			.Padding(FMargin(8.0f, 5.0f))
			[
				SNew(SWrapBox)
				.UseAllottedSize(true)
				.InnerSlotPadding(FVector2D(4.0f, 4.0f))

				// Segmented EDIT | TEST Toggle (TEST lets real hover/press/click pass straight through to live UButtons!)
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBorder)
						.BorderImage(FUIForgeStyle::DarkWellBrush())
						.Padding(FMargin(2.0f))
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SNew(SBorder)
								.BorderImage(FUIForgeStyle::PillBrush())
								.BorderBackgroundColor_Lambda([WeakSelf]()
								{
									auto S = WeakSelf.Pin();
									return FSlateColor((S.IsValid() && !S->bTestClickMode) ? FUIForgeStyle::AccentPrimary() : FLinearColor::Transparent);
								})
								.Padding(FMargin(0.0f))
								[
									SNew(SButton)
									.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
									.ContentPadding(FMargin(8.0f, 4.0f))
									.ToolTipText(LOCTEXT("EditModeTip", "EDIT mode: click to select, drag (>4px) to move & resize widgets."))
									.OnClicked_Lambda([WeakSelf]()
									{
										if (auto S = WeakSelf.Pin())
										{
											S->bTestClickMode = false;
											S->StopStudioMusicPreview();
											if (IsValid(S->ActiveController))
											{
												S->ActiveController->SetAllowEditorAudioPreview(false);
											}
											if (S->PreviewHost.IsValid() && S->SettleFramesRemaining == 0)
											{
												S->PreviewHost->SetVisibility(EVisibility::HitTestInvisible);
											}
										}
										return FReply::Handled();
									})
									[
										SNew(STextBlock)
										.Text(LOCTEXT("EditModeLbl", "EDIT"))
										.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
										.ColorAndOpacity_Lambda([WeakSelf]()
										{
											auto S = WeakSelf.Pin();
											return FSlateColor((S.IsValid() && !S->bTestClickMode) ? FUIForgeStyle::TextOnAccent() : FUIForgeStyle::TextMuted());
										})
									]
								]
							]
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SNew(SBorder)
								.BorderImage(FUIForgeStyle::PillBrush())
								.BorderBackgroundColor_Lambda([WeakSelf]()
								{
									auto S = WeakSelf.Pin();
									return FSlateColor((S.IsValid() && S->bTestClickMode) ? FUIForgeStyle::AccentSecondary() : FLinearColor::Transparent);
								})
								.Padding(FMargin(0.0f))
								[
									SNew(SButton)
									.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
									.ContentPadding(FMargin(8.0f, 4.0f))
									.ToolTipText(LOCTEXT("TestModeTip", "TEST mode: clicks & hover pass straight through to live UButtons (real Hover/Pressed/Active sprite switching!)."))
									.OnClicked_Lambda([WeakSelf]()
									{
										if (auto S = WeakSelf.Pin())
										{
											S->bTestClickMode = true;
											if (S->PreviewHost.IsValid() && S->SettleFramesRemaining == 0)
											{
												S->PreviewHost->SetVisibility(EVisibility::Visible);
											}
											if (IsValid(S->ActiveController))
											{
												S->ActiveController->ClearAllElementManualStates();
												S->ActiveController->SetAllowEditorAudioPreview(true);
											}
											S->ActivePreviewState = EUIForgePreviewState::Idle;
										}
										return FReply::Handled();
									})
									[
										SNew(STextBlock)
										.Text(LOCTEXT("TestModeLbl", "TEST"))
										.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
										.ColorAndOpacity_Lambda([WeakSelf]()
										{
											auto S = WeakSelf.Pin();
											return FSlateColor((S.IsValid() && S->bTestClickMode) ? FUIForgeStyle::TextOnAccent() : FUIForgeStyle::TextMuted());
										})
									]
								]
							]
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3, 0, 0, 0)
					[
						FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoEditTest", "EDIT | TEST: Use EDIT mode to click, drag, and resize widgets with the 8-handle box. Switch to TEST mode to hover and click real buttons live with their Hover/Pressed/Active sprites and sounds."))
					]
				]

				+ SWrapBox::Slot().VAlign(VAlign_Center) [ MakeToggleChip(LOCTEXT("GridBtn", "Grid"), [WeakSelf](){ auto S = WeakSelf.Pin(); return S.IsValid() && S->bShowGrid; }, [WeakSelf](){ if (auto S = WeakSelf.Pin()) { S->bShowGrid = !S->bShowGrid; } }) ]
				+ SWrapBox::Slot().VAlign(VAlign_Center) [ MakeToggleChip(LOCTEXT("SnapBtn", "Snap"), [WeakSelf](){ auto S = WeakSelf.Pin(); return S.IsValid() && S->bSnapToGrid; }, [WeakSelf](){ if (auto S = WeakSelf.Pin()) { S->bSnapToGrid = !S->bSnapToGrid; } }) ]
				+ SWrapBox::Slot().VAlign(VAlign_Center) [ MakeToggleChip(
					LOCTEXT("BoxBtn", "Box"),
					[WeakSelf](){ auto S = WeakSelf.Pin(); return S.IsValid() && S->bShowSelectionChrome; },
					[WeakSelf](){ if (auto S = WeakSelf.Pin()) { S->bShowSelectionChrome = !S->bShowSelectionChrome; if (S->CanvasOverlay.IsValid()) { S->CanvasOverlay->Invalidate(EInvalidateWidgetReason::Paint); } } },
					LOCTEXT("BoxBtnTip", "Show/hide the selection frame and resize handles (Shortcut: H). While dragging or resizing, chrome auto-ghosts to thin corner ticks with live neighbor gap readouts.")) ]

				// Guides ▾ dropdown (Thirds, Thumb, Wireframe, Safe Area, + V Guide, + H Guide, Clear Guides)
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SComboButton)
						.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
						.ContentPadding(FMargin(9.0f, 4.0f))
						.ToolTipText(LOCTEXT("GuidesMenuTip", "Thirds, Thumb Zones, Wireframe, Safe Area, and movable X/Y ruler guidelines."))
						.OnGetMenuContent(FOnGetContent::CreateSP(this, &SUIForgeThemePreviewTab::BuildGuidesMenuContent))
						.ButtonContent()
						[
							SNew(STextBlock)
							.Text_Lambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								const int32 GCount = S.IsValid() ? (S->CachedVerticalGuides.Num() + S->CachedHorizontalGuides.Num()) : 0;
								return GCount > 0
									? FText::Format(LOCTEXT("GuidesMenuCount", "Guides ({0})"), FText::AsNumber(GCount))
									: LOCTEXT("GuidesMenuLbl", "Guides");
							})
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity_Lambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								const bool bAny = S.IsValid() && (S->bShowRuleOfThirds || S->bShowThumbZones || S->bShowWireframe || S->ActiveSafeAreaGuide != EUIForgeSafeAreaGuide::None || S->CachedVerticalGuides.Num() > 0 || S->CachedHorizontalGuides.Num() > 0);
								return FSlateColor(bAny ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextPrimary());
							})
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3, 0, 0, 0)
					[
						FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoGuidesSafeZone", "Guides / Safe Zone: Toggle Rule of Thirds, mobile Thumb Zones, Wireframe outlines, Notch/TV Safe Areas, and draggable X/Y ruler guides to keep HUD elements aligned and readable on every screen."))
					]
				]

				// Aspect Ratio Dropdown
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(118.0f).MinDesiredHeight(26.0f)
					[
						SNew(SComboBox<TSharedPtr<FString>>)
						.OptionsSource(&AspectPresetOptions)
						.InitiallySelectedItem(SelectedAspectPresetOption)
						.OnGenerateWidget_Lambda([](TSharedPtr<FString> Item) -> TSharedRef<SWidget>
						{
							return SNew(SBox).Padding(FMargin(6, 4))
							[
								SNew(STextBlock)
								.Text(FText::FromString(Item.IsValid() ? *Item : TEXT("")))
								.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
							];
						})
						.OnSelectionChanged_Lambda([WeakSelf](TSharedPtr<FString> Item, ESelectInfo::Type)
						{
							if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
							{
								if (Item.IsValid())
								{
									Self->SelectedAspectPresetOption = Item;
									Self->ActiveCanvasDims = SUIForgeStudioPrivate::ParseAspectPresetDims(*Item);
									if (Self->CanvasOverlay.IsValid())
									{
										Self->CanvasOverlay->SetCanvasDimensions(Self->ActiveCanvasDims);
									}
									Self->RefreshCanvasOverlayRects();
								}
							}
						})
						.Content()
						[
							SNew(STextBlock)
							.Text_Lambda([WeakSelf]()
							{
								if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
								{
									return FText::FromString(Self->SelectedAspectPresetOption.IsValid() ? *Self->SelectedAspectPresetOption : TEXT("16:9 Landscape"));
								}
								return FText::FromString(TEXT("16:9 Landscape"));
							})
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
						]
					]
				]

				// QA ▾ dropdown (Pseudo +40%, Colorblind, Wrap SafeZone)
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(SComboButton)
					.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
					.ContentPadding(FMargin(9.0f, 4.0f))
					.ToolTipText(LOCTEXT("QAMenuTip", "Localization pseudo-expansion, colorblind simulation, and SafeZone wrapper."))
					.OnGetMenuContent(FOnGetContent::CreateSP(this, &SUIForgeThemePreviewTab::BuildQAMenuContent))
					.ButtonContent()
					[
						SNew(STextBlock)
						.Text(LOCTEXT("QAMenuLbl", "QA"))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity_Lambda([WeakSelf]()
						{
							auto S = WeakSelf.Pin();
							const bool bAny = S.IsValid() && (S->bPseudoLocEnabled || S->ActiveColorblindMode != EUIForgeColorblindMode::Normal);
							return FSlateColor(bAny ? FUIForgeStyle::AccentAmber() : FUIForgeStyle::TextPrimary());
						})
					]
				]

				// Before / After Snapshot Toggle
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(SButton)
					.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
					.ContentPadding(FMargin(9.0f, 4.0f))
					.OnClicked_Lambda([WeakSelf]()
					{
						if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
						{
							Self->ApplySnapshotComparison(!Self->bShowBeforeSnapshot);
						}
						return FReply::Handled();
					})
					[
						SNew(STextBlock)
						.Text_Lambda([WeakSelf]()
						{
							const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
							return (Self.IsValid() && Self->bShowBeforeSnapshot) ? LOCTEXT("AfterLbl", "SHOWING: BEFORE") : LOCTEXT("BeforeAfterLbl", "Before / After");
						})
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity_Lambda([WeakSelf]()
						{
							const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
							return FSlateColor((Self.IsValid() && Self->bShowBeforeSnapshot) ? FUIForgeStyle::AccentAmber() : FUIForgeStyle::TextPrimary());
						})
					]
				]

				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([WeakSelf]()
					{
						if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
						{
							return FText::FromString(FString::Printf(TEXT("%.0f × %.0f"), Self->ActiveCanvasDims.X, Self->ActiveCanvasDims.Y));
						}
						return LOCTEXT("CanvasResFallback", "1600 × 900");
					})
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
				]
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeActionButton(
						LOCTEXT("RefreshMini", "Refresh"),
						FUIForgeStyle::DefaultButtonStyle(),
						FUIForgeStyle::TextPrimary(),
						FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleRefreshClicked),
						true, FMargin(9.0f, 4.0f), 9)
				]
				// Compact Zoom & Pan Pills: [-] [Fit] [100%] [+]
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(SBorder)
					.BorderImage(FUIForgeStyle::DarkWellBrush())
					.Padding(FMargin(2.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("ZoomOutBtn", "−"),
								FUIForgeStyle::GhostButtonStyle(),
								FUIForgeStyle::TextPrimary(),
								FOnClicked::CreateLambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->SetCanvasZoom(S->CanvasZoom - 0.1f); } return FReply::Handled(); }),
								true, FMargin(7.0f, 3.0f), 9,
								LOCTEXT("ZoomOutTip", "Zoom out (-10%, or Ctrl+Wheel)."))
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("ZoomFitBtn", "Fit"),
								FUIForgeStyle::GhostButtonStyle(),
								FUIForgeStyle::AccentPrimary(),
								FOnClicked::CreateLambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->ResetCanvasZoomAndPan(); } return FReply::Handled(); }),
								true, FMargin(7.0f, 3.0f), 9,
								LOCTEXT("ZoomFitTip", "Reset zoom to 100% Fit and clear pan offset."))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3, 0)
						[
							SNew(SButton)
							.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
							.ContentPadding(FMargin(5.0f, 3.0f))
							.ToolTipText(LOCTEXT("Zoom100Tip", "Reset zoom to 100%. Use Ctrl+Wheel to zoom and Middle-Mouse or Space+Drag to pan."))
							.OnClicked_Lambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->SetCanvasZoom(1.0f); } return FReply::Handled(); })
							[
								SNew(STextBlock)
								.Text_Lambda([WeakSelf]()
								{
									const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
									const int32 Pct = Self.IsValid() ? FMath::RoundToInt(Self->CanvasZoom * 100.0f) : 100;
									return FText::FromString(FString::Printf(TEXT("%d%%"), Pct));
								})
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
							]
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("ZoomInBtn", "+"),
								FUIForgeStyle::GhostButtonStyle(),
								FUIForgeStyle::TextPrimary(),
								FOnClicked::CreateLambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->SetCanvasZoom(S->CanvasZoom + 0.1f); } return FReply::Handled(); }),
								true, FMargin(7.0f, 3.0f), 9,
								LOCTEXT("ZoomInTip", "Zoom in (+10%, or Ctrl+Wheel)."))
						]
					]
				]
				// Subtle chip explaining canvas drag is disabled when no Theme is active
				+ SWrapBox::Slot().VAlign(VAlign_Center)
				[
					SNew(SBorder)
					.Visibility_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && !IsValid(S->PreviewTheme)) ? EVisibility::Visible : EVisibility::Collapsed; })
					.BorderImage(FUIForgeStyle::PillBrush())
					.Padding(FMargin(8.0f, 2.0f))
					[
						SNew(STextBlock)
						.Text(LOCTEXT("NoThemeDragChip", "Drag off — assign a Theme"))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
					]
				]
			]
		]

		// Slim Contextual Event Skin Strip (collapsed on Default or Demo)
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			BuildEventSkinCanvasStrip()
		]

		// Always-Live Dynamic Canvas Viewport + optional Theme-Only Sheet Overlay (HARD-CLIPPED!)
		+ SVerticalBox::Slot()
		.FillHeight(1.0f)
		[
			SNew(SBorder)
			.BorderImage(FUIForgeStyle::SolidWhiteBrush())
			.BorderBackgroundColor(FSlateColor(FUIForgeStyle::CanvasBackdrop()))
			.Clipping(EWidgetClipping::ClipToBoundsAlways)
			.Padding(8.0f)
			[
				SNew(SUIForgeStudioPrivate::SUIForgeCanvasViewport)
				.OnZoomIn_Lambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->SetCanvasZoom(S->CanvasZoom + 0.1f); } })
				.OnZoomOut_Lambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->SetCanvasZoom(S->CanvasZoom - 0.1f); } })
				.OnPanDelta([WeakSelf](const FVector2D& Delta) { if (auto S = WeakSelf.Pin()) { S->PanCanvasBy(Delta); } })
				.IsTestMode([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->bTestClickMode; })
				[
					SNew(SOverlay)
					.Clipping(EWidgetClipping::ClipToBoundsAlways)
					+ SOverlay::Slot()
					[
						SNew(SBox)
						.Visibility_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && S->bShowingThemeSheetOverlay) ? EVisibility::Collapsed : EVisibility::Visible; })
						.RenderTransformPivot(FVector2D(0.5f, 0.5f))
						.RenderTransform_Lambda([WeakSelf]() -> TOptional<FSlateRenderTransform>
						{
							const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
							if (!Self.IsValid()) { return TOptional<FSlateRenderTransform>(); }
							return FSlateRenderTransform(Self->CanvasZoom, FVector2f(Self->CanvasPanOffset));
						})
						[
							SNew(SScaleBox)
							.Stretch(EStretch::ScaleToFit)
							[
								SAssignNew(CanvasOverlay, SUIForgeCanvasOverlay)
								.bShowGrid_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->bShowGrid; })
								.bSnapToGrid_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->bSnapToGrid; })
								.bShowWireframe_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->bShowWireframe; })
								.bShowRuleOfThirds_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->bShowRuleOfThirds; })
								.bShowThumbZones_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->bShowThumbZones; })
								.bUseFine4px8pxGrid_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->bUseFine4px8pxGrid; })
								.bPseudoLocActive_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->bPseudoLocEnabled; })
								.ColorblindMode_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() ? S->ActiveColorblindMode : EUIForgeColorblindMode::Normal; })
								.SafeAreaGuide_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() ? S->ActiveSafeAreaGuide : EUIForgeSafeAreaGuide::None; })
								.SelectedElement_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() ? S->SelectedElementName : NAME_None; })
								.bAllowInteraction_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && IsValid(S->PreviewTheme) && !S->bShowBeforeSnapshot && !S->bComparingDefaultSkin && !S->bShowingThemeSheetOverlay; })
								.bPassThroughMode_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->bTestClickMode; })
								.bShowNineSliceGuides_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return !S.IsValid() || S->bShowNineSliceGuides; })
								.bShowSelectionChrome_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return !S.IsValid() || S->bShowSelectionChrome; })
								.OnToggleSelectionChrome_Lambda([WeakSelf]()
								{
									if (auto S = WeakSelf.Pin())
									{
										S->bShowSelectionChrome = !S->bShowSelectionChrome;
										if (S->CanvasOverlay.IsValid())
										{
											S->CanvasOverlay->Invalidate(EInvalidateWidgetReason::Paint);
										}
									}
								})
								.OnSelectElement(FOnUIForgeCanvasSelectElement::CreateSP(this, &SUIForgeThemePreviewTab::HandleCanvasSelectElement))
								.OnOffsetChanged(FOnUIForgeCanvasOffsetChanged::CreateSP(this, &SUIForgeThemePreviewTab::HandleCanvasOffsetChanged))
								.OnSizeChanged(FOnUIForgeCanvasSizeChanged::CreateSP(this, &SUIForgeThemePreviewTab::HandleCanvasSizeChanged))
								.OnDragEnded(FOnUIForgeCanvasDragEnded::CreateSP(this, &SUIForgeThemePreviewTab::HandleCanvasDragEnded))
								.OnDeleteElement(FOnUIForgeCanvasDeleteElement::CreateSP(this, &SUIForgeThemePreviewTab::HandleCanvasDeleteElement))
								.OnRenameElement(FOnUIForgeCanvasRenameElement::CreateSP(this, &SUIForgeThemePreviewTab::HandleCanvasRenameElement))
								.OnElementContextMenu(FOnUIForgeCanvasContextMenu::CreateSP(this, &SUIForgeThemePreviewTab::HandleCanvasElementContextMenu))
								.OnGuidesChanged(FOnUIForgeCanvasGuidesChanged::CreateSP(this, &SUIForgeThemePreviewTab::HandleCanvasGuidesChanged))
								.OnQueryDragMetrics(FOnUIForgeCanvasQueryDragMetrics::CreateSP(this, &SUIForgeThemePreviewTab::HandleQueryCanvasDragMetrics))
								[
									SAssignNew(PreviewHost, SBox)
								]
							]
						]
					]
					+ SOverlay::Slot()
					[
						SAssignNew(ThemeSheetOverlayHost, SBox)
						.Visibility_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && S->bShowingThemeSheetOverlay) ? EVisibility::Visible : EVisibility::Collapsed; })
					]
				]
			]
		]

		// Bottom Quick-Screen Pill Strip
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			BuildScreenQuickStrip()
		];
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildScreenQuickStrip()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	auto MakeScreenPill = [this, WeakSelf](const FText& Label, EUIForgeStudioMode Mode) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
			.ContentPadding(FMargin(10.0f, 5.0f))
			.OnClicked(this, &SUIForgeThemePreviewTab::HandleScreenSwitchClicked, Mode)
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity_Lambda([WeakSelf, Mode]()
				{
					auto S = WeakSelf.Pin();
					return FSlateColor((S.IsValid() && !S->bShowingThemeSheetOverlay && S->ActiveMode == Mode) ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextPrimary());
				})
			];
	};

	// ONLY real live WBP Screens appear in the Screens bar. Theme-only assets live in PROJECTS!
	return SNew(SBorder)
		.BorderImage(FUIForgeStyle::SolidWhiteBrush())
		.BorderBackgroundColor(FSlateColor(FUIForgeStyle::PanelBg()))
		.Padding(FMargin(8.0f, 5.0f))
		[
			SNew(SScrollBox)
			.Orientation(Orient_Horizontal)
			+ SScrollBox::Slot()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("QuickStripHdr", "TEMPLATES:"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ MakeScreenPill(LOCTEXT("QS_ARPG", "Action RPG HUD"), EUIForgeStudioMode::ActionRPGHUD) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ MakeScreenPill(LOCTEXT("QS_Show", "Showcase"), EUIForgeStudioMode::MaterialLab) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ MakeScreenPill(LOCTEXT("QS_Menu", "Main Menu"), EUIForgeStudioMode::MainMenu) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ MakeScreenPill(LOCTEXT("QS_Inv", "Inv Loadout"), EUIForgeStudioMode::InventoryLoadout) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ MakeScreenPill(LOCTEXT("QS_Loot", "Victory Loot"), EUIForgeStudioMode::VictoryLootModal) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 4, 0)
				[
					SNew(STextBlock)
					.Visibility_Lambda([WeakSelf]()
					{
						auto S = WeakSelf.Pin();
						EUIForgeLayoutTemplate Unused;
						return (S.IsValid() && !IsValid(S->CustomWidgetBlueprint) && S->TryGetTemplatePresetForMode(S->ActiveMode, Unused))
							? EVisibility::Visible : EVisibility::Collapsed;
					})
					.Text(LOCTEXT("QuickTplSkinHdr", "SKIN:"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2, 0)
				[
					SNew(SHorizontalBox)
					.Visibility_Lambda([WeakSelf]()
					{
						auto S = WeakSelf.Pin();
						EUIForgeLayoutTemplate Unused;
						return (S.IsValid() && !IsValid(S->CustomWidgetBlueprint) && S->TryGetTemplatePresetForMode(S->ActiveMode, Unused))
							? EVisibility::Visible : EVisibility::Collapsed;
					})
					+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("TplSkinFlame", "Flame"),
							FUIForgeStyle::DefaultButtonStyle(),
							FUIForgeStyle::AccentAmber(),
							FOnClicked::CreateLambda([WeakSelf]()
							{
								if (auto S = WeakSelf.Pin()) { S->ApplyTemplateVariant(S->ActiveMode, TEXT("")); }
								return FReply::Handled();
							}),
							true, FMargin(8, 3), 9)
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("TplSkinFrost", "Frost"),
							FUIForgeStyle::DefaultButtonStyle(),
							FUIForgeStyle::AccentCyan(),
							FOnClicked::CreateLambda([WeakSelf]()
							{
								if (auto S = WeakSelf.Pin()) { S->ApplyTemplateVariant(S->ActiveMode, TEXT("Frost")); }
								return FReply::Handled();
							}),
							true, FMargin(8, 3), 9)
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("TplSkinVoid", "Void"),
							FUIForgeStyle::DefaultButtonStyle(),
							FLinearColor(0.78f, 0.44f, 1.0f, 1.0f),
							FOnClicked::CreateLambda([WeakSelf]()
							{
								if (auto S = WeakSelf.Pin()) { S->ApplyTemplateVariant(S->ActiveMode, TEXT("Void")); }
								return FReply::Handled();
							}),
							true, FMargin(8, 3), 9)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("ThemeOnlyMovedHint", "<- Projects & variants live in PROJECTS tab"))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
				]
			]
		];
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildRightInspectorPane()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	return SNew(SBorder)
		.BorderImage(FUIForgeStyle::SolidWhiteBrush())
		.BorderBackgroundColor(FSlateColor(FUIForgeStyle::PanelBg()))
		.Padding(FMargin(10.0f))
		[
			SNew(SVerticalBox)

			// Spacious Selected Element Header Card
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 0, 0, 8)
			[
				FUIForgeStyle::MakeCard(
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text_Lambda([WeakSelf]()
							{
								TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
								return (!Self.IsValid() || Self->SelectedElementName.IsNone())
									? LOCTEXT("NoElemSel", "No Element Selected")
									: FText::FromName(Self->SelectedElementName);
							})
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(SBorder)
							.BorderImage(FUIForgeStyle::PillBrush())
							.BorderBackgroundColor_Lambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								if (!S.IsValid() || S->IsDemoThemeAsset())
								{
									return FSlateColor(FUIForgeStyle::BorderSteel() * FLinearColor(1, 1, 1, 0.35f));
								}
								return FSlateColor((!S->ActiveProjectVariantName.IsEmpty() ? FUIForgeStyle::AccentAmber() : FUIForgeStyle::AccentCyan()) * FLinearColor(1, 1, 1, 0.18f));
							})
							.Padding(FMargin(8.0f, 3.0f))
							.ToolTipText(LOCTEXT("RightScopeBadgeTip", "Style changes (colors, sprites, fonts, text, offsets, FX) save ONLY to this Theme Data Asset."))
							[
								SNew(STextBlock)
								.Text_Lambda([WeakSelf]()
								{
									auto S = WeakSelf.Pin();
									if (!S.IsValid() || S->IsDemoThemeAsset())
									{
										return LOCTEXT("ScopeReadOnlyDemo", "READ-ONLY DEMO");
									}
									if (S->bComparingDefaultSkin)
									{
										return LOCTEXT("ScopePreviewDefault", "PREVIEW: DEFAULT");
									}
									if (!S->ActiveProjectVariantName.IsEmpty())
									{
										return FText::FromString(FString::Printf(TEXT("SKIN: %s"), *S->ActiveProjectVariantName.ToUpper()));
									}
									return LOCTEXT("ScopeDefaultSkin", "SKIN: DEFAULT");
								})
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity_Lambda([WeakSelf]()
								{
									auto S = WeakSelf.Pin();
									if (!S.IsValid() || S->IsDemoThemeAsset())
									{
										return FSlateColor(FUIForgeStyle::TextMuted());
									}
									return FSlateColor(!S->ActiveProjectVariantName.IsEmpty() ? FUIForgeStyle::AccentAmber() : FUIForgeStyle::AccentCyan());
								})
							]
						]
					]
					// Row 1: Snapshot Controls + Adv FX
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0, 8, 0, 0)
					[
						SNew(SWrapBox)
						.UseAllottedSize(true)
						.InnerSlotPadding(FVector2D(4.0f, 4.0f))
						+ SWrapBox::Slot().VAlign(VAlign_Center)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("RevertElemBtn", "Revert"),
								FUIForgeStyle::DefaultButtonStyle(),
								FUIForgeStyle::TextPrimary(),
								FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleRevertSelectedClicked),
								TAttribute<bool>::CreateLambda([WeakSelf]()
								{
									auto S = WeakSelf.Pin();
									return S.IsValid() && !S->SelectedElementName.IsNone() && S->SessionSnapshot.bValid
										&& S->SessionSnapshot.Elements.Contains(S->SelectedElementName) && !S->bShowBeforeSnapshot;
								}),
								FMargin(9, 4), 9)
						]
						+ SWrapBox::Slot().VAlign(VAlign_Center)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("ResetThemeSnapBtn", "Reset"),
								FUIForgeStyle::DefaultButtonStyle(),
								FUIForgeStyle::TextMuted(),
								FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleResetThemeToSnapshotClicked),
								TAttribute<bool>::CreateLambda([WeakSelf]()
								{
									auto S = WeakSelf.Pin();
									return S.IsValid() && S->SessionSnapshot.bValid && !S->bShowBeforeSnapshot;
								}),
								FMargin(9, 4), 9)
						]
						+ SWrapBox::Slot().VAlign(VAlign_Center)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("SaveSnapBtn", "Snapshot"),
								FUIForgeStyle::DefaultButtonStyle(),
								FUIForgeStyle::AccentCyan(),
								FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleSaveSnapshotClicked),
								TAttribute<bool>::CreateLambda([WeakSelf]()
								{
									auto S = WeakSelf.Pin();
									return S.IsValid() && !S->bShowBeforeSnapshot;
								}),
								FMargin(9, 4), 9)
						]
						+ SWrapBox::Slot().VAlign(VAlign_Center)
						[
							SNew(SCheckBox)
							.IsChecked_Lambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								return (S.IsValid() && S->bAdvancedFXMode) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
							})
							.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState NewState)
							{
								if (auto S = WeakSelf.Pin())
								{
									S->bAdvancedFXMode = (NewState == ECheckBoxState::Checked);
									if (S->bShowRawDetailsView && S->ThemeDetailsView.IsValid())
									{
										S->ThemeDetailsView->ForceRefresh();
									}
									S->RebuildSelectedElementInspector();
								}
							})
							[
								SNew(STextBlock)
								.Text(LOCTEXT("AdvFXLbl", "Adv FX"))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
							]
						]
					]
					// Row 2: Element CRUD Controls (Visible, Dup, Rename, Delete)
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0, 6, 0, 0)
					[
						SNew(SWrapBox)
						.UseAllottedSize(true)
						.InnerSlotPadding(FVector2D(5.0f, 4.0f))
						+ SWrapBox::Slot().VAlign(VAlign_Center)
						[
							SNew(SCheckBox)
							.IsEnabled_Lambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								return S.IsValid() && !S->SelectedElementName.IsNone() && IsValid(S->PreviewTheme) && !S->bShowBeforeSnapshot && !S->bShowingThemeSheetOverlay;
							})
							.IsChecked_Lambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								if (!S.IsValid() || S->SelectedElementName.IsNone()) { return ECheckBoxState::Checked; }
								const FUIForgeElementStyle* Style = S->GetSelectedStyle();
								return (!Style || Style->bVisible) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
							})
							.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState)
							{
								if (auto S = WeakSelf.Pin())
								{
									if (!S->SelectedElementName.IsNone())
									{
										S->HandleToggleElementVisibility(S->SelectedElementName);
									}
								}
							})
							[
								SNew(STextBlock)
								.Text(LOCTEXT("ElemVisibleLbl", "Visible"))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
							]
						]
						+ SWrapBox::Slot().VAlign(VAlign_Center)
						[
							SNew(SCheckBox)
							.Visibility_Lambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								if (!S.IsValid() || S->SelectedElementName.IsNone() || !IsValid(S->PreviewWidget) || !IsValid(S->PreviewWidget->WidgetTree)) { return EVisibility::Collapsed; }
								const UWidget* W = S->PreviewWidget->WidgetTree->FindWidget(S->SelectedElementName);
								const bool bNonInteractive = IsValid(W)
									&& !W->IsA<UButton>() && !W->IsA<USlider>() && !W->IsA<UCheckBox>()
									&& !W->IsA<UEditableTextBox>() && !W->IsA<UEditableText>()
									&& !W->IsA<UMultiLineEditableTextBox>() && !W->IsA<UMultiLineEditableText>()
									&& !W->IsA<UComboBoxString>() && !W->IsA<USpinBox>();
								return bNonInteractive ? EVisibility::Visible : EVisibility::Collapsed;
							})
							.IsEnabled_Lambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								if (!S.IsValid() || !S->CanEditPreviewTheme() || S->SelectedElementName.IsNone()) { return false; }
								if (const FUIForgeElementStyle* St = S->GetSelectedStyle())
								{
									if (!St->FollowButtonElement.IsNone()) { return false; }
								}
								return true;
							})
							.IsChecked_Lambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								if (!S.IsValid() || S->SelectedElementName.IsNone()) { return ECheckBoxState::Unchecked; }
								const FUIForgeElementStyle* St = S->GetSelectedStyle();
								return (St && (St->bClickThrough || !St->FollowButtonElement.IsNone())) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
							})
							.ToolTipText_Lambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								const FUIForgeElementStyle* St = S.IsValid() ? S->GetSelectedStyle() : nullptr;
								if (St && !St->FollowButtonElement.IsNone())
								{
									return FText::Format(LOCTEXT("ClickThroughForcedByDecalTip", "Forced ON while linked as a Button Decal on '{0}'. Detach Decal to toggle."), FText::FromName(St->FollowButtonElement));
								}
								return LOCTEXT("ClickThroughTip", "Pass hover and clicks straight through this visual to buttons underneath (still selectable in EDIT mode).");
							})
							.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState NewState)
							{
								auto Self = WeakSelf.Pin();
								if (!Self.IsValid() || !Self->CanEditPreviewTheme() || Self->SelectedElementName.IsNone()) { return; }
								if (const FUIForgeElementStyle* Cur = Self->GetSelectedStyle())
								{
									if (!Cur->FollowButtonElement.IsNone()) { return; }
								}
								FScopedTransaction Tx(LOCTEXT("ToggleClickThroughTx", "UI Forge: Toggle Click-Through"));
								Self->PreviewTheme->Modify();
								if (FUIForgeElementStyle* St = Self->EnsureSelectedStyleMutable())
								{
									St->bClickThrough = (NewState == ECheckBoxState::Checked);
									Self->NotifyThemeEdited(false);
								}
								else
								{
									Tx.Cancel();
								}
							})
							[
								SNew(STextBlock)
								.Text(LOCTEXT("ElemClickThroughLbl", "Click-Through"))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
							]
						]
						+ SWrapBox::Slot().VAlign(VAlign_Center)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("DupElemBtn", "Dup"),
								FUIForgeStyle::DefaultButtonStyle(),
								FUIForgeStyle::TextPrimary(),
								FOnClicked::CreateLambda([WeakSelf]()
								{
									if (auto S = WeakSelf.Pin()) { S->HandleDuplicateWidget(S->SelectedElementName); }
									return FReply::Handled();
								}),
								TAttribute<bool>::CreateLambda([WeakSelf]()
								{
									auto S = WeakSelf.Pin();
									return S.IsValid() && !S->SelectedElementName.IsNone() && S->CanMutateCustomWidgetTree();
								}),
								FMargin(9, 4), 9,
								LOCTEXT("DupElemTip", "Duplicate this widget inside the custom WidgetBlueprint (requires custom WBP_*)."))
						]
						+ SWrapBox::Slot().VAlign(VAlign_Center)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("RenameElemBtn", "Rename"),
								FUIForgeStyle::DefaultButtonStyle(),
								FUIForgeStyle::AccentCyan(),
								FOnClicked::CreateLambda([WeakSelf]()
								{
									if (auto S = WeakSelf.Pin()) { S->HandleRenameWidgetClicked(S->SelectedElementName); }
									return FReply::Handled();
								}),
								TAttribute<bool>::CreateLambda([WeakSelf]()
								{
									auto S = WeakSelf.Pin();
									return S.IsValid() && !S->SelectedElementName.IsNone() && S->CanMutateCustomWidgetTree();
								}),
								FMargin(9, 4), 9,
								LOCTEXT("RenameElemTip", "Rename this widget in the custom WidgetBlueprint and migrate its Theme style entry."))
						]
						+ SWrapBox::Slot().VAlign(VAlign_Center)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("DelElemBtn", "Delete"),
								FUIForgeStyle::DangerButtonStyle(),
								FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateLambda([WeakSelf]()
								{
									if (auto S = WeakSelf.Pin()) { S->HandleDeleteWidget(S->SelectedElementName); }
									return FReply::Handled();
								}),
								TAttribute<bool>::CreateLambda([WeakSelf]()
								{
									auto S = WeakSelf.Pin();
									if (!S.IsValid() || S->SelectedElementName.IsNone() || S->bShowBeforeSnapshot || S->bComparingDefaultSkin || S->bShowingThemeSheetOverlay) { return false; }
									if (S->CanMutateCustomWidgetTree()) { return true; }
									return S->CanEditPreviewTheme() && S->PreviewTheme->FindElementStyle(S->SelectedElementName) != nullptr;
								}),
								FMargin(9, 4), 9,
								LOCTEXT("DelElemTip", "Delete this widget from the custom WBP and Theme (or remove orphaned theme entry)."))
						]
					],
					FMargin(12.0f, 10.0f),
					true)
			]

			// Scrollable Quick Cards + Collapsed-by-default Raw UE Properties
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SAssignNew(SelectedElementCardsContainer, SVerticalBox)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0, 10, 0, 4)
					[
						SAssignNew(RawDetailsExpandableArea, SExpandableArea)
						.InitiallyCollapsed(!bShowRawDetailsView)
						.BorderImage(FUIForgeStyle::CardBrush())
						.BodyBorderImage(FUIForgeStyle::DarkWellBrush())
						.HeaderPadding(FMargin(10.0f, 8.0f))
						.Padding(FMargin(6.0f))
						.OnAreaExpansionChanged_Lambda([WeakSelf](bool bExpanded)
						{
							if (auto S = WeakSelf.Pin())
							{
								S->bShowRawDetailsView = bExpanded;
								if (bExpanded)
								{
									S->SyncDetailsViewObject(S->PreviewTheme);
								}
								else if (S->ThemeDetailsView.IsValid() && SUIForgeStudioPrivate::IsSafeObjects() && !S->bIsSyncingDetailsView)
								{
									TGuardValue<bool> SyncGuard(S->bIsSyncingDetailsView, true);
									S->ThemeDetailsView->SetObject(nullptr);
								}
							}
						})
						.HeaderContent()
						[
							SNew(STextBlock)
							.Text(LOCTEXT("RawDetailsHeader", "Raw UE Properties (IDetailsView)"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						]
						.BodyContent()
						[
							SNew(SBox)
							.MinDesiredHeight(280.0f)
							.IsEnabled_Lambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								return S.IsValid() && !S->bShowBeforeSnapshot && !S->bComparingDefaultSkin && !S->IsDemoThemeAsset();
							})
							[
								ThemeDetailsView.IsValid()
									? ThemeDetailsView.ToSharedRef()
									: StaticCastSharedRef<SWidget>(SNullWidget::NullWidget)
							]
						]
					]
				]
			]
		];
}

// ============================================================================
// Left Drawer Views (Center Canvas Stays Always Live!)
// ============================================================================

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildElementsDrawer()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	auto CanAddAttr = TAttribute<bool>::CreateLambda([WeakSelf]()
	{
		auto S = WeakSelf.Pin();
		return S.IsValid() && S->CanMutateCustomWidgetTree();
	});
	auto AddTipAttr = TAttribute<FText>::CreateLambda([WeakSelf]()
	{
		auto S = WeakSelf.Pin();
		if (S.IsValid() && S->CanMutateCustomWidgetTree())
		{
			return LOCTEXT("AddWidgetEnabledTip", "Add a new widget directly into the open custom WidgetBlueprint (WBP_*).");
		}
		return LOCTEXT("AddWidgetDisabledTip", "Built-in preview screens are read-only. Click '+ NEW SCREEN' or pick a custom WBP_* in the top bar to add/delete widgets.");
	});
	auto MakeAddBtn = [WeakSelf, CanAddAttr, AddTipAttr](const FText& Label, EUIForgeAddWidgetKind Kind) -> TSharedRef<SWidget>
	{
		return FUIForgeStyle::MakeActionButton(
			Label,
			FUIForgeStyle::DefaultButtonStyle(),
			FUIForgeStyle::AccentCyan(),
			FOnClicked::CreateLambda([WeakSelf, Kind]()
			{
				if (auto S = WeakSelf.Pin()) { S->HandleAddWidgetClicked(Kind); }
				return FReply::Handled();
			}),
			CanAddAttr,
			FMargin(7.0f, 4.0f), 9,
			AddTipAttr.Get());
	};

	return SNew(SVerticalBox)
		// + Add Widget Toolbar Strip (C1 real UI builder CRUD)
		+ SVerticalBox::Slot().AutoHeight().Padding(2, 0, 2, 6)
		[
			SNew(SBorder)
			.BorderImage(FUIForgeStyle::DarkWellBrush())
			.Padding(FMargin(5.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Visibility_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && S->CanMutateCustomWidgetTree()) ? EVisibility::Visible : EVisibility::Collapsed; })
							.Text(LOCTEXT("AddStripHdrOn", "+ ADD WIDGET"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentCyan()))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 0, 0)
						[
							SNew(SBorder)
							.BorderImage(FUIForgeStyle::PillBrush())
							.BorderBackgroundColor(FSlateColor(FUIForgeStyle::BorderSteel() * FLinearColor(1, 1, 1, 0.35f)))
							.Padding(FMargin(6.0f, 1.5f))
							.ToolTipText(LOCTEXT("SharedWBPBadgeTip", "Adding, deleting, or renaming widgets updates this Widget Blueprint across all skins."))
							[
								SNew(STextBlock)
								.Text(LOCTEXT("SharedWBPBadge", "SHARED WBP"))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 8))
								.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 0, 0)
						[
							FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoAddWidget", "ADD WIDGET: Insert a new Panel, Button, Text, Image, Bar, or layout container directly onto the open custom WidgetBlueprint (WBP_*). Every new widget is attached with full 8-handle resize & drag support."))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("CleanOrphansBtn", "Clean Orphans"),
							FUIForgeStyle::GhostButtonStyle(),
							FUIForgeStyle::TextMuted(),
							FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleCleanOrphansClicked),
							TAttribute<bool>::CreateLambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								return S.IsValid() && IsValid(S->PreviewTheme) && IsValid(S->PreviewWidget) && !S->bShowBeforeSnapshot && !S->bShowingThemeSheetOverlay;
							}),
							FMargin(6.0f, 2.0f), 9,
							LOCTEXT("CleanOrphansTip", "Remove entries from PreviewTheme->ScreenGroups that no longer exist in the active WidgetTree."))
					]
				]
				// Friendly single-line onboarding bar on read-only built-in templates
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(SBorder)
					.Visibility_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && !S->CanMutateCustomWidgetTree()) ? EVisibility::Visible : EVisibility::Collapsed; })
					.BorderImage(FUIForgeStyle::PillBrush())
					.Padding(FMargin(8.0f, 4.0f))
					[
						SNew(STextBlock)
						.Text(LOCTEXT("ReadOnlyTemplateBanner", "Built-in template (read-only) — click + New Screen or Duplicate Theme to edit."))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
						.AutoWrapText(true)
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SWrapBox)
					.Visibility_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && S->CanMutateCustomWidgetTree()) ? EVisibility::Visible : EVisibility::Collapsed; })
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(4.0f, 4.0f))
					.ToolTipText(AddTipAttr)
					+ SWrapBox::Slot() [ MakeAddBtn(LOCTEXT("AddPanelBtn", "+ Panel"), EUIForgeAddWidgetKind::Panel) ]
					+ SWrapBox::Slot() [ MakeAddBtn(LOCTEXT("AddBtnBtn", "+ Button"), EUIForgeAddWidgetKind::Button) ]
					+ SWrapBox::Slot() [ MakeAddBtn(LOCTEXT("AddTextBtn", "+ Text"), EUIForgeAddWidgetKind::Text) ]
					+ SWrapBox::Slot() [ MakeAddBtn(LOCTEXT("AddImgBtn", "+ Image"), EUIForgeAddWidgetKind::Image) ]
					+ SWrapBox::Slot() [ MakeAddBtn(LOCTEXT("AddBarBtn", "+ Bar"), EUIForgeAddWidgetKind::Bar) ]
					+ SWrapBox::Slot()
					[
						SNew(SComboButton)
						.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
						.ContentPadding(FMargin(7.0f, 4.0f))
						.IsEnabled(CanAddAttr)
						.OnGetMenuContent(FOnGetContent::CreateSP(this, &SUIForgeThemePreviewTab::BuildMoreWidgetsMenuContent))
						.ButtonContent()
						[
							SNew(STextBlock)
							.Text(LOCTEXT("AddMoreBtn", "+ More"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
						]
					]
				]
			]
		]
		// Search input
		+ SVerticalBox::Slot().AutoHeight().Padding(2, 0, 2, 4)
		[
			SNew(SBox).MinDesiredHeight(30.0f)
			[
				SNew(SEditableTextBox)
				.HintText(LOCTEXT("SearchWidgetsHint", "Search widgets or text..."))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
				.Text(FText::FromString(WidgetSearchText))
				.OnTextChanged_Lambda([WeakSelf](const FText& NewText)
				{
					if (auto S = WeakSelf.Pin())
					{
						S->WidgetSearchText = NewText.ToString();
						S->RebuildWidgetTreeList();
					}
				})
			]
		]
		// Expand All / Collapse All strip
		+ SVerticalBox::Slot().AutoHeight().Padding(2, 0, 2, 4)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("ExpandAllGroupsBtn", "v Expand All"),
					FUIForgeStyle::GhostButtonStyle(),
					FUIForgeStyle::TextMuted(),
					FOnClicked::CreateLambda([WeakSelf]()
					{
						if (auto S = WeakSelf.Pin())
						{
							S->CollapsedElementGroups.Empty();
							S->RebuildWidgetTreeList();
						}
						return FReply::Handled();
					}),
					true, FMargin(6.0f, 2.0f), 9)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("CollapseAllGroupsBtn", "> Collapse All"),
					FUIForgeStyle::GhostButtonStyle(),
					FUIForgeStyle::TextMuted(),
					FOnClicked::CreateLambda([WeakSelf]()
					{
						if (auto S = WeakSelf.Pin())
						{
							S->CollapsedElementGroups.Add(TEXT("Panels"));
							S->CollapsedElementGroups.Add(TEXT("Containers"));
							S->CollapsedElementGroups.Add(TEXT("Buttons"));
							S->CollapsedElementGroups.Add(TEXT("Inputs"));
							S->CollapsedElementGroups.Add(TEXT("Bars"));
							S->CollapsedElementGroups.Add(TEXT("Images"));
							S->CollapsedElementGroups.Add(TEXT("Texts"));
							S->RebuildWidgetTreeList();
						}
						return FReply::Handled();
					}),
					true, FMargin(6.0f, 2.0f), 9)
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f) [ SNullWidget::NullWidget ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("WidgetTreeMiniHdr", "WIDGET TREE"))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 8))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoWidgetTree", "WIDGET TREE: Browse every widget on the active screen grouped by type. Click any row to select it for editing, toggle visibility, duplicate, rename, or delete."))
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.0f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot().Padding(2, 0)
			[
				SAssignNew(WidgetTreeContainer, SVerticalBox)
			]
		];
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildMaterialsDrawer()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	TSharedRef<SVerticalBox> Root = SNew(SVerticalBox);

	// Header + Import PNG + Jump to Showcase Lab
	Root->AddSlot().AutoHeight().Padding(2, 0, 2, 6)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("AssetsDrawerHdr", "Asset Library"))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
			[
				FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoAssetsLibrary", "ASSETS (Materials / Shaders & Sprites / Textures): Switch between live procedural UI materials and crisp PNG/Texture2D sprites, filter by Plugin/Project/All scope, and click any swatch to apply it to the selected widget."))
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("ImportPNGBtn", "+ Import PNG"),
				FUIForgeStyle::AmberButtonStyle(),
				FUIForgeStyle::TextOnAccent(),
				FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleImportPNGClicked),
				true, FMargin(8, 4), 9)
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("OpenShowcaseLabBtn", "Lab"),
				FUIForgeStyle::CyanButtonStyle(),
				FUIForgeStyle::TextOnAccent(),
				FOnClicked::CreateLambda([WeakSelf]()
				{
					if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
					{
						Self->SwitchCanvasScreen(EUIForgeStudioMode::MaterialLab);
					}
					return FReply::Handled();
				}),
				true, FMargin(8, 4), 9)
		]
	];

	// Mode pills: Materials | Sprites | Audio
	auto MakeTypePill = [WeakSelf](const FText& Label, EUIForgeAssetLibraryTab TabMode) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
			.ContentPadding(FMargin(9.0f, 4.0f))
			.OnClicked_Lambda([WeakSelf, TabMode]()
			{
				if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
				{
					Self->ActiveAssetTab = TabMode;
					Self->AssetsPageIndex = 0;
					Self->RebuildMaterialSwatches();
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity_Lambda([WeakSelf, TabMode]()
				{
					TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
					return FSlateColor((Self.IsValid() && Self->ActiveAssetTab == TabMode) ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextMuted());
				})
			];
	};

	// Scope pills: Plugin | Project | All
	auto MakeScopePill = [WeakSelf](const FText& Label, EUIForgeAssetScope Scope) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
			.ContentPadding(FMargin(8.0f, 4.0f))
			.OnClicked_Lambda([WeakSelf, Scope]()
			{
				if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
				{
					Self->ActiveAssetScope = Scope;
					Self->AssetsPageIndex = 0;
					Self->RebuildMaterialSwatches();
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity_Lambda([WeakSelf, Scope]()
				{
					TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
					return FSlateColor((Self.IsValid() && Self->ActiveAssetScope == Scope) ? FUIForgeStyle::AccentAmber() : FUIForgeStyle::TextMuted());
				})
			];
	};

	Root->AddSlot().AutoHeight().Padding(2, 0, 2, 5)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0) [ MakeTypePill(LOCTEXT("SubMats", "Materials"), EUIForgeAssetLibraryTab::Materials) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
		[
			FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoMatsPill", "MATERIALS / SHADERS: Animated or stylized UI shader materials. Click a swatch to assign it as IdleMaterial on the selected widget."))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0) [ MakeTypePill(LOCTEXT("SubSprites", "Sprites"), EUIForgeAssetLibraryTab::Sprites) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
		[
			FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoSpritesPill", "SPRITES / TEXTURES: PNG and Texture2D UI art. Click a swatch to assign it to the selected widget (enable Clear IdleMaterial below to show the crisp PNG)."))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0) [ MakeTypePill(LOCTEXT("SubAudio", "Audio"), EUIForgeAssetLibraryTab::Audio) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
		[
			FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoAudioPill", "AUDIO / SFX & MUSIC: Browse SoundWaves, SoundCues, and MetaSounds. Preview live with Play and assign directly as Click, Hover, Open, or Screen Music."))
		]
		+ SHorizontalBox::Slot().FillWidth(1.0f) [ SNullWidget::NullWidget ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ MakeScopePill(LOCTEXT("ScPlugin", "Plugin"), EUIForgeAssetScope::Plugin) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ MakeScopePill(LOCTEXT("ScProject", "Project"), EUIForgeAssetScope::Project) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ MakeScopePill(LOCTEXT("ScAll", "All"), EUIForgeAssetScope::All) ]
	];

	// Optional "Replace Material" toggle when applying a Sprite swatch
	Root->AddSlot().AutoHeight().Padding(2, 0, 2, 5)
	[
		SNew(SBox)
		.Visibility_Lambda([WeakSelf]()
		{
			TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
			return (Self.IsValid() && Self->ActiveAssetTab == EUIForgeAssetLibraryTab::Sprites) ? EVisibility::Visible : EVisibility::Collapsed;
		})
		[
			SNew(SCheckBox)
			.IsChecked_Lambda([WeakSelf]()
			{
				TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
				return (Self.IsValid() && Self->bApplySpriteAsPrimary) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
			})
			.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState NewState)
			{
				if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
				{
					Self->bApplySpriteAsPrimary = (NewState == ECheckBoxState::Checked);
				}
			})
			[
				SNew(STextBlock)
				.Text(LOCTEXT("UseSpritePrimaryLbl", "Clear IdleMaterial when applying sprite (show crisp PNG)"))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
		]
	];

	// Amber prompt if nothing is selected (dynamically hidden once an element is selected)
	Root->AddSlot().AutoHeight().Padding(2, 0, 2, 6)
	[
		SNew(SBox)
		.Visibility_Lambda([WeakSelf]()
		{
			TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
			return (Self.IsValid() && Self->SelectedElementName.IsNone()) ? EVisibility::Visible : EVisibility::Collapsed;
		})
		[
			FUIForgeStyle::MakeCard(
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("SelectElemFirstMat", "Select a widget first to apply a shader or sprite live."))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
					.AutoWrapText(true)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
					[
						FUIForgeStyle::MakeActionButton(LOCTEXT("SelFirstBtn", "First Button"), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(),
							FOnClicked::CreateLambda([WeakSelf]() { if (auto Self = WeakSelf.Pin()) { Self->SelectFirstElementOfType(false, true, false); } return FReply::Handled(); }),
							true, FMargin(8, 4), 9)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						FUIForgeStyle::MakeActionButton(LOCTEXT("SelFirstPanel", "First Panel"), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(),
							FOnClicked::CreateLambda([WeakSelf]() { if (auto Self = WeakSelf.Pin()) { Self->SelectFirstElementOfType(false, false, true); } return FReply::Handled(); }),
							true, FMargin(8, 4), 9)
					]
				],
				FMargin(10, 8), true)
		]
	];

	// Filter search (rebuilds ONLY MaterialSwatchGrid so search box keeps keyboard focus!)
	Root->AddSlot().AutoHeight().Padding(2, 0, 2, 8)
	[
		SNew(SBox).MinDesiredHeight(30.0f)
		[
			SNew(SEditableTextBox)
			.HintText(LOCTEXT("SearchAssetsHint", "Filter materials / sprites..."))
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
			.Text(FText::FromString(MaterialSearchText))
			.OnTextChanged_Lambda([WeakSelf](const FText& NewText)
			{
				if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
				{
					Self->MaterialSearchText = NewText.ToString();
					Self->AssetsPageIndex = 0;
					Self->RebuildMaterialSwatches();
				}
			})
		]
	];

	Root->AddSlot().FillHeight(1.0f)
	[
		SNew(SScrollBox)
		+ SScrollBox::Slot().Padding(2, 0)
		[
			SAssignNew(MaterialSwatchGrid, SWrapBox)
			.UseAllottedSize(true)
			.InnerSlotPadding(FVector2D(8.0f, 8.0f))
		]
	];

	Root->AddSlot().AutoHeight().Padding(4, 5, 4, 2)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("AssetsPrevPage", "<"),
				FUIForgeStyle::DefaultButtonStyle(),
				FUIForgeStyle::TextPrimary(),
				FOnClicked::CreateLambda([WeakSelf]()
				{
					if (auto Self = WeakSelf.Pin())
					{
						if (Self->AssetsPageIndex > 0)
						{
							Self->AssetsPageIndex--;
							Self->RebuildMaterialSwatches();
						}
					}
					return FReply::Handled();
				}),
				TAttribute<bool>::CreateLambda([WeakSelf]()
				{
					auto S = WeakSelf.Pin();
					return S.IsValid() && !S->bAssetsShowAll && S->AssetsPageIndex > 0;
				}),
				FMargin(8, 3), 9)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2, 0)
		[
			SAssignNew(AssetsPageLabelText, STextBlock)
			.Text(LOCTEXT("AssetsPageInit", "Page 1 / 1"))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
			.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 6, 0)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("AssetsNextPage", ">"),
				FUIForgeStyle::DefaultButtonStyle(),
				FUIForgeStyle::TextPrimary(),
				FOnClicked::CreateLambda([WeakSelf]()
				{
					if (auto Self = WeakSelf.Pin())
					{
						const int32 TotalPages = FMath::Max(1, FMath::DivideAndRoundUp(Self->LastAssetsTotalMatching, FMath::Max(1, Self->AssetsPageSize)));
						if (Self->AssetsPageIndex + 1 < TotalPages)
						{
							Self->AssetsPageIndex++;
							Self->RebuildMaterialSwatches();
						}
					}
					return FReply::Handled();
				}),
				TAttribute<bool>::CreateLambda([WeakSelf]()
				{
					auto S = WeakSelf.Pin();
					if (!S.IsValid() || S->bAssetsShowAll) { return false; }
					const int32 TotalPages = FMath::Max(1, FMath::DivideAndRoundUp(S->LastAssetsTotalMatching, FMath::Max(1, S->AssetsPageSize)));
					return (S->AssetsPageIndex + 1) < TotalPages;
				}),
				FMargin(8, 3), 9)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
			.ContentPadding(FMargin(8, 3))
			.OnClicked_Lambda([WeakSelf]()
			{
				if (auto Self = WeakSelf.Pin())
				{
					Self->bAssetsShowAll = !Self->bAssetsShowAll;
					Self->AssetsPageIndex = 0;
					Self->RebuildMaterialSwatches();
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text_Lambda([WeakSelf]()
				{
					auto S = WeakSelf.Pin();
					return (S.IsValid() && S->bAssetsShowAll) ? LOCTEXT("AssetsPaginateBtn", "Paginate") : LOCTEXT("AssetsShowAllBtn", "Show All");
				})
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentSecondary()))
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).HAlign(HAlign_Right)
		[
			SAssignNew(MaterialFooterText, STextBlock)
			.Text(LOCTEXT("AssetsFooterInit", ""))
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
			.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			.Justification(ETextJustify::Right)
		]
	];

	RebuildMaterialSwatches();
	return Root;
}

void SUIForgeThemePreviewTab::RebuildMaterialSwatches()
{
	// Destroy old SImage widgets referencing FSlateBrush* BEFORE freeing previous brush allocations.
	if (MaterialSwatchGrid.IsValid())
	{
		MaterialSwatchGrid->ClearChildren();
	}
	ClearMaterialCarouselResources();

	if (!MaterialSwatchGrid.IsValid() || !SUIForgeStudioPrivate::IsSafeObjects())
	{
		return;
	}

	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);

	if (ActiveAssetTab == EUIForgeAssetLibraryTab::Audio)
	{
		if (!bAudioCacheValid || CachedAudioScope != ActiveAssetScope)
		{
			CachedAudioPaths.Reset();
			FAssetRegistryModule& ARM = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
			FARFilter Filter;
			Filter.ClassPaths.Add(USoundBase::StaticClass()->GetClassPathName());
			Filter.bRecursiveClasses = true;
			Filter.bRecursivePaths = true;
			if (ActiveAssetScope == EUIForgeAssetScope::Plugin)
			{
				Filter.PackagePaths.Add(TEXT("/UIForgeStudio/Audio"));
			}
			else if (ActiveAssetScope == EUIForgeAssetScope::Project)
			{
				Filter.PackagePaths.Add(TEXT("/Game"));
			}
			else
			{
				Filter.PackagePaths.Add(TEXT("/UIForgeStudio/Audio"));
				Filter.PackagePaths.Add(TEXT("/Game"));
			}
			TArray<FAssetData> FoundSounds;
			ARM.Get().GetAssets(Filter, FoundSounds);
			FoundSounds.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });
			for (const FAssetData& AD : FoundSounds)
			{
				CachedAudioPaths.Add(AD.GetObjectPathString());
				if (CachedAudioPaths.Num() >= 512) { break; }
			}
			CachedAudioScope = ActiveAssetScope;
			bAudioCacheValid = true;
		}

		TArray<FString> MatchingAudio;
		for (const FString& Path : CachedAudioPaths)
		{
			const FString ShortName = FPackageName::GetShortName(Path);
			if (!MaterialSearchText.IsEmpty() && !ShortName.Contains(MaterialSearchText, ESearchCase::IgnoreCase))
			{
				continue;
			}
			MatchingAudio.Add(Path);
		}
		const int32 TotalMatching = MatchingAudio.Num();
		LastAssetsTotalMatching = TotalMatching;
		const int32 PageSize = FMath::Max(1, AssetsPageSize);
		const int32 TotalPages = FMath::Max(1, FMath::DivideAndRoundUp(TotalMatching, PageSize));
		AssetsPageIndex = FMath::Clamp(AssetsPageIndex, 0, TotalPages - 1);
		const int32 StartIdx = bAssetsShowAll ? 0 : (AssetsPageIndex * PageSize);
		const int32 EndIdx = bAssetsShowAll ? FMath::Min(TotalMatching, 240) : FMath::Min(StartIdx + PageSize, TotalMatching);

		for (int32 Idx = StartIdx; Idx < EndIdx; ++Idx)
		{
			const FString ObjPath = MatchingAudio[Idx];
			const FString ShortName = FPackageName::GetShortName(ObjPath);
			const bool bIsPluginSnd = ObjPath.StartsWith(TEXT("/UIForgeStudio/"));
			const bool bIsMusicName = ShortName.StartsWith(TEXT("MUS_"), ESearchCase::IgnoreCase) || ShortName.Contains(TEXT("Loop"), ESearchCase::IgnoreCase);

			MaterialSwatchGrid->AddSlot().Padding(2.0f)
			[
				SNew(SBox).WidthOverride(332.0f)
				[
					SNew(SBorder)
					.BorderImage(FUIForgeStyle::DarkWellBrush())
					.Padding(FMargin(7.0f, 5.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 5, 0)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("AudPlayGlyph", "▶"),
								FUIForgeStyle::CyanButtonStyle(),
								FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateLambda([WeakSelf, ObjPath, bIsMusicName]()
								{
									if (auto S = WeakSelf.Pin())
									{
										if (USoundBase* Snd = LoadObject<USoundBase>(nullptr, *ObjPath))
										{
											S->AuditionSound(Snd, bIsMusicName);
										}
									}
									return FReply::Handled();
								}),
								true, FMargin(6, 2), 8, LOCTEXT("AudPlayTip", "Preview this sound live."))
						]
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0, 0, 4, 0)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(STextBlock)
								.Text(FText::FromString(ShortName))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
								.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
								.ToolTipText(FText::FromString(ObjPath))
							]
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(STextBlock)
								.Text(bIsPluginSnd ? LOCTEXT("SndSrcPlugin", "PLUGIN • Starter SFX") : LOCTEXT("SndSrcGame", "GAME • Project Audio"))
								.Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
								.ColorAndOpacity(FSlateColor(bIsPluginSnd ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextMuted()))
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2, 0)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("AudSetClick", "Click"),
								FUIForgeStyle::DefaultButtonStyle(),
								FUIForgeStyle::TextPrimary(),
								FOnClicked::CreateLambda([WeakSelf, ObjPath]()
								{
									if (auto S = WeakSelf.Pin(); S.IsValid() && S->CanEditPreviewTheme())
									{
										if (USoundBase* Snd = LoadObject<USoundBase>(nullptr, *ObjPath))
										{
											if (!S->SelectedElementName.IsNone())
											{
												FScopedTransaction Tx(LOCTEXT("SetElemClickSndTx", "UI Forge: Assign Element Click Sound"));
												S->PreviewTheme->Modify();
												if (auto* St = S->EnsureSelectedStyleMutable()) { St->PressedSound = Snd; S->NotifyThemeEdited(false); S->ShowStudioToast(FText::Format(LOCTEXT("AssignedClickToast", "Assigned {0} to Click/Tap."), FText::FromString(Snd->GetName())), true); }
												else { Tx.Cancel(); }
											}
											else
											{
												FScopedTransaction Tx(LOCTEXT("SetDefClickSndTx", "UI Forge: Assign Default Click Sound"));
												S->PreviewTheme->Modify();
												S->PreviewTheme->DefaultClickSound = Snd;
												S->NotifyThemeEdited(false);
												S->ShowStudioToast(FText::Format(LOCTEXT("AssignedDefClickToast", "Assigned {0} as Theme Default Click."), FText::FromString(Snd->GetName())), true);
											}
										}
									}
									return FReply::Handled();
								}),
								TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
								FMargin(5, 2), 8, LOCTEXT("AudSetClickTip", "Assign as Selected Element Click/Tap sound (or Theme Default Click if nothing is selected)."))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2, 0)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("AudSetOpen", "Open"),
								FUIForgeStyle::DefaultButtonStyle(),
								FUIForgeStyle::AccentAmber(),
								FOnClicked::CreateLambda([WeakSelf, ObjPath]()
								{
									if (auto S = WeakSelf.Pin(); S.IsValid() && S->CanEditPreviewTheme())
									{
										if (USoundBase* Snd = LoadObject<USoundBase>(nullptr, *ObjPath))
										{
											FScopedTransaction Tx(LOCTEXT("SetOpenSndTx", "UI Forge: Assign Screen Open Sound"));
											S->PreviewTheme->Modify();
											S->PreviewTheme->ScreenOpenSound = Snd;
											S->NotifyThemeEdited(false);
											S->ShowStudioToast(FText::Format(LOCTEXT("AssignedOpenToast", "Assigned {0} as Screen/Box Open Sound."), FText::FromString(Snd->GetName())), true);
										}
									}
									return FReply::Handled();
								}),
								TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
								FMargin(5, 2), 8, LOCTEXT("AudSetOpenTip", "Assign as this Screen / Popup / Tooltip Open Sound."))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2, 0)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("AudSetBGM", "BGM"),
								FUIForgeStyle::DefaultButtonStyle(),
								FUIForgeStyle::StatusGreen(),
								FOnClicked::CreateLambda([WeakSelf, ObjPath]()
								{
									if (auto S = WeakSelf.Pin(); S.IsValid() && S->CanEditPreviewTheme())
									{
										if (USoundBase* Snd = LoadObject<USoundBase>(nullptr, *ObjPath))
										{
											FScopedTransaction Tx(LOCTEXT("SetBGMSndTx", "UI Forge: Assign Screen Music"));
											S->PreviewTheme->Modify();
											S->PreviewTheme->ScreenMusic = Snd;
											S->NotifyThemeEdited(false);
											S->ShowStudioToast(FText::Format(LOCTEXT("AssignedBGMToast", "Assigned {0} as Screen Music."), FText::FromString(Snd->GetName())), true);
										}
									}
									return FReply::Handled();
								}),
								TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
								FMargin(5, 2), 8, LOCTEXT("AudSetBGMTip", "Assign as this Screen's background looping music / jingle."))
						]
					]
				]
			];
		}

		if (MaterialFooterText.IsValid())
		{
			MaterialFooterText->SetText(TotalMatching == 0
				? LOCTEXT("AudioCountZero", "0 audio assets")
				: FText::FromString(FString::Printf(TEXT("Showing %d–%d of %d audio assets"), StartIdx + 1, EndIdx, TotalMatching)));
		}
		return;
	}

	if (ActiveAssetTab == EUIForgeAssetLibraryTab::Sprites)
	{
		if (!bTextureCacheValid || CachedTextureScope != ActiveAssetScope)
		{
			FUIForgePresetCatalog::DiscoverTexturesByScope(ActiveAssetScope, CachedTexturePaths, 1024);
			CachedTextureScope = ActiveAssetScope;
			bTextureCacheValid = true;
		}
		const TArray<FString>& TexPaths = CachedTexturePaths;

		TArray<FString> MatchingPaths;
		MatchingPaths.Reserve(TexPaths.Num());
		for (const FString& Path : TexPaths)
		{
			const FString AssetShortName = FPackageName::GetShortName(Path);
			if (!MaterialSearchText.IsEmpty() && !AssetShortName.Contains(MaterialSearchText, ESearchCase::IgnoreCase))
			{
				continue;
			}
			MatchingPaths.Add(Path);
		}

		const int32 TotalMatching = MatchingPaths.Num();
		LastAssetsTotalMatching = TotalMatching;
		const int32 PageSize = FMath::Max(1, AssetsPageSize);
		const int32 TotalPages = FMath::Max(1, FMath::DivideAndRoundUp(TotalMatching, PageSize));
		AssetsPageIndex = FMath::Clamp(AssetsPageIndex, 0, TotalPages - 1);
		constexpr int32 MaxShowAllSwatches = 240;
		const bool bShowAllCapped = bAssetsShowAll && (TotalMatching > MaxShowAllSwatches);
		const int32 StartIdx = bAssetsShowAll ? 0 : (AssetsPageIndex * PageSize);
		const int32 EndIdx = bAssetsShowAll ? FMath::Min(TotalMatching, MaxShowAllSwatches) : FMath::Min(StartIdx + PageSize, TotalMatching);

		int32 Shown = 0;
		for (int32 Idx = StartIdx; Idx < EndIdx; ++Idx)
		{
			const FString& Path = MatchingPaths[Idx];
			UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path);
			if (!IsValid(Tex))
			{
				continue;
			}

			TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateBrush>();
			Brush->SetResourceObject(Tex);
			Brush->DrawAs = ESlateBrushDrawType::Image;
			Brush->ImageSize = FVector2D(104.0f, 52.0f);
			MaterialCarouselBrushes.Add(Brush);

			const FString ShortName = Tex->GetName().Replace(TEXT("T_UIF_"), TEXT(""));
			TWeakObjectPtr<UTexture2D> WeakTex = Tex;

			MaterialSwatchGrid->AddSlot()
			[
				SNew(SButton)
				.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
				.ContentPadding(FMargin(6.0f))
				.ToolTipText(FText::FromString(Tex->GetPathName()))
				.OnClicked_Lambda([WeakSelf, WeakTex]()
				{
					TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
					if (!Self.IsValid() || !SUIForgeStudioPrivate::IsSafeObjects() || !WeakTex.IsValid() || !Self->CanEditPreviewTheme() || Self->bShowingThemeSheetOverlay)
					{
						return FReply::Handled();
					}
					if (Self->SelectedElementName.IsNone())
					{
						Self->ShowStudioToast(LOCTEXT("PickElemForSprToast", "Select an element first to apply this sprite."), false);
						return FReply::Handled();
					}
					FScopedTransaction Tx(LOCTEXT("ApplySpriteSwatch", "UI Forge: Apply Sprite Swatch"));
					Self->PreviewTheme->Modify();
					if (FUIForgeElementStyle* Style = Self->EnsureSelectedStyleMutable())
					{
						Style->IdleSprite = WeakTex.Get();
						const bool bHadMaterial = IsValid(Style->IdleMaterial)
							|| IsValid(Style->HoveredMaterial)
							|| IsValid(Style->PressedMaterial)
							|| IsValid(Style->ActiveMaterial);
						if (Self->bApplySpriteAsPrimary)
						{
							Style->IdleMaterial = nullptr;
							Style->HoveredMaterial = nullptr;
							Style->PressedMaterial = nullptr;
							Style->ActiveMaterial = nullptr;
						}
						Self->NotifyThemeEdited(false);
						Self->RebuildSelectedElementInspector();
						if (!Self->bApplySpriteAsPrimary && bHadMaterial)
						{
							if (!IsEngineExitRequested() && FSlateApplication::IsInitialized())
							{
								FNotificationInfo Info(FText::Format(LOCTEXT("SpriteWithMatWarn", "Set IdleSprite {0}. Note: State material(s) (Idle/Hovered/Pressed/Active) remain active and may mask this sprite."), FText::FromString(WeakTex->GetName())));
								Info.ExpireDuration = 5.5f;
								Info.bUseSuccessFailIcons = false;
								Info.Image = FAppStyle::GetBrush(TEXT("Icons.WarningWithColor"));
								Info.bFireAndForget = true;
								FSlateNotificationManager::Get().AddNotification(Info);
							}
						}
						else
						{
							Self->ShowStudioToast(FText::Format(LOCTEXT("SpriteAppliedMsg", "Applied sprite {0} to {1}"), FText::FromString(WeakTex->GetName()), FText::FromName(Self->SelectedElementName)), true);
						}
					}
					return FReply::Handled();
				})
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(SBox).WidthOverride(104.0f).HeightOverride(52.0f)
						[
							SNew(SImage).Image(Brush.Get())
						]
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 5, 0, 0)
					[
						SNew(SBox).WidthOverride(104.0f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(ShortName.Left(14)))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
							.Justification(ETextJustify::Center)
						]
					]
				]
			];
			Shown++;
		}

		if (AssetsPageLabelText.IsValid())
		{
			AssetsPageLabelText->SetText(bAssetsShowAll
				? LOCTEXT("AssetsPageAll", "All")
				: FText::FromString(FString::Printf(TEXT("Page %d / %d"), AssetsPageIndex + 1, TotalPages)));
		}
		if (MaterialFooterText.IsValid())
		{
			if (TotalMatching == 0)
			{
				MaterialFooterText->SetText(LOCTEXT("AssetsCountZero", "0 items"));
			}
			else if (bShowAllCapped)
			{
				MaterialFooterText->SetText(FText::FromString(FString::Printf(TEXT("Showing first %d of %d — narrow with Search or paginate"), MaxShowAllSwatches, TotalMatching)));
			}
			else if (bAssetsShowAll)
			{
				MaterialFooterText->SetText(FText::FromString(FString::Printf(TEXT("Showing all %d of %d"), Shown, TotalMatching)));
			}
			else
			{
				MaterialFooterText->SetText(FText::FromString(FString::Printf(TEXT("Showing %d–%d of %d"), StartIdx + 1, EndIdx, TotalMatching)));
			}
		}
		if (Shown == 0)
		{
			MaterialSwatchGrid->AddSlot()
			[
				SNew(SBox).Padding(FMargin(8.0f))
				[
					SNew(STextBlock)
					.Text(LOCTEXT("NoSpritesFound", "No sprites found in this scope. Click '+ Import PNG' to add your own!"))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					.AutoWrapText(true)
				]
			];
		}
		return;
	}

	if (!bMaterialCacheValid || CachedMaterialScope != ActiveAssetScope)
	{
		FUIForgePresetCatalog::DiscoverMaterialsByScope(ActiveAssetScope, CachedMaterialPaths, 1024);
		CachedMaterialScope = ActiveAssetScope;
		bMaterialCacheValid = true;
	}
	const TArray<FString>& MatPaths = CachedMaterialPaths;

	TArray<FString> MatchingMatPaths;
	MatchingMatPaths.Reserve(MatPaths.Num());
	for (const FString& Path : MatPaths)
	{
		const FString AssetShortName = FPackageName::GetShortName(Path);
		if (!MaterialSearchText.IsEmpty() && !AssetShortName.Contains(MaterialSearchText, ESearchCase::IgnoreCase))
		{
			continue;
		}
		MatchingMatPaths.Add(Path);
	}

	const int32 TotalMatching = MatchingMatPaths.Num();
	LastAssetsTotalMatching = TotalMatching;
	const int32 PageSize = FMath::Max(1, AssetsPageSize);
	const int32 TotalPages = FMath::Max(1, FMath::DivideAndRoundUp(TotalMatching, PageSize));
	AssetsPageIndex = FMath::Clamp(AssetsPageIndex, 0, TotalPages - 1);
	constexpr int32 MaxShowAllSwatches = 240;
	const bool bShowAllCapped = bAssetsShowAll && (TotalMatching > MaxShowAllSwatches);
	const int32 StartIdx = bAssetsShowAll ? 0 : (AssetsPageIndex * PageSize);
	const int32 EndIdx = bAssetsShowAll ? FMath::Min(TotalMatching, MaxShowAllSwatches) : FMath::Min(StartIdx + PageSize, TotalMatching);

	int32 Shown = 0;
	for (int32 Idx = StartIdx; Idx < EndIdx; ++Idx)
	{
		const FString& Path = MatchingMatPaths[Idx];
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *Path);
		if (!UUIForgeThemeDataAsset::IsValidUIMaterial(Mat))
		{
			continue;
		}
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, GetTransientPackage());
		if (!IsValid(MID)) { continue; }
		MID->SetScalarParameterValue(TEXT("bEnableAnim"), 1.0f);
		MID->SetScalarParameterValue(TEXT("AnimSpeed"), 1.0f);
		MID->SetScalarParameterValue(TEXT("FillPercent"), 0.75f);
		MaterialCarouselMIDs.Add(MID);

		TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateBrush>();
		Brush->SetResourceObject(MID);
		Brush->DrawAs = ESlateBrushDrawType::Image;
		Brush->ImageSize = FVector2D(104.0f, 52.0f);
		MaterialCarouselBrushes.Add(Brush);

		const FString ShortName = Mat->GetName().Replace(TEXT("MI_UIF_"), TEXT("")).Replace(TEXT("M_UIF_"), TEXT(""));
		TWeakObjectPtr<UMaterialInterface> WeakMat = Mat;

		MaterialSwatchGrid->AddSlot()
		[
			SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
			.ContentPadding(FMargin(6.0f))
			.ToolTipText(FText::FromString(Mat->GetPathName()))
			.OnClicked_Lambda([WeakSelf, WeakMat]()
			{
				TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
				if (!Self.IsValid() || !SUIForgeStudioPrivate::IsSafeObjects() || !WeakMat.IsValid() || !Self->CanEditPreviewTheme() || Self->bShowingThemeSheetOverlay)
				{
					return FReply::Handled();
				}
				if (Self->SelectedElementName.IsNone())
				{
					Self->ShowStudioToast(LOCTEXT("PickElemForMatToast", "Select an element first to apply this material."), false);
					return FReply::Handled();
				}
				FScopedTransaction Tx(LOCTEXT("ApplyMatSwatch", "UI Forge: Apply Material Swatch"));
				Self->PreviewTheme->Modify();
				if (FUIForgeElementStyle* Style = Self->EnsureSelectedStyleMutable())
				{
					Style->IdleMaterial = WeakMat.Get();
					Style->bEnableMaterialAnimation = true;
					const bool bSpriteModeWinning = IsValid(Self->PreviewTheme)
						&& Self->PreviewTheme->bPreferSpritesOverMaterials
						&& IsValid(Style->IdleSprite);
					Self->NotifyThemeEdited(false);
					Self->RebuildSelectedElementInspector();
					if (bSpriteModeWinning)
					{
						if (!IsEngineExitRequested() && FSlateApplication::IsInitialized())
						{
							FNotificationInfo Info(LOCTEXT("SpriteWinningOverMatWarn", "Sprite mode is winning — uncheck Prefer Sprites or clear IdleSprite to see this material."));
							Info.ExpireDuration = 5.5f;
							Info.bUseSuccessFailIcons = false;
							Info.Image = FAppStyle::GetBrush(TEXT("Icons.WarningWithColor"));
							Info.bFireAndForget = true;
							FSlateNotificationManager::Get().AddNotification(Info);
						}
					}
					else
					{
						Self->ShowStudioToast(FText::Format(LOCTEXT("MatAppliedMsg", "Applied {0} to {1}"), FText::FromString(WeakMat->GetName()), FText::FromName(Self->SelectedElementName)), true);
					}
				}
				return FReply::Handled();
			})
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(SBox).WidthOverride(104.0f).HeightOverride(52.0f)
					[
						SNew(SImage).Image(Brush.Get())
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 5, 0, 0)
				[
					SNew(SBox).WidthOverride(104.0f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(ShortName.Left(14)))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
						.Justification(ETextJustify::Center)
					]
				]
			]
		];
		Shown++;
	}

	if (AssetsPageLabelText.IsValid())
	{
		AssetsPageLabelText->SetText(bAssetsShowAll
			? LOCTEXT("AssetsPageAll", "All")
			: FText::FromString(FString::Printf(TEXT("Page %d / %d"), AssetsPageIndex + 1, TotalPages)));
	}
	if (MaterialFooterText.IsValid())
	{
		if (TotalMatching == 0)
		{
			MaterialFooterText->SetText(LOCTEXT("AssetsCountZero", "0 items"));
		}
		else if (bShowAllCapped)
		{
			MaterialFooterText->SetText(FText::FromString(FString::Printf(TEXT("Showing first %d of %d — narrow with Search or paginate"), MaxShowAllSwatches, TotalMatching)));
		}
		else if (bAssetsShowAll)
		{
			MaterialFooterText->SetText(FText::FromString(FString::Printf(TEXT("Showing all %d of %d"), Shown, TotalMatching)));
		}
		else
		{
			MaterialFooterText->SetText(FText::FromString(FString::Printf(TEXT("Showing %d–%d of %d"), StartIdx + 1, EndIdx, TotalMatching)));
		}
	}
	if (Shown == 0)
	{
		MaterialSwatchGrid->AddSlot()
		[
			SNew(SBox).Padding(FMargin(8.0f))
			[
				SNew(STextBlock)
				.Text(LOCTEXT("NoMatsFound", "No MD_UI materials found in this scope."))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
				.AutoWrapText(true)
			]
		];
	}
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildPresetsDrawer()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	auto MakeGenreChip = [WeakSelf](const FText& Label, bool bAll, EUIForgeGenrePack Genre) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
			.ContentPadding(FMargin(8.0f, 4.0f))
			.OnClicked_Lambda([WeakSelf, bAll, Genre]()
			{
				if (auto S = WeakSelf.Pin())
				{
					S->bTemplatesFilterAll = bAll;
					S->TemplatesGenreFilter = Genre;
					S->RebuildPresetsPanel();
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity_Lambda([WeakSelf, bAll, Genre]()
				{
					auto S = WeakSelf.Pin();
					const bool bActive = S.IsValid() && (bAll ? S->bTemplatesFilterAll : (!S->bTemplatesFilterAll && S->TemplatesGenreFilter == Genre));
					return FSlateColor(bActive ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextMuted());
				})
			];
	};

	TSharedRef<SWidget> Widget = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2, 0, 2, 6)
		[
			SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4, 4))
			+ SWrapBox::Slot() [ MakeGenreChip(LOCTEXT("GAll", "ALL"), true, EUIForgeGenrePack::General) ]
			+ SWrapBox::Slot() [ MakeGenreChip(LOCTEXT("GARPG", "ARPG"), false, EUIForgeGenrePack::ActionRPG) ]
			+ SWrapBox::Slot() [ MakeGenreChip(LOCTEXT("GBrawler", "BRAWLER"), false, EUIForgeGenrePack::ArcadeBrawler) ]
			+ SWrapBox::Slot() [ MakeGenreChip(LOCTEXT("GCozy", "COZY"), false, EUIForgeGenrePack::CozyInventory) ]
		]
		+ SVerticalBox::Slot().FillHeight(1.0f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot().Padding(2, 0)
			[
				SAssignNew(PresetsBodyContainer, SVerticalBox)
			]
		];

	RebuildPresetsPanel();
	return Widget;
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildThemesDrawer()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	TSharedRef<SWidget> Widget = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2, 0, 2, 6)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("ThemesDrawerHdr", "Projects & Themes"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
				[
					FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoProjectsDrawer", "PROJECTS: Organize your game UI into /Game/UI/<Project>/ folders with linked screens, nested popups/tooltips, event variants (e.g. Halloween), and one-click theme swapping."))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("ExportJsonMini", "Export JSON"),
					FUIForgeStyle::DefaultButtonStyle(),
					FUIForgeStyle::AccentAmber(),
					FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleExportThemeJsonClicked),
					TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && IsValid(S->PreviewTheme); }),
					FMargin(8, 4), 9)
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.0f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot().Padding(2, 0)
			[
				SAssignNew(ThemesBodyContainer, SVerticalBox)
			]
		];

	RebuildThemesPanel();
	return Widget;
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildAIDrawer()
{
	TSharedRef<SWidget> Widget = SNew(SScrollBox)
		+ SScrollBox::Slot().Padding(2, 0)
		[
			SAssignNew(AIBridgeBodyContainer, SVerticalBox)
		];
	RebuildAIBridgePanel();
	return Widget;
}

// ============================================================================
// Live Dynamic Panel Rebuilds (Immediate, Zero Flash)
// ============================================================================

void SUIForgeThemePreviewTab::RebuildActiveDrawer()
{
	if (!LeftDrawerHost.IsValid())
	{
		return;
	}

	const EUIForgeDrawerTab TargetDrawer = ActiveDrawer;
	WidgetTreeContainer.Reset();
	MaterialSwatchGrid.Reset();
	AssetsPageLabelText.Reset();
	MaterialFooterText.Reset();
	PresetsBodyContainer.Reset();
	ThemesBodyContainer.Reset();
	AIBridgeBodyContainer.Reset();

	// Keep previous MaterialCarouselBrushes alive while SetContent() tears down old SImage widgets.
	TArray<TSharedPtr<FSlateBrush>> OldMatBrushes;
	TArray<TObjectPtr<UMaterialInstanceDynamic>> OldMatMIDs;
	if (TargetDrawer != EUIForgeDrawerTab::Materials)
	{
		OldMatBrushes = MoveTemp(MaterialCarouselBrushes);
		OldMatMIDs = MoveTemp(MaterialCarouselMIDs);
	}
	else
	{
		OldMatBrushes = MaterialCarouselBrushes;
		OldMatMIDs = MaterialCarouselMIDs;
		MaterialCarouselBrushes.Reset();
		MaterialCarouselMIDs.Reset();
	}

	switch (TargetDrawer)
	{
	case EUIForgeDrawerTab::Elements:
		LeftDrawerHost->SetContent(BuildElementsDrawer());
		RebuildWidgetTreeList();
		break;
	case EUIForgeDrawerTab::Materials:
		LeftDrawerHost->SetContent(BuildMaterialsDrawer());
		break;
	case EUIForgeDrawerTab::Presets:
		LeftDrawerHost->SetContent(BuildPresetsDrawer());
		break;
	case EUIForgeDrawerTab::Themes:
		LeftDrawerHost->SetContent(BuildThemesDrawer());
		break;
	case EUIForgeDrawerTab::AI:
		LeftDrawerHost->SetContent(BuildAIDrawer());
		break;
	}
	OldMatBrushes.Reset();
	OldMatMIDs.Reset();
}

void SUIForgeThemePreviewTab::RebuildWidgetTreeList()
{
	if (!WidgetTreeContainer.IsValid())
	{
		return;
	}
	WidgetTreeContainer->ClearChildren();

	RefreshDiagnostics();

	// 1. Guided Binding Status Pill
	FLinearColor BindColor = FUIForgeStyle::StatusGreen();
	if (LastBindingReport.Status == EUIForgeBindingStatus::Partial) { BindColor = FUIForgeStyle::StatusWarn(); }
	else if (LastBindingReport.Status == EUIForgeBindingStatus::Unbound) { BindColor = FUIForgeStyle::StatusDanger(); }

	WidgetTreeContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
	[
		SNew(SButton)
		.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
		.ContentPadding(FMargin(10, 6))
		.OnClicked(this, &SUIForgeThemePreviewTab::HandleCycleUnmappedClicked)
		[
			SNew(STextBlock)
			.Text(FText::FromString(LastBindingReport.SummaryText))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
			.ColorAndOpacity(FSlateColor(BindColor))
			.AutoWrapText(true)
		]
	];

	// 2. Contrast Alert Pill + Auto-Fix Button
	if (LowContrastCount > 0)
	{
		WidgetTreeContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
		[
			FUIForgeStyle::MakeCard(
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(STextBlock)
					.Text(FText::Format(LOCTEXT("ContrastWarnFmt", "⚠ {0} low-contrast labels"), FText::AsNumber(LowContrastCount)))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::StatusDanger()))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					FUIForgeStyle::MakeActionButton(
						LOCTEXT("AutoFixAllBtn", "Auto-Fix Text"),
						FUIForgeStyle::AmberButtonStyle(),
						FUIForgeStyle::TextOnAccent(),
						FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleAutoFixAllContrastClicked),
						TAttribute<bool>::CreateLambda([WeakTree = TWeakPtr<SUIForgeThemePreviewTab>(SharedThis(this))]()
						{
							const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakTree.Pin();
							return Self.IsValid() && Self->CanEditPreviewTheme();
						}),
						FMargin(10, 5), 9)
				],
				FMargin(10, 8))
		];
	}

	// 2b. Expandable Pro UI Checklist (7-Point Mobile & Accessibility Audit)
	{
		TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
		const bool bAllPassed = (LastChecklistReport.PassCount == LastChecklistReport.TotalChecks && LastChecklistReport.TotalChecks > 0);
		const FLinearColor CheckCol = bAllPassed
			? FUIForgeStyle::StatusGreen()
			: (LastChecklistReport.PassCount >= 5 ? FUIForgeStyle::StatusWarn() : FUIForgeStyle::StatusDanger());

		TSharedRef<SVerticalBox> ChecklistBody = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SButton)
				.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
				.ContentPadding(FMargin(2, 2))
				.OnClicked_Lambda([WeakSelf]()
				{
					if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
					{
						Self->bChecklistExpanded = !Self->bChecklistExpanded;
						Self->RebuildWidgetTreeList();
					}
					return FReply::Handled();
				})
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(FText::FromString(FString::Printf(TEXT("%s PRO UI CHECKLIST"), bChecklistExpanded ? TEXT("v") : TEXT(">"))))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 0, 0)
						[
							FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoProChecklist", "PRO UI CHECKLIST: Runs a live 7-point mobile & accessibility audit (touch target sizes, text contrast, safe zones, unmapped widgets). Click to expand issues and one-click fixes."))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						FUIForgeStyle::MakeBadgePill(
							FText::FromString(FString::Printf(TEXT("%d/%d"), LastChecklistReport.PassCount, LastChecklistReport.TotalChecks)),
							CheckCol * FLinearColor(1, 1, 1, 0.18f),
							CheckCol,
							CheckCol * FLinearColor(1, 1, 1, 0.55f),
							9)
					]
				]
			];

		if (bChecklistExpanded)
		{
			for (const FUIForgeChecklistItem& Item : LastChecklistReport.Items)
			{
				const FLinearColor ItemCol = Item.bPassed ? FUIForgeStyle::StatusGreen() : FUIForgeStyle::StatusWarn();
				TSharedRef<SVerticalBox> RowBox = SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Text(FText::FromString(FString::Printf(TEXT("%s  %s"), Item.bPassed ? TEXT("✓") : TEXT("!"), *Item.Title)))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity(FSlateColor(ItemCol))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(14, 1, 0, 0)
					[
						SNew(STextBlock)
						.Text(FText::FromString(Item.Detail))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						.AutoWrapText(true)
					];

				if (Item.OffendingElements.Num() > 0)
				{
					TSharedRef<SWrapBox> OffWrap = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(3, 2));
					const int32 MaxShow = FMath::Min(Item.OffendingElements.Num(), 6);
					for (int32 i = 0; i < MaxShow; ++i)
					{
						const FName OffName = Item.OffendingElements[i];
						OffWrap->AddSlot()
						[
							FUIForgeStyle::MakeActionButton(
								FText::FromName(OffName),
								FUIForgeStyle::DefaultButtonStyle(),
								FUIForgeStyle::AccentCyan(),
								FOnClicked::CreateLambda([WeakSelf, OffName]()
								{
									if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
									{
										Self->SelectElement(OffName);
									}
									return FReply::Handled();
								}),
								true, FMargin(6, 2), 9)
						];
					}
					RowBox->AddSlot().AutoHeight().Padding(14, 3, 0, 0) [ OffWrap ];
				}

				ChecklistBody->AddSlot().AutoHeight().Padding(0, 4, 0, 2) [ RowBox ];
			}
		}

		WidgetTreeContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
		[
			FUIForgeStyle::MakeCard(ChecklistBody, FMargin(8, 7), !bAllPassed)
		];
	}

	// 3. Categorized Leaf Widget Tree
	UWidgetTree* Tree = IsValid(PreviewWidget) ? PreviewWidget->WidgetTree.Get() : nullptr;
	if (!IsValid(Tree))
	{
		WidgetTreeContainer->AddSlot().AutoHeight().Padding(6)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("NoTreeLoaded", "No live widget tree active."))
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
			.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
		];
		WidgetTreeContainer->SlatePrepass(1.0f);
		return;
	}

	TArray<UWidget*> Panels, Containers, Buttons, Inputs, Bars, Images, Texts;
	Tree->ForEachWidget([&](UWidget* W)
	{
		if (!IsValid(W)) { return; }
		const FString NameStr = W->GetName();
		if (NameStr.StartsWith(TEXT("Size_")) || NameStr.StartsWith(TEXT("LabelSize_")) || NameStr.StartsWith(TEXT("UIF_FXOverlay_")) || NameStr.StartsWith(TEXT("UIF_SliderFill_")))
		{
			return;
		}
		if (!WidgetSearchText.IsEmpty() && !NameStr.Contains(WidgetSearchText))
		{
			if (const UTextBlock* TB = Cast<UTextBlock>(W))
			{
				if (!TB->GetText().ToString().Contains(WidgetSearchText))
				{
					return;
				}
			}
			else
			{
				return;
			}
		}

		if (W->IsA<UBorder>())           { Panels.Add(W); }
		else if (W->IsA<UButton>())      { Buttons.Add(W); }
		else if (W->IsA<USlider>() || W->IsA<UCheckBox>() || W->IsA<UEditableTextBox>()) { Inputs.Add(W); }
		else if (W->IsA<UProgressBar>()) { Bars.Add(W); }
		else if (W->IsA<UImage>())       { Images.Add(W); }
		else if (W->IsA<UTextBlock>())   { Texts.Add(W); }
		else if (W->IsA<UOverlay>() || W->IsA<UHorizontalBox>() || W->IsA<UVerticalBox>() || W->IsA<USizeBox>() || W->IsA<UScrollBox>() || W->IsA<UCanvasPanel>()) { Containers.Add(W); }
	});

	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	auto AddCategory = [this, WeakSelf](const FName GroupKey, const FText& Label, const TArray<UWidget*>& Items)
	{
		if (Items.Num() == 0) { return; }
		const bool bForceExpandedForSearch = !WidgetSearchText.IsEmpty();
		const bool bIsCollapsed = !bForceExpandedForSearch && CollapsedElementGroups.Contains(GroupKey);
		const FString Glyph = bIsCollapsed ? TEXT(">") : TEXT("v");

		WidgetTreeContainer->AddSlot().AutoHeight().Padding(0, 8, 0, 3)
		[
			SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
			.ContentPadding(FMargin(4.0f, 3.0f))
			.ToolTipText(bIsCollapsed ? LOCTEXT("ExpandCatTip", "Expand category") : LOCTEXT("CollapseCatTip", "Collapse category"))
			.OnClicked_Lambda([WeakSelf, GroupKey]()
			{
				if (auto S = WeakSelf.Pin())
				{
					if (S->CollapsedElementGroups.Contains(GroupKey))
					{
						S->CollapsedElementGroups.Remove(GroupKey);
					}
					else
					{
						S->CollapsedElementGroups.Add(GroupKey);
					}
					S->RebuildWidgetTreeList();
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(FText::Format(LOCTEXT("CatHdrToggle", "{0} {1} ({2})"), FText::FromString(Glyph), Label, FText::AsNumber(Items.Num())))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity(FSlateColor(bIsCollapsed ? FUIForgeStyle::TextMuted() : FUIForgeStyle::TextPrimary()))
			]
		];

		if (bIsCollapsed)
		{
			return;
		}

		for (UWidget* W : Items)
		{
			const FName ElemName = W->GetFName();
			const bool bIsSelected = (ElemName == SelectedElementName);
			const bool bIsUnmapped = LastBindingReport.UnmappedWidgetNames.Contains(ElemName);
			const FUIForgeContrastResult* CR = ContrastResultsMap.Find(ElemName);
			const bool bLowContrast = (CR && CR->bIsLowContrast);
			const FUIForgeElementStyle* ElemStyle = IsValid(PreviewTheme) ? PreviewTheme->FindElementStyle(ElemName) : nullptr;
			const bool bIsHidden = (ElemStyle && !ElemStyle->bVisible);
			const bool bCanDelete = CanMutateCustomWidgetTree() && !W->GetName().Equals(TEXT("RootCanvas")) && !W->GetName().Equals(TEXT("SafeZone_Root"));

			FString DisplayLine = ElemName.ToString();
			if (const UTextBlock* TB = Cast<UTextBlock>(W))
			{
				FString Snippet = TB->GetText().ToString();
				if (ElemStyle && ElemStyle->bOverrideText && !ElemStyle->TextOverride.IsEmpty())
				{
					Snippet = ElemStyle->TextOverride.ToString();
				}
				if (Snippet.Len() > 16) { Snippet = Snippet.Left(16) + TEXT("…"); }
				if (!Snippet.IsEmpty())
				{
					DisplayLine = FString::Printf(TEXT("%s  \"%s\""), *ElemName.ToString(), *Snippet);
				}
			}

			WidgetTreeContainer->AddSlot().AutoHeight().Padding(0, 1.5f)
			[
				SNew(SBorder)
				.BorderImage(FAppStyle::GetNoBrush())
				.Padding(FMargin(0.0f))
				.OnMouseButtonDown_Lambda([WeakSelf, ElemName](const FGeometry&, const FPointerEvent& MouseEvent) -> FReply
				{
					if (MouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
					{
						if (auto S = WeakSelf.Pin())
						{
							S->OpenElementContextMenu(ElemName, MouseEvent.GetScreenSpacePosition());
						}
						return FReply::Handled();
					}
					return FReply::Unhandled();
				})
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SButton)
						.ButtonStyle(bIsSelected ? &FUIForgeStyle::CyanButtonStyle() : &FUIForgeStyle::GhostButtonStyle())
						.ContentPadding(FMargin(6, 5))
						.OnClicked_Lambda([WeakSelf, ElemName]()
						{
							if (auto S = WeakSelf.Pin()) { S->SelectElement(ElemName); }
							return FReply::Handled();
						})
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Text(FText::FromString(DisplayLine))
								.Font(FCoreStyle::GetDefaultFontStyle(bIsSelected ? "Bold" : "Regular", 10))
								.ColorAndOpacity(FSlateColor(bIsHidden
									? (FUIForgeStyle::TextMuted() * FLinearColor(1.0f, 1.0f, 1.0f, 0.65f))
									: (bIsSelected ? FUIForgeStyle::TextOnAccent() : FUIForgeStyle::TextPrimary())))
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
							[
								bIsHidden
									? FUIForgeStyle::MakeBadgePill(LOCTEXT("HiddenBadge", "HIDDEN"), FUIForgeStyle::CardBg(), FUIForgeStyle::TextMuted(), FUIForgeStyle::BorderSteel(), 9)
									: (bLowContrast
										? FUIForgeStyle::MakeBadgePill(LOCTEXT("LowCBadge", "!"), FUIForgeStyle::StatusDanger() * FLinearColor(1,1,1,0.22f), FUIForgeStyle::StatusDanger(), FUIForgeStyle::StatusDanger(), 9)
										: (bIsUnmapped
											? FUIForgeStyle::MakeBadgePill(LOCTEXT("UnmapBadge", "U"), FUIForgeStyle::StatusWarn() * FLinearColor(1,1,1,0.22f), FUIForgeStyle::StatusWarn(), FUIForgeStyle::StatusWarn(), 9)
											: StaticCastSharedRef<SWidget>(SNullWidget::NullWidget)))
							]
						]
					]
					// Compact Eye visibility toggle (H3)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2, 0, 0, 0)
					[
						SNew(SButton)
						.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
						.ContentPadding(FMargin(4, 4))
						.IsEnabled_Lambda([WeakSelf]()
						{
							auto S = WeakSelf.Pin();
							return S.IsValid() && IsValid(S->PreviewTheme) && !S->bShowBeforeSnapshot && !S->bShowingThemeSheetOverlay;
						})
						.ToolTipText(bIsHidden ? LOCTEXT("ShowElemTip", "Show element (bVisible = true)") : LOCTEXT("HideElemTip", "Hide element (bVisible = false)"))
						.OnClicked_Lambda([WeakSelf, ElemName]()
						{
							if (auto S = WeakSelf.Pin()) { S->HandleToggleElementVisibility(ElemName); }
							return FReply::Handled();
						})
						[
							SNew(STextBlock)
							.Text(FText::FromString(bIsHidden ? TEXT("○") : TEXT("●")))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FSlateColor(bIsHidden ? FUIForgeStyle::TextMuted() : FUIForgeStyle::AccentCyan()))
						]
					]
					// Compact Delete button (enabled on custom WBPs)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(1, 0, 0, 0)
					[
						SNew(SButton)
						.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
						.ContentPadding(FMargin(4, 4))
						.Visibility(bCanDelete ? EVisibility::Visible : EVisibility::Collapsed)
						.ToolTipText(LOCTEXT("RowDelTip", "Delete widget from custom WidgetBlueprint & Theme"))
						.OnClicked_Lambda([WeakSelf, ElemName]()
						{
							if (auto S = WeakSelf.Pin()) { S->HandleDeleteWidget(ElemName); }
							return FReply::Handled();
						})
						[
							SNew(STextBlock)
							.Text(LOCTEXT("RowDelGlyph", "×"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::StatusDanger()))
						]
					]
				]
			];
		}
	};

	AddCategory(TEXT("Panels"), LOCTEXT("CatPanels", "PANELS"), Panels);
	AddCategory(TEXT("Containers"), LOCTEXT("CatContainers", "CONTAINERS"), Containers);
	AddCategory(TEXT("Buttons"), LOCTEXT("CatButtons", "BUTTONS"), Buttons);
	AddCategory(TEXT("Inputs"), LOCTEXT("CatInputs", "INPUTS"), Inputs);
	AddCategory(TEXT("Bars"), LOCTEXT("CatBars", "BARS & METERS"), Bars);
	AddCategory(TEXT("Images"), LOCTEXT("CatImages", "IMAGES & ICONS"), Images);
	AddCategory(TEXT("Texts"), LOCTEXT("CatTexts", "TEXT LABELS"), Texts);

	// Prepass immediately so newly created SWrapBox/STextBlock widgets never pile at (0,0) for 2 frames.
	WidgetTreeContainer->SlatePrepass(1.0f);
}

void SUIForgeThemePreviewTab::RebuildPresetsPanel()
{
	if (!PresetsBodyContainer.IsValid())
	{
		return;
	}
	PresetsBodyContainer->ClearChildren();

	struct FTplEntry { const TCHAR* Name; const TCHAR* Desc; EUIForgeStudioMode Mode; EUIForgeGenrePack Genre; };
	const FTplEntry Templates[] = {
		{ TEXT("Action RPG HUD"),     TEXT("HP/Mana bars, minimap, skill bar & badges."),   EUIForgeStudioMode::ActionRPGHUD,     EUIForgeGenrePack::ActionRPG },
		{ TEXT("Main Menu"),          TEXT("Heroic menu card with Play/Loadout/Exit CTAs."),EUIForgeStudioMode::MainMenu,         EUIForgeGenrePack::ArcadeBrawler },
		{ TEXT("Inventory Loadout"),  TEXT("Stats sidebar, mannequin grid & backpack."),    EUIForgeStudioMode::InventoryLoadout, EUIForgeGenrePack::CozyInventory },
		{ TEXT("Victory Loot Modal"), TEXT("Centered reward modal with mythic cards."),     EUIForgeStudioMode::VictoryLootModal, EUIForgeGenrePack::ActionRPG }
	};

	PresetsBodyContainer->AddSlot().AutoHeight().Padding(0, 4, 0, 6)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			FUIForgeStyle::MakeSectionTitle(LOCTEXT("StarterTplsTitle", "LAYOUT TEMPLATES"), FUIForgeStyle::AccentCyan(), 10)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
		[
			FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoStarterTemplates", "STARTER TEMPLATES: Ready-made HUD, Menu, Inventory, and Loot Modal layouts. Click Load Live to preview immediately, or Copy & Rename to make your own editable copy."))
		]
	];

	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	for (const FTplEntry& T : Templates)
	{
		if (!bTemplatesFilterAll && T.Genre != TemplatesGenreFilter)
		{
			continue;
		}
		PresetsBodyContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
		[
			FUIForgeStyle::MakeCard(
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(STextBlock).Text(FText::FromString(T.Name)).Font(FCoreStyle::GetDefaultFontStyle("Bold", 11)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						FUIForgeStyle::MakeBadgePill(FText::FromString(FUIForgePresetCatalog::GenreToString(T.Genre)), FUIForgeStyle::CardHover(), FUIForgeStyle::AccentCyan(), FUIForgeStyle::BorderSteel(), 9)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 8)
				[
					SNew(STextBlock).Text(FText::FromString(T.Desc)).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())).AutoWrapText(true)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4, 4))
					+ SWrapBox::Slot()
					[
						FUIForgeStyle::MakeActionButton(LOCTEXT("LoadTplBtn", "Flame"), FUIForgeStyle::AmberButtonStyle(), FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateLambda([WeakSelf, Mode = T.Mode]()
							{
								if (auto S = WeakSelf.Pin()) { S->ApplyTemplateVariant(Mode, TEXT("")); }
								return FReply::Handled();
							}), true, FMargin(9, 4), 9, LOCTEXT("TplFlameTip", "Load this template with the Flame Gold theme."))
					]
					+ SWrapBox::Slot()
					[
						FUIForgeStyle::MakeActionButton(LOCTEXT("LoadTplFrostBtn", "Frost"), FUIForgeStyle::CyanButtonStyle(), FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateLambda([WeakSelf, Mode = T.Mode]()
							{
								if (auto S = WeakSelf.Pin()) { S->ApplyTemplateVariant(Mode, TEXT("Frost")); }
								return FReply::Handled();
							}), true, FMargin(9, 4), 9, LOCTEXT("TplFrostTip", "Load this template with the Frost Rune theme."))
					]
					+ SWrapBox::Slot()
					[
						FUIForgeStyle::MakeActionButton(LOCTEXT("LoadTplVoidBtn", "Void"), FUIForgeStyle::DefaultButtonStyle(), FLinearColor(0.78f, 0.44f, 1.0f, 1.0f),
							FOnClicked::CreateLambda([WeakSelf, Mode = T.Mode]()
							{
								if (auto S = WeakSelf.Pin()) { S->ApplyTemplateVariant(Mode, TEXT("Void")); }
								return FReply::Handled();
							}), true, FMargin(9, 4), 9, LOCTEXT("TplVoidTip", "Load this template with the Void Arcane theme."))
					]
					+ SWrapBox::Slot()
					[
						FUIForgeStyle::MakeActionButton(LOCTEXT("CopyTplBtn", "Copy & Rename"), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::AccentAmber(),
							FOnClicked::CreateLambda([WeakSelf, Mode = T.Mode]()
							{
								// H8: Load template theme directly without unloading the user's open custom WBP!
								if (auto S = WeakSelf.Pin())
								{
									if (!SUIForgeStudioPrivate::IsSafeObjects()) { return FReply::Handled(); }
									const FString Suffix = S->GetTemplateAssetSuffix(Mode);
									const FString ActiveVar = (S->ActiveMode == Mode) ? S->ActiveTemplateVariantName : FString();
									FString ThemePath = S->GetTemplateThemePath(Mode, ActiveVar);
									UUIForgeThemeDataAsset* TemplateTheme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *ThemePath);
									if (!IsValid(TemplateTheme) && !ActiveVar.IsEmpty())
									{
										ThemePath = S->GetTemplateThemePath(Mode, TEXT(""));
										TemplateTheme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *ThemePath);
									}
									if (IsValid(TemplateTheme))
									{
										S->OpenCopyAndRenameModal(TemplateTheme, FString::Printf(TEXT("DA_UIF_%s_Custom"), *Suffix));
									}
									else
									{
										S->ShowStudioToast(LOCTEXT("TplThemeMissing", "Could not load template theme asset to copy."), false);
									}
								}
								return FReply::Handled();
							}), true, FMargin(9, 4), 9)
					]
				],
				FMargin(10, 9), ActiveMode == T.Mode)
		];
	}

	PresetsBodyContainer->AddSlot().AutoHeight().Padding(0, 10, 0, 6)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			FUIForgeStyle::MakeSectionTitle(LOCTEXT("GenrePacksHdr", "GENRE THEME PACKS"), FUIForgeStyle::AccentAmber(), 10)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
		[
			FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoGenrePacks", "PRESETS & GENRE PACKS: Curated color, border, and shader style packs tuned for specific game genres. Click a preset to restyle the active screen in one click."))
		]
	];

	for (const FUIForgeGenrePackInfo& Pack : FUIForgePresetCatalog::GetGenrePacks())
	{
		if (!bTemplatesFilterAll && Pack.Genre != TemplatesGenreFilter)
		{
			continue;
		}
		TSharedRef<SVerticalBox> PackBody = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(Pack.Title).Font(FCoreStyle::GetDefaultFontStyle("Bold", 11)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					FUIForgeStyle::MakeBadgePill(FText::FromString(Pack.BadgeText), Pack.AccentColor * FLinearColor(1,1,1,0.18f), Pack.AccentColor, Pack.AccentColor * FLinearColor(1,1,1,0.45f), 9)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 6)
			[
				SNew(STextBlock).Text(Pack.Subtitle).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())).AutoWrapText(true)
			];

		TSharedRef<SWrapBox> PackBtns = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(5, 5));
		for (const FString& AssetPath : Pack.ThemeAssetPaths)
		{
			const FString ShortAsset = FPackageName::GetShortName(AssetPath).Replace(TEXT("DA_UIF_Theme_"), TEXT("")).Replace(TEXT("DA_UIF_Template_"), TEXT(""));
			PackBtns->AddSlot()
			[
				FUIForgeStyle::MakeActionButton(FText::FromString(ShortAsset), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(),
					FOnClicked::CreateLambda([WeakSelf, AssetPath]()
					{
						if (auto S = WeakSelf.Pin())
						{
							if (SUIForgeStudioPrivate::IsSafeObjects())
							{
								if (UUIForgeThemeDataAsset* Loaded = LoadObject<UUIForgeThemeDataAsset>(nullptr, *AssetPath))
								{
									S->SetTheme(Loaded);
									S->ShowStudioToast(FText::Format(LOCTEXT("PackThemeLoaded", "Swapped theme to {0}"), FText::FromString(Loaded->GetName())), true);
								}
							}
						}
						return FReply::Handled();
					}), true, FMargin(8, 4), 9)
			];
		}
		PackBody->AddSlot().AutoHeight() [ PackBtns ];
		PresetsBodyContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8) [ FUIForgeStyle::MakeCard(PackBody, FMargin(10, 9)) ];
	}
}

void SUIForgeThemePreviewTab::RebuildThemesPanel()
{
	if (!ThemesBodyContainer.IsValid())
	{
		return;
	}
	ThemesBodyContainer->ClearChildren();

	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);

	auto AddThemeCard = [this, WeakSelf](const SUIForgeStudioPrivate::FThemePresetDescriptor& Desc)
	{
		const bool bIsActive = !bShowingThemeSheetOverlay && IsValid(PreviewTheme) && PreviewTheme->GetPathName() == Desc.Path;
		const bool bIsSheetOpen = bShowingThemeSheetOverlay && IsValid(PreviewSheetTheme) && PreviewSheetTheme->GetPathName() == Desc.Path;

		FText ActionLabel;
		FOnClicked ActionClick;
		const FButtonStyle* BtnStyle = &FUIForgeStyle::DefaultButtonStyle();

		if (Desc.bIsGameThemeAsset && !Desc.bHasLinkedScreen)
		{
			ActionLabel = bIsSheetOpen ? LOCTEXT("SheetOpenLbl", "VIEWING") : LOCTEXT("PreviewSheetLbl", "Preview Sheet");
			BtnStyle = bIsSheetOpen ? &FUIForgeStyle::CyanButtonStyle() : &FUIForgeStyle::AmberButtonStyle();
			ActionClick = FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleOpenThemeSheetClicked, FString(Desc.Path));
		}
		else if (Desc.bIsGameThemeAsset && Desc.bHasLinkedScreen)
		{
			ActionLabel = bIsActive ? LOCTEXT("ActiveScreenLbl", "OPEN") : LOCTEXT("OpenLinkedScreenLbl", "Open Screen");
			BtnStyle = bIsActive ? &FUIForgeStyle::CyanButtonStyle() : &FUIForgeStyle::DefaultButtonStyle();
			ActionClick = FOnClicked::CreateLambda([WeakSelf, Mode = Desc.LinkedScreenMode]()
			{
				if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
				{
					Self->SwitchCanvasScreen(Mode);
					Self->RebuildThemesPanel();
				}
				return FReply::Handled();
			});
		}
		else
		{
			ActionLabel = bIsActive ? LOCTEXT("ActiveThemeLbl", "ACTIVE") : LOCTEXT("SwapThemeLbl", "Apply Live");
			BtnStyle = bIsActive ? &FUIForgeStyle::CyanButtonStyle() : &FUIForgeStyle::DefaultButtonStyle();
			ActionClick = FOnClicked::CreateLambda([WeakSelf, Path = FString(Desc.Path)]()
			{
				if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
				{
					if (SUIForgeStudioPrivate::IsSafeObjects())
					{
						if (UUIForgeThemeDataAsset* Loaded = LoadObject<UUIForgeThemeDataAsset>(nullptr, *Path))
						{
							Self->SetTheme(Loaded);
							Self->RebuildThemesPanel();
						}
					}
				}
				return FReply::Handled();
			});
		}

		const FLinearColor BtnTextColor = (BtnStyle == &FUIForgeStyle::DefaultButtonStyle())
			? FUIForgeStyle::TextPrimary()
			: FUIForgeStyle::TextOnAccent();

		const FLinearColor DisplayAccent = UUIForgeController::SimulateColorblind(Desc.Accent, ActiveColorblindMode);
		ThemesBodyContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 7)
		[
			FUIForgeStyle::MakeCard(
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(FText::FromString(Desc.Name))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						FUIForgeStyle::MakeBadgePill(
							FText::FromString(Desc.Badge),
							DisplayAccent * FLinearColor(1, 1, 1, 0.18f),
							DisplayAccent,
							DisplayAccent * FLinearColor(1, 1, 1, 0.45f),
							9)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 6)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(FText::FromString(Desc.bIsGameThemeAsset && !Desc.bHasLinkedScreen
							? TEXT("THEME-ONLY • SAFE PREVIEW")
							: FUIForgePresetCatalog::GenreToString(Desc.Genre)))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						FUIForgeStyle::MakeActionButton(ActionLabel, *BtnStyle, BtnTextColor, ActionClick, true, FMargin(9, 4), 9)
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).HeightOverride(4.0f)
					[
						SNew(SBorder).BorderImage(FUIForgeStyle::SolidWhiteBrush()).BorderBackgroundColor(FSlateColor(DisplayAccent))
					]
				],
				FMargin(10, 8), bIsActive || bIsSheetOpen)
		];
	};

	// Dismissible 1 -> 2 -> 3 Start Guide (Light/Dark Mode safe)
	const bool bGuideDismissed = (SUIForgeStudioPrivate::IsSafeObjects() && GetDefault<UUIForgeEditorSettings>())
		? GetDefault<UUIForgeEditorSettings>()->bStartGuideDismissed
		: false;
	if (!bGuideDismissed)
	{
		ThemesBodyContainer->AddSlot().AutoHeight().Padding(0, 2, 0, 8)
		[
			FUIForgeStyle::MakeCard(
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("NoBrush"))
				.ForegroundColor(FSlateColor(FUIForgeStyle::TextPrimary()))
				.Padding(FMargin(0.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(LOCTEXT("StartGuideHdr", "START GUIDE: 1 -> 2 -> 3"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("StartGuideDismiss", "X"),
								FUIForgeStyle::GhostButtonStyle(),
								FUIForgeStyle::TextMuted(),
								FOnClicked::CreateLambda([WeakSelf]()
								{
									if (auto S = WeakSelf.Pin())
									{
										if (SUIForgeStudioPrivate::IsSafeObjects())
										{
											if (UUIForgeEditorSettings* Settings = GetMutableDefault<UUIForgeEditorSettings>())
											{
												Settings->bStartGuideDismissed = true;
												Settings->SaveConfig();
											}
										}
										S->RebuildThemesPanel();
									}
									return FReply::Handled();
								}),
								true, FMargin(6.0f, 1.0f), 9,
								LOCTEXT("StartGuideDismissTip", "Dismiss Start Guide (you can re-open it anytime via 'Guide')."))
						]
					]
					// Step 1
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(LOCTEXT("StartGuideStep1", "1. Create or Open a Project (/Game/UI/<Name>/)"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
							.AutoWrapText(true)
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("StartGuideNewProjBtn", "+ New"),
								FUIForgeStyle::GreenButtonStyle(),
								FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateLambda([WeakSelf]()
								{
									if (auto S = WeakSelf.Pin()) { S->OpenCreateProjectModal(); }
									return FReply::Handled();
								}),
								true, FMargin(6.0f, 2.0f), 9)
						]
					]
					// Step 2
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("StartGuideStep2", "2. Add a Screen (+ New Screen inside project, or To Project… to copy an open screen)"))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						.AutoWrapText(true)
					]
					// Step 3
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Text(LOCTEXT("StartGuideStep3", "3. Style, Animate & Ship — edit in ELEMENTS; come back here for Variants or swapping sprites."))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						.AutoWrapText(true)
					]
				],
				FMargin(10, 8), true)
		];
	}

	// GAME UI PROJECTS & Event Variant Packs
	{
		TArray<FUIForgeProjectInfo> Projects;
		FUIForgePresetCatalog::ListUIProjects(Projects);

		TSharedRef<SHorizontalBox> ProjHeaderRow = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("GameProjectsHdr", "GAME UI PROJECTS"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 0, 0)
				[
					FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoGameProjects", "GAME UI PROJECTS: Each project lives under /Game/UI/<Name>/ and groups your Screen Widget Blueprints, Themes, and Event Variants (like Halloween or Winter). Click Open to activate a project."))
				]
			];
		if (bGuideDismissed)
		{
			ProjHeaderRow->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("ReopenGuideBtn", "Guide"),
					FUIForgeStyle::DefaultButtonStyle(),
					FUIForgeStyle::TextMuted(),
					FOnClicked::CreateLambda([WeakSelf]()
					{
						if (auto S = WeakSelf.Pin())
						{
							if (SUIForgeStudioPrivate::IsSafeObjects())
							{
								if (UUIForgeEditorSettings* Settings = GetMutableDefault<UUIForgeEditorSettings>())
								{
									Settings->bStartGuideDismissed = false;
									Settings->SaveConfig();
								}
							}
							S->RebuildThemesPanel();
						}
						return FReply::Handled();
					}),
					true, FMargin(6.0f, 3.0f), 9,
					LOCTEXT("ReopenGuideTip", "Show the 1 -> 2 -> 3 Start Guide."))
			];
		}
		ProjHeaderRow->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("NewProjectBtn", "+ New Project"),
				FUIForgeStyle::GreenButtonStyle(),
				FUIForgeStyle::TextOnAccent(),
				FOnClicked::CreateLambda([WeakSelf]()
				{
					if (auto S = WeakSelf.Pin()) { S->OpenCreateProjectModal(); }
					return FReply::Handled();
				}),
				true, FMargin(8.0f, 3.0f), 9)
		];

		ThemesBodyContainer->AddSlot().AutoHeight().Padding(2, 4, 2, 4)
		[
			ProjHeaderRow
		];

		if (Projects.Num() == 0)
		{
			ThemesBodyContainer->AddSlot().AutoHeight().Padding(2, 0, 2, 8)
			[
				FUIForgeStyle::MakeCard(
					SNew(STextBlock)
					.Text(LOCTEXT("NoProjectsHint", "No /Game/UI/* projects yet. Click + New Project to organize your Screens, Themes, and Event Variants."))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					.AutoWrapText(true),
					FMargin(10, 7))
			];
		}
		else
		{
			const FString ActiveWBPObjPath = IsValid(CustomWidgetBlueprint) ? CustomWidgetBlueprint->GetPathName() : FString();
			bool bActiveWBPExternalGameAsset = false;
			FString ActiveWBPPkgName;
			if (IsValid(CustomWidgetBlueprint))
			{
				const UPackage* WBPPkg = CustomWidgetBlueprint->GetOutermost();
				if (WBPPkg && WBPPkg != GetTransientPackage() && !WBPPkg->HasAnyFlags(RF_Transient))
				{
					ActiveWBPPkgName = WBPPkg->GetName();
					bActiveWBPExternalGameAsset = ActiveWBPPkgName.StartsWith(TEXT("/Game/"), ESearchCase::CaseSensitive);
				}
			}

			for (const FUIForgeProjectInfo& Proj : Projects)
			{
				const bool bProjActive = (ActiveUIProjectPath == Proj.RootPath);
				const bool bIsSample = Proj.bIsBuiltInSample;
				const bool bHasDefaultThemes = (Proj.DefaultThemes.Num() > 0);
				const bool bCanSaveCurrentHere = !bIsSample && bActiveWBPExternalGameAsset
					&& !ActiveWBPPkgName.StartsWith(Proj.RootPath + TEXT("/"), ESearchCase::IgnoreCase);

				TSharedRef<SVerticalBox> ProjBody = SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(FText::FromString(Proj.Name))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
							.ColorAndOpacity(FSlateColor(bProjActive ? FUIForgeStyle::AccentAmber() : FUIForgeStyle::TextPrimary()))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
						[
							SNew(SBox)
							.Visibility(bIsSample ? EVisibility::Visible : EVisibility::Collapsed)
							[
								FUIForgeStyle::MakeBadgePill(
									LOCTEXT("SampleReadOnlyBadge", "DEMO • READ-ONLY"),
									FUIForgeStyle::AccentCyan() * FLinearColor(1, 1, 1, 0.16f),
									FUIForgeStyle::AccentCyan(),
									FUIForgeStyle::AccentCyan() * FLinearColor(1, 1, 1, 0.45f),
									8)
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							FUIForgeStyle::MakeActionButton(
								bProjActive ? LOCTEXT("ProjActiveLbl", "ACTIVE") : LOCTEXT("ProjOpenLbl", "Open"),
								bProjActive ? FUIForgeStyle::CyanButtonStyle() : FUIForgeStyle::DefaultButtonStyle(),
								bProjActive ? FUIForgeStyle::TextOnAccent() : FUIForgeStyle::TextPrimary(),
								FOnClicked::CreateLambda([WeakSelf, Root = Proj.RootPath]()
								{
									if (auto S = WeakSelf.Pin()) { S->SelectUIProject(Root); }
									return FReply::Handled();
								}),
								true, FMargin(8, 3), 9)
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 3, 0, 5)
					[
						SNew(STextBlock)
						.Text(FText::FromString(FString::Printf(TEXT("Screens (%d) • Themes (%d) • Variants (%d)"),
							Proj.ScreenWBPs.Num(), Proj.DefaultThemes.Num(), Proj.VariantNames.Num())))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					];

				if (bProjActive)
				{
					// Project screen actions: Clone Demo (sample) OR + New Screen & conditional Save Current Here...
					TSharedRef<SWrapBox> ActionWrap = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4, 3));
					if (bIsSample)
					{
						ActionWrap->AddSlot()
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("CloneSampleBtn", "Clone Demo to /Game/UI/ →"),
								FUIForgeStyle::GreenButtonStyle(),
								FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateLambda([WeakSelf]()
								{
									if (auto S = WeakSelf.Pin())
									{
										FString NewRoot, Err;
										if (FUIForgePresetCatalog::CloneBuiltInSampleProjectToGame(TEXT("DarkFantasyDemo"), NewRoot, Err))
										{
											S->SelectUIProject(NewRoot);
											const FString FirstScreen = NewRoot + TEXT("/WBP_DF_SkillTree.WBP_DF_SkillTree");
											if (FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(FirstScreen)))
											{
												S->OpenProjectScreenAsset(FirstScreen, NewRoot);
											}
											S->ShowStudioToast(FText::Format(LOCTEXT("CloneSampleOK", "Cloned editable demo into {0}"), FText::FromString(NewRoot)), true);
										}
										else
										{
											S->ShowStudioToast(FText::FromString(Err), false);
										}
									}
									return FReply::Handled();
								}),
								true, FMargin(8, 3), 9,
								LOCTEXT("CloneSampleTip", "Copies all 7 screens, 7 default themes, 2 event variants, and hierarchy into an editable /Game/UI/DarkFantasyDemo/ project."))
						];
					}
					else
					{
						ActionWrap->AddSlot()
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("ProjNewScreenBtn", "+ New Screen"),
								FUIForgeStyle::GreenButtonStyle(),
								FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleNewScreenClicked),
								true, FMargin(7, 3), 9,
								LOCTEXT("ProjNewScreenTip", "Create a new WBP_* + DA_UIF_Theme_* inside this project."))
						];
					}
					if (bCanSaveCurrentHere)
					{
						ActionWrap->AddSlot()
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("ProjSaveCurHereBtn", "Save Current Here…"),
								FUIForgeStyle::AmberButtonStyle(),
								FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateLambda([WeakSelf, Root = Proj.RootPath]()
								{
									if (auto S = WeakSelf.Pin()) { S->OpenSaveScreenToProjectModal(Root); }
									return FReply::Handled();
								}),
								true, FMargin(7, 3), 9,
								LOCTEXT("ProjSaveCurHereTip", "Duplicate the currently open external screen & theme into this project."))
						];
					}
					ProjBody->AddSlot().AutoHeight().Padding(0, 0, 0, 5) [ ActionWrap ];

					// Section 1: 1. SCREENS (Shared Layouts) + [+ New]
					if (Proj.ScreenWBPs.Num() > 0)
					{
						TSharedRef<SVerticalBox> ScreensList = SNew(SVerticalBox);
						ScreensList->AddSlot().AutoHeight().Padding(0, 2, 0, 3)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Text(LOCTEXT("ProjScreensMiniHdr", "1. SCREENS (Shared Layouts)"))
									.Font(FCoreStyle::GetDefaultFontStyle("Bold", 8))
									.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
								]
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 0, 0)
								[
									FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoScreenHierarchy", "Nest popups & tooltips under the screen that triggers them. Editing layout here updates the shared Widget Blueprint across all skins."))
								]
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(SBox)
								.Visibility(bIsSample ? EVisibility::Collapsed : EVisibility::Visible)
								[
									FUIForgeStyle::MakeActionButton(
										LOCTEXT("ProjScreensPlusNew", "+ New"),
										FUIForgeStyle::GreenButtonStyle(),
										FUIForgeStyle::TextOnAccent(),
										FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleNewScreenClicked),
										true, FMargin(6, 2), 8,
										LOCTEXT("ProjScreensPlusNewTip", "Create a new shared WBP_* layout + Default Theme inside this project."))
								]
							]
						];

						// Build validated hierarchy lookup restricted to screens that actually exist in Proj.ScreenWBPs
						TMap<FString, FString> LowerToCanonical;
						LowerToCanonical.Reserve(Proj.ScreenWBPs.Num());
						for (const FString& WBPObjPath : Proj.ScreenWBPs)
						{
							LowerToCanonical.Add(WBPObjPath.ToLower(), WBPObjPath);
						}

						TMap<FString, FString> ChildToParent;
						TMap<FString, FString> ChildToLabel;
						TMap<FString, TArray<FString>> ParentToChildren;
						TArray<FUIForgeScreenHierarchyEntry> HierarchyEntries;
						if (bIsSample)
						{
							FUIForgePresetCatalog::GetBuiltInSampleHierarchy(HierarchyEntries);
						}
						else if (SUIForgeStudioPrivate::IsSafeObjects())
						{
							if (const UUIForgeEditorSettings* Settings = GetDefault<UUIForgeEditorSettings>())
							{
								HierarchyEntries = Settings->ScreenHierarchy;
							}
						}
						for (const FUIForgeScreenHierarchyEntry& Entry : HierarchyEntries)
						{
							if (!Entry.ProjectRootPath.Equals(Proj.RootPath, ESearchCase::IgnoreCase))
							{
								continue;
							}
							const FString* CanonChild = LowerToCanonical.Find(Entry.ChildWBPPath.ToLower());
							const FString* CanonParent = LowerToCanonical.Find(Entry.ParentWBPPath.ToLower());
							if (!CanonChild || !CanonParent || CanonChild->Equals(*CanonParent, ESearchCase::IgnoreCase))
							{
								continue;
							}
							if (ChildToParent.Contains(*CanonChild))
							{
								continue;
							}
							// Reject cycles against already-accepted links
							bool bCycle = false;
							FString Cur = *CanonParent;
							for (int32 Step = 0; Step < 32; ++Step)
							{
								if (Cur.Equals(*CanonChild, ESearchCase::IgnoreCase))
								{
									bCycle = true;
									break;
								}
								const FString* NextParent = ChildToParent.Find(Cur);
								if (!NextParent) { break; }
								Cur = *NextParent;
							}
							if (bCycle) { continue; }
							ChildToParent.Add(*CanonChild, *CanonParent);
							ChildToLabel.Add(*CanonChild, Entry.LinkLabel.IsEmpty() ? TEXT("POPUP") : Entry.LinkLabel);
							ParentToChildren.FindOrAdd(*CanonParent).Add(*CanonChild);
						}

						TSet<FString> RenderedScreens;
						TFunction<void(const FString&, int32)> AppendScreenNode;
						AppendScreenNode = [&](const FString& WBPObjPath, int32 Depth)
						{
							if (RenderedScreens.Contains(WBPObjPath.ToLower()))
							{
								return;
							}
							RenderedScreens.Add(WBPObjPath.ToLower());

							const int32 ClampedDepth = FMath::Min(Depth, 4);
							const FString CleanAssetName = FSoftObjectPath(WBPObjPath).GetAssetName();
							const bool bIsOpenScreen = !ActiveWBPObjPath.IsEmpty() && ActiveWBPObjPath.Equals(WBPObjPath, ESearchCase::IgnoreCase);
							const bool bIsChild = (Depth > 0) || ChildToParent.Contains(WBPObjPath);
							const FString* LabelPtr = ChildToLabel.Find(WBPObjPath);
							const FString Prefix = bIsChild ? TEXT("|- ") : (bIsOpenScreen ? TEXT("> ") : TEXT("- "));

							TSharedRef<SHorizontalBox> RowContent = SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
								[
									SNew(SButton)
									.ButtonStyle(bIsOpenScreen ? &FUIForgeStyle::CyanButtonStyle() : &FUIForgeStyle::DefaultButtonStyle())
									.ContentPadding(FMargin(6.0f, 3.0f))
									.ToolTipText(FText::FromString(FString::Printf(TEXT("Open %s (and pair its matching theme)"), *WBPObjPath)))
									.OnClicked_Lambda([WeakSelf, WBPObjPath, Root = Proj.RootPath]()
									{
										if (auto S = WeakSelf.Pin())
										{
											S->OpenProjectScreenAsset(WBPObjPath, Root);
										}
										return FReply::Handled();
									})
									[
										SNew(SHorizontalBox)
										+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
										[
											SNew(STextBlock)
											.Text(FText::FromString(Prefix + CleanAssetName))
											.Font(FCoreStyle::GetDefaultFontStyle(bIsOpenScreen ? "Bold" : "Regular", 9))
											.ColorAndOpacity(FSlateColor(bIsOpenScreen ? FUIForgeStyle::TextOnAccent() : FUIForgeStyle::TextPrimary()))
											.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
										]
										+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
										[
											SNew(SBox)
											.Visibility((bIsChild && LabelPtr && !LabelPtr->IsEmpty()) ? EVisibility::Visible : EVisibility::Collapsed)
											[
												FUIForgeStyle::MakeBadgePill(
													FText::FromString(LabelPtr ? LabelPtr->ToUpper() : FString()),
													bIsOpenScreen ? (FUIForgeStyle::TextOnAccent() * FLinearColor(1, 1, 1, 0.22f)) : (FUIForgeStyle::AccentAmber() * FLinearColor(1, 1, 1, 0.16f)),
													bIsOpenScreen ? FUIForgeStyle::TextOnAccent() : FUIForgeStyle::AccentAmber(),
													bIsOpenScreen ? (FUIForgeStyle::TextOnAccent() * FLinearColor(1, 1, 1, 0.45f)) : (FUIForgeStyle::AccentAmber() * FLinearColor(1, 1, 1, 0.45f)),
													8)
											]
										]
										+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
										[
											SNew(STextBlock)
											.Visibility(bIsOpenScreen ? EVisibility::Visible : EVisibility::Collapsed)
											.Text(LOCTEXT("ScreenRowOpenBadge", "OPEN"))
											.Font(FCoreStyle::GetDefaultFontStyle("Bold", 8))
											.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextOnAccent()))
										]
									]
								]
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3, 0, 0, 0)
								[
									SNew(SBox)
									.Visibility(bIsSample ? EVisibility::Collapsed : EVisibility::Visible)
									[
										FUIForgeStyle::MakeActionButton(
											LOCTEXT("LinkChildScreenBtn", "+Link"),
											FUIForgeStyle::DefaultButtonStyle(),
											FUIForgeStyle::AccentAmber(),
											FOnClicked::CreateLambda([WeakSelf, Root = Proj.RootPath, WBPObjPath]()
											{
												if (auto S = WeakSelf.Pin())
												{
													S->OpenLinkScreenChildModal(Root, WBPObjPath);
												}
												return FReply::Handled();
											}),
											true, FMargin(5.0f, 3.0f), 8,
											LOCTEXT("LinkChildScreenTip", "Nest an existing screen or create a new popup/tooltip under this screen."))
									]
								];

							if (bIsChild && !bIsSample)
							{
								RowContent->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(2, 0, 0, 0)
								[
									FUIForgeStyle::MakeActionButton(
										LOCTEXT("UnlinkChildScreenBtn", "x"),
										FUIForgeStyle::GhostButtonStyle(),
										FUIForgeStyle::TextMuted(),
										FOnClicked::CreateLambda([WeakSelf, Root = Proj.RootPath, WBPObjPath]()
										{
											if (auto S = WeakSelf.Pin())
											{
												S->SetScreenHierarchyLink(Root, WBPObjPath, FString(), FString());
											}
											return FReply::Handled();
										}),
										true, FMargin(5.0f, 2.0f), 8,
										LOCTEXT("UnlinkChildScreenTip", "Unlink from parent (promote to top-level screen)"))
								];
							}

							ScreensList->AddSlot().AutoHeight().Padding(FMargin(14.0f * static_cast<float>(ClampedDepth), 1.0f, 0.0f, 1.0f))
							[
								RowContent
							];

							if (const TArray<FString>* Children = ParentToChildren.Find(WBPObjPath))
							{
								for (const FString& ChildPath : *Children)
								{
									AppendScreenNode(ChildPath, Depth + 1);
								}
							}
						};

						// 1. Render root screens first (no parent in this project)
						for (const FString& WBPObjPath : Proj.ScreenWBPs)
						{
							if (!ChildToParent.Contains(WBPObjPath))
							{
								AppendScreenNode(WBPObjPath, 0);
							}
						}
						// 2. Fallback: ensure any screen not reached (e.g. deeper than expected or orphaned link) is still listed as a child if it has a parent.
						for (const FString& WBPObjPath : Proj.ScreenWBPs)
						{
							if (!RenderedScreens.Contains(WBPObjPath.ToLower()))
							{
								AppendScreenNode(WBPObjPath, ChildToParent.Contains(WBPObjPath) ? 4 : 0);
							}
						}

						ProjBody->AddSlot().AutoHeight().Padding(0, 0, 0, 6) [ ScreensList ];
					}

					// Section 2: 2. SKINS (Swappable Themes) + [+ Event] + helper line
					ProjBody->AddSlot().AutoHeight().Padding(0, 4, 0, 3)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Text(LOCTEXT("ProjSkinsMiniHdr", "2. SKINS (Swappable Themes)"))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 8))
								.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 0, 0)
							[
								FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoSkinsSec", "Each skin is a Theme Data Asset pack (Default or /Variants/<Event>/). Swapping skins changes colors, sprites, fonts & FX while Blueprint layouts stay untouched."))
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(SBox)
							.Visibility(bIsSample ? EVisibility::Collapsed : EVisibility::Visible)
							[
								FUIForgeStyle::MakeActionButton(
									LOCTEXT("DupAsVarBtn", "+ Event"),
									FUIForgeStyle::AmberButtonStyle(),
									FUIForgeStyle::TextOnAccent(),
									FOnClicked::CreateLambda([WeakSelf, Root = Proj.RootPath]()
									{
										if (auto S = WeakSelf.Pin()) { S->OpenDuplicateVariantModal(Root); }
										return FReply::Handled();
									}),
									TAttribute<bool>::CreateLambda([WeakSelf, bHasDefaultThemes]() { auto S = WeakSelf.Pin(); return S.IsValid() && bHasDefaultThemes && !S->bComparingDefaultSkin && !S->bShowBeforeSnapshot; }),
									FMargin(6, 2), 8,
									bHasDefaultThemes
										? LOCTEXT("DupAsVarTipEnabled", "Create a new Event / Variant Skin folder (e.g. Winter, Halloween) without modifying Default.")
										: LOCTEXT("DupAsVarTipDisabled", "Add a screen/theme first, then create Event Skins."))
							]
						]
					];
					TSharedRef<SWrapBox> VariantWrap = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4, 3));
					auto AddVarChip = [WeakSelf, &VariantWrap](const FString& VarName, const FString& DisplayLabel, bool bSelected)
					{
						const bool bIsDefaultChip = VarName.IsEmpty();
						VariantWrap->AddSlot()
						[
							FUIForgeStyle::MakeActionButton(
								FText::FromString(DisplayLabel),
								bSelected ? (bIsDefaultChip ? FUIForgeStyle::CyanButtonStyle() : FUIForgeStyle::AmberButtonStyle()) : FUIForgeStyle::DefaultButtonStyle(),
								bSelected ? FUIForgeStyle::TextOnAccent() : FUIForgeStyle::TextPrimary(),
								FOnClicked::CreateLambda([WeakSelf, VarName]()
								{
									if (auto S = WeakSelf.Pin()) { S->SelectProjectVariant(VarName); }
									return FReply::Handled();
								}),
								true, FMargin(7, 2), 9)
						];
					};
					AddVarChip(FString(), TEXT("Default"), ActiveProjectVariantName.IsEmpty());
					for (const FString& Var : Proj.VariantNames)
					{
						AddVarChip(Var, Var, ActiveProjectVariantName == Var);
					}
					ProjBody->AddSlot().AutoHeight() [ VariantWrap ];
					ProjBody->AddSlot().AutoHeight().Padding(0, 3, 0, 0)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("SkinsSwapHelper", "Swaps visuals only — Blueprints stay untouched."))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					];
				}

				ThemesBodyContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
				[
					FUIForgeStyle::MakeCard(ProjBody, FMargin(10, 8), bProjActive)
				];
			}
		}
	}

	// Collapsible DEMO THEMES (8) — default collapsed so project themes aren't overwritten by accident.
	ThemesBodyContainer->AddSlot().AutoHeight().Padding(2, 6, 2, 4)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
			.ContentPadding(FMargin(2, 2))
			.ToolTipText(LOCTEXT("DemoThemesExpanderTip", "Swap onto the active live screen immediately — collapsed by default so you don't accidentally overwrite your project theme."))
			.OnClicked_Lambda([WeakSelf]()
			{
				if (auto S = WeakSelf.Pin())
				{
					S->bShowDemoThemes = !S->bShowDemoThemes;
					S->RebuildThemesPanel();
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(FText::FromString(FString::Printf(TEXT("%s Demo Swatches (Read-Only) (11)"), bShowDemoThemes ? TEXT("v") : TEXT(">"))))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentCyan()))
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 0, 0)
		[
			FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoDemoThemes", "DEMO SWATCHES (Read-Only): 11 built-in showcase themes (including Dark Fantasy Flame, Frost & Void) you can preview live. Collapsed by default so you never confuse them with your project skins."))
		]
	];
	if (bShowDemoThemes)
	{
		ThemesBodyContainer->AddSlot().AutoHeight().Padding(4, 0, 2, 5)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("DemoThemesSecSub", "Swap onto the active live screen immediately — collapsed by default so you don't accidentally overwrite your project theme."))
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
			.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			.AutoWrapText(true)
		];
		for (const SUIForgeStudioPrivate::FThemePresetDescriptor& Desc : SUIForgeStudioPrivate::AllThemes)
		{
			if (!Desc.bIsGameThemeAsset)
			{
				AddThemeCard(Desc);
			}
		}
	}
}

void SUIForgeThemePreviewTab::RebuildSelectedElementInspector()
{
	if (!SelectedElementCardsContainer.IsValid())
	{
		return;
	}
	SelectedElementCardsContainer->ClearChildren();
	ButtonStateSlotBrushes.Reset();

	if (SelectedElementName.IsNone() || !IsValid(PreviewTheme))
	{
		TWeakPtr<SUIForgeThemePreviewTab> EmptyWeakSelf = SharedThis(this);
		SelectedElementCardsContainer->AddSlot().AutoHeight().Padding(0, 6)
		[
			FUIForgeStyle::MakeCard(
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("PickElemPrompt", "Click any widget on the live canvas or in the ELEMENTS drawer to edit its text, sprites, shaders, position, size, and FX animation layers."))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					.AutoWrapText(true)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
					[
						FUIForgeStyle::MakeActionButton(LOCTEXT("QuickSelText", "Select First Text"), FUIForgeStyle::CyanButtonStyle(), FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateLambda([EmptyWeakSelf]() { if (auto S = EmptyWeakSelf.Pin()) { S->SelectFirstElementOfType(true, false, false); } return FReply::Handled(); }), true, FMargin(10, 5), 9)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						FUIForgeStyle::MakeActionButton(LOCTEXT("QuickSelBtn", "Select First Button"), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(),
							FOnClicked::CreateLambda([EmptyWeakSelf]() { if (auto S = EmptyWeakSelf.Pin()) { S->SelectFirstElementOfType(false, true, false); } return FReply::Handled(); }), true, FMargin(10, 5), 9)
					]
				], FMargin(12, 10))
		];
		SelectedElementCardsContainer->AddSlot().AutoHeight().Padding(0, 6, 0, 0)
		[
			BuildScreenAudioCard(EmptyWeakSelf)
		];
		SelectedElementCardsContainer->SlatePrepass(1.0f);
		return;
	}

	if (IsDemoThemeAsset())
	{
		SelectedElementCardsContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
		[
			SNew(SBorder)
			.BorderImage(FUIForgeStyle::PillBrush())
			.Padding(FMargin(10.0f, 6.0f))
			[
				SNew(STextBlock)
				.Text(LOCTEXT("ReadOnlyDemoThemeBanner", "Read-only plugin demo theme (/UIForgeStudio/). Use 'To Project...' or 'Duplicate Theme' to edit a copy in /Game/."))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
				.AutoWrapText(true)
			]
		];
	}

	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	const FUIForgeElementStyle* Style = GetSelectedStyle();
	const FName InspectedElem = SelectedElementName;
	UWidget* SelectedWidgetPtr = (IsValid(PreviewWidget) && IsValid(PreviewWidget->WidgetTree))
		? PreviewWidget->WidgetTree->FindWidget(InspectedElem)
		: nullptr;
	const bool bSelIsText = IsSelectedElementText();
	const bool bSelIsButton = IsValid(SelectedWidgetPtr) && SelectedWidgetPtr->IsA<UButton>();
	const bool bSelIsCheckBox = IsValid(SelectedWidgetPtr) && SelectedWidgetPtr->IsA<UCheckBox>();
	const bool bSelIsSlider = IsValid(SelectedWidgetPtr) && SelectedWidgetPtr->IsA<USlider>();
	const bool bSelIsTextInput = IsValid(SelectedWidgetPtr) && SelectedWidgetPtr->IsA<UEditableTextBox>();
	const bool bSelIsProgressBar = IsValid(SelectedWidgetPtr) && SelectedWidgetPtr->IsA<UProgressBar>();
	const bool bSelIsImageOrBorder = IsValid(SelectedWidgetPtr) && (SelectedWidgetPtr->IsA<UImage>() || SelectedWidgetPtr->IsA<UBorder>());
	const bool bSelHasLegacyBtnSprites = Style && (
		IsValid(Style->HoveredSprite) || IsValid(Style->PressedSprite) || IsValid(Style->DisabledSprite)
		|| IsValid(Style->ActiveSprite) || IsValid(Style->ActiveHoveredSprite) || IsValid(Style->ActivePressedSprite) || IsValid(Style->ActiveDisabledSprite));
	const bool bShowQuickSwapCard = !bSelIsText;
	const bool bShowColorHueCard = !bSelIsText;
	const bool bShowBtnStatesCard = bSelIsButton || bSelIsCheckBox || bSelIsSlider || bSelIsTextInput || (!bSelIsText && !bSelIsImageOrBorder && ShouldShowButtonStatesCard());
	const bool bShowAudioCard = bSelIsButton || bSelIsCheckBox || bSelIsSlider || bSelIsTextInput;

	// 1. State Preview Tabs (IDLE / HOVER / PRESSED / DISABLED + independent ACTIVE toggle)
	auto MakeStateBtn = [WeakSelf](const FText& Label, EUIForgePreviewState State) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
			.ContentPadding(FMargin(6, 5))
			.OnClicked_Lambda([WeakSelf, State]()
			{
				if (auto S = WeakSelf.Pin()) { S->ApplyPreviewStateToSelected(State); }
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity_Lambda([WeakSelf, State]()
				{
					auto S = WeakSelf.Pin();
					return FSlateColor((S.IsValid() && S->ActivePreviewState == State) ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextMuted());
				})
			];
	};

	TSharedRef<SWidget> ActiveToggleBtn = SNew(SButton)
		.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
		.ContentPadding(FMargin(6, 5))
		.ToolTipText(LOCTEXT("StActiveTip", "Toggle Active/Selected state independently to preview Active + Idle/Hover/Pressed/Disabled sprites."))
		.OnClicked_Lambda([WeakSelf]()
		{
			if (auto S = WeakSelf.Pin())
			{
				S->bPreviewActiveState = !S->bPreviewActiveState;
				if (IsValid(S->ActiveController) && !S->SelectedElementName.IsNone())
				{
					S->ActiveController->SetElementActiveState(S->SelectedElementName, S->bPreviewActiveState);
				}
				S->ApplyPreviewStateToSelected(S->ActivePreviewState);
			}
			return FReply::Handled();
		})
		[
			SNew(STextBlock)
			.Text(LOCTEXT("StActive", "ACTIVE"))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
			.ColorAndOpacity_Lambda([WeakSelf]()
			{
				auto S = WeakSelf.Pin();
				return FSlateColor((S.IsValid() && S->bPreviewActiveState) ? FUIForgeStyle::AccentAmber() : FUIForgeStyle::TextMuted());
			})
		];

	SelectedElementCardsContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 2, 0) [ MakeStateBtn(LOCTEXT("StIdle", "IDLE"), EUIForgePreviewState::Idle) ]
		+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(2, 0) [ MakeStateBtn(LOCTEXT("StHover", "HOVER"), EUIForgePreviewState::Hover) ]
		+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(2, 0) [ MakeStateBtn(LOCTEXT("StPress", "PRESSED"), EUIForgePreviewState::Pressed) ]
		+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(2, 0) [ MakeStateBtn(LOCTEXT("StDis", "DISABLED"), EUIForgePreviewState::Disabled) ]
		+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(2, 0, 0, 0) [ ActiveToggleBtn ]
	];

	// 2. TEXT EDITOR Card (auto-shown for UTextBlock, UEditableTextBox, or text-styled elements)
	if (bSelIsText || bSelIsTextInput)
	{
		const FUIForgeContrastResult* CR = ContrastResultsMap.Find(SelectedElementName);
		const bool bLowContrast = bSelIsText && (CR && CR->bIsLowContrast);
		const FName TextFallbackGroup = bSelIsTextInput ? FName(TEXT("06. Inputs & Controls")) : FName(TEXT("05. Text Labels"));

		// H4: Pull live UTextBlock / UEditableTextBox defaults when Theme override flags are false instead of hardcoded 18/white.
		const UTextBlock* LiveTB = (IsValid(PreviewWidget) && IsValid(PreviewWidget->WidgetTree))
			? Cast<UTextBlock>(PreviewWidget->WidgetTree->FindWidget(SelectedElementName))
			: nullptr;
		const UEditableTextBox* LiveETB = (IsValid(PreviewWidget) && IsValid(PreviewWidget->WidgetTree))
			? Cast<UEditableTextBox>(PreviewWidget->WidgetTree->FindWidget(SelectedElementName))
			: nullptr;
		int32 LiveFontSize = 18;
		int32 LiveOutlineSize = 0;
		FLinearColor LiveTextColor = FLinearColor::White;
		ETextJustify::Type LiveJustify = ETextJustify::Left;
		if (IsValid(LiveTB))
		{
			const FSlateFontInfo LiveFont = LiveTB->GetFont();
			LiveFontSize = FMath::Clamp(FMath::RoundToInt(LiveFont.Size), 6, 140);
			LiveOutlineSize = FMath::Clamp(LiveFont.OutlineSettings.OutlineSize, 0, 12);
			const FSlateColor SlateCol = LiveTB->GetColorAndOpacity();
			if (SlateCol.IsColorSpecified()) { LiveTextColor = SlateCol.GetSpecifiedColor(); }
			if (const FByteProperty* JustProp = FindFProperty<FByteProperty>(UTextLayoutWidget::StaticClass(), TEXT("Justification")))
			{
				LiveJustify = static_cast<ETextJustify::Type>(JustProp->GetPropertyValue_InContainer(LiveTB));
			}
		}
		else if (IsValid(LiveETB))
		{
#if (ENGINE_MAJOR_VERSION > 5) || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 9)
			const FEditableTextBoxStyle& ETBStyle = LiveETB->GetWidgetStyle();
#else
			PRAGMA_DISABLE_DEPRECATION_WARNINGS
			const FEditableTextBoxStyle& ETBStyle = LiveETB->WidgetStyle;
			PRAGMA_ENABLE_DEPRECATION_WARNINGS
#endif
			const FSlateFontInfo LiveFont = ETBStyle.TextStyle.Font;
			LiveFontSize = FMath::Clamp(FMath::RoundToInt(LiveFont.Size), 6, 140);
			LiveOutlineSize = FMath::Clamp(LiveFont.OutlineSettings.OutlineSize, 0, 12);
			if (ETBStyle.TextStyle.ColorAndOpacity.IsColorSpecified())
			{
				LiveTextColor = ETBStyle.TextStyle.ColorAndOpacity.GetSpecifiedColor();
			}
			else if (ETBStyle.ForegroundColor.IsColorSpecified())
			{
				LiveTextColor = ETBStyle.ForegroundColor.GetSpecifiedColor();
			}
			LiveJustify = LiveETB->GetJustification();
		}

		const int32 CurFontSize = (Style && Style->bOverrideFontSize) ? Style->FontSize : LiveFontSize;
		const int32 CurOutline = (Style && Style->bOverrideTextOutline) ? Style->OutlineSize : LiveOutlineSize;
		const FLinearColor CurTextColor = (Style && Style->bOverrideTextColor) ? Style->TextColor : LiveTextColor;
		const ETextJustify::Type CurJustify = (Style && Style->bOverrideJustification) ? Style->TextJustification.GetValue() : LiveJustify;

		auto MakeColorChip = [WeakSelf, CurTextColor, TextFallbackGroup](const FLinearColor& SwatchCol) -> TSharedRef<SWidget>
		{
			const bool bIsActiveColor = CurTextColor.Equals(SwatchCol, 0.05f);
			return SNew(SButton)
				.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
				.ContentPadding(FMargin(2))
				.OnClicked_Lambda([WeakSelf, SwatchCol, TextFallbackGroup]()
				{
					auto Self = WeakSelf.Pin();
					if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return FReply::Handled(); }
					FScopedTransaction Tx(LOCTEXT("SetTxtColor", "UI Forge: Set Text Color"));
					Self->PreviewTheme->Modify();
					if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable(TextFallbackGroup))
					{
						S->bOverrideTextColor = true;
						S->TextColor = SwatchCol;
						Self->NotifyThemeEdited(false);
						Self->RebuildSelectedElementInspector();
					}
					return FReply::Handled();
				})
				[
					SNew(SBorder)
					.BorderImage(FUIForgeStyle::SolidWhiteBrush())
					.BorderBackgroundColor(FSlateColor(bIsActiveColor ? FUIForgeStyle::AccentCyan() : FLinearColor::Transparent))
					.Padding(FMargin(bIsActiveColor ? 1.5f : 0.0f))
					[
						SNew(SBox).WidthOverride(22).HeightOverride(22)
						[
							SNew(SBorder).BorderImage(FUIForgeStyle::SolidWhiteBrush()).BorderBackgroundColor(FSlateColor(SwatchCol))
						]
					]
				];
		};

		auto MakeAlignBtn = [WeakSelf, CurJustify, TextFallbackGroup](const FText& Label, ETextJustify::Type Align) -> TSharedRef<SWidget>
		{
			const bool bActive = (CurJustify == Align);
			return FUIForgeStyle::MakeActionButton(
				Label,
				bActive ? FUIForgeStyle::CyanButtonStyle() : FUIForgeStyle::DefaultButtonStyle(),
				bActive ? FUIForgeStyle::TextOnAccent() : FUIForgeStyle::TextPrimary(),
				FOnClicked::CreateLambda([WeakSelf, Align, TextFallbackGroup]()
				{
					auto Self = WeakSelf.Pin();
					if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return FReply::Handled(); }
					FScopedTransaction Tx(LOCTEXT("SetTxtAlign", "UI Forge: Set Text Alignment"));
					Self->PreviewTheme->Modify();
					if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable(TextFallbackGroup))
					{
						S->bOverrideJustification = true;
						S->TextJustification = Align;
						Self->NotifyThemeEdited(false);
						Self->RebuildSelectedElementInspector();
					}
					return FReply::Handled();
				}),
				true, FMargin(10, 4), 9);
		};

		const FName TargetTextElem = SelectedElementName;
		TSharedRef<SWidget> TextInput = SNew(SBox).MinDesiredHeight(32.0f)
		[
			SNew(SEditableTextBox)
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
			.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme() && !S->bPseudoLocEnabled; })
			.Text(GetSelectedTextDisplayValue())
			.OnTextChanged_Lambda([WeakSelf, TargetTextElem, TextFallbackGroup](const FText& NewText)
			{
				auto Self = WeakSelf.Pin();
				if (!Self.IsValid() || Self->bPseudoLocEnabled || !Self->CanEditPreviewTheme() || TargetTextElem.IsNone()) { return; }
				if (!Self->PendingEditTx.IsValid())
				{
					Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditInlineText", "UI Forge: Edit Text"));
					Self->PreviewTheme->Modify();
				}
				if (FUIForgeElementStyle* S = Self->PreviewTheme->FindOrAddElementStyle(TextFallbackGroup, TargetTextElem))
				{
					TGuardValue<bool> SuppressGuard(Self->bSuppressNextInspectorRebuild, true);
					S->bOverrideText = true;
					S->TextOverride = NewText;
					Self->PreviewTheme->MarkPackageDirty();
					Self->PreviewTheme->OnThemeChanged.Broadcast(Self->PreviewTheme);
					if (IsValid(Self->ActiveController)) { Self->ActiveController->RefreshElement(TargetTextElem); }
				}
			})
			.OnTextCommitted_Lambda([WeakSelf, TargetTextElem, TextFallbackGroup](const FText& NewText, ETextCommit::Type CommitType)
			{
				auto Self = WeakSelf.Pin();
				if (!Self.IsValid()) { return; }
				if (Self->bPseudoLocEnabled || CommitType == ETextCommit::OnCleared || !Self->CanEditPreviewTheme() || TargetTextElem.IsNone())
				{
					Self->PendingEditTx.Reset();
					return;
				}
				if (!Self->PendingEditTx.IsValid())
				{
					Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditInlineText", "UI Forge: Edit Text"));
					Self->PreviewTheme->Modify();
				}
				if (FUIForgeElementStyle* S = Self->PreviewTheme->FindOrAddElementStyle(TextFallbackGroup, TargetTextElem))
				{
					S->bOverrideText = true;
					S->TextOverride = NewText;
					Self->PreviewTheme->MarkPackageDirty();
					Self->PreviewTheme->OnThemeChanged.Broadcast(Self->PreviewTheme);
					if (IsValid(Self->ActiveController)) { Self->ActiveController->RefreshElement(TargetTextElem); }
					Self->RebuildWidgetTreeList();
				}
				Self->PendingEditTx.Reset();
			})
		];

		TSharedRef<SVerticalBox> TextCardBody = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeSectionTitle(LOCTEXT("InlineTextTitle", "TEXT EDITOR"), FUIForgeStyle::AccentAmber(), 11)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
				[
					FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoTextEditor", "TEXT EDITOR: Edit the displayed label string, font size, alignment, color, and contrast outline directly inside the Theme Data Asset with instant live preview."))
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
			[
				TextInput
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
				[
					SNew(STextBlock).Text(LOCTEXT("SizeLbl", "Size")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 10, 0)
				[
					SNew(SBox).MinDesiredHeight(28.0f)
					[
						SNew(SSpinBox<int32>)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
						.MinValue(6).MaxValue(140)
						.Value(CurFontSize)
						.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
						.OnBeginSliderMovement_Lambda([WeakSelf]()
						{
							auto Self = WeakSelf.Pin();
							if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
							Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditFontSize", "UI Forge: Edit Font Size"));
							Self->PreviewTheme->Modify();
						})
						.OnValueChanged_Lambda([WeakSelf, TextFallbackGroup](int32 NewVal)
						{
							auto Self = WeakSelf.Pin();
							if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
							if (!Self->PendingEditTx.IsValid())
							{
								Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditFontSize", "UI Forge: Edit Font Size"));
								Self->PreviewTheme->Modify();
							}
							if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable(TextFallbackGroup))
							{
								S->bOverrideFontSize = true;
								S->FontSize = FMath::Clamp(NewVal, 6, 140);
								Self->ApplyLivePreviewEdit();
							}
						})
						.OnEndSliderMovement_Lambda([WeakSelf](int32)
						{
							auto Self = WeakSelf.Pin();
							if (!Self.IsValid()) { return; }
							Self->PendingEditTx.Reset();
							if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); }
						})
						.OnValueCommitted_Lambda([WeakSelf, TextFallbackGroup](int32 NewVal, ETextCommit::Type CommitType)
						{
							auto Self = WeakSelf.Pin();
							if (!Self.IsValid()) { return; }
							if (CommitType == ETextCommit::OnCleared || !Self->CanEditPreviewTheme()) { Self->PendingEditTx.Reset(); return; }
							if (!Self->PendingEditTx.IsValid())
							{
								Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditFontSize", "UI Forge: Edit Font Size"));
								Self->PreviewTheme->Modify();
							}
							if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable(TextFallbackGroup))
							{
								S->bOverrideFontSize = true;
								S->FontSize = FMath::Clamp(NewVal, 6, 140);
								Self->NotifyThemeEdited(false);
							}
							Self->PendingEditTx.Reset();
						})
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
				[
					SNew(STextBlock).Text(LOCTEXT("OutlineLbl", "Outline")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f)
				[
					SNew(SBox).MinDesiredHeight(28.0f)
					[
						SNew(SSpinBox<int32>)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
						.MinValue(0).MaxValue(12)
						.Value(CurOutline)
						.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
						.OnBeginSliderMovement_Lambda([WeakSelf]()
						{
							auto Self = WeakSelf.Pin();
							if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
							Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditOutlineSize", "UI Forge: Edit Text Outline"));
							Self->PreviewTheme->Modify();
						})
						.OnValueChanged_Lambda([WeakSelf, TextFallbackGroup](int32 NewVal)
						{
							auto Self = WeakSelf.Pin();
							if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
							if (!Self->PendingEditTx.IsValid())
							{
								Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditOutlineSize", "UI Forge: Edit Text Outline"));
								Self->PreviewTheme->Modify();
							}
							if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable(TextFallbackGroup))
							{
								S->bOverrideTextOutline = true;
								S->OutlineSize = FMath::Clamp(NewVal, 0, 12);
								Self->ApplyLivePreviewEdit();
							}
						})
						.OnEndSliderMovement_Lambda([WeakSelf](int32)
						{
							auto Self = WeakSelf.Pin();
							if (!Self.IsValid()) { return; }
							Self->PendingEditTx.Reset();
							if (Self->CanEditPreviewTheme())
							{
								Self->NotifyThemeEdited(false);
								Self->RebuildWidgetTreeList();
							}
						})
						.OnValueCommitted_Lambda([WeakSelf, TextFallbackGroup](int32 NewVal, ETextCommit::Type CommitType)
						{
							auto Self = WeakSelf.Pin();
							if (!Self.IsValid()) { return; }
							if (CommitType == ETextCommit::OnCleared || !Self->CanEditPreviewTheme()) { Self->PendingEditTx.Reset(); return; }
							if (!Self->PendingEditTx.IsValid())
							{
								Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditOutlineSize", "UI Forge: Edit Text Outline"));
								Self->PreviewTheme->Modify();
							}
							if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable(TextFallbackGroup))
							{
								S->bOverrideTextOutline = true;
								S->OutlineSize = FMath::Clamp(NewVal, 0, 12);
								Self->NotifyThemeEdited(false);
								Self->RebuildWidgetTreeList();
							}
							Self->PendingEditTx.Reset();
						})
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 3, 0) [ MakeColorChip(FLinearColor::White) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 3, 0) [ MakeColorChip(FUIForgeStyle::AccentCyan()) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 3, 0) [ MakeColorChip(FUIForgeStyle::AccentAmber()) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 3, 0) [ MakeColorChip(FUIForgeStyle::StatusGreen()) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0) [ MakeColorChip(FUIForgeStyle::StatusDanger()) ]
				+ SHorizontalBox::Slot().FillWidth(1.0f) [ SNullWidget::NullWidget ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ MakeAlignBtn(LOCTEXT("AlL", "L"), ETextJustify::Left) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ MakeAlignBtn(LOCTEXT("AlC", "C"), ETextJustify::Center) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ MakeAlignBtn(LOCTEXT("AlR", "R"), ETextJustify::Right) ]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)
				[
					SNew(SCheckBox)
					.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
					.IsChecked((Style && Style->bAutoWrapText) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
					.OnCheckStateChanged_Lambda([WeakSelf, TextFallbackGroup](ECheckBoxState NewState)
					{
						auto Self = WeakSelf.Pin();
						if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
						FScopedTransaction Tx(LOCTEXT("ToggleWrapTxt", "UI Forge: Toggle Auto-Wrap Text"));
						Self->PreviewTheme->Modify();
						if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable(TextFallbackGroup))
						{
							S->bOverrideAutoWrapText = true;
							S->bAutoWrapText = (NewState == ECheckBoxState::Checked);
							Self->NotifyThemeEdited(false);
						}
					})
					[
						SNew(STextBlock).Text(LOCTEXT("WrapTxtLbl", "Wrap")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)
				[
					SNew(SCheckBox)
					.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
					.IsChecked((Style && Style->bAutoShrinkText) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
					.OnCheckStateChanged_Lambda([WeakSelf, TextFallbackGroup](ECheckBoxState NewState)
					{
						auto Self = WeakSelf.Pin();
						if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
						FScopedTransaction Tx(LOCTEXT("ToggleShrinkTxt", "UI Forge: Toggle Auto-Shrink Text"));
						Self->PreviewTheme->Modify();
						if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable(TextFallbackGroup))
						{
							S->bAutoShrinkText = (NewState == ECheckBoxState::Checked);
							Self->NotifyThemeEdited(false);
						}
					})
					[
						SNew(STextBlock).Text(LOCTEXT("ShrinkTxtLbl", "Auto-Shrink")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f) [ SNullWidget::NullWidget ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeActionButton(
						LOCTEXT("AutoWrapFitBtn", "Auto-Wrap / Fit"),
						FUIForgeStyle::DefaultButtonStyle(),
						FUIForgeStyle::AccentCyan(),
						FOnClicked::CreateLambda([WeakSelf, TextFallbackGroup]()
						{
							auto Self = WeakSelf.Pin();
							if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return FReply::Handled(); }
							FScopedTransaction Tx(LOCTEXT("AutoWrapFitTx", "UI Forge: Auto-Wrap / Fit Text"));
							Self->PreviewTheme->Modify();
							if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable(TextFallbackGroup))
							{
								S->bOverrideAutoWrapText = true;
								S->bAutoWrapText = true;
								S->bAutoShrinkText = true;
								S->bOverrideTextOutline = true;
								S->OutlineSize = FMath::Max(S->OutlineSize, 2);
								Self->NotifyThemeEdited(false);
								Self->RebuildSelectedElementInspector();
								Self->RebuildWidgetTreeList();
							}
							return FReply::Handled();
						}),
						TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
						FMargin(8, 3), 9)
				]
			];

		BuildInspectorTextTypographyRows(TextCardBody, WeakSelf, Style);

		if (bLowContrast)
		{
			TextCardBody->AddSlot().AutoHeight().Padding(0, 8, 0, 0)
			[
				FUIForgeStyle::MakeActionButton(
					FText::FromString(FString::Printf(TEXT("⚠ Low Contrast (%s) — Auto-Outline Fix"), *CR->Summary)),
					FUIForgeStyle::AmberButtonStyle(),
					FUIForgeStyle::TextOnAccent(),
					FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleAutoFixSelectedContrastClicked),
					TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
					FMargin(10, 6), 9)
			];
		}

		SelectedElementCardsContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
		[
			FUIForgeStyle::MakeCard(TextCardBody, FMargin(12, 10), bLowContrast)
		];
	}

	// 2b. BAR PREVIEW Card (context-sensitive for UProgressBar)
	if (bSelIsProgressBar)
	{
		const bool bMatOverridesBg = Style && IsValid(Style->IdleMaterial);
		TSharedRef<SVerticalBox> BarBody = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeSectionTitle(LOCTEXT("BarPreviewTitle", "BAR PREVIEW"), FUIForgeStyle::AccentCyan(), 11)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
				[
					FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoBarPreview", "BAR / PROGRESS: Drag the slider to test fill percentage, colors, and materials live on this ProgressBar without affecting gameplay logic."))
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
				[
					SNew(STextBlock).Text(LOCTEXT("BarPctLbl", "Preview %")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0, 0, 8, 0)
				[
					SNew(SSlider)
					.MinValue(0.0f).MaxValue(1.0f)
					.Value_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() ? S->BarPreviewPercent : 0.75f; })
					.OnValueChanged_Lambda([WeakSelf, InspectedElem](float NewPct)
					{
						auto S = WeakSelf.Pin();
						if (!S.IsValid() || !FMath::IsFinite(NewPct)) { return; }
						S->BarPreviewPercent = FMath::Clamp(NewPct, 0.0f, 1.0f);
						if (IsValid(S->ActiveController))
						{
							S->EnsureElementRegisteredInController(InspectedElem);
							S->ActiveController->SetBarProgress(InspectedElem, S->BarPreviewPercent, 0.0f);
						}
					})
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
				[
					SNew(STextBlock)
					.Text_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return FText::FromString(FString::Printf(TEXT("%.0f%%"), (S.IsValid() ? S->BarPreviewPercent : 0.75f) * 100.0f)); })
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentCyan()))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeActionButton(
						LOCTEXT("BarDmgFlashBtn", "Damage Flash"),
						FUIForgeStyle::DangerButtonStyle(),
						FUIForgeStyle::TextOnAccent(),
						FOnClicked::CreateLambda([WeakSelf, InspectedElem]()
						{
							auto S = WeakSelf.Pin();
							if (S.IsValid() && IsValid(S->ActiveController))
							{
								S->EnsureElementRegisteredInController(InspectedElem);
								S->ActiveController->SetBarProgress(InspectedElem, S->BarPreviewPercent, 1.0f);
							}
							return FReply::Handled();
						}),
						true, FMargin(8, 4), 9)
				]
			];
		if (bMatOverridesBg)
		{
			BarBody->AddSlot().AutoHeight()
			[
				SNew(STextBlock)
				.Text(LOCTEXT("BarMatOverrideWarn", "⚠ IdleMaterial is set — it may override the bar BackgroundImage."))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
				.AutoWrapText(true)
			];
		}
		SelectedElementCardsContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
		[
			FUIForgeStyle::MakeCard(BarBody, FMargin(12, 10))
		];
	}

	BuildInspectorQuickSwapSection(WeakSelf, Style, bShowQuickSwapCard, bSelIsImageOrBorder, bSelHasLegacyBtnSprites, bShowBtnStatesCard);
	BuildInspectorMoveResizeSection(WeakSelf, Style, InspectedElem);
	BuildInspectorFXLayersSection(WeakSelf, Style);
	BuildInspectorColorAndAudioSection(WeakSelf, Style, bShowColorHueCard, bShowAudioCard);

	// Prepass immediately so newly created inspector cards never pile at (0,0) for 2 frames.
	SelectedElementCardsContainer->SlatePrepass(1.0f);
}

void SUIForgeThemePreviewTab::BuildInspectorTextTypographyRows(
	TSharedRef<SVerticalBox> TextCardBody,
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf,
	const FUIForgeElementStyle* Style)
{
	const FVector2D CurShadowOffset = Style ? Style->ShadowOffset : FVector2D(0.0f, 3.0f);
	const FLinearColor CurShadowColor = Style ? Style->ShadowColor : FLinearColor(0.02f, 0.03f, 0.06f, 0.92f);
	const bool bShadowOn = (Style && Style->bOverrideTextShadow);

	auto MakeShadowChip = [WeakSelf, bShadowOn, CurShadowColor](const FLinearColor& SwatchCol, const FText& Tip) -> TSharedRef<SWidget>
	{
		const bool bActive = bShadowOn && CurShadowColor.Equals(SwatchCol, 0.05f);
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
			.ToolTipText(Tip)
			.ContentPadding(FMargin(1))
			.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
			.OnClicked_Lambda([WeakSelf, SwatchCol]()
			{
				auto Self = WeakSelf.Pin();
				if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return FReply::Handled(); }
				FScopedTransaction Tx(LOCTEXT("SetTxtShadowColor", "UI Forge: Set Text Shadow Color"));
				Self->PreviewTheme->Modify();
				if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
				{
					S->bOverrideTextShadow = true;
					S->ShadowColor = SwatchCol;
					Self->NotifyThemeEdited(false);
					Self->RebuildSelectedElementInspector();
				}
				return FReply::Handled();
			})
			[
				SNew(SBorder)
				.BorderImage(FUIForgeStyle::SolidWhiteBrush())
				.BorderBackgroundColor(FSlateColor(bActive ? FUIForgeStyle::AccentCyan() : FLinearColor(1.0f, 1.0f, 1.0f, 0.18f)))
				.Padding(FMargin(1.0f))
				[
					SNew(SBox).WidthOverride(16).HeightOverride(16)
					[
						SNew(SBorder).BorderImage(FUIForgeStyle::SolidWhiteBrush()).BorderBackgroundColor(FSlateColor(SwatchCol))
					]
				]
			];
	};

	auto MakeShadowAxisSpin = [WeakSelf](bool bIsX, float InitVal) -> TSharedRef<SWidget>
	{
		return SNew(SBox).MinDesiredWidth(46.0f).MinDesiredHeight(24.0f)
		[
			SNew(SSpinBox<float>)
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
			.MinValue(-32.0f).MaxValue(32.0f)
			.MinSliderValue(-16.0f).MaxSliderValue(16.0f)
			.Delta(0.5f)
			.Value(FMath::Clamp(InitVal, -32.0f, 32.0f))
			.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
			.OnBeginSliderMovement_Lambda([WeakSelf]()
			{
				auto Self = WeakSelf.Pin();
				if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
				Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditShadowOffset", "UI Forge: Edit Text Shadow Offset"));
				Self->PreviewTheme->Modify();
			})
			.OnValueChanged_Lambda([WeakSelf, bIsX](float NewVal)
			{
				auto Self = WeakSelf.Pin();
				if (!Self.IsValid() || !Self->CanEditPreviewTheme() || !FMath::IsFinite(NewVal)) { return; }
				if (!Self->PendingEditTx.IsValid())
				{
					Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditShadowOffset", "UI Forge: Edit Text Shadow Offset"));
					Self->PreviewTheme->Modify();
				}
				if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
				{
					S->bOverrideTextShadow = true;
					const float Clamped = FMath::Clamp(NewVal, -32.0f, 32.0f);
					if (bIsX) { S->ShadowOffset.X = Clamped; }
					else { S->ShadowOffset.Y = Clamped; }
					Self->ApplyLivePreviewEdit();
				}
			})
			.OnEndSliderMovement_Lambda([WeakSelf](float)
			{
				auto Self = WeakSelf.Pin();
				if (!Self.IsValid()) { return; }
				Self->PendingEditTx.Reset();
				if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); }
			})
			.OnValueCommitted_Lambda([WeakSelf, bIsX](float NewVal, ETextCommit::Type CommitType)
			{
				auto Self = WeakSelf.Pin();
				if (!Self.IsValid()) { return; }
				if (CommitType == ETextCommit::OnCleared)
				{
					if (Self->PendingEditTx.IsValid())
					{
						Self->PendingEditTx->Cancel();
						Self->PendingEditTx.Reset();
					}
					if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); }
					return;
				}
				if (!Self->CanEditPreviewTheme() || !FMath::IsFinite(NewVal))
				{
					Self->PendingEditTx.Reset();
					return;
				}
				if (!Self->PendingEditTx.IsValid())
				{
					Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditShadowOffset", "UI Forge: Edit Text Shadow Offset"));
					Self->PreviewTheme->Modify();
				}
				if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
				{
					S->bOverrideTextShadow = true;
					const float Clamped = FMath::Clamp(NewVal, -32.0f, 32.0f);
					if (bIsX) { S->ShadowOffset.X = Clamped; }
					else { S->ShadowOffset.Y = Clamped; }
					Self->NotifyThemeEdited(false);
				}
				Self->PendingEditTx.Reset();
			})
		];
	};

	// Row 1: Font asset picker + Clear + Import TTF/OTF
	TextCardBody->AddSlot().AutoHeight().Padding(0, 8, 0, 0)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
		[
			SNew(SBox).WidthOverride(44.0f)
			[
				SNew(STextBlock).Text(LOCTEXT("FontLbl", "Font")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
		[
			SNew(SObjectPropertyEntryBox)
			.AllowedClass(UFont::StaticClass())
			.AllowClear(true)
			.DisplayThumbnail(false)
			.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
			.ObjectPath_Lambda([WeakSelf]()
			{
				auto Self = WeakSelf.Pin();
				const FUIForgeElementStyle* S = Self.IsValid() ? Self->GetSelectedStyle() : nullptr;
				return (S && IsValid(S->FontObject)) ? S->FontObject->GetPathName() : FString();
			})
			.OnObjectChanged_Lambda([WeakSelf](const FAssetData& AssetData)
			{
				auto Self = WeakSelf.Pin();
				if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
				UFont* NewFont = Cast<UFont>(AssetData.GetAsset());
				FScopedTransaction Tx(LOCTEXT("PickFontTx", "UI Forge: Set Font Asset"));
				Self->PreviewTheme->Modify();
				if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
				{
					S->FontObject = NewFont;
					S->TypefaceName = NAME_None;
					Self->NotifyThemeEdited(false);
					Self->bNeedsInspectorCardsRefresh = true;
				}
			})
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("ClearFontBtn", "Clear"),
				FUIForgeStyle::GhostButtonStyle(),
				FUIForgeStyle::TextMuted(),
				FOnClicked::CreateLambda([WeakSelf]()
				{
					auto Self = WeakSelf.Pin();
					if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return FReply::Handled(); }
					FScopedTransaction Tx(LOCTEXT("ClearFontTx", "UI Forge: Clear Font Asset"));
					Self->PreviewTheme->Modify();
					if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
					{
						S->FontObject = nullptr;
						S->TypefaceName = NAME_None;
						Self->NotifyThemeEdited(false);
						Self->RebuildSelectedElementInspector();
					}
					return FReply::Handled();
				}),
				TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
				FMargin(6, 3), 9,
				LOCTEXT("ClearFontTip", "Revert to the Widget Blueprint's default font."))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("ImportTTFBtn", "+ Import TTF"),
				FUIForgeStyle::DefaultButtonStyle(),
				FUIForgeStyle::AccentCyan(),
				FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleImportFontClicked),
				TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
				FMargin(8, 3), 9,
				LOCTEXT("ImportTTFTip", "Import a .ttf or .otf font file into /Game/UIForgeAssets/Fonts and assign it to this text element."))
		]
	];

	// Row 2: Fill / Gradient Material (strictly MD_UI) + Gold 1-click + Clear
	TextCardBody->AddSlot().AutoHeight().Padding(0, 6, 0, 0)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
		[
			SNew(SBox).WidthOverride(44.0f)
			[
				SNew(STextBlock).Text(LOCTEXT("FontMatLbl", "Fill Mat")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
		[
			SNew(SObjectPropertyEntryBox)
			.AllowedClass(UMaterialInterface::StaticClass())
			.AllowClear(true)
			.DisplayThumbnail(false)
			.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
			.OnShouldFilterAsset_Lambda([](const FAssetData& AssetData) -> bool
			{
				if (!AssetData.IsValid()) { return true; }
				FString DomainStr;
				if (AssetData.GetTagValue(TEXT("MaterialDomain"), DomainStr))
				{
					return !DomainStr.Equals(TEXT("MD_UI"), ESearchCase::IgnoreCase);
				}
				if (UMaterialInterface* Mat = Cast<UMaterialInterface>(AssetData.GetAsset()))
				{
					return !UUIForgeThemeDataAsset::IsValidUIMaterial(Mat);
				}
				return true;
			})
			.ObjectPath_Lambda([WeakSelf]()
			{
				auto Self = WeakSelf.Pin();
				const FUIForgeElementStyle* S = Self.IsValid() ? Self->GetSelectedStyle() : nullptr;
				return (S && IsValid(S->FontMaterial)) ? S->FontMaterial->GetPathName() : FString();
			})
			.OnObjectChanged_Lambda([WeakSelf](const FAssetData& AssetData)
			{
				auto Self = WeakSelf.Pin();
				if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
				UMaterialInterface* NewMat = Cast<UMaterialInterface>(AssetData.GetAsset());
				if (IsValid(NewMat) && !UUIForgeThemeDataAsset::IsValidUIMaterial(NewMat))
				{
					Self->ShowStudioToast(LOCTEXT("NonUIFontMatWarn", "Font fill material must use Material Domain: User Interface (MD_UI)."), false);
					return;
				}
				FScopedTransaction Tx(LOCTEXT("PickFontMatTx", "UI Forge: Set Font Fill Material"));
				Self->PreviewTheme->Modify();
				if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
				{
					S->FontMaterial = NewMat;
					Self->NotifyThemeEdited(false);
					Self->bNeedsInspectorCardsRefresh = true;
				}
			})
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("GoldMatBtn", "Gold"),
				FUIForgeStyle::AmberButtonStyle(),
				FUIForgeStyle::TextOnAccent(),
				FOnClicked::CreateLambda([WeakSelf]()
				{
					auto Self = WeakSelf.Pin();
					if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return FReply::Handled(); }
					UMaterialInterface* GoldMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/UIForgeStudio/Materials/M_UIF_TextGradient_Gold.M_UIF_TextGradient_Gold"));
					if (!UUIForgeThemeDataAsset::IsValidUIMaterial(GoldMat))
					{
						Self->ShowStudioToast(LOCTEXT("GoldMatMissing", "Could not load M_UIF_TextGradient_Gold (MD_UI)."), false);
						return FReply::Handled();
					}
					FScopedTransaction Tx(LOCTEXT("ApplyGoldFontMatTx", "UI Forge: Apply Gold Text Gradient"));
					Self->PreviewTheme->Modify();
					if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
					{
						S->FontMaterial = GoldMat;
						Self->NotifyThemeEdited(false);
						Self->RebuildSelectedElementInspector();
						Self->ShowStudioToast(LOCTEXT("GoldMatApplied", "Applied Gold gradient fill material."), true);
					}
					return FReply::Handled();
				}),
				TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
				FMargin(8, 3), 9,
				LOCTEXT("GoldMatTip", "Apply M_UIF_TextGradient_Gold vertical gradient fill material."))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("ClearFontMatBtn", "Clear"),
				FUIForgeStyle::GhostButtonStyle(),
				FUIForgeStyle::TextMuted(),
				FOnClicked::CreateLambda([WeakSelf]()
				{
					auto Self = WeakSelf.Pin();
					if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return FReply::Handled(); }
					FScopedTransaction Tx(LOCTEXT("ClearFontMatTx", "UI Forge: Clear Font Fill Material"));
					Self->PreviewTheme->Modify();
					if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
					{
						S->FontMaterial = nullptr;
						Self->NotifyThemeEdited(false);
						Self->RebuildSelectedElementInspector();
					}
					return FReply::Handled();
				}),
				TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
				FMargin(6, 3), 9,
				LOCTEXT("ClearFontMatTip", "Clear the font fill material."))
		]
	];

	// Row 3: Drop Shadow checkbox + X/Y spinboxes + 3 shadow color chips + Comic Pop 1-click preset
	TextCardBody->AddSlot().AutoHeight().Padding(0, 6, 0, 0)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
		[
			SNew(SCheckBox)
			.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
			.IsChecked(bShadowOn ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
			.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState NewState)
			{
				auto Self = WeakSelf.Pin();
				if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
				FScopedTransaction Tx(LOCTEXT("ToggleTxtShadow", "UI Forge: Toggle Text Drop Shadow"));
				Self->PreviewTheme->Modify();
				if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
				{
					S->bOverrideTextShadow = (NewState == ECheckBoxState::Checked);
					Self->NotifyThemeEdited(false);
					Self->RebuildSelectedElementInspector();
				}
			})
			[
				SNew(STextBlock).Text(LOCTEXT("ShadowLbl", "Shadow")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 2, 0)
		[
			SNew(STextBlock).Text(LOCTEXT("ShadXLbl", "X")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
		[
			MakeShadowAxisSpin(true, static_cast<float>(CurShadowOffset.X))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 2, 0)
		[
			SNew(STextBlock).Text(LOCTEXT("ShadYLbl", "Y")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
		[
			MakeShadowAxisSpin(false, static_cast<float>(CurShadowOffset.Y))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 2, 0)
		[
			MakeShadowChip(FLinearColor(0.02f, 0.03f, 0.06f, 0.94f), LOCTEXT("ShadNavyTip", "Dark Navy shadow"))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 2, 0)
		[
			MakeShadowChip(FLinearColor(0.0f, 0.0f, 0.0f, 0.95f), LOCTEXT("ShadBlackTip", "Pure Black shadow"))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
		[
			MakeShadowChip(FLinearColor(0.25f, 0.03f, 0.03f, 0.95f), LOCTEXT("ShadCrimsonTip", "Deep Crimson shadow"))
		]
		+ SHorizontalBox::Slot().FillWidth(1.0f) [ SNullWidget::NullWidget ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("ComicPopBtn", "Comic Pop"),
				FUIForgeStyle::CyanButtonStyle(),
				FUIForgeStyle::TextOnAccent(),
				FOnClicked::CreateLambda([WeakSelf]()
				{
					auto Self = WeakSelf.Pin();
					if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return FReply::Handled(); }
					UMaterialInterface* GoldMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/UIForgeStudio/Materials/M_UIF_TextGradient_Gold.M_UIF_TextGradient_Gold"));
					const bool bHasGold = UUIForgeThemeDataAsset::IsValidUIMaterial(GoldMat);
					FScopedTransaction Tx(LOCTEXT("ComicPopTx", "UI Forge: Apply Comic Pop Text Style"));
					Self->PreviewTheme->Modify();
					if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
					{
						S->bOverrideTextOutline = true;
						S->OutlineSize = 3;
						S->OutlineColor = FLinearColor(0.04f, 0.06f, 0.10f, 1.0f);
						S->bOverrideTextShadow = true;
						S->ShadowOffset = FVector2D(0.0f, 3.0f);
						S->ShadowColor = FLinearColor(0.02f, 0.03f, 0.06f, 0.94f);
						if (bHasGold)
						{
							S->FontMaterial = GoldMat;
						}
						Self->NotifyThemeEdited(false);
						Self->RebuildSelectedElementInspector();
						Self->RebuildWidgetTreeList();
						Self->ShowStudioToast(
							bHasGold
								? LOCTEXT("ComicPopAppliedGold", "Applied Comic Pop (outline + drop shadow + gold gradient).")
								: LOCTEXT("ComicPopAppliedNoGold", "Applied Comic Pop (outline + drop shadow)."),
							true);
					}
					return FReply::Handled();
				}),
				TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
				FMargin(8, 3), 9,
				LOCTEXT("ComicPopTip", "Apply bold 3px dark outline, crisp drop shadow (0, 3), and Gold gradient fill material."))
		]
	];
}

void SUIForgeThemePreviewTab::BuildInspectorQuickSwapSection(
	const TWeakPtr<SUIForgeThemePreviewTab>& WeakSelf,
	const FUIForgeElementStyle* Style,
	bool bShowQuickSwapCard,
	bool bSelIsImageOrBorder,
	bool bSelHasLegacyBtnSprites,
	bool bShowBtnStatesCard)
{
	// 3. QUICK SWAP Card (hidden on UTextBlock)
	if (bShowQuickSwapCard)
	{
		const bool bHasSpriteAndMatConflict = Style && IsValid(PreviewTheme) && PreviewTheme->bPreferSpritesOverMaterials && IsValid(Style->IdleSprite) && IsValid(Style->IdleMaterial);
		SelectedElementCardsContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
		[
			FUIForgeStyle::MakeCard(
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						FUIForgeStyle::MakeSectionTitle(LOCTEXT("QuickSwapTitle", "QUICK SWAP"), FUIForgeStyle::AccentCyan(), 11)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
					[
						FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoQuickSwap", "QUICK SWAP: Swap the active sprite texture, UI shader material, or style preset in one click, and tune 9-slice margins (in pixels) so borders stay crisp at any widget size."))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(STextBlock)
					.Visibility(bHasSpriteAndMatConflict ? EVisibility::Visible : EVisibility::Collapsed)
					.Text(LOCTEXT("SpriteMatConflictWarn", "⚠ Theme prefers Sprites over Materials — IdleSprite currently overrides IdleMaterial. Use 'Clear All Materials' or clear IdleSprite."))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
					.AutoWrapText(true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
					[
						SNew(SBox).WidthOverride(68.0f)
						[
							SNew(STextBlock).Text(LOCTEXT("SpriteLbl", "Sprite")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SNew(SObjectPropertyEntryBox)
						.AllowedClass(UTexture2D::StaticClass())
						.ObjectPath(this, &SUIForgeThemePreviewTab::GetSelectedSpritePath)
						.OnObjectChanged(this, &SUIForgeThemePreviewTab::OnSelectedSpritePicked)
						.AllowClear(true)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
					[
						SNew(SBox).WidthOverride(68.0f)
						[
							SNew(STextBlock).Text(LOCTEXT("MatLbl", "Material")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SNew(SObjectPropertyEntryBox)
						.AllowedClass(UMaterialInterface::StaticClass())
						.ObjectPath(this, &SUIForgeThemePreviewTab::GetSelectedMaterialPath)
						.OnObjectChanged(this, &SUIForgeThemePreviewTab::OnSelectedMaterialPicked)
						.AllowClear(true)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("ClearAllMatsBtn", "Clear All Mats"),
							FUIForgeStyle::GhostButtonStyle(),
							FUIForgeStyle::AccentAmber(),
							FOnClicked::CreateLambda([WeakSelf]()
							{
								auto Self = WeakSelf.Pin();
								if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return FReply::Handled(); }
								FScopedTransaction Tx(LOCTEXT("ClearAllMatsTx", "UI Forge: Clear All Materials"));
								Self->PreviewTheme->Modify();
								if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
								{
									const bool bAny = IsValid(S->IdleMaterial) || IsValid(S->HoveredMaterial) || IsValid(S->PressedMaterial) || IsValid(S->ActiveMaterial);
									if (!bAny) { Tx.Cancel(); return FReply::Handled(); }
									S->IdleMaterial = nullptr;
									S->HoveredMaterial = nullptr;
									S->PressedMaterial = nullptr;
									S->ActiveMaterial = nullptr;
									Self->NotifyThemeEdited(true);
									Self->RebuildSelectedElementInspector();
									Self->ShowStudioToast(LOCTEXT("ClearedAllMatsOk", "Cleared Idle, Hovered, Pressed & Active materials."), true);
								}
								else { Tx.Cancel(); }
								return FReply::Handled();
							}),
							TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
							FMargin(6, 3), 9,
							LOCTEXT("ClearAllMatsTip", "Clear IdleMaterial, HoveredMaterial, PressedMaterial, and ActiveMaterial."))
					]
				]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
				[
					SNew(SBox).WidthOverride(68.0f)
					[
						SNew(STextBlock).Text(LOCTEXT("PresetLbl", "Preset")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f)
				[
					SNew(SBox).MinDesiredHeight(28.0f)
					[
						SNew(SComboBox<TSharedPtr<FString>>)
						.OptionsSource(&QuickPresetOptions)
						.InitiallySelectedItem(SelectedQuickPresetOption)
						.OnGenerateWidget_Lambda([](TSharedPtr<FString> Item) -> TSharedRef<SWidget>
						{
							return SNew(SBox).Padding(FMargin(6, 4))
							[
								SNew(STextBlock).Text(FText::FromString(Item.IsValid() ? *Item : TEXT(""))).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
							];
						})
						.OnSelectionChanged_Lambda([WeakSelf](TSharedPtr<FString> Item, ESelectInfo::Type)
						{
							if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
							{
								if (Item.IsValid()) { Self->SelectedQuickPresetOption = Item; }
							}
						})
						.Content()
						[
							SNew(STextBlock)
							.Text_Lambda([WeakSelf]()
							{
								auto S = WeakSelf.Pin();
								return FText::FromString((S.IsValid() && S->SelectedQuickPresetOption.IsValid()) ? *S->SelectedQuickPresetOption : TEXT("Idle Pulse"));
							})
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
						]
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0)
				[
					FUIForgeStyle::MakeActionButton(
						LOCTEXT("ApplyPresetBtn", "Apply"),
						FUIForgeStyle::CyanButtonStyle(),
						FUIForgeStyle::TextOnAccent(),
						FOnClicked::CreateLambda([WeakSelf]()
						{
							auto Self = WeakSelf.Pin();
							if (!Self.IsValid() || !Self->SelectedQuickPresetOption.IsValid())
							{
								return FReply::Handled();
							}
							const FName* FoundId = Self->QuickPresetLabelToId.Find(*Self->SelectedQuickPresetOption);
							return Self->HandleApplyQuickPreset(FoundId ? *FoundId : FName(**Self->SelectedQuickPresetOption));
						}),
						TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && !S->bShowBeforeSnapshot; }),
						FMargin(12, 5), 9)
				]
			]
			// Pixel 9-Slice row (L / T / R / B px)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SCheckBox)
						.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
						.IsChecked((Style && Style->bUse9Slice && Style->bUsePixelSliceMargin) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
						.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState NewState)
						{
							auto Self = WeakSelf.Pin();
							if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
							FScopedTransaction Tx(LOCTEXT("TogglePxSlice", "UI Forge: Toggle Pixel 9-Slice"));
							Self->PreviewTheme->Modify();
							if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
							{
								const bool bOn = (NewState == ECheckBoxState::Checked);
								S->bUsePixelSliceMargin = bOn;
								S->bUse9Slice = bOn;
								Self->NotifyThemeEdited(false);
								Self->RequestOverlayRectRefresh(2);
								Self->RebuildSelectedElementInspector();
							}
							else
							{
								Tx.Cancel();
							}
						})
						[
							SNew(STextBlock)
							.Text((Style && Style->bUse9Slice && !Style->bUsePixelSliceMargin)
								? LOCTEXT("PxSliceUVLbl", "9-Slice Px (UV)")
								: LOCTEXT("PxSliceLbl", "9-Slice Px"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
					[
						SNew(SButton)
						.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
						.ContentPadding(FMargin(6.0f, 2.0f))
						.ToolTipText(LOCTEXT("Link9SliceTip", "Lock L / T / R / B pixel margins so editing one updates all four sides uniformly."))
						.OnClicked_Lambda([WeakSelf]()
						{
							if (auto Self = WeakSelf.Pin())
							{
								Self->bLinkNineSliceMargins = !Self->bLinkNineSliceMargins;
							}
							return FReply::Handled();
						})
						[
							SNew(STextBlock)
							.Text_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && S->bLinkNineSliceMargins) ? LOCTEXT("Linked9SliceLbl", "Linked") : LOCTEXT("Link9SliceLbl", "Link"); })
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 8))
							.ColorAndOpacity_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return FSlateColor((S.IsValid() && S->bLinkNineSliceMargins) ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextMuted()); })
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
					[
						SNew(SButton)
						.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
						.ContentPadding(FMargin(6.0f, 2.0f))
						.ToolTipText(LOCTEXT("CutLines9SliceTip", "Toggle amber dashed 9-slice cut lines over the selected widget in the live canvas."))
						.OnClicked_Lambda([WeakSelf]()
						{
							if (auto Self = WeakSelf.Pin())
							{
								Self->bShowNineSliceGuides = !Self->bShowNineSliceGuides;
								if (Self->CanvasOverlay.IsValid())
								{
									Self->CanvasOverlay->Invalidate(EInvalidateWidgetReason::Paint);
								}
							}
							return FReply::Handled();
						})
						[
							SNew(STextBlock)
							.Text(LOCTEXT("CutLinesLbl", "Cut Lines"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 8))
							.ColorAndOpacity_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return FSlateColor((S.IsValid() && S->bShowNineSliceGuides) ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextMuted()); })
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("Reset9SliceBtn", "Reset"),
							FUIForgeStyle::GhostButtonStyle(),
							FUIForgeStyle::AccentAmber(),
							FOnClicked::CreateLambda([WeakSelf]()
							{
								auto Self = WeakSelf.Pin();
								if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return FReply::Handled(); }
								if (const FUIForgeElementStyle* Cur = Self->GetSelectedStyle())
								{
									const bool bNoOp = (!Cur->bUse9Slice && !Cur->bUsePixelSliceMargin
										&& FMath::IsNearlyEqual(Cur->SliceMarginPx.Left, 16.0f, 1e-3f)
										&& FMath::IsNearlyEqual(Cur->SliceMarginPx.Top, 16.0f, 1e-3f)
										&& FMath::IsNearlyEqual(Cur->SliceMarginPx.Right, 16.0f, 1e-3f)
										&& FMath::IsNearlyEqual(Cur->SliceMarginPx.Bottom, 16.0f, 1e-3f)
										&& FMath::IsNearlyEqual(Cur->NineSliceBorderScale, 1.0f, 1e-3f));
									if (bNoOp)
									{
										return FReply::Handled();
									}
								}
								FScopedTransaction Tx(LOCTEXT("Reset9SliceTx", "UI Forge: Reset 9-Slice"));
								Self->PreviewTheme->Modify();
								if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
								{
									S->bUse9Slice = false;
									S->bUsePixelSliceMargin = false;
									S->SliceMarginPx = FMargin(16.0f, 16.0f, 16.0f, 16.0f);
									S->NineSliceBorderScale = 1.0f;
									Self->NotifyThemeEdited(false);
									Self->RequestOverlayRectRefresh(2);
									Self->RebuildSelectedElementInspector();
								}
								else
								{
									Tx.Cancel();
								}
								return FReply::Handled();
							}),
							TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
							FMargin(6.0f, 2.0f), 9,
							LOCTEXT("Reset9SliceTip", "Disable 9-slice, reset pixel margin to 16/16/16/16 and border scale to 1.0x, and snap back to normal Image draw mode."))
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f) [ SNullWidget::NullWidget ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(FText::FromString((Style && IsValid(Style->IdleSprite))
							? ([&]()
							{
								const FIntPoint Imp = Style->IdleSprite->GetImportedSize();
								const int32 TW = (Imp.X > 0) ? Imp.X : Style->IdleSprite->GetSizeX();
								const int32 TH = (Imp.Y > 0) ? Imp.Y : Style->IdleSprite->GetSizeY();
								return FString::Printf(TEXT("Tex: %d×%dpx"), TW, TH);
							})()
							: TEXT("Tex: none")))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,3,0) [ SNew(STextBlock).Text(LOCTEXT("SlL", "L")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0,0,5,0) [ SNew(SSpinBox<float>).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).MinValue(0.0f).MaxValue(1024.0f).Delta(1.0f).Value_Lambda([WeakSelf](){ auto S = WeakSelf.Pin(); const auto* St = S.IsValid() ? S->GetSelectedStyle() : nullptr; return St ? St->SliceMarginPx.Left : 16.0f; }).OnBeginSliderMovement_Lambda([WeakSelf](){ auto Self = WeakSelf.Pin(); if (Self.IsValid() && Self->CanEditPreviewTheme()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SlLTx","UI Forge: 9-Slice Left Px")); Self->PreviewTheme->Modify(); } }).OnValueChanged_Lambda([WeakSelf](float V){ auto Self = WeakSelf.Pin(); if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { return; } if (!Self->PendingEditTx.IsValid()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SlLTx","UI Forge: 9-Slice Left Px")); Self->PreviewTheme->Modify(); } if (auto* S = Self->EnsureSelectedStyleMutable()) { const float C = FMath::Clamp(V, 0.0f, 1024.0f); S->bUse9Slice = true; S->bUsePixelSliceMargin = true; if (Self->bLinkNineSliceMargins) { S->SliceMarginPx = FMargin(C, C, C, C); } else { S->SliceMarginPx.Left = C; } Self->ApplyLivePreviewEdit(); Self->RequestOverlayRectRefresh(2); } }).OnEndSliderMovement_Lambda([WeakSelf](float){ auto Self = WeakSelf.Pin(); if (!Self.IsValid()) { return; } Self->PendingEditTx.Reset(); if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); Self->RequestOverlayRectRefresh(2); } }).OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type C){ auto Self = WeakSelf.Pin(); if (!Self.IsValid()) { return; } if (C == ETextCommit::OnCleared || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { if (Self->PendingEditTx.IsValid()) { Self->PendingEditTx->Cancel(); Self->PendingEditTx.Reset(); } return; } if (!Self->PendingEditTx.IsValid()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SlLTx","UI Forge: 9-Slice Left Px")); Self->PreviewTheme->Modify(); } if (auto* S = Self->EnsureSelectedStyleMutable()) { const float Cl = FMath::Clamp(V, 0.0f, 1024.0f); S->bUse9Slice = true; S->bUsePixelSliceMargin = true; if (Self->bLinkNineSliceMargins) { S->SliceMarginPx = FMargin(Cl, Cl, Cl, Cl); } else { S->SliceMarginPx.Left = Cl; } Self->NotifyThemeEdited(false); Self->RequestOverlayRectRefresh(2); } Self->PendingEditTx.Reset(); }) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,3,0) [ SNew(STextBlock).Text(LOCTEXT("SlT", "T")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0,0,5,0) [ SNew(SSpinBox<float>).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).MinValue(0.0f).MaxValue(1024.0f).Delta(1.0f).Value_Lambda([WeakSelf](){ auto S = WeakSelf.Pin(); const auto* St = S.IsValid() ? S->GetSelectedStyle() : nullptr; return St ? St->SliceMarginPx.Top : 16.0f; }).OnBeginSliderMovement_Lambda([WeakSelf](){ auto Self = WeakSelf.Pin(); if (Self.IsValid() && Self->CanEditPreviewTheme()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SlTTx","UI Forge: 9-Slice Top Px")); Self->PreviewTheme->Modify(); } }).OnValueChanged_Lambda([WeakSelf](float V){ auto Self = WeakSelf.Pin(); if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { return; } if (!Self->PendingEditTx.IsValid()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SlTTx","UI Forge: 9-Slice Top Px")); Self->PreviewTheme->Modify(); } if (auto* S = Self->EnsureSelectedStyleMutable()) { const float C = FMath::Clamp(V, 0.0f, 1024.0f); S->bUse9Slice = true; S->bUsePixelSliceMargin = true; if (Self->bLinkNineSliceMargins) { S->SliceMarginPx = FMargin(C, C, C, C); } else { S->SliceMarginPx.Top = C; } Self->ApplyLivePreviewEdit(); Self->RequestOverlayRectRefresh(2); } }).OnEndSliderMovement_Lambda([WeakSelf](float){ auto Self = WeakSelf.Pin(); if (!Self.IsValid()) { return; } Self->PendingEditTx.Reset(); if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); Self->RequestOverlayRectRefresh(2); } }).OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type C){ auto Self = WeakSelf.Pin(); if (!Self.IsValid()) { return; } if (C == ETextCommit::OnCleared || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { if (Self->PendingEditTx.IsValid()) { Self->PendingEditTx->Cancel(); Self->PendingEditTx.Reset(); } return; } if (!Self->PendingEditTx.IsValid()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SlTTx","UI Forge: 9-Slice Top Px")); Self->PreviewTheme->Modify(); } if (auto* S = Self->EnsureSelectedStyleMutable()) { const float Cl = FMath::Clamp(V, 0.0f, 1024.0f); S->bUse9Slice = true; S->bUsePixelSliceMargin = true; if (Self->bLinkNineSliceMargins) { S->SliceMarginPx = FMargin(Cl, Cl, Cl, Cl); } else { S->SliceMarginPx.Top = Cl; } Self->NotifyThemeEdited(false); Self->RequestOverlayRectRefresh(2); } Self->PendingEditTx.Reset(); }) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,3,0) [ SNew(STextBlock).Text(LOCTEXT("SlR", "R")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0,0,5,0) [ SNew(SSpinBox<float>).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).MinValue(0.0f).MaxValue(1024.0f).Delta(1.0f).Value_Lambda([WeakSelf](){ auto S = WeakSelf.Pin(); const auto* St = S.IsValid() ? S->GetSelectedStyle() : nullptr; return St ? St->SliceMarginPx.Right : 16.0f; }).OnBeginSliderMovement_Lambda([WeakSelf](){ auto Self = WeakSelf.Pin(); if (Self.IsValid() && Self->CanEditPreviewTheme()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SlRTx","UI Forge: 9-Slice Right Px")); Self->PreviewTheme->Modify(); } }).OnValueChanged_Lambda([WeakSelf](float V){ auto Self = WeakSelf.Pin(); if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { return; } if (!Self->PendingEditTx.IsValid()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SlRTx","UI Forge: 9-Slice Right Px")); Self->PreviewTheme->Modify(); } if (auto* S = Self->EnsureSelectedStyleMutable()) { const float C = FMath::Clamp(V, 0.0f, 1024.0f); S->bUse9Slice = true; S->bUsePixelSliceMargin = true; if (Self->bLinkNineSliceMargins) { S->SliceMarginPx = FMargin(C, C, C, C); } else { S->SliceMarginPx.Right = C; } Self->ApplyLivePreviewEdit(); Self->RequestOverlayRectRefresh(2); } }).OnEndSliderMovement_Lambda([WeakSelf](float){ auto Self = WeakSelf.Pin(); if (!Self.IsValid()) { return; } Self->PendingEditTx.Reset(); if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); Self->RequestOverlayRectRefresh(2); } }).OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type C){ auto Self = WeakSelf.Pin(); if (!Self.IsValid()) { return; } if (C == ETextCommit::OnCleared || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { if (Self->PendingEditTx.IsValid()) { Self->PendingEditTx->Cancel(); Self->PendingEditTx.Reset(); } return; } if (!Self->PendingEditTx.IsValid()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SlRTx","UI Forge: 9-Slice Right Px")); Self->PreviewTheme->Modify(); } if (auto* S = Self->EnsureSelectedStyleMutable()) { const float Cl = FMath::Clamp(V, 0.0f, 1024.0f); S->bUse9Slice = true; S->bUsePixelSliceMargin = true; if (Self->bLinkNineSliceMargins) { S->SliceMarginPx = FMargin(Cl, Cl, Cl, Cl); } else { S->SliceMarginPx.Right = Cl; } Self->NotifyThemeEdited(false); Self->RequestOverlayRectRefresh(2); } Self->PendingEditTx.Reset(); }) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,3,0) [ SNew(STextBlock).Text(LOCTEXT("SlB", "B")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ]
					+ SHorizontalBox::Slot().FillWidth(1.0f) [ SNew(SSpinBox<float>).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).MinValue(0.0f).MaxValue(1024.0f).Delta(1.0f).Value_Lambda([WeakSelf](){ auto S = WeakSelf.Pin(); const auto* St = S.IsValid() ? S->GetSelectedStyle() : nullptr; return St ? St->SliceMarginPx.Bottom : 16.0f; }).OnBeginSliderMovement_Lambda([WeakSelf](){ auto Self = WeakSelf.Pin(); if (Self.IsValid() && Self->CanEditPreviewTheme()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SlBTx","UI Forge: 9-Slice Bottom Px")); Self->PreviewTheme->Modify(); } }).OnValueChanged_Lambda([WeakSelf](float V){ auto Self = WeakSelf.Pin(); if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { return; } if (!Self->PendingEditTx.IsValid()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SlBTx","UI Forge: 9-Slice Bottom Px")); Self->PreviewTheme->Modify(); } if (auto* S = Self->EnsureSelectedStyleMutable()) { const float C = FMath::Clamp(V, 0.0f, 1024.0f); S->bUse9Slice = true; S->bUsePixelSliceMargin = true; if (Self->bLinkNineSliceMargins) { S->SliceMarginPx = FMargin(C, C, C, C); } else { S->SliceMarginPx.Bottom = C; } Self->ApplyLivePreviewEdit(); Self->RequestOverlayRectRefresh(2); } }).OnEndSliderMovement_Lambda([WeakSelf](float){ auto Self = WeakSelf.Pin(); if (!Self.IsValid()) { return; } Self->PendingEditTx.Reset(); if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); Self->RequestOverlayRectRefresh(2); } }).OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type C){ auto Self = WeakSelf.Pin(); if (!Self.IsValid()) { return; } if (C == ETextCommit::OnCleared || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { if (Self->PendingEditTx.IsValid()) { Self->PendingEditTx->Cancel(); Self->PendingEditTx.Reset(); } return; } if (!Self->PendingEditTx.IsValid()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SlBTx","UI Forge: 9-Slice Bottom Px")); Self->PreviewTheme->Modify(); } if (auto* S = Self->EnsureSelectedStyleMutable()) { const float Cl = FMath::Clamp(V, 0.0f, 1024.0f); S->bUse9Slice = true; S->bUsePixelSliceMargin = true; if (Self->bLinkNineSliceMargins) { S->SliceMarginPx = FMargin(Cl, Cl, Cl, Cl); } else { S->SliceMarginPx.Bottom = Cl; } Self->NotifyThemeEdited(false); Self->RequestOverlayRectRefresh(2); } Self->PendingEditTx.Reset(); }) ]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
				[
					SNew(SHorizontalBox)
					.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("BorderScale9SliceLbl", "Border Scale"))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						.ToolTipText(LOCTEXT("BorderScale9SliceTip", "Scales rendered 9-slice corner & border cap thickness (0.05x-2.0x) so ornate high-res frames fit small widgets without SX/SY Render Scale hacks."))
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SNew(SSpinBox<float>)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
						.MinValue(0.05f).MaxValue(2.0f).Delta(0.02f)
						.MinSliderValue(0.05f).MaxSliderValue(2.0f)
						.Value_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); const auto* St = S.IsValid() ? S->GetSelectedStyle() : nullptr; return St ? St->NineSliceBorderScale : 1.0f; })
						.OnBeginSliderMovement_Lambda([WeakSelf]() { auto Self = WeakSelf.Pin(); if (Self.IsValid() && Self->CanEditPreviewTheme()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("BorderScale9SliceTx", "UI Forge: 9-Slice Border Scale")); Self->PreviewTheme->Modify(); } })
						.OnValueChanged_Lambda([WeakSelf](float V) { auto Self = WeakSelf.Pin(); if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { return; } if (!Self->PendingEditTx.IsValid()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("BorderScale9SliceTx", "UI Forge: 9-Slice Border Scale")); Self->PreviewTheme->Modify(); } if (auto* S = Self->EnsureSelectedStyleMutable()) { S->bUse9Slice = true; S->NineSliceBorderScale = FMath::Clamp(V, 0.05f, 2.0f); Self->ApplyLivePreviewEdit(); Self->RequestOverlayRectRefresh(2); } })
						.OnEndSliderMovement_Lambda([WeakSelf](float) { auto Self = WeakSelf.Pin(); if (!Self.IsValid()) { return; } Self->PendingEditTx.Reset(); if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); Self->RequestOverlayRectRefresh(2); } })
						.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type C) { auto Self = WeakSelf.Pin(); if (!Self.IsValid()) { return; } if (C == ETextCommit::OnCleared || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { if (Self->PendingEditTx.IsValid()) { Self->PendingEditTx->Cancel(); Self->PendingEditTx.Reset(); } return; } if (!Self->PendingEditTx.IsValid()) { Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("BorderScale9SliceTx", "UI Forge: 9-Slice Border Scale")); Self->PreviewTheme->Modify(); } if (auto* S = Self->EnsureSelectedStyleMutable()) { S->bUse9Slice = true; S->NineSliceBorderScale = FMath::Clamp(V, 0.05f, 2.0f); Self->NotifyThemeEdited(false); Self->RequestOverlayRectRefresh(2); } Self->PendingEditTx.Reset(); })
					]
				]
			],
			FMargin(12, 10))
		];
	}

	// 3b. BUTTON STATES (5x2 SPRITES) Card (shown for UButtons; legacy non-button assets show a small amber note instead)
	if (bSelIsImageOrBorder && bSelHasLegacyBtnSprites)
	{
		SelectedElementCardsContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
		[
			FUIForgeStyle::MakeCard(
				SNew(STextBlock)
				.Text(LOCTEXT("LegacyBtnSpritesNote", "ℹ Legacy theme assigns button hover/pressed sprites to this non-button widget. They are preserved on disk."))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
				.AutoWrapText(true),
				FMargin(10, 7))
		];
	}
	if (bShowBtnStatesCard)
	{
		UWidget* StatesWidgetPtr = (IsValid(PreviewWidget) && IsValid(PreviewWidget->WidgetTree))
			? PreviewWidget->WidgetTree->FindWidget(SelectedElementName)
			: nullptr;
		const bool bStatesCheckBox = IsValid(StatesWidgetPtr) && StatesWidgetPtr->IsA<UCheckBox>();
		const bool bStatesSlider = IsValid(StatesWidgetPtr) && StatesWidgetPtr->IsA<USlider>();
		const bool bStatesTextInput = IsValid(StatesWidgetPtr) && StatesWidgetPtr->IsA<UEditableTextBox>();

		FText StatesCardTitle = LOCTEXT("BtnStatesTitle", "BUTTON STATES (5×2 SPRITES)");
		FText StatesInfoTip = LOCTEXT("InfoButtonStates", "BUTTON STATES (5x2): Assign up to 5 Inactive + 5 Active state sprites (Idle, Hover, Pressed, Disabled, Focus). Use Auto-Fill Folder to match naming automatically, and choose Sprite Only (1.0x crisp) vs Juice hover/press scale.");
		const TCHAR* Row1Labels[4] = { TEXT("Idle"), TEXT("Hover"), TEXT("Pressed"), TEXT("Disabled") };
		const TCHAR* Row2Labels[4] = { TEXT("Active"), TEXT("Act.Hover"), TEXT("Act.Pressed"), TEXT("Act.Disabled") };

		if (bStatesCheckBox)
		{
			StatesCardTitle = LOCTEXT("CheckBoxStatesTitle", "CHECKBOX STATES (UNCHECKED / CHECKED)");
			StatesInfoTip = LOCTEXT("InfoCheckBoxStates", "CHECKBOX STATES: Assign Unchecked (Idle) and Checked (Active) textures plus optional Hover/Pressed/Undetermined variants. Drives native UCheckBox OnCheckStateChanged widgets live in TEST mode and in game.");
			Row1Labels[0] = TEXT("Unchecked"); Row1Labels[1] = TEXT("Unch.Hov"); Row1Labels[2] = TEXT("Unch.Prs"); Row1Labels[3] = TEXT("Undeterm.");
			Row2Labels[0] = TEXT("Checked");   Row2Labels[1] = TEXT("Chk.Hov");  Row2Labels[2] = TEXT("Chk.Prs");  Row2Labels[3] = TEXT("Chk.Dis");
		}
		else if (bStatesSlider)
		{
			StatesCardTitle = LOCTEXT("SliderStatesTitle", "SLIDER SPRITES (TRACK & RUNNER THUMB)");
			StatesInfoTip = LOCTEXT("InfoSliderStates", "SLIDER SPRITES: Assign the 9-slice Track Bar (Idle) and sliding Runner Thumb gem (Active) plus optional Hover/Disabled variants. Drives native USlider OnValueChanged widgets live in TEST mode and in game.");
			Row1Labels[0] = TEXT("Track");     Row1Labels[1] = TEXT("Track Hov"); Row1Labels[2] = TEXT("Track Prs"); Row1Labels[3] = TEXT("Track Dis");
			Row2Labels[0] = TEXT("Thumb");     Row2Labels[1] = TEXT("Thumb Hov"); Row2Labels[2] = TEXT("Thumb Prs"); Row2Labels[3] = TEXT("Thumb Dis");
		}
		else if (bStatesTextInput)
		{
			StatesCardTitle = LOCTEXT("TextInputStatesTitle", "TEXT INPUT STATES (NORMAL / FOCUSED)");
			StatesInfoTip = LOCTEXT("InfoTextInputStates", "TEXT INPUT STATES: Assign 9-slice Normal, Hover, ReadOnly, and Focused (Active) field backgrounds. Drives native UEditableTextBox widgets live in TEST mode and in game.");
			Row1Labels[0] = TEXT("Normal BG"); Row1Labels[1] = TEXT("Hover BG");  Row1Labels[2] = TEXT("Press BG");  Row1Labels[3] = TEXT("ReadOnly");
			Row2Labels[0] = TEXT("Focused");   Row2Labels[1] = TEXT("Foc.Hov");   Row2Labels[2] = TEXT("Foc.Prs");   Row2Labels[3] = TEXT("Foc.Dis");
		}

		struct FStateSlotDef
		{
			int32 SlotIndex;
			const TCHAR* Label;
			bool bActiveRow;
			UTexture2D* Tex;
		};

		const FStateSlotDef InactiveRow[4] = {
			{ 0, Row1Labels[0], false, Style ? Style->IdleSprite.Get()     : nullptr },
			{ 1, Row1Labels[1], false, Style ? Style->HoveredSprite.Get()  : nullptr },
			{ 2, Row1Labels[2], false, Style ? Style->PressedSprite.Get()  : nullptr },
			{ 3, Row1Labels[3], false, Style ? Style->DisabledSprite.Get() : nullptr }
		};
		const FStateSlotDef ActiveRow[4] = {
			{ 4, Row2Labels[0], true, Style ? Style->ActiveSprite.Get()         : nullptr },
			{ 5, Row2Labels[1], true, Style ? Style->ActiveHoveredSprite.Get()  : nullptr },
			{ 6, Row2Labels[2], true, Style ? Style->ActivePressedSprite.Get()  : nullptr },
			{ 7, Row2Labels[3], true, Style ? Style->ActiveDisabledSprite.Get() : nullptr }
		};

		auto BuildSlotCell = [this, WeakSelf](const FStateSlotDef& Def) -> TSharedRef<SWidget>
		{
			const bool bAssigned = IsValid(Def.Tex);
			const FLinearColor LabelColor = bAssigned
				? (Def.bActiveRow ? FUIForgeStyle::AccentAmber() : FUIForgeStyle::AccentCyan())
				: FUIForgeStyle::TextMuted();

			TSharedRef<SWidget> ThumbContent = SNullWidget::NullWidget;
			if (bAssigned)
			{
				TSharedPtr<FSlateBrush> SlotBrush = MakeShared<FSlateBrush>();
				SlotBrush->SetResourceObject(Def.Tex);
				SlotBrush->DrawAs = ESlateBrushDrawType::Image;
				SlotBrush->ImageSize = FVector2D(74.0f, 34.0f);
				ButtonStateSlotBrushes.Add(SlotBrush);

				ThumbContent = SNew(SImage)
					.Image(SlotBrush.Get());
			}
			else
			{
				ThumbContent = SNew(STextBlock)
					.Text(LOCTEXT("BtnStateEmpty", "Empty"))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted() * FLinearColor(1, 1, 1, 0.55f)))
					.Justification(ETextJustify::Center);
			}

			const int32 SlotIdx = Def.SlotIndex;
			return SNew(SBox)
				.WidthOverride(82.0f)
				[
					SNew(SVerticalBox)
					// Slot label (9pt Bold, highlighted when assigned)
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 3)
					[
						SNew(STextBlock)
						.Text(FText::FromString(Def.Label))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity(FSlateColor(LabelColor))
						.Justification(ETextJustify::Center)
					]
					// Live thumbnail well (74x34)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 3)
					[
						SNew(SBox)
						.WidthOverride(74.0f)
						.HeightOverride(34.0f)
						[
							SNew(SBorder)
							.BorderImage(FUIForgeStyle::DarkWellBrush())
							.Padding(FMargin(2.0f))
							.HAlign(HAlign_Center)
							.VAlign(VAlign_Center)
							[
								ThumbContent
							]
						]
					]
					// Compact picker + Clear button
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						.IsEnabled_Lambda([WeakSelf]()
						{
							auto S = WeakSelf.Pin();
							return S.IsValid() && S->CanEditPreviewTheme();
						})
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0, 0, 2, 0)
						[
							SNew(SObjectPropertyEntryBox)
							.AllowedClass(UTexture2D::StaticClass())
							.DisplayThumbnail(false)
							.DisplayUseSelected(false)
							.DisplayBrowse(false)
							.DisplayCompactSize(true)
							.AllowClear(false)
							.ObjectPath_Lambda([WeakSelf, SlotIdx]()
							{
								auto S = WeakSelf.Pin();
								return S.IsValid() ? S->GetButtonStateSpritePath(SlotIdx) : FString();
							})
							.OnObjectChanged_Lambda([WeakSelf, SlotIdx](const FAssetData& AD)
							{
								if (auto S = WeakSelf.Pin())
								{
									S->OnButtonStateSpritePicked(AD, SlotIdx);
								}
							})
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(SButton)
							.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
							.ContentPadding(FMargin(4.0f, 2.0f))
							.IsEnabled_Lambda([WeakSelf, bAssigned]()
							{
								auto S = WeakSelf.Pin();
								return S.IsValid() && S->CanEditPreviewTheme() && bAssigned;
							})
							.ToolTipText(LOCTEXT("ClearStateSpriteTip", "Clear this state sprite slot."))
							.OnClicked_Lambda([WeakSelf, SlotIdx]()
							{
								if (auto S = WeakSelf.Pin())
								{
									return S->HandleClearButtonStateSprite(SlotIdx);
								}
								return FReply::Handled();
							})
							[
								SNew(STextBlock)
								.Text(LOCTEXT("ClearStateSpriteX", "×"))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(FSlateColor(bAssigned ? FUIForgeStyle::TextPrimary() : FUIForgeStyle::TextMuted()))
							]
						]
					]
				];
		};

		TSharedRef<SWrapBox> InactiveGrid = SNew(SWrapBox)
			.UseAllottedSize(true)
			.InnerSlotPadding(FVector2D(4.0f, 4.0f));
		for (const FStateSlotDef& Def : InactiveRow)
		{
			InactiveGrid->AddSlot() [ BuildSlotCell(Def) ];
		}

		TSharedRef<SWrapBox> ActiveGrid = SNew(SWrapBox)
			.UseAllottedSize(true)
			.InnerSlotPadding(FVector2D(4.0f, 4.0f));
		for (const FStateSlotDef& Def : ActiveRow)
		{
			ActiveGrid->AddSlot() [ BuildSlotCell(Def) ];
		}

		SelectedElementCardsContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
		[
			FUIForgeStyle::MakeCard(
				SNew(SVerticalBox)
				// Header
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						FUIForgeStyle::MakeSectionTitle(StatesCardTitle, FUIForgeStyle::AccentAmber(), 10)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
					[
						FUIForgeStyle::MakeInfoBadge(StatesInfoTip)
					]
				]
				// 3 compact action buttons
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(SWrapBox)
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(4.0f, 4.0f))
					+ SWrapBox::Slot()
					[
						SNew(SBox)
						.Visibility((!bStatesCheckBox && !bStatesSlider && !bStatesTextInput) ? EVisibility::Visible : EVisibility::Collapsed)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("ApplyTopNav5x2Btn", "Apply TopNav 5×2"),
								FUIForgeStyle::AmberButtonStyle(),
								FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateLambda([WeakSelf]()
								{
									if (auto S = WeakSelf.Pin()) { return S->HandleApplyTopNav5x2Clicked(); }
									return FReply::Handled();
								}),
								TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
								FMargin(8.0f, 4.0f), 9,
								LOCTEXT("ApplyTopNav5x2Tip", "Applies all 8 aligned /UIForgeStudio/Textures/TopMenuTabs/T_TopNav_* sprites, clears IdleMaterial, disables 9-slice, and sets crisp hover/press juice."))
						]
					]
					+ SWrapBox::Slot()
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("AutoFillFolderBtn", "Auto-Fill Folder"),
							FUIForgeStyle::CyanButtonStyle(),
							FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateLambda([WeakSelf]()
							{
								if (auto S = WeakSelf.Pin()) { return S->HandleAutoFillButtonStateFolderClicked(); }
								return FReply::Handled();
							}),
							TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
							FMargin(8.0f, 4.0f), 9,
							LOCTEXT("AutoFillFolderTip", "Scans the folder of IdleSprite (or ActiveSprite) and fills empty state slots with matching sibling textures."))
					]
					+ SWrapBox::Slot()
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("SwapAIBtn", "Swap A↔I"),
							FUIForgeStyle::DefaultButtonStyle(),
							FUIForgeStyle::TextPrimary(),
							FOnClicked::CreateLambda([WeakSelf]()
							{
								if (auto S = WeakSelf.Pin()) { return S->HandleSwapActiveInactiveSpritesClicked(); }
								return FReply::Handled();
							}),
							TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
							FMargin(8.0f, 4.0f), 9,
							LOCTEXT("SwapAITip", "Swaps Inactive (Idle/Hover/Pressed/Disabled) with Active (Active/Act.Hover/Act.Pressed/Act.Disabled) sprite sets."))
					]
					+ SWrapBox::Slot()
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("ClearStatesBtn", "Clear States"),
							FUIForgeStyle::GhostButtonStyle(),
							FUIForgeStyle::StatusDanger(),
							FOnClicked::CreateLambda([WeakSelf]()
							{
								if (auto S = WeakSelf.Pin()) { return S->HandleClearButtonStateSpritesClicked(); }
								return FReply::Handled();
							}),
							TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
							FMargin(8.0f, 4.0f), 9,
							LOCTEXT("ClearStatesTip", "Clears all 8 button state sprite slots (Idle/Hover/Pressed/Disabled + Active row) back to empty."))
					]
				]
				// Compact Juice Override & Sprite-Only (1.0x) row
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(SBorder)
					.BorderImage(FUIForgeStyle::DarkWellBrush())
					.Padding(FMargin(8.0f, 5.0f))
					[
						SNew(SWrapBox)
						.UseAllottedSize(true)
						.InnerSlotPadding(FVector2D(6.0f, 4.0f))
						+ SWrapBox::Slot().VAlign(VAlign_Center)
						[
							SNew(SCheckBox)
							.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
							.IsChecked_Lambda([WeakSelf]()
							{
								const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
								const FUIForgeElementStyle* St = Self.IsValid() ? Self->GetSelectedStyle() : nullptr;
								return (St && St->bOverrideJuice) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
							})
							.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState NewState)
							{
								const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
								if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
								FScopedTransaction Tx(LOCTEXT("ToggleOverrideJuiceTx", "UI Forge: Toggle Override Juice"));
								Self->PreviewTheme->Modify();
								if (FUIForgeElementStyle* St = Self->EnsureSelectedStyleMutable())
								{
									St->bOverrideJuice = (NewState == ECheckBoxState::Checked);
									Self->NotifyThemeEdited(false);
								}
								else
								{
									Tx.Cancel();
								}
							})
							[
								SNew(STextBlock)
								.Text(LOCTEXT("OverrideJuiceLbl", "Override Juice"))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
							]
						]
						+ SWrapBox::Slot().VAlign(VAlign_Center)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
							[
								SNew(STextBlock)
								.Text(LOCTEXT("BtnHoverScaleLbl", "Hover"))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
							]
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SNew(SBox).WidthOverride(64.0f).MinDesiredHeight(22.0f)
								[
									SNew(SSpinBox<float>)
									.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
									.MinValue(0.85f).MaxValue(1.30f).Delta(0.01f)
									.IsEnabled_Lambda([WeakSelf]()
									{
										const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
										const FUIForgeElementStyle* St = Self.IsValid() ? Self->GetSelectedStyle() : nullptr;
										return Self.IsValid() && Self->CanEditPreviewTheme() && St && St->bOverrideJuice;
									})
									.Value_Lambda([WeakSelf]()
									{
										const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
										const FUIForgeElementStyle* St = Self.IsValid() ? Self->GetSelectedStyle() : nullptr;
										return St ? St->HoverScale : ((Self.IsValid() && IsValid(Self->PreviewTheme)) ? Self->PreviewTheme->DefaultHoverScale : 1.055f);
									})
									.OnBeginSliderMovement_Lambda([WeakSelf]()
									{
										const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
										if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
										if (const FUIForgeElementStyle* St = Self->GetSelectedStyle(); St && St->bOverrideJuice)
										{
											Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditHoverScaleTx", "UI Forge: Edit Hover Scale"));
											Self->PreviewTheme->Modify();
										}
									})
									.OnValueChanged_Lambda([WeakSelf](float V)
									{
										const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
										if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { return; }
										if (const FUIForgeElementStyle* CheckSt = Self->GetSelectedStyle(); CheckSt && CheckSt->bOverrideJuice)
										{
											if (!Self->PendingEditTx.IsValid())
											{
												Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditHoverScaleTx", "UI Forge: Edit Hover Scale"));
												Self->PreviewTheme->Modify();
											}
											if (FUIForgeElementStyle* St = Self->GetSelectedStyleMutable())
											{
												St->HoverScale = FMath::Clamp(V, 0.85f, 1.30f);
												Self->ApplyLivePreviewEdit();
											}
										}
									})
									.OnEndSliderMovement_Lambda([WeakSelf](float)
									{
										const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
										if (!Self.IsValid()) { return; }
										Self->PendingEditTx.Reset();
										if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); }
									})
									.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CommitType)
									{
										const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
										if (!Self.IsValid()) { return; }
										if (CommitType == ETextCommit::OnCleared || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { Self->PendingEditTx.Reset(); return; }
										if (!Self->PendingEditTx.IsValid())
										{
											Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditHoverScaleTx", "UI Forge: Edit Hover Scale"));
											Self->PreviewTheme->Modify();
										}
										if (FUIForgeElementStyle* St = Self->EnsureSelectedStyleMutable(); St && St->bOverrideJuice)
										{
											St->HoverScale = FMath::Clamp(V, 0.85f, 1.30f);
											Self->NotifyThemeEdited(false);
										}
										else
										{
											Self->PendingEditTx->Cancel();
										}
										Self->PendingEditTx.Reset();
									})
								]
							]
						]
						+ SWrapBox::Slot().VAlign(VAlign_Center)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
							[
								SNew(STextBlock)
								.Text(LOCTEXT("BtnPressScaleLbl", "Press"))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
							]
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SNew(SBox).WidthOverride(64.0f).MinDesiredHeight(22.0f)
								[
									SNew(SSpinBox<float>)
									.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
									.MinValue(0.70f).MaxValue(1.10f).Delta(0.01f)
									.IsEnabled_Lambda([WeakSelf]()
									{
										const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
										const FUIForgeElementStyle* St = Self.IsValid() ? Self->GetSelectedStyle() : nullptr;
										return Self.IsValid() && Self->CanEditPreviewTheme() && St && St->bOverrideJuice;
									})
									.Value_Lambda([WeakSelf]()
									{
										const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
										const FUIForgeElementStyle* St = Self.IsValid() ? Self->GetSelectedStyle() : nullptr;
										return St ? St->PressScale : ((Self.IsValid() && IsValid(Self->PreviewTheme)) ? Self->PreviewTheme->DefaultPressScale : 0.93f);
									})
									.OnBeginSliderMovement_Lambda([WeakSelf]()
									{
										const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
										if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
										if (const FUIForgeElementStyle* St = Self->GetSelectedStyle(); St && St->bOverrideJuice)
										{
											Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditPressScaleTx", "UI Forge: Edit Press Scale"));
											Self->PreviewTheme->Modify();
										}
									})
									.OnValueChanged_Lambda([WeakSelf](float V)
									{
										const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
										if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { return; }
										if (const FUIForgeElementStyle* CheckSt = Self->GetSelectedStyle(); CheckSt && CheckSt->bOverrideJuice)
										{
											if (!Self->PendingEditTx.IsValid())
											{
												Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditPressScaleTx", "UI Forge: Edit Press Scale"));
												Self->PreviewTheme->Modify();
											}
											if (FUIForgeElementStyle* St = Self->GetSelectedStyleMutable())
											{
												St->PressScale = FMath::Clamp(V, 0.70f, 1.10f);
												Self->ApplyLivePreviewEdit();
											}
										}
									})
									.OnEndSliderMovement_Lambda([WeakSelf](float)
									{
										const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
										if (!Self.IsValid()) { return; }
										Self->PendingEditTx.Reset();
										if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); }
									})
									.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CommitType)
									{
										const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
										if (!Self.IsValid()) { return; }
										if (CommitType == ETextCommit::OnCleared || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { Self->PendingEditTx.Reset(); return; }
										if (!Self->PendingEditTx.IsValid())
										{
											Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditPressScaleTx", "UI Forge: Edit Press Scale"));
											Self->PreviewTheme->Modify();
										}
										if (FUIForgeElementStyle* St = Self->EnsureSelectedStyleMutable(); St && St->bOverrideJuice)
										{
											St->PressScale = FMath::Clamp(V, 0.70f, 1.10f);
											Self->NotifyThemeEdited(false);
										}
										else
										{
											Self->PendingEditTx->Cancel();
										}
										Self->PendingEditTx.Reset();
									})
								]
							]
						]
						+ SWrapBox::Slot().VAlign(VAlign_Center)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("SpriteOnlyJuiceBtn", "Sprite Only (1.0×)"),
								FUIForgeStyle::DefaultButtonStyle(),
								FUIForgeStyle::AccentCyan(),
								FOnClicked::CreateLambda([WeakSelf]()
								{
									const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
									if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return FReply::Handled(); }
									FScopedTransaction Tx(LOCTEXT("SpriteOnlyJuiceTx", "UI Forge: Sprite Only (1.0x) Juice"));
									Self->PreviewTheme->Modify();
									if (FUIForgeElementStyle* St = Self->EnsureSelectedStyleMutable())
									{
										St->bOverrideJuice = true;
										St->HoverScale = 1.0f;
										St->PressScale = 1.0f;
										Self->NotifyThemeEdited(false);
										Self->RebuildSelectedElementInspector();
									}
									else
									{
										Tx.Cancel();
									}
									return FReply::Handled();
								}),
								TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
								FMargin(8.0f, 3.0f), 9,
								LOCTEXT("SpriteOnlyJuiceTip", "Sets Hover & Press scale to 1.0× so button scaling doesn't double-animate over painted Hover/Pressed sprites."))
						]
					]
				]
				// Row 1: INACTIVE
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("InactiveRowLbl", "INACTIVE"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentCyan()))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					InactiveGrid
				]
				// Row 2: ACTIVE
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("ActiveRowLbl", "ACTIVE"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					ActiveGrid
				]
				// Live Dynamic Slider Fill & Linked % Readout (shown only for USlider)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, bStatesSlider ? 8 : 0, 0, 0)
				[
					SNew(SBox)
					.Visibility(bStatesSlider ? EVisibility::Visible : EVisibility::Collapsed)
					[
						SNew(SBorder)
						.BorderImage(FUIForgeStyle::DarkWellBrush())
						.Padding(FMargin(8.0f, 6.0f))
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[
									SNew(SCheckBox)
									.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
									.IsChecked_Lambda([WeakSelf]()
									{
										auto S = WeakSelf.Pin();
										const FUIForgeElementStyle* St = S.IsValid() ? S->GetSelectedStyle() : nullptr;
										return (St && St->bEnableSliderActiveFill) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
									})
									.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState NewState)
									{
										auto S = WeakSelf.Pin();
										if (!S.IsValid() || !S->CanEditPreviewTheme()) { return; }
										FScopedTransaction Tx(LOCTEXT("ToggleSliderFillTx", "UI Forge: Toggle Slider Active Fill"));
										S->PreviewTheme->Modify();
										if (FUIForgeElementStyle* St = S->EnsureSelectedStyleMutable())
										{
											St->bEnableSliderActiveFill = (NewState == ECheckBoxState::Checked);
											S->NotifyThemeEdited(false);
										}
										else { Tx.Cancel(); }
									})
									[
										SNew(STextBlock)
										.Text(LOCTEXT("SliderActiveFillLbl", "Live Fill Bar"))
										.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
										.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
									]
								]
								+ SHorizontalBox::Slot().FillWidth(1.0f).HAlign(HAlign_Right).VAlign(VAlign_Center)
								[
									SNew(SHorizontalBox)
									.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
									+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ SNew(SColorBlock).Size(FVector2D(16, 16)).Color(FLinearColor(1.00f, 0.72f, 0.24f, 1.0f)).ToolTipText(LOCTEXT("SldSwGold", "Flame Gold")).OnMouseButtonDown_Lambda([WeakSelf](const FGeometry&, const FPointerEvent& E){ if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled(); auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme()) return FReply::Handled(); FScopedTransaction Tx(LOCTEXT("SldFillGoldTx", "UI Forge: Set Slider Fill Color")); S->PreviewTheme->Modify(); if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderFillColor = FLinearColor(1.00f, 0.72f, 0.24f, 1.0f); S->NotifyThemeEdited(false); } else { Tx.Cancel(); } return FReply::Handled(); }) ]
									+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ SNew(SColorBlock).Size(FVector2D(16, 16)).Color(FLinearColor(0.24f, 0.80f, 1.00f, 1.0f)).ToolTipText(LOCTEXT("SldSwCyan", "Frost Cyan")).OnMouseButtonDown_Lambda([WeakSelf](const FGeometry&, const FPointerEvent& E){ if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled(); auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme()) return FReply::Handled(); FScopedTransaction Tx(LOCTEXT("SldFillCyanTx", "UI Forge: Set Slider Fill Color")); S->PreviewTheme->Modify(); if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderFillColor = FLinearColor(0.24f, 0.80f, 1.00f, 1.0f); S->NotifyThemeEdited(false); } else { Tx.Cancel(); } return FReply::Handled(); }) ]
									+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ SNew(SColorBlock).Size(FVector2D(16, 16)).Color(FLinearColor(0.76f, 0.30f, 1.00f, 1.0f)).ToolTipText(LOCTEXT("SldSwViolet", "Void Violet")).OnMouseButtonDown_Lambda([WeakSelf](const FGeometry&, const FPointerEvent& E){ if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled(); auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme()) return FReply::Handled(); FScopedTransaction Tx(LOCTEXT("SldFillVioletTx", "UI Forge: Set Slider Fill Color")); S->PreviewTheme->Modify(); if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderFillColor = FLinearColor(0.76f, 0.30f, 1.00f, 1.0f); S->NotifyThemeEdited(false); } else { Tx.Cancel(); } return FReply::Handled(); }) ]
									+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ SNew(SColorBlock).Size(FVector2D(16, 16)).Color(FLinearColor(0.94f, 0.27f, 0.30f, 1.0f)).ToolTipText(LOCTEXT("SldSwRed", "Crimson")).OnMouseButtonDown_Lambda([WeakSelf](const FGeometry&, const FPointerEvent& E){ if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled(); auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme()) return FReply::Handled(); FScopedTransaction Tx(LOCTEXT("SldFillRedTx", "UI Forge: Set Slider Fill Color")); S->PreviewTheme->Modify(); if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderFillColor = FLinearColor(0.94f, 0.27f, 0.30f, 1.0f); S->NotifyThemeEdited(false); } else { Tx.Cancel(); } return FReply::Handled(); }) ]
									+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0) [ SNew(SColorBlock).Size(FVector2D(16, 16)).Color(FLinearColor(0.16f, 0.80f, 0.44f, 1.0f)).ToolTipText(LOCTEXT("SldSwGreen", "Emerald")).OnMouseButtonDown_Lambda([WeakSelf](const FGeometry&, const FPointerEvent& E){ if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled(); auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme()) return FReply::Handled(); FScopedTransaction Tx(LOCTEXT("SldFillGreenTx", "UI Forge: Set Slider Fill Color")); S->PreviewTheme->Modify(); if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderFillColor = FLinearColor(0.16f, 0.80f, 0.44f, 1.0f); S->NotifyThemeEdited(false); } else { Tx.Cancel(); } return FReply::Handled(); }) ]
								]
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 3, 0)
									[
										SNew(STextBlock).Text(LOCTEXT("SldFillHLbl", "Fill H")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
									]
									+ SHorizontalBox::Slot().FillWidth(1.0f)
									[
										SNew(SSpinBox<float>)
										.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
										.MinValue(0.0f).MaxValue(64.0f).MinSliderValue(0.0f).MaxSliderValue(24.0f).Delta(0.5f)
										.ToolTipText(LOCTEXT("SldFillHTip", "Active fill bar height in px (0 = Auto from track thickness)."))
										.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
										.Value_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); const auto* St = S.IsValid() ? S->GetSelectedStyle() : nullptr; return St ? St->SliderFillHeight : 0.0f; })
										.OnBeginSliderMovement_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); if (S.IsValid() && S->CanEditPreviewTheme()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldFillHTx", "UI Forge: Edit Slider Fill Height")); S->PreviewTheme->Modify(); } })
										.OnValueChanged_Lambda([WeakSelf](float V) { auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) return; if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldFillHTx", "UI Forge: Edit Slider Fill Height")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderFillHeight = FMath::Clamp(V, 0.0f, 64.0f); S->ApplyLivePreviewEdit(); } })
										.OnEndSliderMovement_Lambda([WeakSelf](float) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; S->PendingEditTx.Reset(); if (S->CanEditPreviewTheme()) S->NotifyThemeEdited(false); })
										.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CT) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; if (CT == ETextCommit::OnCleared || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) { if (S->PendingEditTx.IsValid()) { S->PendingEditTx->Cancel(); S->PendingEditTx.Reset(); } return; } if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldFillHTx", "UI Forge: Edit Slider Fill Height")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderFillHeight = FMath::Clamp(V, 0.0f, 64.0f); S->NotifyThemeEdited(false); } S->PendingEditTx.Reset(); })
									]
								]
								+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 3, 0)
									[
										SNew(STextBlock).Text(LOCTEXT("SldInsetLbl", "Inset")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
									]
									+ SHorizontalBox::Slot().FillWidth(1.0f)
									[
										SNew(SSpinBox<float>)
										.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
										.MinValue(-1.0f).MaxValue(256.0f).MinSliderValue(-1.0f).MaxSliderValue(120.0f).Delta(1.0f)
										.ToolTipText(LOCTEXT("SldInsetTip", "Left/right horizontal inset from track ends in px (-1 = Auto from 9-slice border)."))
										.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
										.Value_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); const auto* St = S.IsValid() ? S->GetSelectedStyle() : nullptr; return St ? St->SliderFillInset : -1.0f; })
										.OnBeginSliderMovement_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); if (S.IsValid() && S->CanEditPreviewTheme()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldInsetTx", "UI Forge: Edit Slider Fill Inset")); S->PreviewTheme->Modify(); } })
										.OnValueChanged_Lambda([WeakSelf](float V) { auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) return; if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldInsetTx", "UI Forge: Edit Slider Fill Inset")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderFillInset = FMath::Clamp(V, -1.0f, 256.0f); S->ApplyLivePreviewEdit(); } })
										.OnEndSliderMovement_Lambda([WeakSelf](float) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; S->PendingEditTx.Reset(); if (S->CanEditPreviewTheme()) S->NotifyThemeEdited(false); })
										.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CT) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; if (CT == ETextCommit::OnCleared || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) { if (S->PendingEditTx.IsValid()) { S->PendingEditTx->Cancel(); S->PendingEditTx.Reset(); } return; } if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldInsetTx", "UI Forge: Edit Slider Fill Inset")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderFillInset = FMath::Clamp(V, -1.0f, 256.0f); S->NotifyThemeEdited(false); } S->PendingEditTx.Reset(); })
									]
								]
								+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 3, 0)
									[
										SNew(STextBlock).Text(LOCTEXT("SldOffYLbl", "Off Y")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
									]
									+ SHorizontalBox::Slot().FillWidth(1.0f)
									[
										SNew(SSpinBox<float>)
										.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
										.MinValue(-64.0f).MaxValue(64.0f).MinSliderValue(-20.0f).MaxSliderValue(20.0f).Delta(0.5f)
										.ToolTipText(LOCTEXT("SldOffYTip", "Vertical groove alignment offset in px."))
										.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
										.Value_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); const auto* St = S.IsValid() ? S->GetSelectedStyle() : nullptr; return St ? St->SliderFillOffsetY : 0.0f; })
										.OnBeginSliderMovement_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); if (S.IsValid() && S->CanEditPreviewTheme()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldOffYTx", "UI Forge: Edit Slider Fill Offset Y")); S->PreviewTheme->Modify(); } })
										.OnValueChanged_Lambda([WeakSelf](float V) { auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) return; if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldOffYTx", "UI Forge: Edit Slider Fill Offset Y")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderFillOffsetY = FMath::Clamp(V, -64.0f, 64.0f); S->ApplyLivePreviewEdit(); } })
										.OnEndSliderMovement_Lambda([WeakSelf](float) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; S->PendingEditTx.Reset(); if (S->CanEditPreviewTheme()) S->NotifyThemeEdited(false); })
										.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CT) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; if (CT == ETextCommit::OnCleared || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) { if (S->PendingEditTx.IsValid()) { S->PendingEditTx->Cancel(); S->PendingEditTx.Reset(); } return; } if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldOffYTx", "UI Forge: Edit Slider Fill Offset Y")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderFillOffsetY = FMath::Clamp(V, -64.0f, 64.0f); S->NotifyThemeEdited(false); } S->PendingEditTx.Reset(); })
									]
								]
								+ SHorizontalBox::Slot().FillWidth(1.0f)
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 3, 0)
									[
										SNew(STextBlock).Text(LOCTEXT("SldThumbLbl", "Thumb")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
									]
									+ SHorizontalBox::Slot().FillWidth(1.0f)
									[
										SNew(SSpinBox<float>)
										.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
										.MinValue(0.25f).MaxValue(3.0f).MinSliderValue(0.5f).MaxSliderValue(2.5f).Delta(0.05f)
										.ToolTipText(LOCTEXT("SldThumbTip", "Runner thumb gem scale multiplier."))
										.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
										.Value_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); const auto* St = S.IsValid() ? S->GetSelectedStyle() : nullptr; return St ? St->SliderThumbScale : 1.0f; })
										.OnBeginSliderMovement_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); if (S.IsValid() && S->CanEditPreviewTheme()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldThumbScaleTx", "UI Forge: Edit Slider Thumb Scale")); S->PreviewTheme->Modify(); } })
										.OnValueChanged_Lambda([WeakSelf](float V) { auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) return; if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldThumbScaleTx", "UI Forge: Edit Slider Thumb Scale")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderThumbScale = FMath::Clamp(V, 0.25f, 3.0f); S->ApplyLivePreviewEdit(); } })
										.OnEndSliderMovement_Lambda([WeakSelf](float) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; S->PendingEditTx.Reset(); if (S->CanEditPreviewTheme()) S->NotifyThemeEdited(false); })
										.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CT) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; if (CT == ETextCommit::OnCleared || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) { if (S->PendingEditTx.IsValid()) { S->PendingEditTx->Cancel(); S->PendingEditTx.Reset(); } return; } if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldThumbScaleTx", "UI Forge: Edit Slider Thumb Scale")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderThumbScale = FMath::Clamp(V, 0.25f, 3.0f); S->NotifyThemeEdited(false); } S->PendingEditTx.Reset(); })
									]
								]
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 3, 0)
									[
										SNew(STextBlock).Text(LOCTEXT("SldStartLbl", "Start")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
									]
									+ SHorizontalBox::Slot().FillWidth(1.0f)
									[
										SNew(SSpinBox<float>)
										.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
										.MinValue(-1.0f).MaxValue(256.0f).MinSliderValue(-1.0f).MaxSliderValue(128.0f).Delta(1.0f)
										.ToolTipText(LOCTEXT("SldStartTip", "Left stop inset (px) where the runner begins at 0%. -1 = Auto from track cap/thumb."))
										.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
										.Value_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); const auto* St = S.IsValid() ? S->GetSelectedStyle() : nullptr; return St ? St->SliderTravelStart : -1.0f; })
										.OnBeginSliderMovement_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); if (S.IsValid() && S->CanEditPreviewTheme()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldStartTx", "UI Forge: Edit Slider Travel Start")); S->PreviewTheme->Modify(); } })
										.OnValueChanged_Lambda([WeakSelf](float V) { auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) return; if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldStartTx", "UI Forge: Edit Slider Travel Start")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderTravelStart = FMath::Clamp(V, -1.0f, 256.0f); S->ApplyLivePreviewEdit(); } })
										.OnEndSliderMovement_Lambda([WeakSelf](float) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; S->PendingEditTx.Reset(); if (S->CanEditPreviewTheme()) S->NotifyThemeEdited(false); })
										.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CT) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; if (CT == ETextCommit::OnCleared || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) { if (S->PendingEditTx.IsValid()) { S->PendingEditTx->Cancel(); S->PendingEditTx.Reset(); } return; } if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldStartTx", "UI Forge: Edit Slider Travel Start")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderTravelStart = FMath::Clamp(V, -1.0f, 256.0f); S->NotifyThemeEdited(false); } else if (S->PendingEditTx.IsValid()) { S->PendingEditTx->Cancel(); } S->PendingEditTx.Reset(); })
									]
								]
								+ SHorizontalBox::Slot().FillWidth(1.0f)
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 3, 0)
									[
										SNew(STextBlock).Text(LOCTEXT("SldEndLbl", "End")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
									]
									+ SHorizontalBox::Slot().FillWidth(1.0f)
									[
										SNew(SSpinBox<float>)
										.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
										.MinValue(-1.0f).MaxValue(256.0f).MinSliderValue(-1.0f).MaxSliderValue(128.0f).Delta(1.0f)
										.ToolTipText(LOCTEXT("SldEndTip", "Right stop inset (px) where the runner finishes at 100%. -1 = Mirror Start."))
										.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
										.Value_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); const auto* St = S.IsValid() ? S->GetSelectedStyle() : nullptr; return St ? St->SliderTravelEnd : -1.0f; })
										.OnBeginSliderMovement_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); if (S.IsValid() && S->CanEditPreviewTheme()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldEndTx", "UI Forge: Edit Slider Travel End")); S->PreviewTheme->Modify(); } })
										.OnValueChanged_Lambda([WeakSelf](float V) { auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) return; if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldEndTx", "UI Forge: Edit Slider Travel End")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderTravelEnd = FMath::Clamp(V, -1.0f, 256.0f); S->ApplyLivePreviewEdit(); } })
										.OnEndSliderMovement_Lambda([WeakSelf](float) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; S->PendingEditTx.Reset(); if (S->CanEditPreviewTheme()) S->NotifyThemeEdited(false); })
										.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CT) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; if (CT == ETextCommit::OnCleared || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) { if (S->PendingEditTx.IsValid()) { S->PendingEditTx->Cancel(); S->PendingEditTx.Reset(); } return; } if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SldEndTx", "UI Forge: Edit Slider Travel End")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->SliderTravelEnd = FMath::Clamp(V, -1.0f, 256.0f); S->NotifyThemeEdited(false); } else if (S->PendingEditTx.IsValid()) { S->PendingEditTx->Cancel(); } S->PendingEditTx.Reset(); })
									]
								]
							]
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
								[
									SNew(SEditableTextBox)
									.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
									.HintText(LOCTEXT("SldLinkedTextHint", "Linked Text (e.g. Txt_VolVal)"))
									.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
									.Text_Lambda([WeakSelf]()
									{
										auto S = WeakSelf.Pin();
										const FUIForgeElementStyle* St = S.IsValid() ? S->GetSelectedStyle() : nullptr;
										return (St && !St->LinkedValueTextElement.IsNone()) ? FText::FromName(St->LinkedValueTextElement) : FText::GetEmpty();
									})
									.OnTextCommitted_Lambda([WeakSelf](const FText& NewText, ETextCommit::Type CommitType)
									{
										if (CommitType == ETextCommit::OnCleared) { return; }
										auto S = WeakSelf.Pin();
										if (!S.IsValid() || !S->CanEditPreviewTheme()) { return; }
										FScopedTransaction Tx(LOCTEXT("SldLinkedTextTx", "UI Forge: Set Slider Linked Text"));
										S->PreviewTheme->Modify();
										if (FUIForgeElementStyle* St = S->EnsureSelectedStyleMutable())
										{
											const FString Clean = NewText.ToString().TrimStartAndEnd();
											St->LinkedValueTextElement = Clean.IsEmpty() ? NAME_None : FName(*Clean);
											S->NotifyThemeEdited(false);
										}
										else { Tx.Cancel(); }
									})
								]
								+ SHorizontalBox::Slot().AutoWidth()
								[
									SNew(SBox).WidthOverride(92.0f)
									[
										SNew(SEditableTextBox)
										.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
										.HintText(LOCTEXT("SldFmtHint", "{0}%"))
										.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
										.Text_Lambda([WeakSelf]()
										{
											auto S = WeakSelf.Pin();
											const FUIForgeElementStyle* St = S.IsValid() ? S->GetSelectedStyle() : nullptr;
											return St ? FText::FromString(St->SliderValueFormat) : FText::FromString(TEXT("{0}%"));
										})
										.OnTextCommitted_Lambda([WeakSelf](const FText& NewText, ETextCommit::Type CommitType)
										{
											if (CommitType == ETextCommit::OnCleared) { return; }
											auto S = WeakSelf.Pin();
											if (!S.IsValid() || !S->CanEditPreviewTheme()) { return; }
											FScopedTransaction Tx(LOCTEXT("SldFmtTx", "UI Forge: Set Slider Value Format"));
											S->PreviewTheme->Modify();
											if (FUIForgeElementStyle* St = S->EnsureSelectedStyleMutable())
											{
												St->SliderValueFormat = NewText.ToString();
												S->NotifyThemeEdited(false);
											}
											else { Tx.Cancel(); }
										})
									]
								]
							]
						]
					]
				]
				// Text Input Inner Padding Controls (shown only for UEditableTextBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, bStatesTextInput ? 8 : 0, 0, 0)
				[
					SNew(SBox)
					.Visibility(bStatesTextInput ? EVisibility::Visible : EVisibility::Collapsed)
					[
						SNew(SBorder)
						.BorderImage(FUIForgeStyle::DarkWellBrush())
						.Padding(FMargin(8.0f, 6.0f))
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
							[
								SNew(STextBlock)
								.Text(LOCTEXT("InputPadTitle", "INNER PAD"))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
								.ToolTipText(LOCTEXT("InputPadTip", "Text inset inside the input bar artwork. Use -1 for automatic 9-slice inner-well padding."))
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 3, 0)
							[
								SNew(STextBlock).Text(LOCTEXT("InputPadHLbl", "H")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 6, 0)
							[
								SNew(SSpinBox<float>)
								.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
								.MinValue(-1.0f).MaxValue(256.0f).MinSliderValue(-1.0f).MaxSliderValue(160.0f).Delta(1.0f)
								.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
								.Value_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); const auto* St = S.IsValid() ? S->GetSelectedStyle() : nullptr; return St ? static_cast<float>(St->InputTextPadding.X) : -1.0f; })
								.OnBeginSliderMovement_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); if (S.IsValid() && S->CanEditPreviewTheme()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("InputPadHTx", "UI Forge: Edit Input Padding H")); S->PreviewTheme->Modify(); } })
								.OnValueChanged_Lambda([WeakSelf](float V) { auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) return; if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("InputPadHTx", "UI Forge: Edit Input Padding H")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->InputTextPadding.X = FMath::Clamp(V, -1.0f, 256.0f); S->ApplyLivePreviewEdit(); } })
								.OnEndSliderMovement_Lambda([WeakSelf](float) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; S->PendingEditTx.Reset(); if (S->CanEditPreviewTheme()) S->NotifyThemeEdited(false); })
								.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CT) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; if (CT == ETextCommit::OnCleared || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) { if (S->PendingEditTx.IsValid()) { S->PendingEditTx->Cancel(); S->PendingEditTx.Reset(); } return; } if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("InputPadHTx", "UI Forge: Edit Input Padding H")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->InputTextPadding.X = FMath::Clamp(V, -1.0f, 256.0f); S->NotifyThemeEdited(false); } S->PendingEditTx.Reset(); })
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 3, 0)
							[
								SNew(STextBlock).Text(LOCTEXT("InputPadVLbl", "V")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 6, 0)
							[
								SNew(SSpinBox<float>)
								.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
								.MinValue(-1.0f).MaxValue(128.0f).MinSliderValue(-1.0f).MaxSliderValue(64.0f).Delta(1.0f)
								.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
								.Value_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); const auto* St = S.IsValid() ? S->GetSelectedStyle() : nullptr; return St ? static_cast<float>(St->InputTextPadding.Y) : -1.0f; })
								.OnBeginSliderMovement_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); if (S.IsValid() && S->CanEditPreviewTheme()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("InputPadVTx", "UI Forge: Edit Input Padding V")); S->PreviewTheme->Modify(); } })
								.OnValueChanged_Lambda([WeakSelf](float V) { auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) return; if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("InputPadVTx", "UI Forge: Edit Input Padding V")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->InputTextPadding.Y = FMath::Clamp(V, -1.0f, 128.0f); S->ApplyLivePreviewEdit(); } })
								.OnEndSliderMovement_Lambda([WeakSelf](float) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; S->PendingEditTx.Reset(); if (S->CanEditPreviewTheme()) S->NotifyThemeEdited(false); })
								.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CT) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; if (CT == ETextCommit::OnCleared || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) { if (S->PendingEditTx.IsValid()) { S->PendingEditTx->Cancel(); S->PendingEditTx.Reset(); } return; } if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("InputPadVTx", "UI Forge: Edit Input Padding V")); S->PreviewTheme->Modify(); } if (auto* St = S->EnsureSelectedStyleMutable()) { St->InputTextPadding.Y = FMath::Clamp(V, -1.0f, 128.0f); S->NotifyThemeEdited(false); } S->PendingEditTx.Reset(); })
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								FUIForgeStyle::MakeActionButton(
									LOCTEXT("InputPadAutoBtn", "Auto"),
									FUIForgeStyle::GhostButtonStyle(),
									FUIForgeStyle::AccentCyan(),
									FOnClicked::CreateLambda([WeakSelf]()
									{
										auto S = WeakSelf.Pin();
										if (!S.IsValid() || !S->CanEditPreviewTheme()) { return FReply::Handled(); }
										FScopedTransaction Tx(LOCTEXT("InputPadAutoTx", "UI Forge: Auto Input Padding"));
										S->PreviewTheme->Modify();
										if (auto* St = S->EnsureSelectedStyleMutable())
										{
											St->InputTextPadding = FVector2D(-1.0, -1.0);
											S->NotifyThemeEdited(false);
										}
										else { Tx.Cancel(); }
										return FReply::Handled();
									}),
									TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
									FMargin(6, 2), 8,
									LOCTEXT("InputPadAutoTip", "Reset text input padding to automatic 9-slice inner-well calculation."))
							]
						]
					]
				],
				FMargin(12, 10))
		];
	}

}

void SUIForgeThemePreviewTab::BuildInspectorMoveResizeSection(
	const TWeakPtr<SUIForgeThemePreviewTab>& WeakSelf,
	const FUIForgeElementStyle* Style,
	FName InspectedElem)
{
	// 4. MOVE & RESIZE Card
	const bool bResizable = IsSelectedElementResizable();
	const bool bStretchedCanvas = IsSelectedElementStretchedCanvas();
	const int32 CurZ = Style ? Style->ZOrder : 0;
	const bool bCurOverhang = Style ? Style->bAllowOverhang : false;
	const bool bCurOverrideAnchor = Style ? Style->bOverrideAnchor : false;

	// Live spinbox helper: relative slider range (no 100px jumps!), dynamic ActivePixelStep delta, live Value_Lambda, single Undo tx per drag.
	auto MakeLayoutSpinBox = [WeakSelf](
		float MinV,
		float MaxV,
		bool bUsePixelStep,
		float FixedDelta,
		float SliderSpan,
		const FText& TxLabel,
		TFunction<float(const FUIForgeElementStyle&)> Getter,
		TFunction<void(FUIForgeElementStyle&, float)> Setter,
		TAttribute<bool> IsEnabledAttr = true,
		const FText& Tooltip = FText::GetEmpty()) -> TSharedRef<SWidget>
	{
		TSharedRef<TFunction<float(const FUIForgeElementStyle&)>> SharedGetter = MakeShared<TFunction<float(const FUIForgeElementStyle&)>>(MoveTemp(Getter));
		TSharedRef<TFunction<void(FUIForgeElementStyle&, float)>> SharedSetter = MakeShared<TFunction<void(FUIForgeElementStyle&, float)>>(MoveTemp(Setter));
		auto ReadCur = [WeakSelf, SharedGetter]() -> float
		{
			auto Self = WeakSelf.Pin();
			if (!Self.IsValid()) { return 0.0f; }
			const FUIForgeElementStyle* S = Self->GetSelectedStyle();
			return S ? (*SharedGetter)(*S) : 0.0f;
		};
		TSharedRef<float> DragOrigin = MakeShared<float>(ReadCur());
		TSharedRef<bool> bDragging = MakeShared<bool>(false);
		return SNew(SBox).MinDesiredHeight(28.0f).ToolTipText(Tooltip)
		[
			SNew(SSpinBox<float>)
			.IsEnabled(IsEnabledAttr)
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
			.MinValue(MinV).MaxValue(MaxV)
			.MinSliderValue_Lambda([ReadCur, DragOrigin, bDragging, MinV, SliderSpan]() -> TOptional<float>
			{
				if (!*bDragging) { *DragOrigin = ReadCur(); }
				return TOptional<float>(FMath::Max(MinV, *DragOrigin - SliderSpan));
			})
			.MaxSliderValue_Lambda([ReadCur, DragOrigin, bDragging, MaxV, SliderSpan]() -> TOptional<float>
			{
				if (!*bDragging) { *DragOrigin = ReadCur(); }
				return TOptional<float>(FMath::Min(MaxV, *DragOrigin + SliderSpan));
			})
			.Delta_Lambda([WeakSelf, bUsePixelStep, FixedDelta]()
			{
				auto Self = WeakSelf.Pin();
				return (bUsePixelStep && Self.IsValid()) ? Self->ActivePixelStep : FixedDelta;
			})
			.LinearDeltaSensitivity(1.0f)
			.Value_Lambda(ReadCur)
			.OnBeginSliderMovement_Lambda([WeakSelf, ReadCur, DragOrigin, bDragging, TxLabel]()
			{
				auto Self = WeakSelf.Pin();
				if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
				*DragOrigin = ReadCur();
				*bDragging = true;
				Self->PendingLayoutTx = MakeUnique<FScopedTransaction>(TxLabel);
				Self->PreviewTheme->Modify();
			})
			.OnValueChanged_Lambda([WeakSelf, SharedSetter, TxLabel](float NewVal)
			{
				auto Self = WeakSelf.Pin();
				if (!Self.IsValid() || !FMath::IsFinite(NewVal) || !Self->CanEditPreviewTheme()) { return; }
				if (!Self->PendingLayoutTx.IsValid())
				{
					Self->PendingLayoutTx = MakeUnique<FScopedTransaction>(TxLabel);
					Self->PreviewTheme->Modify();
				}
				if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
				{
					(*SharedSetter)(*S, NewVal);
					Self->ApplyLivePreviewEdit();
				}
			})
			.OnEndSliderMovement_Lambda([WeakSelf, ReadCur, DragOrigin, bDragging](float)
			{
				*bDragging = false;
				*DragOrigin = ReadCur();
				auto Self = WeakSelf.Pin();
				if (!Self.IsValid()) { return; }
				Self->PendingLayoutTx.Reset();
				if (Self->CanEditPreviewTheme())
				{
					Self->NotifyThemeEdited(false);
				}
			})
			.OnValueCommitted_Lambda([WeakSelf, ReadCur, DragOrigin, bDragging, SharedSetter, TxLabel](float NewVal, ETextCommit::Type CommitType)
			{
				*bDragging = false;
				auto Self = WeakSelf.Pin();
				if (!Self.IsValid() || CommitType == ETextCommit::OnCleared || !FMath::IsFinite(NewVal) || !Self->CanEditPreviewTheme()) { return; }
				Self->PendingLayoutTx.Reset();
				FScopedTransaction Tx(TxLabel);
				Self->PreviewTheme->Modify();
				if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
				{
					(*SharedSetter)(*S, NewVal);
					Self->NotifyThemeEdited(false);
				}
				*DragOrigin = ReadCur();
			})
		];
	};

	auto MakeStepPill = [WeakSelf](float StepPx) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
			.ContentPadding(FMargin(6.0f, 2.0f))
			.OnClicked_Lambda([WeakSelf, StepPx]()
			{
				if (auto S = WeakSelf.Pin()) { S->ApplyPixelStep(StepPx); }
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(FText::AsNumber(static_cast<int32>(StepPx)))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity_Lambda([WeakSelf, StepPx]()
				{
					auto S = WeakSelf.Pin();
					const bool bActive = S.IsValid() && FMath::IsNearlyEqual(S->ActivePixelStep, StepPx, 0.1f);
					return FSlateColor(bActive ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextMuted());
				})
			];
	};

	const FText WHTooltip = bStretchedCanvas
		? LOCTEXT("WHStretchedTip", "Disabled: element uses Stretch anchor on the canvas. Switch AnchorPreset or use Position Offset.")
		: LOCTEXT("WHEditTip", "Pixel Size Override (0 = widget natural size).");
	const TAttribute<bool> CanEditSizeAttr = TAttribute<bool>::CreateLambda([WeakSelf, bStretchedCanvas]()
	{
		auto S = WeakSelf.Pin();
		return S.IsValid() && S->CanEditPreviewTheme() && !bStretchedCanvas;
	});
	const TAttribute<bool> CanAlignAttr = TAttribute<bool>::CreateLambda([WeakSelf]()
	{
		auto S = WeakSelf.Pin();
		return S.IsValid() && S->CanEditPreviewTheme();
	});

	TSharedRef<SVerticalBox> MoveResizeBody = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeSectionTitle(LOCTEXT("MoveResizeTitle", "MOVE & RESIZE"), FUIForgeStyle::AccentCyan(), 11)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
				[
					FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoMoveResize", "MOVE & RESIZE: Drag the widget body or any of the 8 canvas handles directly, or nudge numerically here. Pick STEP px for snap increments, adjust Anchor Preset, and change Z-Order layer stacking."))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
			[
				SNew(STextBlock).Text(LOCTEXT("StepLbl", "STEP:")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(1, 0) [ MakeStepPill(1.0f) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(1, 0) [ MakeStepPill(4.0f) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(1, 0) [ MakeStepPill(8.0f) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(1, 0) [ MakeStepPill(16.0f) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(1, 0) [ MakeStepPill(50.0f) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3, 0, 0, 0)
			[
				SNew(STextBlock).Text(LOCTEXT("StepPxUnit", "px")).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
		]
		// Row 1: Anchor Offset X / Y
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,6,0) [ SNew(SBox).WidthOverride(18.0f) [ SNew(STextBlock).Text(LOCTEXT("LblX", "X")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ] ]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0,0,10,0) [ MakeLayoutSpinBox(-4000.0f, 4000.0f, true, 1.0f, 200.0f, LOCTEXT("EditX","UI Forge: Edit X"), [](const FUIForgeElementStyle& S){ return static_cast<float>(S.PositionOffset.X); }, [](FUIForgeElementStyle& S, float V){ S.PositionOffset.X = FMath::Clamp(V, -4000.0f, 4000.0f); }) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,6,0) [ SNew(SBox).WidthOverride(18.0f) [ SNew(STextBlock).Text(LOCTEXT("LblY", "Y")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ] ]
			+ SHorizontalBox::Slot().FillWidth(1.0f) [ MakeLayoutSpinBox(-4000.0f, 4000.0f, true, 1.0f, 200.0f, LOCTEXT("EditY","UI Forge: Edit Y"), [](const FUIForgeElementStyle& S){ return static_cast<float>(S.PositionOffset.Y); }, [](FUIForgeElementStyle& S, float V){ S.PositionOffset.Y = FMath::Clamp(V, -4000.0f, 4000.0f); }) ]
		]
		// Canvas Abs (X, Y) Readout Badge
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(STextBlock)
			.ToolTipText(LOCTEXT("CanvasAbsTip", "Anchor Offset (X/Y above) is relative to the widget's Canvas Slot anchor preset. Canvas Abs shows its live top-left coordinate on the canvas."))
			.Text_Lambda([WeakSelf, InspectedElem]()
			{
				auto S = WeakSelf.Pin();
				if (!S.IsValid()) { return FText::GetEmpty(); }
				for (const FUIForgeCanvasElementRect& R : S->LastCanvasRects)
				{
					if (R.ElementName == InspectedElem)
					{
						return FText::FromString(FString::Printf(TEXT("Canvas Abs: (%.0f, %.0f) px  •  Rendered: %.0f×%.0f px"), R.TopLeft.X, R.TopLeft.Y, R.Size.X, R.Size.Y));
					}
				}
				return LOCTEXT("CanvasAbsPending", "Canvas Abs: (waiting for layout pass)");
			})
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
			.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
		]
		// Row 2: Spacious Width / Height
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,6,0) [ SNew(SBox).WidthOverride(18.0f) [ SNew(STextBlock).Text(LOCTEXT("LblW", "W")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ] ]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0,0,10,0) [ MakeLayoutSpinBox(0.0f, 4096.0f, true, 1.0f, 200.0f, LOCTEXT("EditW","UI Forge: Edit W"), [](const FUIForgeElementStyle& S){ return static_cast<float>(S.SizeOverride.X); }, [](FUIForgeElementStyle& S, float V){ S.SizeOverride.X = FMath::Clamp(V, 0.0f, 4096.0f); }, CanEditSizeAttr, WHTooltip) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,6,0) [ SNew(SBox).WidthOverride(18.0f) [ SNew(STextBlock).Text(LOCTEXT("LblH", "H")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ] ]
			+ SHorizontalBox::Slot().FillWidth(1.0f) [ MakeLayoutSpinBox(0.0f, 4096.0f, true, 1.0f, 200.0f, LOCTEXT("EditH","UI Forge: Edit H"), [](const FUIForgeElementStyle& S){ return static_cast<float>(S.SizeOverride.Y); }, [](FUIForgeElementStyle& S, float V){ S.SizeOverride.Y = FMath::Clamp(V, 0.0f, 4096.0f); }, CanEditSizeAttr, WHTooltip) ]
		]
		// Row 3: 1-Click Canvas Align
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
			[
				SNew(STextBlock).Text(LOCTEXT("AlignRowLbl", "ALIGN")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(1, 0) [ FUIForgeStyle::MakeActionButton(LOCTEXT("AlignLeftBtn", "Left"),  FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(), FOnClicked::CreateLambda([WeakSelf](){ if (auto S = WeakSelf.Pin()){ S->AlignSelectedElementToCanvas(0, -1); } return FReply::Handled(); }), CanAlignAttr, FMargin(4, 3), 9) ]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(1, 0) [ FUIForgeStyle::MakeActionButton(LOCTEXT("AlCH", "Ctr H"), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(), FOnClicked::CreateLambda([WeakSelf](){ if (auto S = WeakSelf.Pin()){ S->AlignSelectedElementToCanvas(0, 0); } return FReply::Handled(); }), CanAlignAttr, FMargin(4, 3), 9) ]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(1, 0) [ FUIForgeStyle::MakeActionButton(LOCTEXT("AlignRightBtn", "Right"), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(), FOnClicked::CreateLambda([WeakSelf](){ if (auto S = WeakSelf.Pin()){ S->AlignSelectedElementToCanvas(0, 1); } return FReply::Handled(); }), CanAlignAttr, FMargin(4, 3), 9) ]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(1, 0) [ FUIForgeStyle::MakeActionButton(LOCTEXT("AlT", "Top"),   FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(), FOnClicked::CreateLambda([WeakSelf](){ if (auto S = WeakSelf.Pin()){ S->AlignSelectedElementToCanvas(1, -1); } return FReply::Handled(); }), CanAlignAttr, FMargin(4, 3), 9) ]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(1, 0) [ FUIForgeStyle::MakeActionButton(LOCTEXT("AlCV", "Ctr V"), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(), FOnClicked::CreateLambda([WeakSelf](){ if (auto S = WeakSelf.Pin()){ S->AlignSelectedElementToCanvas(1, 0); } return FReply::Handled(); }), CanAlignAttr, FMargin(4, 3), 9) ]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(1, 0) [ FUIForgeStyle::MakeActionButton(LOCTEXT("AlB", "Bot"),   FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(), FOnClicked::CreateLambda([WeakSelf](){ if (auto S = WeakSelf.Pin()){ S->AlignSelectedElementToCanvas(1, 1); } return FReply::Handled(); }), CanAlignAttr, FMargin(4, 3), 9) ]
		]
		// Row 4: Scale X / Scale Y / Rot / Overhang
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,4,0) [ SNew(STextBlock).Text(LOCTEXT("LblSX", "SX")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0,0,6,0) [ MakeLayoutSpinBox(0.1f, 4.0f, false, 0.05f, 1.0f, LOCTEXT("EditScaleX","UI Forge: Edit Scale X"), [](const FUIForgeElementStyle& S){ return static_cast<float>(S.Scale2D.X); }, [](FUIForgeElementStyle& S, float V){ S.Scale2D.X = FMath::Clamp(V, 0.1f, 4.0f); }) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,4,0) [ SNew(STextBlock).Text(LOCTEXT("LblSY", "SY")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0,0,6,0) [ MakeLayoutSpinBox(0.1f, 4.0f, false, 0.05f, 1.0f, LOCTEXT("EditScaleY","UI Forge: Edit Scale Y"), [](const FUIForgeElementStyle& S){ return static_cast<float>(S.Scale2D.Y); }, [](FUIForgeElementStyle& S, float V){ S.Scale2D.Y = FMath::Clamp(V, 0.1f, 4.0f); }) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,4,0) [ SNew(STextBlock).Text(LOCTEXT("LblRot", "Rot")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0,0,8,0) [ MakeLayoutSpinBox(-360.0f, 360.0f, false, 1.0f, 90.0f, LOCTEXT("EditRot","UI Forge: Edit Rotation"), [](const FUIForgeElementStyle& S){ return S.RotationAngle; }, [](FUIForgeElementStyle& S, float V){ S.RotationAngle = FMath::Clamp(V, -360.0f, 360.0f); }) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SCheckBox)
				.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && !S->bShowBeforeSnapshot; })
				.IsChecked(bCurOverhang ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
				.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState NewState)
				{
					auto Self = WeakSelf.Pin();
					if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
					FScopedTransaction Tx(LOCTEXT("EditOverhang", "UI Forge: Toggle Allow Overhang"));
					Self->PreviewTheme->Modify();
					if (auto* S = Self->EnsureSelectedStyleMutable()) { S->bAllowOverhang = (NewState == ECheckBoxState::Checked); Self->NotifyThemeEdited(false); }
				})
				[
					SNew(STextBlock).Text(LOCTEXT("OverhangLbl", "Overhang")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
				]
			]
		]
		// Row 4b: Button Decal Link (non-interactive visuals only)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(SHorizontalBox)
			.Visibility_Lambda([WeakSelf, InspectedElem]()
			{
				auto S = WeakSelf.Pin();
				if (!S.IsValid() || InspectedElem.IsNone() || !IsValid(S->PreviewWidget) || !IsValid(S->PreviewWidget->WidgetTree)) { return EVisibility::Collapsed; }
				const UWidget* W = S->PreviewWidget->WidgetTree->FindWidget(InspectedElem);
				const bool bCanBeDecal = IsValid(W) && (W->IsA<UImage>() || W->IsA<UTextBlock>() || W->IsA<UBorder>() || W->IsA<UProgressBar>());
				return bCanBeDecal ? EVisibility::Visible : EVisibility::Collapsed;
			})
			.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("ButtonDecalLbl", "Decal On"))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
				.ToolTipText(LOCTEXT("ButtonDecalTip", "Link this visual to a UButton/UCheckBox on this screen so it becomes click-through and scales/moves with the button's hover, press, and motion FX."))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 5, 0)
			[
				SNew(SComboButton)
				.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
				.ContentPadding(FMargin(8.0f, 3.0f))
				.OnGetMenuContent_Lambda([WeakSelf, InspectedElem]() -> TSharedRef<SWidget>
				{
					FMenuBuilder Menu(true, nullptr);
					auto ApplyHost = [WeakSelf, InspectedElem](FName HostName)
					{
						auto Self = WeakSelf.Pin();
						if (!Self.IsValid() || !Self->CanEditPreviewTheme() || InspectedElem.IsNone() || Self->SelectedElementName != InspectedElem) { return; }
						FScopedTransaction Tx(LOCTEXT("SetButtonDecalTx", "UI Forge: Set Button Decal Host"));
						Self->PreviewTheme->Modify();
						if (FUIForgeElementStyle* St = Self->EnsureSelectedStyleMutable())
						{
							St->FollowButtonElement = HostName;
							if (!HostName.IsNone()) { St->bClickThrough = true; }
							Self->NotifyThemeEdited(false);
							Self->RebuildSelectedElementInspector();
						}
						else
						{
							Tx.Cancel();
						}
					};
					Menu.AddMenuEntry(
						LOCTEXT("DecalNoneOption", "None (Free)"),
						LOCTEXT("DecalNoneOptionTip", "Detach from host button."),
						FSlateIcon(),
						FUIAction(FExecuteAction::CreateLambda([ApplyHost]() { ApplyHost(NAME_None); })));
					if (auto Self = WeakSelf.Pin())
					{
						if (IsValid(Self->PreviewWidget) && IsValid(Self->PreviewWidget->WidgetTree))
						{
							TArray<FName> HostCandidates;
							Self->PreviewWidget->WidgetTree->ForEachWidget([&HostCandidates, InspectedElem](UWidget* W)
							{
								if (!IsValid(W) || W->GetFName() == InspectedElem) { return; }
								if (W->IsA<UButton>() || W->IsA<UCheckBox>())
								{
									HostCandidates.Add(W->GetFName());
								}
							});
							HostCandidates.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
							for (const FName& BtnName : HostCandidates)
							{
								Menu.AddMenuEntry(
									FText::FromName(BtnName),
									LOCTEXT("DecalHostOptionTip", "Link as a click-through decal following this button's hover/press scale and motion."),
									FSlateIcon(),
									FUIAction(FExecuteAction::CreateLambda([ApplyHost, BtnName]() { ApplyHost(BtnName); })));
							}
						}
					}
					return Menu.MakeWidget();
				})
				.ButtonContent()
				[
					SNew(STextBlock)
					.Text_Lambda([WeakSelf]()
					{
						auto S = WeakSelf.Pin();
						const FUIForgeElementStyle* St = S.IsValid() ? S->GetSelectedStyle() : nullptr;
						return (St && !St->FollowButtonElement.IsNone())
							? FText::FromName(St->FollowButtonElement)
							: LOCTEXT("DecalNoneShort", "None (Free)");
					})
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
					.ColorAndOpacity_Lambda([WeakSelf]()
					{
						auto S = WeakSelf.Pin();
						const FUIForgeElementStyle* St = S.IsValid() ? S->GetSelectedStyle() : nullptr;
						return FSlateColor((St && !St->FollowButtonElement.IsNone()) ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextPrimary());
					})
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("AutoLinkDecalBtn", "Auto-Link"),
					FUIForgeStyle::GhostButtonStyle(),
					FUIForgeStyle::AccentCyan(),
					FOnClicked::CreateLambda([WeakSelf, InspectedElem]()
					{
						auto Self = WeakSelf.Pin();
						if (!Self.IsValid() || !Self->CanEditPreviewTheme() || InspectedElem.IsNone() || Self->SelectedElementName != InspectedElem) { return FReply::Handled(); }
						const FUIForgeCanvasElementRect* SelRect = nullptr;
						for (const FUIForgeCanvasElementRect& R : Self->LastCanvasRects)
						{
							if (R.ElementName == InspectedElem) { SelRect = &R; break; }
						}
						if (!SelRect)
						{
							Self->ShowStudioToast(LOCTEXT("AutoLinkNoRect", "Select a visible element on the canvas first."), false);
							return FReply::Handled();
						}
						const FVector2D SelCenter = SelRect->TopLeft + SelRect->Size * 0.5;
						const FVector2D SelMax = SelRect->TopLeft + SelRect->Size;
						UWidgetTree* LiveTree = IsValid(Self->PreviewWidget) ? Self->PreviewWidget->WidgetTree.Get() : nullptr;
						FName BestBtn = NAME_None;
						bool bBestContainsCenter = false;
						int32 BestZ = TNumericLimits<int32>::Lowest();
						double BestOverlap = 0.0;
						for (const FUIForgeCanvasElementRect& R : Self->LastCanvasRects)
						{
							if (R.ElementName == InspectedElem) { continue; }
							bool bIsHostControl = R.bIsButton;
							if (!bIsHostControl && IsValid(LiveTree))
							{
								if (const UWidget* HostW = LiveTree->FindWidget(R.ElementName))
								{
									bIsHostControl = HostW->IsA<UCheckBox>();
								}
							}
							if (!bIsHostControl) { continue; }
							const FVector2D RMax = R.TopLeft + R.Size;
							const bool bContainsCenter = (SelCenter.X >= R.TopLeft.X && SelCenter.X <= RMax.X && SelCenter.Y >= R.TopLeft.Y && SelCenter.Y <= RMax.Y);
							const double OX = FMath::Max(0.0, FMath::Min(SelMax.X, RMax.X) - FMath::Max(SelRect->TopLeft.X, R.TopLeft.X));
							const double OY = FMath::Max(0.0, FMath::Min(SelMax.Y, RMax.Y) - FMath::Max(SelRect->TopLeft.Y, R.TopLeft.Y));
							const double Overlap = OX * OY;
							if (Overlap <= 1.0 && !bContainsCenter) { continue; }
							const bool bBetter = BestBtn.IsNone()
								|| (bContainsCenter && !bBestContainsCenter)
								|| (bContainsCenter && bBestContainsCenter && (R.ZOrder > BestZ || (R.ZOrder == BestZ && Overlap > BestOverlap)))
								|| (!bContainsCenter && !bBestContainsCenter && Overlap > BestOverlap);
							if (bBetter)
							{
								BestBtn = R.ElementName;
								bBestContainsCenter = bContainsCenter;
								BestZ = R.ZOrder;
								BestOverlap = Overlap;
							}
						}
						if (BestBtn.IsNone())
						{
							Self->ShowStudioToast(FText::Format(LOCTEXT("AutoLinkNoneFound", "No button found underneath '{0}'."), FText::FromName(InspectedElem)), false);
							return FReply::Handled();
						}
						FScopedTransaction Tx(LOCTEXT("AutoLinkDecalTx", "UI Forge: Auto-Link Button Decal"));
						Self->PreviewTheme->Modify();
						if (FUIForgeElementStyle* St = Self->EnsureSelectedStyleMutable())
						{
							St->FollowButtonElement = BestBtn;
							St->bClickThrough = true;
							Self->NotifyThemeEdited(false);
							Self->RebuildSelectedElementInspector();
							Self->ShowStudioToast(FText::Format(LOCTEXT("AutoLinkOK", "Linked '{0}' as decal on '{1}'."), FText::FromName(InspectedElem), FText::FromName(BestBtn)), true);
						}
						else
						{
							Tx.Cancel();
						}
						return FReply::Handled();
					}),
					TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
					FMargin(6.0f, 2.0f), 8,
					LOCTEXT("AutoLinkDecalTip", "Automatically detect the button directly underneath this icon/text and link it as a click-through Button Decal."))
			]
		]
		// Row 5: Anchor Preset Override
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
			[
				SNew(SCheckBox)
				.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
				.IsChecked(bCurOverrideAnchor ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
				.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState NewState)
				{
					auto Self = WeakSelf.Pin();
					if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
					FScopedTransaction Tx(LOCTEXT("ToggleAnchorOverrideTx", "UI Forge: Toggle Anchor Override"));
					Self->PreviewTheme->Modify();
					if (auto* S = Self->EnsureSelectedStyleMutable())
					{
						const bool bEnableAnchor = (NewState == ECheckBoxState::Checked);
						S->bOverrideAnchor = bEnableAnchor;
						if (bEnableAnchor)
						{
							if (S->AnchorPreset == EUIForgeAnchorPreset::StretchFill)
							{
								S->PositionOffset = FVector2D::ZeroVector;
							}
							else if (IsValid(Self->PreviewWidget) && IsValid(Self->PreviewWidget->WidgetTree))
							{
								UWidget* TargetW = Self->PreviewWidget->WidgetTree->FindWidget(Self->SelectedElementName);
								USizeBox* ParentSB = nullptr;
								UWidget* TransformTarget = IsValid(TargetW) ? UUIForgeController::ResolveTransformTarget(TargetW, ParentSB) : nullptr;
								const UCanvasPanelSlot* CS = IsValid(TransformTarget) ? Cast<UCanvasPanelSlot>(TransformTarget->Slot) : nullptr;
								if (!CS && IsValid(TargetW)) { CS = Cast<UCanvasPanelSlot>(TargetW->Slot); }
								if (CS)
								{
									const FAnchors CurAnchors = CS->GetAnchors();
									if (CurAnchors.Minimum.Equals(FVector2D::ZeroVector, 0.001f) && CurAnchors.Maximum.Equals(FVector2D(1.0f, 1.0f), 0.001f))
									{
										S->PositionOffset = FVector2D::ZeroVector;
									}
								}
							}
						}
						Self->NotifyThemeEdited(false);
						Self->RebuildSelectedElementInspector();
					}
				})
				[
					SNew(STextBlock).Text(LOCTEXT("AnchorOverrideLbl", "Anchor")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				SNew(SComboBox<TSharedPtr<FString>>)
				.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
				.OptionsSource(&AnchorPresetOptions)
				.OnGenerateWidget_Lambda([](TSharedPtr<FString> Item) -> TSharedRef<SWidget>
				{
					return SNew(SBox).Padding(FMargin(6, 4))
					[
						SNew(STextBlock).Text(FText::FromString(Item.IsValid() ? *Item : TEXT(""))).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
					];
				})
				.OnSelectionChanged_Lambda([WeakSelf](TSharedPtr<FString> Item, ESelectInfo::Type SelectInfo)
				{
					auto Self = WeakSelf.Pin();
					if (!Self.IsValid() || !Item.IsValid() || SelectInfo == ESelectInfo::Direct || !Self->CanEditPreviewTheme()) { return; }
					if (const EUIForgeAnchorPreset* Found = Self->AnchorPresetLabelMap.Find(*Item))
					{
						FScopedTransaction Tx(LOCTEXT("EditAnchorPresetTx", "UI Forge: Change Anchor Preset"));
						Self->PreviewTheme->Modify();
						if (auto* S = Self->EnsureSelectedStyleMutable())
						{
							if (*Found == EUIForgeAnchorPreset::StretchFill)
							{
								S->PositionOffset = FVector2D::ZeroVector;
							}
							else
							{
								// Compensate PositionOffset so the widget stays visually pinned on screen when switching anchor corners.
								const FUIForgeCanvasElementRect* FoundRect = nullptr;
								for (const FUIForgeCanvasElementRect& R : Self->LastCanvasRects)
								{
									if (R.ElementName == Self->SelectedElementName) { FoundRect = &R; break; }
								}
								if (FoundRect && IsValid(Self->PreviewWidget) && IsValid(Self->PreviewWidget->WidgetTree))
								{
									UWidget* TargetW = Self->PreviewWidget->WidgetTree->FindWidget(Self->SelectedElementName);
									USizeBox* ParentSB = nullptr;
									UWidget* TransformTarget = IsValid(TargetW) ? UUIForgeController::ResolveTransformTarget(TargetW, ParentSB) : nullptr;
									const UCanvasPanelSlot* CS = IsValid(TransformTarget) ? Cast<UCanvasPanelSlot>(TransformTarget->Slot) : nullptr;
									if (!CS && IsValid(TargetW)) { CS = Cast<UCanvasPanelSlot>(TargetW->Slot); }
									if (CS)
									{
										const FAnchors CurAnchors = CS->GetAnchors();
										const bool bIsFullStretch = CurAnchors.Minimum.Equals(FVector2D::ZeroVector, 0.001f) && CurAnchors.Maximum.Equals(FVector2D(1.0f, 1.0f), 0.001f);
										const FVector2D BaseCanvasPos = bIsFullStretch ? FVector2D::ZeroVector : (CS->GetPosition() - S->PositionOffset);
										S->PositionOffset = FUIForgePresetCatalog::ComputeCompensatedAnchorOffset(
											Self->ActiveCanvasDims,
											FoundRect->TopLeft,
											FoundRect->Size,
											*Found,
											BaseCanvasPos);
									}
								}
							}
							S->bOverrideAnchor = true;
							S->AnchorPreset = *Found;
							Self->NotifyThemeEdited(false);
							Self->RebuildSelectedElementInspector();
						}
					}
				})
				.Content()
				[
					SNew(STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					.Text_Lambda([WeakSelf]()
					{
						auto Self = WeakSelf.Pin();
						if (!Self.IsValid()) { return FText::FromString(TEXT("Top Left")); }
						const FUIForgeElementStyle* S = Self->GetSelectedStyle();
						const EUIForgeAnchorPreset Cur = S ? S->AnchorPreset : EUIForgeAnchorPreset::TopLeft;
						for (const TPair<FString, EUIForgeAnchorPreset>& P : Self->AnchorPresetLabelMap)
						{
							if (P.Value == Cur) { return FText::FromString(P.Key); }
						}
						return FText::FromString(TEXT("Top Left"));
					})
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("LayerOrderLbl", "LAYER ORDER"))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 3, 0)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("LayerSendToBack", "<< Back"),
					FUIForgeStyle::DefaultButtonStyle(),
					FUIForgeStyle::TextPrimary(),
					FOnClicked::CreateLambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->ApplyLayerOrderDelta(-2); } return FReply::Handled(); }),
					TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
					FMargin(6.0f, 3.0f), 9,
					LOCTEXT("LayerToBackTip", "Send element behind all other elements (MinZ - 1)."))
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("LayerStepBack", "< Back"),
					FUIForgeStyle::DefaultButtonStyle(),
					FUIForgeStyle::TextPrimary(),
					FOnClicked::CreateLambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->ApplyLayerOrderDelta(-1); } return FReply::Handled(); }),
					TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
					FMargin(6.0f, 3.0f), 9,
					LOCTEXT("LayerStepBackTip", "Move element backward one layer (Z - 1)."))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(2, 0)
			[
				FUIForgeStyle::MakeBadgePill(
					FText::Format(LOCTEXT("LayerPillFmt", "Layer {0}"), FText::AsNumber(CurZ)),
					FUIForgeStyle::AccentCyan() * FLinearColor(1, 1, 1, 0.16f),
					FUIForgeStyle::AccentCyan(),
					FUIForgeStyle::AccentCyan() * FLinearColor(1, 1, 1, 0.45f),
					9)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0, 3, 0)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("LayerStepFront", "Front >"),
					FUIForgeStyle::DefaultButtonStyle(),
					FUIForgeStyle::TextPrimary(),
					FOnClicked::CreateLambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->ApplyLayerOrderDelta(1); } return FReply::Handled(); }),
					TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
					FMargin(6.0f, 3.0f), 9,
					LOCTEXT("LayerStepFrontTip", "Move element forward one layer (Z + 1)."))
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("LayerBringToFront", "Front >>"),
					FUIForgeStyle::DefaultButtonStyle(),
					FUIForgeStyle::TextPrimary(),
					FOnClicked::CreateLambda([WeakSelf]() { if (auto S = WeakSelf.Pin()) { S->ApplyLayerOrderDelta(2); } return FReply::Handled(); }),
					TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
					FMargin(6.0f, 3.0f), 9,
					LOCTEXT("LayerToFrontTip", "Bring element in front of all other elements (MaxZ + 1)."))
			]
		];

	SelectedElementCardsContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
	[
		FUIForgeStyle::MakeCard(MoveResizeBody, FMargin(12, 10))
	];

}

void SUIForgeThemePreviewTab::BuildInspectorFXLayersSection(
	const TWeakPtr<SUIForgeThemePreviewTab>& WeakSelf,
	const FUIForgeElementStyle* Style)
{
	// 5. MOTION FX LAYERS Card (pure motion only — !bIsOverlayEffect)
	int32 MotionLayerCount = 0;
	int32 OverlayLayerCount = 0;
	if (Style)
	{
		for (const FUIForgeFXLayer& L : Style->FXLayers)
		{
			if (L.bIsOverlayEffect) { OverlayLayerCount++; }
			else { MotionLayerCount++; }
		}
	}

	TSharedRef<SVerticalBox> FXCardBody = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeSectionTitle(
						FText::Format(LOCTEXT("FXLayersTitleFmt", "MOTION FX LAYERS ({0})"), FText::AsNumber(MotionLayerCount)),
						FUIForgeStyle::AccentCyan(), 11)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
				[
					FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoMotionFX", "MOTION FX LAYERS: Stackable motion-only animations (pulse, shake, bounce, wiggle, breathing) that run smoothly at runtime without changing your sprites. Use Ask Agent + to add custom recipes and Save/Load Pack to share."))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("AskAgentMotionBtn", "Ask Agent +"),
					FUIForgeStyle::AmberButtonStyle(),
					FUIForgeStyle::TextOnAccent(),
					FOnClicked::CreateLambda([WeakSelf]()
					{
						if (auto S = WeakSelf.Pin()) { S->OpenAskAgentMotionModal(); }
						return FReply::Handled();
					}),
					true, FMargin(9.0f, 3.0f), 9,
					LOCTEXT("AskAgentMotionTip", "Ask an AI agent for more custom animations (online queue or copy prompt + paste JSON)."))
			]
		];

	TSharedRef<SWrapBox> AddLayerWrap = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(5, 5));
	for (const FUIForgeFXLayerPreset& FP : FUIForgePresetCatalog::GetFXLayerPresets())
	{
		AddLayerWrap->AddSlot()
		[
			FUIForgeStyle::MakeActionButton(
				FText::Format(LOCTEXT("AddFXPresetFmt", "+ {0}"), FP.DisplayName),
				FUIForgeStyle::DefaultButtonStyle(),
				FUIForgeStyle::AccentCyan(),
				FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleAddFXLayerPreset, FP.PresetId),
				TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
				FMargin(8, 4), 9, FP.Description)
		];
	}
	FXCardBody->AddSlot().AutoHeight().Padding(0, 0, 0, 8) [ AddLayerWrap ];

	// Custom Agent Motion Presets shelf (always visible so users can export/import packs even when empty)
	{
		const FText MotionFileTip = FText::Format(
			LOCTEXT("CustomMotionSavedTipFmt", "Persisted automatically at:\n{0}"),
			FText::FromString(FUIForgePresetCatalog::GetCustomMotionPresetsFilePath()));

		TSharedRef<SWrapBox> CustomMotionBar = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(5, 3));
		CustomMotionBar->AddSlot().VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(FText::Format(LOCTEXT("CustomMotionHdrFmt", "CUSTOM PRESETS ({0})"), FText::AsNumber(CustomMotionPresets.Num())))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
			.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
		];
		CustomMotionBar->AddSlot().VAlign(VAlign_Center)
		[
			SNew(SBox)
			.ToolTipText(MotionFileTip)
			[
				FUIForgeStyle::MakeBadgePill(
					LOCTEXT("CustomMotionSavedBadge", "Saved ✓"),
					FUIForgeStyle::StatusGreen() * FLinearColor(1.0f, 1.0f, 1.0f, 0.20f),
					FUIForgeStyle::StatusGreen(),
					FUIForgeStyle::StatusGreen() * FLinearColor(1.0f, 1.0f, 1.0f, 0.55f),
					8)
			]
		];
		CustomMotionBar->AddSlot().VAlign(VAlign_Center)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("SaveMotionPackBtn", "Save Pack…"),
				FUIForgeStyle::DefaultButtonStyle(),
				FUIForgeStyle::TextPrimary(),
				FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleSaveMotionPackClicked),
				CustomMotionPresets.Num() > 0, FMargin(6, 2), 9,
				LOCTEXT("SaveMotionPackTip", "Export all custom motion presets to a shareable .json pack file."))
		];
		CustomMotionBar->AddSlot().VAlign(VAlign_Center)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("LoadMotionPackBtn", "Load Pack…"),
				FUIForgeStyle::DefaultButtonStyle(),
				FUIForgeStyle::AccentCyan(),
				FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleLoadMotionPackClicked),
				true, FMargin(6, 2), 9,
				LOCTEXT("LoadMotionPackTip", "Import custom motion presets from a .json pack file (max 1 MiB)."))
		];
		if (CustomMotionPresets.Num() > 0)
		{
			CustomMotionBar->AddSlot().VAlign(VAlign_Center)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("ClearCustomMotionBtn", "Clear All"),
					FUIForgeStyle::GhostButtonStyle(),
					FUIForgeStyle::StatusDanger(),
					FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleClearCustomMotionPresetsClicked),
					true, FMargin(6, 2), 9,
					LOCTEXT("ClearCustomMotionTip", "Delete all saved custom motion presets."))
			];
		}

		FXCardBody->AddSlot().AutoHeight().Padding(0, 2, 0, 4) [ CustomMotionBar ];

		if (CustomMotionPresets.Num() > 0)
		{
			TSharedRef<SWrapBox> CustomWrap = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(5, 4));
			for (const FUIForgeCustomMotionRecipe& Recipe : CustomMotionPresets)
			{
				const FText Tip = FText::FromString(FString::Printf(TEXT("%s\nPrompt: %s"), *Recipe.Description, *Recipe.Prompt));
				CustomWrap->AddSlot()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()
					[
						FUIForgeStyle::MakeActionButton(
							FText::FromString(FString::Printf(TEXT("+ %s"), *Recipe.DisplayName)),
							FUIForgeStyle::AmberButtonStyle(),
							FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleApplyCustomMotionPreset, Recipe.PresetId),
							TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
							FMargin(7, 3), 9, Tip)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("DelCustomMotionX", "×"),
							FUIForgeStyle::DangerButtonStyle(),
							FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleDeleteCustomMotionPreset, Recipe.PresetId),
							true, FMargin(5, 3), 9,
							LOCTEXT("DelCustomMotionTip", "Delete this custom agent motion preset."))
					]
				];
			}
			FXCardBody->AddSlot().AutoHeight().Padding(0, 0, 0, 8) [ CustomWrap ];
		}
	}

	if (Style && MotionLayerCount > 0)
	{
		for (int32 LayerIdx = 0; LayerIdx < Style->FXLayers.Num(); ++LayerIdx)
		{
			const FUIForgeFXLayer& Layer = Style->FXLayers[LayerIdx];
			if (Layer.bIsOverlayEffect) { continue; }
			int32 PrevMotionIdx = INDEX_NONE;
			for (int32 ScanIdx = LayerIdx - 1; ScanIdx >= 0; --ScanIdx)
			{
				if (!Style->FXLayers[ScanIdx].bIsOverlayEffect)
				{
					PrevMotionIdx = ScanIdx;
					break;
				}
			}
			int32 NextMotionIdx = INDEX_NONE;
			for (int32 ScanIdx = LayerIdx + 1; ScanIdx < Style->FXLayers.Num(); ++ScanIdx)
			{
				if (!Style->FXLayers[ScanIdx].bIsOverlayEffect)
				{
					NextMotionIdx = ScanIdx;
					break;
				}
			}
			FXCardBody->AddSlot().AutoHeight().Padding(0, 3)
			[
				SNew(SBorder)
				.BorderImage(FUIForgeStyle::DarkWellBrush())
				.Padding(FMargin(10, 7))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 7, 0)
						[
							SNew(SCheckBox)
							.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
							.IsChecked(Layer.bEnabled ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
							.OnCheckStateChanged_Lambda([WeakSelf, LayerIdx](ECheckBoxState NewState)
							{
								const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
								if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
								FScopedTransaction Tx(LOCTEXT("ToggleFX", "UI Forge: Toggle FX Layer"));
								Self->PreviewTheme->Modify();
								if (auto* S = Self->GetSelectedStyleMutable(); S && S->FXLayers.IsValidIndex(LayerIdx))
								{
									S->FXLayers[LayerIdx].bEnabled = (NewState == ECheckBoxState::Checked);
									Self->NotifyThemeEdited(false);
								}
							})
						]
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(FText::FromString(FString::Printf(
								TEXT("%s  [%s]"),
								*Layer.LayerName.ToString(),
								StaticEnum<EUIForgeFXLayerType>()
									? *StaticEnum<EUIForgeFXLayerType>()->GetDisplayNameTextByValue(static_cast<int64>(Layer.LayerType)).ToString()
									: *FUIForgePresetCatalog::FXLayerTypeToString(Layer.LayerType))))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
							.ColorAndOpacity(FSlateColor(Layer.bEnabled ? FUIForgeStyle::TextPrimary() : FUIForgeStyle::TextMuted()))
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0)
						[
							FUIForgeStyle::MakeActionButton(
								FText::FromString(Layer.BlendMode == EUIForgeFXBlendMode::Additive ? TEXT("ADD") : TEXT("ALPHA")),
								FUIForgeStyle::GhostButtonStyle(),
								FUIForgeStyle::AccentAmber(),
								FOnClicked::CreateLambda([WeakSelf, LayerIdx]()
								{
									const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
									if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return FReply::Handled(); }
									FScopedTransaction Tx(LOCTEXT("FlipBlendFX", "UI Forge: Flip FX Blend Mode"));
									Self->PreviewTheme->Modify();
									if (auto* S = Self->GetSelectedStyleMutable(); S && S->FXLayers.IsValidIndex(LayerIdx))
									{
										S->FXLayers[LayerIdx].BlendMode = (S->FXLayers[LayerIdx].BlendMode == EUIForgeFXBlendMode::Additive)
											? EUIForgeFXBlendMode::Translucent : EUIForgeFXBlendMode::Additive;
										Self->NotifyThemeEdited(false);
										Self->RebuildSelectedElementInspector();
									}
									return FReply::Handled();
								}), TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }), FMargin(6, 3), 9)
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(1, 0)
						[
							FUIForgeStyle::MakeActionButton(LOCTEXT("MoveUpFX", "↑"), FUIForgeStyle::GhostButtonStyle(), FUIForgeStyle::TextMuted(),
								FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleMoveFXLayer, LayerIdx, (PrevMotionIdx != INDEX_NONE) ? (PrevMotionIdx - LayerIdx) : 0),
								PrevMotionIdx != INDEX_NONE && !bShowBeforeSnapshot, FMargin(6, 2), 10)
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(1, 0)
						[
							FUIForgeStyle::MakeActionButton(LOCTEXT("MoveDnFX", "↓"), FUIForgeStyle::GhostButtonStyle(), FUIForgeStyle::TextMuted(),
								FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleMoveFXLayer, LayerIdx, (NextMotionIdx != INDEX_NONE) ? (NextMotionIdx - LayerIdx) : 0),
								NextMotionIdx != INDEX_NONE && !bShowBeforeSnapshot, FMargin(6, 2), 10)
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0)
						[
							FUIForgeStyle::MakeActionButton(LOCTEXT("DelFX", "×"), FUIForgeStyle::DangerButtonStyle(), FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleDeleteFXLayer, LayerIdx), !bShowBeforeSnapshot, FMargin(7, 2), 10)
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,4,0) [ SNew(STextBlock).Text(LOCTEXT("OpLbl", "Op")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ]
						+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0,0,8,0)
						[
							SNew(SBox).MinDesiredHeight(26.0f)
							[
								SNew(SSpinBox<float>).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10)).MinValue(0.0f).MaxValue(1.0f).Delta(0.05f).Value(Layer.Opacity)
								.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
								.OnBeginSliderMovement_Lambda([WeakSelf]()
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
									Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("FXOp", "UI Forge: FX Opacity"));
									Self->PreviewTheme->Modify();
								})
								.OnValueChanged_Lambda([WeakSelf, LayerIdx](float V)
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { return; }
									if (!Self->PendingEditTx.IsValid())
									{
										Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("FXOp", "UI Forge: FX Opacity"));
										Self->PreviewTheme->Modify();
									}
									if (auto* S = Self->GetSelectedStyleMutable(); S && S->FXLayers.IsValidIndex(LayerIdx)) { S->FXLayers[LayerIdx].Opacity = FMath::Clamp(V,0.0f,1.0f); Self->ApplyLivePreviewEdit(); }
								})
								.OnEndSliderMovement_Lambda([WeakSelf](float)
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid()) { return; }
									Self->PendingEditTx.Reset();
									if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); }
								})
								.OnValueCommitted_Lambda([WeakSelf, LayerIdx](float V, ETextCommit::Type CommitType)
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid()) { return; }
									if (CommitType == ETextCommit::OnCleared || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { Self->PendingEditTx.Reset(); return; }
									if (!Self->PendingEditTx.IsValid())
									{
										Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("FXOp", "UI Forge: FX Opacity"));
										Self->PreviewTheme->Modify();
									}
									if (auto* S = Self->GetSelectedStyleMutable(); S && S->FXLayers.IsValidIndex(LayerIdx)) { S->FXLayers[LayerIdx].Opacity = FMath::Clamp(V,0.0f,1.0f); Self->NotifyThemeEdited(false); }
									Self->PendingEditTx.Reset();
								})
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,4,0) [ SNew(STextBlock).Text(LOCTEXT("SpdLbl", "Spd")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ]
						+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0,0,8,0)
						[
							SNew(SBox).MinDesiredHeight(26.0f)
							[
								SNew(SSpinBox<float>).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10)).MinValue(0.0f).MaxValue(8.0f).Delta(0.1f).Value(Layer.Speed)
								.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
								.OnBeginSliderMovement_Lambda([WeakSelf]()
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
									Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("FXSpd", "UI Forge: FX Speed"));
									Self->PreviewTheme->Modify();
								})
								.OnValueChanged_Lambda([WeakSelf, LayerIdx](float V)
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { return; }
									if (!Self->PendingEditTx.IsValid())
									{
										Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("FXSpd", "UI Forge: FX Speed"));
										Self->PreviewTheme->Modify();
									}
									if (auto* S = Self->GetSelectedStyleMutable(); S && S->FXLayers.IsValidIndex(LayerIdx)) { S->FXLayers[LayerIdx].Speed = FMath::Clamp(V,0.0f,8.0f); Self->ApplyLivePreviewEdit(); }
								})
								.OnEndSliderMovement_Lambda([WeakSelf](float)
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid()) { return; }
									Self->PendingEditTx.Reset();
									if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); }
								})
								.OnValueCommitted_Lambda([WeakSelf, LayerIdx](float V, ETextCommit::Type CommitType)
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid()) { return; }
									if (CommitType == ETextCommit::OnCleared || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { Self->PendingEditTx.Reset(); return; }
									if (!Self->PendingEditTx.IsValid())
									{
										Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("FXSpd", "UI Forge: FX Speed"));
										Self->PreviewTheme->Modify();
									}
									if (auto* S = Self->GetSelectedStyleMutable(); S && S->FXLayers.IsValidIndex(LayerIdx)) { S->FXLayers[LayerIdx].Speed = FMath::Clamp(V,0.0f,8.0f); Self->NotifyThemeEdited(false); }
									Self->PendingEditTx.Reset();
								})
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,4,0) [ SNew(STextBlock).Text(LOCTEXT("IntLbl", "Int")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ]
						+ SHorizontalBox::Slot().FillWidth(1.0f)
						[
							SNew(SBox).MinDesiredHeight(26.0f)
							[
								SNew(SSpinBox<float>).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10)).MinValue(0.0f).MaxValue(5.0f).Delta(0.1f).Value(Layer.Intensity)
								.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
								.OnBeginSliderMovement_Lambda([WeakSelf]()
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
									Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("FXInt", "UI Forge: FX Intensity"));
									Self->PreviewTheme->Modify();
								})
								.OnValueChanged_Lambda([WeakSelf, LayerIdx](float V)
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { return; }
									if (!Self->PendingEditTx.IsValid())
									{
										Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("FXInt", "UI Forge: FX Intensity"));
										Self->PreviewTheme->Modify();
									}
									if (auto* S = Self->GetSelectedStyleMutable(); S && S->FXLayers.IsValidIndex(LayerIdx)) { S->FXLayers[LayerIdx].Intensity = FMath::Clamp(V,0.0f,5.0f); Self->ApplyLivePreviewEdit(); }
								})
								.OnEndSliderMovement_Lambda([WeakSelf](float)
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid()) { return; }
									Self->PendingEditTx.Reset();
									if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); }
								})
								.OnValueCommitted_Lambda([WeakSelf, LayerIdx](float V, ETextCommit::Type CommitType)
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid()) { return; }
									if (CommitType == ETextCommit::OnCleared || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { Self->PendingEditTx.Reset(); return; }
									if (!Self->PendingEditTx.IsValid())
									{
										Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("FXInt", "UI Forge: FX Intensity"));
										Self->PreviewTheme->Modify();
									}
									if (auto* S = Self->GetSelectedStyleMutable(); S && S->FXLayers.IsValidIndex(LayerIdx)) { S->FXLayers[LayerIdx].Intensity = FMath::Clamp(V,0.0f,5.0f); Self->NotifyThemeEdited(false); }
									Self->PendingEditTx.Reset();
								})
							]
						]
					]
				]
			];
		}
	}

	SelectedElementCardsContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
	[
		FUIForgeStyle::MakeCard(FXCardBody, FMargin(12, 10))
	];

	// 5b. OVERLAY & AURA FX Card (size-adaptive shader overlays around/over ANY widget including UTextBlock!)
	{
		TSharedRef<SVerticalBox> OverlayCardBody = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 2)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						FUIForgeStyle::MakeSectionTitle(
							FText::Format(LOCTEXT("OverlayFXTitleFmt", "OVERLAY & AURA FX ({0})"), FText::AsNumber(OverlayLayerCount)),
							FUIForgeStyle::AccentSecondary(), 11)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
					[
						FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoOverlayFX", "OVERLAY & AURA FX: Size-adaptive visual layers (glow aura, rays, snow, shine sweeps, rings) drawn around any widget independently of its button sprites. Use Ask Agent + for custom effects and Save/Load Pack to reuse across projects."))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeActionButton(
						LOCTEXT("AskAgentOverlayBtn", "Ask Agent +"),
						FUIForgeStyle::AmberButtonStyle(),
						FUIForgeStyle::TextOnAccent(),
						FOnClicked::CreateLambda([WeakSelf]()
						{
							if (auto S = WeakSelf.Pin()) { S->OpenAskAgentOverlayModal(); }
							return FReply::Handled();
						}),
						true, FMargin(9.0f, 3.0f), 9,
						LOCTEXT("AskAgentOverlayTip", "Ask an AI agent for custom Overlay & Aura presets (instant local, online queue, or copy prompt + paste JSON)."))
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("OverlayFXSubtitle", "Size-adaptive aura, rays, snow & sweeps — scales cleanly to any widget."))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
				.AutoWrapText(true)
			];

		TSharedRef<SWrapBox> OverlayPresetsWrap = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(5, 5));
		for (const FUIForgeOverlayPresetInfo& OP : FUIForgePresetCatalog::GetOverlayFXPresets())
		{
			OverlayPresetsWrap->AddSlot()
			[
				FUIForgeStyle::MakeActionButton(
					FText::FromString(FString::Printf(TEXT("+ %s"), *OP.DisplayName)),
					FUIForgeStyle::DefaultButtonStyle(),
					FUIForgeStyle::AccentSecondary(),
					FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleAddOverlayFXPreset, OP.PresetId),
					TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
					FMargin(8, 4), 9, FText::FromString(OP.Description))
			];
		}
		OverlayCardBody->AddSlot().AutoHeight().Padding(0, 0, 0, 8) [ OverlayPresetsWrap ];

		// Custom Overlay & Aura Presets shelf (always visible so users can export/import packs even when empty)
		{
			const FText OverlayFileTip = FText::Format(
				LOCTEXT("CustomOverlaySavedTipFmt", "Persisted automatically at:\n{0}"),
				FText::FromString(FUIForgePresetCatalog::GetCustomOverlayPresetsFilePath()));

			TSharedRef<SWrapBox> CustomOverlayBar = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(5, 3));
			CustomOverlayBar->AddSlot().VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(FText::Format(LOCTEXT("CustomOverlayHdrFmt", "CUSTOM OVERLAY PRESETS ({0})"), FText::AsNumber(CustomOverlayPresets.Num())))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
			];
			CustomOverlayBar->AddSlot().VAlign(VAlign_Center)
			[
				SNew(SBox)
				.ToolTipText(OverlayFileTip)
				[
					FUIForgeStyle::MakeBadgePill(
						LOCTEXT("CustomOverlaySavedBadge", "Saved ✓"),
						FUIForgeStyle::StatusGreen() * FLinearColor(1.0f, 1.0f, 1.0f, 0.20f),
						FUIForgeStyle::StatusGreen(),
						FUIForgeStyle::StatusGreen() * FLinearColor(1.0f, 1.0f, 1.0f, 0.55f),
						8)
				]
			];
			CustomOverlayBar->AddSlot().VAlign(VAlign_Center)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("SaveOverlayPackBtn", "Save Pack…"),
					FUIForgeStyle::DefaultButtonStyle(),
					FUIForgeStyle::TextPrimary(),
					FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleSaveOverlayPackClicked),
					CustomOverlayPresets.Num() > 0, FMargin(6, 2), 9,
					LOCTEXT("SaveOverlayPackTip", "Export all custom overlay & aura presets to a shareable .json pack file."))
			];
			CustomOverlayBar->AddSlot().VAlign(VAlign_Center)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("LoadOverlayPackBtn", "Load Pack…"),
					FUIForgeStyle::DefaultButtonStyle(),
					FUIForgeStyle::AccentCyan(),
					FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleLoadOverlayPackClicked),
					true, FMargin(6, 2), 9,
					LOCTEXT("LoadOverlayPackTip", "Import custom overlay & aura presets from a .json pack file (max 1 MiB)."))
			];
			if (CustomOverlayPresets.Num() > 0)
			{
				CustomOverlayBar->AddSlot().VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeActionButton(
						LOCTEXT("ClearCustomOverlayBtn", "Clear All"),
						FUIForgeStyle::GhostButtonStyle(),
						FUIForgeStyle::StatusDanger(),
						FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleClearCustomOverlayPresetsClicked),
						true, FMargin(6, 2), 9,
						LOCTEXT("ClearCustomOverlayTip", "Delete all saved custom overlay & aura presets."))
				];
			}

			OverlayCardBody->AddSlot().AutoHeight().Padding(0, 2, 0, 4) [ CustomOverlayBar ];

			if (CustomOverlayPresets.Num() > 0)
			{
				TSharedRef<SWrapBox> CustomOverlayWrap = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(5, 4));
				for (const FUIForgeCustomOverlayPreset& Preset : CustomOverlayPresets)
				{
					const FText Tip = FText::FromString(FString::Printf(TEXT("%s\nMaterial: %s\nPrompt: %s"), *Preset.Description, *Preset.MaterialPath, *Preset.Prompt));
					CustomOverlayWrap->AddSlot()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()
						[
							FUIForgeStyle::MakeActionButton(
								FText::FromString(FString::Printf(TEXT("+ %s"), *Preset.DisplayName)),
								FUIForgeStyle::AmberButtonStyle(),
								FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleApplyCustomOverlayPreset, Preset.PresetId),
								TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
								FMargin(7, 3), 9, Tip)
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("DelCustomOverlayX", "×"),
								FUIForgeStyle::DangerButtonStyle(),
								FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleDeleteCustomOverlayPreset, Preset.PresetId),
								true, FMargin(5, 3), 9,
								LOCTEXT("DelCustomOverlayTip", "Delete this custom overlay preset."))
						]
					];
				}
				OverlayCardBody->AddSlot().AutoHeight().Padding(0, 0, 0, 8) [ CustomOverlayWrap ];
			}
		}

		const FName PinnedElem = SelectedElementName;
		auto MakeOverlaySlider = [WeakSelf, PinnedElem](
			FName PinnedLayerName,
			const FText& Label,
			float MinV,
			float MaxV,
			float Delta,
			const FText& TxLabel,
			TFunction<float(const FUIForgeFXLayer&)> Getter,
			TFunction<void(FUIForgeFXLayer&, float)> Setter,
			const FText& ToolTipText = FText::GetEmpty(),
			TOptional<float> ValueMinOverride = TOptional<float>(),
			TOptional<float> ValueMaxOverride = TOptional<float>()) -> TSharedRef<SWidget>
		{
			const float ClampMin = ValueMinOverride.Get(MinV);
			const float ClampMax = ValueMaxOverride.Get(MaxV);
			TSharedRef<TFunction<float(const FUIForgeFXLayer&)>> SharedGet = MakeShared<TFunction<float(const FUIForgeFXLayer&)>>(MoveTemp(Getter));
			TSharedRef<TFunction<void(FUIForgeFXLayer&, float)>> SharedSet = MakeShared<TFunction<void(FUIForgeFXLayer&, float)>>(MoveTemp(Setter));
			return SNew(SHorizontalBox)
				.ToolTipText(ToolTipText)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 5, 0)
				[
					SNew(SBox).WidthOverride(48.0f)
					[
						SNew(STextBlock)
						.Text(Label)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0, 0, 5, 0)
				[
					SNew(SSlider)
					.MinValue(MinV).MaxValue(MaxV).StepSize(Delta)
					.IsEnabled_Lambda([WeakSelf, PinnedElem, PinnedLayerName]()
					{
						auto Self = WeakSelf.Pin();
						if (!Self.IsValid() || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem) { return false; }
						return SUIForgeStudioPrivate::FindOverlayLayerIndexByName(Self->GetSelectedStyle(), PinnedLayerName) != INDEX_NONE;
					})
					.Value_Lambda([WeakSelf, PinnedElem, PinnedLayerName, SharedGet, MinV, MaxV]()
					{
						auto Self = WeakSelf.Pin();
						const FUIForgeElementStyle* S = (Self.IsValid() && IsValid(Self->PreviewTheme)) ? Self->PreviewTheme->FindElementStyle(PinnedElem) : nullptr;
						const int32 Idx = SUIForgeStudioPrivate::FindOverlayLayerIndexByName(S, PinnedLayerName);
						return (S && S->FXLayers.IsValidIndex(Idx)) ? FMath::Clamp((*SharedGet)(S->FXLayers[Idx]), MinV, MaxV) : 0.0f;
					})
					.OnMouseCaptureBegin_Lambda([WeakSelf, PinnedElem, PinnedLayerName, TxLabel]()
					{
						auto Self = WeakSelf.Pin();
						if (!Self.IsValid() || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem) { return; }
						if (SUIForgeStudioPrivate::FindOverlayLayerIndexByName(Self->GetSelectedStyle(), PinnedLayerName) == INDEX_NONE) { return; }
						Self->PendingLayoutTx = MakeUnique<FScopedTransaction>(TxLabel);
						Self->PreviewTheme->Modify();
					})
					.OnValueChanged_Lambda([WeakSelf, PinnedElem, PinnedLayerName, SharedSet, TxLabel, ClampMin, ClampMax](float V)
					{
						auto Self = WeakSelf.Pin();
						if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem) { return; }
						if (auto* S = Self->GetSelectedStyleMutable())
						{
							const int32 Idx = SUIForgeStudioPrivate::FindOverlayLayerIndexByName(S, PinnedLayerName);
							if (S->FXLayers.IsValidIndex(Idx))
							{
								if (!Self->PendingLayoutTx.IsValid())
								{
									Self->PendingLayoutTx = MakeUnique<FScopedTransaction>(TxLabel);
									Self->PreviewTheme->Modify();
								}
								(*SharedSet)(S->FXLayers[Idx], FMath::Clamp(V, ClampMin, ClampMax));
								Self->ApplyLivePreviewEdit();
							}
						}
					})
					.OnMouseCaptureEnd_Lambda([WeakSelf]()
					{
						auto Self = WeakSelf.Pin();
						if (!Self.IsValid()) { return; }
						Self->PendingLayoutTx.Reset();
						if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); }
					})
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(56.0f).MinDesiredHeight(22.0f)
					[
						SNew(SSpinBox<float>)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
						.MinValue(ClampMin).MaxValue(ClampMax)
						.MinSliderValue(MinV).MaxSliderValue(MaxV)
						.Delta(Delta)
						.IsEnabled_Lambda([WeakSelf, PinnedElem, PinnedLayerName]()
						{
							auto Self = WeakSelf.Pin();
							if (!Self.IsValid() || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem) { return false; }
							return SUIForgeStudioPrivate::FindOverlayLayerIndexByName(Self->GetSelectedStyle(), PinnedLayerName) != INDEX_NONE;
						})
						.Value_Lambda([WeakSelf, PinnedElem, PinnedLayerName, SharedGet]()
						{
							auto Self = WeakSelf.Pin();
							const FUIForgeElementStyle* S = (Self.IsValid() && IsValid(Self->PreviewTheme)) ? Self->PreviewTheme->FindElementStyle(PinnedElem) : nullptr;
							const int32 Idx = SUIForgeStudioPrivate::FindOverlayLayerIndexByName(S, PinnedLayerName);
							return (S && S->FXLayers.IsValidIndex(Idx)) ? (*SharedGet)(S->FXLayers[Idx]) : 0.0f;
						})
						.OnValueChanged_Lambda([WeakSelf, PinnedElem, PinnedLayerName, SharedSet, TxLabel, ClampMin, ClampMax](float V)
						{
							auto Self = WeakSelf.Pin();
							if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem) { return; }
							if (auto* S = Self->GetSelectedStyleMutable())
							{
								const int32 Idx = SUIForgeStudioPrivate::FindOverlayLayerIndexByName(S, PinnedLayerName);
								if (S->FXLayers.IsValidIndex(Idx))
								{
									if (!Self->PendingLayoutTx.IsValid())
									{
										Self->PendingLayoutTx = MakeUnique<FScopedTransaction>(TxLabel);
										Self->PreviewTheme->Modify();
									}
									(*SharedSet)(S->FXLayers[Idx], FMath::Clamp(V, ClampMin, ClampMax));
									Self->ApplyLivePreviewEdit();
								}
							}
						})
						.OnValueCommitted_Lambda([WeakSelf, PinnedElem, PinnedLayerName, SharedSet, TxLabel, ClampMin, ClampMax](float V, ETextCommit::Type CommitType)
						{
							auto Self = WeakSelf.Pin();
							if (!Self.IsValid() || CommitType == ETextCommit::OnCleared || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem) { return; }
							Self->PendingLayoutTx.Reset();
							FScopedTransaction Tx(TxLabel);
							if (auto* S = Self->GetSelectedStyleMutable())
							{
								const int32 Idx = SUIForgeStudioPrivate::FindOverlayLayerIndexByName(S, PinnedLayerName);
								if (S->FXLayers.IsValidIndex(Idx))
								{
									Self->PreviewTheme->Modify();
									(*SharedSet)(S->FXLayers[Idx], FMath::Clamp(V, ClampMin, ClampMax));
									Self->NotifyThemeEdited(false);
									return;
								}
							}
							Tx.Cancel();
						})
					]
				];
		};

		if (Style && OverlayLayerCount > 0)
		{
			for (int32 LayerIdx = 0; LayerIdx < Style->FXLayers.Num(); ++LayerIdx)
			{
				const FUIForgeFXLayer& Layer = Style->FXLayers[LayerIdx];
				if (!Layer.bIsOverlayEffect) { continue; }
				const FName PinnedLayerName = Layer.LayerName;

				OverlayCardBody->AddSlot().AutoHeight().Padding(0, 3)
				[
					SNew(SBorder)
					.BorderImage(FUIForgeStyle::DarkWellBrush())
					.Padding(FMargin(10, 7))
					[
						SNew(SVerticalBox)
						// Row 1: Enable checkbox | LayerName | Color Swatch | × Remove
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 7, 0)
							[
								SNew(SCheckBox)
								.IsEnabled_Lambda([WeakSelf, PinnedElem, PinnedLayerName]()
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid() || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem) { return false; }
									return SUIForgeStudioPrivate::FindOverlayLayerIndexByName(Self->GetSelectedStyle(), PinnedLayerName) != INDEX_NONE;
								})
								.IsChecked(Layer.bEnabled ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
								.OnCheckStateChanged_Lambda([WeakSelf, PinnedElem, PinnedLayerName](ECheckBoxState NewState)
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid() || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem) { return; }
									FScopedTransaction Tx(LOCTEXT("ToggleOverlayFX", "UI Forge: Toggle Overlay FX"));
									if (auto* S = Self->GetSelectedStyleMutable())
									{
										const int32 Idx = SUIForgeStudioPrivate::FindOverlayLayerIndexByName(S, PinnedLayerName);
										if (S->FXLayers.IsValidIndex(Idx))
										{
											Self->PreviewTheme->Modify();
											S->FXLayers[Idx].bEnabled = (NewState == ECheckBoxState::Checked);
											Self->NotifyThemeEdited(false);
											return;
										}
									}
									Tx.Cancel();
								})
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Text(FText::FromName(Layer.LayerName))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
								.ColorAndOpacity(FSlateColor(Layer.bEnabled ? FUIForgeStyle::TextPrimary() : FUIForgeStyle::TextMuted()))
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0)
							[
								SNew(SButton)
								.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
								.ContentPadding(FMargin(2.0f))
								.ToolTipText(LOCTEXT("OverlayColorTip", "Pick overlay aura/effect color."))
								.IsEnabled_Lambda([WeakSelf, PinnedElem, PinnedLayerName]()
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid() || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem) { return false; }
									return SUIForgeStudioPrivate::FindOverlayLayerIndexByName(Self->GetSelectedStyle(), PinnedLayerName) != INDEX_NONE;
								})
								.OnClicked_Lambda([WeakSelf, PinnedElem, PinnedLayerName]()
								{
									if (auto S = WeakSelf.Pin(); S.IsValid() && S->SelectedElementName == PinnedElem)
									{
										const int32 Idx = SUIForgeStudioPrivate::FindOverlayLayerIndexByName(S->GetSelectedStyle(), PinnedLayerName);
										if (Idx != INDEX_NONE)
										{
											S->OpenOverlayColorPicker(Idx);
										}
									}
									return FReply::Handled();
								})
								[
									SNew(SColorBlock)
									.Size(FVector2D(26.0f, 16.0f))
									.ShowBackgroundForAlpha(true)
									.Color_Lambda([WeakSelf, PinnedElem, PinnedLayerName]()
									{
										auto Self = WeakSelf.Pin();
										const FUIForgeElementStyle* S = (Self.IsValid() && IsValid(Self->PreviewTheme)) ? Self->PreviewTheme->FindElementStyle(PinnedElem) : nullptr;
										const int32 Idx = SUIForgeStudioPrivate::FindOverlayLayerIndexByName(S, PinnedLayerName);
										return (S && S->FXLayers.IsValidIndex(Idx)) ? S->FXLayers[Idx].OverlayColor : FLinearColor::White;
									})
								]
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0, 0, 0)
							[
								FUIForgeStyle::MakeActionButton(
									LOCTEXT("SaveOverlayPresetMiniBtn", "Save"),
									FUIForgeStyle::DefaultButtonStyle(),
									FUIForgeStyle::StatusGreen(),
									FOnClicked::CreateLambda([WeakSelf, PinnedElem, PinnedLayerName]()
									{
										auto Self = WeakSelf.Pin();
										if (!Self.IsValid() || Self->SelectedElementName != PinnedElem)
										{
											return FReply::Handled();
										}
										const int32 Idx = SUIForgeStudioPrivate::FindOverlayLayerIndexByName(Self->GetSelectedStyle(), PinnedLayerName);
										if (Idx != INDEX_NONE)
										{
											Self->OpenSaveOverlayPresetModal(Idx);
										}
										return FReply::Handled();
									}),
									TAttribute<bool>::CreateLambda([WeakSelf, PinnedElem, PinnedLayerName]()
									{
										auto Self = WeakSelf.Pin();
										if (!Self.IsValid() || Self->SelectedElementName != PinnedElem) { return false; }
										return SUIForgeStudioPrivate::FindOverlayLayerIndexByName(Self->GetSelectedStyle(), PinnedLayerName) != INDEX_NONE;
									}),
									FMargin(6, 2), 9,
									LOCTEXT("SaveOverlayPresetMiniTip", "Save this overlay layer's live settings as a reusable custom preset."))
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(2, 0, 0, 0)
							[
								FUIForgeStyle::MakeActionButton(
									LOCTEXT("DelOverlayFX", "×"),
									FUIForgeStyle::DangerButtonStyle(),
									FUIForgeStyle::TextOnAccent(),
									FOnClicked::CreateLambda([WeakSelf, PinnedElem, PinnedLayerName]()
									{
										auto Self = WeakSelf.Pin();
										if (!Self.IsValid() || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem)
										{
											return FReply::Handled();
										}
										const int32 Idx = SUIForgeStudioPrivate::FindOverlayLayerIndexByName(Self->GetSelectedStyle(), PinnedLayerName);
										if (Idx != INDEX_NONE)
										{
											return Self->HandleDeleteFXLayer(Idx);
										}
										return FReply::Handled();
									}),
									TAttribute<bool>::CreateLambda([WeakSelf, PinnedElem, PinnedLayerName]()
									{
										auto Self = WeakSelf.Pin();
										if (!Self.IsValid() || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem) { return false; }
										return SUIForgeStudioPrivate::FindOverlayLayerIndexByName(Self->GetSelectedStyle(), PinnedLayerName) != INDEX_NONE;
									}),
									FMargin(7, 2), 10)
							]
						]
						// Sliders: Pad X, Pad Y, Speed, Intensity, Opacity, Scale, Feather, Corner
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeOverlaySlider(PinnedLayerName, LOCTEXT("OvPadX", "Pad X"), -160.0f, 120.0f, 1.0f, LOCTEXT("OvPadXTx", "UI Forge: Overlay Pad X"), [](const FUIForgeFXLayer& L){ return static_cast<float>(L.OverlayPadding.X); }, [](FUIForgeFXLayer& L, float V){ L.OverlayPadding.X = FMath::Clamp(V, -256.0f, 512.0f); }, LOCTEXT("OvPadXTip", "Expand (+) or shrink inward (-) horizontally to hug sprites with transparent borders."), -256.0f, 512.0f) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeOverlaySlider(PinnedLayerName, LOCTEXT("OvPadY", "Pad Y"), -160.0f, 120.0f, 1.0f, LOCTEXT("OvPadYTx", "UI Forge: Overlay Pad Y"), [](const FUIForgeFXLayer& L){ return static_cast<float>(L.OverlayPadding.Y); }, [](FUIForgeFXLayer& L, float V){ L.OverlayPadding.Y = FMath::Clamp(V, -256.0f, 512.0f); }, LOCTEXT("OvPadYTip", "Expand (+) or shrink inward (-) vertically to hug sprites with transparent borders."), -256.0f, 512.0f) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeOverlaySlider(PinnedLayerName, LOCTEXT("OvSpd", "Speed"), 0.0f, 4.0f, 0.05f, LOCTEXT("OvSpdTx", "UI Forge: Overlay Speed"), [](const FUIForgeFXLayer& L){ return L.Speed; }, [](FUIForgeFXLayer& L, float V){ L.Speed = V; }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeOverlaySlider(PinnedLayerName, LOCTEXT("OvInt", "Intens"), 0.0f, 3.0f, 0.05f, LOCTEXT("OvIntTx", "UI Forge: Overlay Intensity"), [](const FUIForgeFXLayer& L){ return L.Intensity; }, [](FUIForgeFXLayer& L, float V){ L.Intensity = V; }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeOverlaySlider(PinnedLayerName, LOCTEXT("OvOpac", "Opac"), 0.0f, 1.0f, 0.02f, LOCTEXT("OvOpacTx", "UI Forge: Overlay Opacity"), [](const FUIForgeFXLayer& L){ return L.Opacity; }, [](FUIForgeFXLayer& L, float V){ L.Opacity = V; }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeOverlaySlider(PinnedLayerName, LOCTEXT("OvScale", "Scale"), 0.25f, 4.0f, 0.05f, LOCTEXT("OvScaleTx", "UI Forge: Overlay Scale"), [](const FUIForgeFXLayer& L){ return L.OverlayScale; }, [](FUIForgeFXLayer& L, float V){ L.OverlayScale = V; }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeOverlaySlider(PinnedLayerName, LOCTEXT("OvFeath", "Feath"), 0.05f, 1.0f, 0.02f, LOCTEXT("OvFeathTx", "UI Forge: Overlay Feather"), [](const FUIForgeFXLayer& L){ return L.OverlayFeather; }, [](FUIForgeFXLayer& L, float V){ L.OverlayFeather = V; }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeOverlaySlider(PinnedLayerName, LOCTEXT("OvCorner", "Corner"), 0.0f, 0.50f, 0.01f, LOCTEXT("OvCornerTx", "UI Forge: Overlay Corner Cutout"), [](const FUIForgeFXLayer& L){ return L.OverlayCornerRadius; }, [](FUIForgeFXLayer& L, float V){ L.OverlayCornerRadius = FMath::Clamp(V, 0.0f, 0.50f); }, LOCTEXT("OvCornerTip", "Rounded corner cutout mask (0.00 = sharp rectangle, 0.50 = full pill/circle cutout).")) ]
					]
				];
			}
		}

		SelectedElementCardsContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
		[
			FUIForgeStyle::MakeCard(OverlayCardBody, FMargin(12, 10))
		];
	}

}

void SUIForgeThemePreviewTab::BuildInspectorColorAndAudioSection(
	const TWeakPtr<SUIForgeThemePreviewTab>& WeakSelf,
	const FUIForgeElementStyle* Style,
	bool bShowColorHueCard,
	bool bShowAudioCard)
{
	// 6. Universal COLOR & HUE Card (hidden on UTextBlock)
	if (bShowColorHueCard)
	{
		const bool bHasAnySprite = Style && (
			IsValid(Style->IdleSprite)
			|| IsValid(Style->HoveredSprite)
			|| IsValid(Style->PressedSprite)
			|| IsValid(Style->DisabledSprite)
			|| IsValid(Style->ActiveSprite)
			|| IsValid(Style->ActiveHoveredSprite)
			|| IsValid(Style->ActivePressedSprite)
			|| IsValid(Style->ActiveDisabledSprite));
		const bool bHasValidIdleMat = Style && IsValid(Style->IdleMaterial) && UUIForgeThemeDataAsset::IsValidUIMaterial(Style->IdleMaterial);
		const bool bOverriddenBySprite = IsValid(PreviewTheme) && PreviewTheme->bPreferSpritesOverMaterials && bHasAnySprite;
		const bool bHasActiveProceduralMaterial = bHasValidIdleMat && !bOverriddenBySprite;

		const float CurHue = Style ? Style->HueShift : 0.0f;
		const float CurSat = Style ? Style->Saturation : 1.0f;
		const float CurBright = Style ? Style->Brightness : 1.0f;

		auto MakeColorSliderRow = [WeakSelf](
			const FText& Label,
			float InitialVal,
			float MinV,
			float MaxV,
			float Delta,
			const FText& TxLabel,
			TFunction<float(const FUIForgeElementStyle&)> Getter,
			TFunction<void(FUIForgeElementStyle&, float)> Setter) -> TSharedRef<SWidget>
		{
			TSharedRef<TFunction<float(const FUIForgeElementStyle&)>> SharedGetter = MakeShared<TFunction<float(const FUIForgeElementStyle&)>>(MoveTemp(Getter));
			TSharedRef<TFunction<void(FUIForgeElementStyle&, float)>> SharedSetter = MakeShared<TFunction<void(FUIForgeElementStyle&, float)>>(MoveTemp(Setter));

			return SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
				[
					SNew(SBox).WidthOverride(52.0f)
					[
						SNew(STextBlock)
						.Text(Label)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0, 0, 6, 0)
				[
					SNew(SSlider)
					.MinValue(MinV)
					.MaxValue(MaxV)
					.StepSize(Delta)
					.Value_Lambda([WeakSelf, SharedGetter, InitialVal]()
					{
						const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
						const FUIForgeElementStyle* S = Self.IsValid() ? Self->GetSelectedStyle() : nullptr;
						return S ? (*SharedGetter)(*S) : InitialVal;
					})
					.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
					.OnMouseCaptureBegin_Lambda([WeakSelf, TxLabel]()
					{
						const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
						if (!Self.IsValid() || !Self->CanEditPreviewTheme() || Self->SelectedElementName.IsNone()) { return; }
						Self->PendingColorTx = MakeUnique<FScopedTransaction>(TxLabel);
						Self->PreviewTheme->Modify();
					})
					.OnValueChanged_Lambda([WeakSelf, SharedSetter, TxLabel, MinV, MaxV](float V)
					{
						const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
						if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { return; }
						if (!Self->PendingColorTx.IsValid())
						{
							Self->PendingColorTx = MakeUnique<FScopedTransaction>(TxLabel);
							Self->PreviewTheme->Modify();
						}
						if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
						{
							(*SharedSetter)(*S, FMath::Clamp(V, MinV, MaxV));
							Self->ApplyLivePreviewEdit();
						}
					})
					.OnMouseCaptureEnd_Lambda([WeakSelf]()
					{
						const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
						if (!Self.IsValid()) { return; }
						Self->PendingColorTx.Reset();
						if (Self->CanEditPreviewTheme())
						{
							Self->NotifyThemeEdited(false);
						}
					})
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(58.0f).MinDesiredHeight(24.0f)
					[
						SNew(SSpinBox<float>)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
						.MinValue(MinV).MaxValue(MaxV).Delta(Delta)
						.Value_Lambda([WeakSelf, SharedGetter, InitialVal]()
						{
							const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
							const FUIForgeElementStyle* S = Self.IsValid() ? Self->GetSelectedStyle() : nullptr;
							return S ? (*SharedGetter)(*S) : InitialVal;
						})
						.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
						.OnBeginSliderMovement_Lambda([WeakSelf, TxLabel]()
						{
							const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
							if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
							Self->PendingColorTx = MakeUnique<FScopedTransaction>(TxLabel);
							Self->PreviewTheme->Modify();
						})
						.OnValueChanged_Lambda([WeakSelf, SharedSetter, TxLabel, MinV, MaxV](float V)
						{
							const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
							if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { return; }
							if (!Self->PendingColorTx.IsValid())
							{
								Self->PendingColorTx = MakeUnique<FScopedTransaction>(TxLabel);
								Self->PreviewTheme->Modify();
							}
							if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
							{
								(*SharedSetter)(*S, FMath::Clamp(V, MinV, MaxV));
								Self->ApplyLivePreviewEdit();
							}
						})
						.OnEndSliderMovement_Lambda([WeakSelf](float)
						{
							const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
							if (!Self.IsValid()) { return; }
							Self->PendingColorTx.Reset();
							if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); }
						})
						.OnValueCommitted_Lambda([WeakSelf, SharedSetter, TxLabel, MinV, MaxV](float V, ETextCommit::Type CommitType)
						{
							const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
							if (!Self.IsValid()) { return; }
							if (CommitType == ETextCommit::OnCleared || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { Self->PendingColorTx.Reset(); return; }
							if (!Self->PendingColorTx.IsValid())
							{
								Self->PendingColorTx = MakeUnique<FScopedTransaction>(TxLabel);
								Self->PreviewTheme->Modify();
							}
							if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
							{
								(*SharedSetter)(*S, FMath::Clamp(V, MinV, MaxV));
								Self->NotifyThemeEdited(false);
							}
							Self->PendingColorTx.Reset();
						})
					]
				];
		};

		TSharedRef<SVerticalBox> ColorHueBody = SNew(SVerticalBox)
			// Header + Reset Color
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						FUIForgeStyle::MakeSectionTitle(LOCTEXT("ColorHueTitle", "COLOR & HUE"), FUIForgeStyle::AccentCyan(), 11)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
					[
						FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoColorHue", "COLOR & HUE: Recolor any sprite or material in-place using Tint Color and HSV wash sliders without exporting or regenerating new art assets."))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeActionButton(
						LOCTEXT("ResetColorBtn", "Reset Color"),
						FUIForgeStyle::GhostButtonStyle(),
						FUIForgeStyle::AccentAmber(),
						FOnClicked::CreateLambda([WeakSelf]()
						{
							const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
							if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return FReply::Handled(); }
							FScopedTransaction Tx(LOCTEXT("ResetColorTx", "UI Forge: Reset Color & Hue"));
							Self->PreviewTheme->Modify();
							if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
							{
								const bool bAlreadyDefault = S->TintColor.Equals(FLinearColor::White, 0.001f)
									&& (!S->bUseProceduralFX || S->ProceduralFX.TintColor.Equals(FLinearColor::White, 0.001f))
									&& FMath::IsNearlyZero(S->HueShift, 0.01f)
									&& FMath::IsNearlyEqual(S->Saturation, 1.0f, 0.001f)
									&& FMath::IsNearlyEqual(S->Brightness, 1.0f, 0.001f);
								if (bAlreadyDefault)
								{
									Tx.Cancel();
									return FReply::Handled();
								}
								S->TintColor = FLinearColor::White;
								if (S->bUseProceduralFX)
								{
									S->ProceduralFX.TintColor = FLinearColor::White;
								}
								S->HueShift = 0.0f;
								S->Saturation = 1.0f;
								S->Brightness = 1.0f;
								Self->NotifyThemeEdited(false);
								Self->RebuildSelectedElementInspector();
							}
							else
							{
								Tx.Cancel();
							}
							return FReply::Handled();
						}),
						TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
						FMargin(7.0f, 2.0f), 9,
						LOCTEXT("ResetColorTip", "Reset Tint Color to White, Hue to 0, Saturation to 1, and Brightness to 1."))
				]
			]
			// Tint Color Picker Swatch + Quick Color Dots
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 6)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
				[
					SNew(SBox).WidthOverride(52.0f)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("TintSwatchLbl", "Tint"))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
				[
					SNew(SBorder)
					.BorderImage(FUIForgeStyle::SolidWhiteBrush())
					.BorderBackgroundColor(FSlateColor(FUIForgeStyle::BorderSteel()))
					.Padding(FMargin(1.0f))
					[
						SNew(SColorBlock)
						.Size(FVector2D(44.0f, 22.0f))
						.ShowBackgroundForAlpha(true)
						.ToolTipText(LOCTEXT("OpenTintPickerTip", "Click to open Color Picker for TintColor."))
						.Color_Lambda([WeakSelf]()
						{
							const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
							const FUIForgeElementStyle* S = Self.IsValid() ? Self->GetSelectedStyle() : nullptr;
							return S ? S->TintColor : FLinearColor::White;
						})
						.OnMouseButtonDown_Lambda([WeakSelf](const FGeometry&, const FPointerEvent& MouseEvent) -> FReply
						{
							if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
							{
								const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
								if (Self.IsValid() && Self->CanEditPreviewTheme())
								{
									Self->OpenTintColorPicker();
									return FReply::Handled();
								}
							}
							return FReply::Unhandled();
						})
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(SWrapBox)
					.UseAllottedSize(true)
					.InnerSlotPadding(FVector2D(3.0f, 2.0f))
					+ SWrapBox::Slot() [ SNew(SColorBlock).Size(FVector2D(18.0f, 18.0f)).Color(FLinearColor::White).ToolTipText(LOCTEXT("SwWhite", "White")).OnMouseButtonDown_Lambda([WeakSelf](const FGeometry&, const FPointerEvent& E){ if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled(); auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme()) return FReply::Handled(); FScopedTransaction Tx(LOCTEXT("PickSwWhite", "UI Forge: Set Tint Color")); S->PreviewTheme->Modify(); if (auto* St = S->EnsureSelectedStyleMutable()) { St->TintColor = FLinearColor::White; if (St->bUseProceduralFX) { St->ProceduralFX.TintColor = St->TintColor; } S->NotifyThemeEdited(false); } return FReply::Handled(); }) ]
					+ SWrapBox::Slot() [ SNew(SColorBlock).Size(FVector2D(18.0f, 18.0f)).Color(FLinearColor(0.13f, 0.83f, 0.93f, 1.0f)).ToolTipText(LOCTEXT("SwCyan", "Cyan")).OnMouseButtonDown_Lambda([WeakSelf](const FGeometry&, const FPointerEvent& E){ if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled(); auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme()) return FReply::Handled(); FScopedTransaction Tx(LOCTEXT("PickSwCyan", "UI Forge: Set Tint Color")); S->PreviewTheme->Modify(); if (auto* St = S->EnsureSelectedStyleMutable()) { St->TintColor = FLinearColor(0.13f, 0.83f, 0.93f, 1.0f); if (St->bUseProceduralFX) { St->ProceduralFX.TintColor = St->TintColor; } S->NotifyThemeEdited(false); } return FReply::Handled(); }) ]
					+ SWrapBox::Slot() [ SNew(SColorBlock).Size(FVector2D(18.0f, 18.0f)).Color(FLinearColor(0.98f, 0.72f, 0.16f, 1.0f)).ToolTipText(LOCTEXT("SwAmber", "Amber / Gold")).OnMouseButtonDown_Lambda([WeakSelf](const FGeometry&, const FPointerEvent& E){ if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled(); auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme()) return FReply::Handled(); FScopedTransaction Tx(LOCTEXT("PickSwAmber", "UI Forge: Set Tint Color")); S->PreviewTheme->Modify(); if (auto* St = S->EnsureSelectedStyleMutable()) { St->TintColor = FLinearColor(0.98f, 0.72f, 0.16f, 1.0f); if (St->bUseProceduralFX) { St->ProceduralFX.TintColor = St->TintColor; } S->NotifyThemeEdited(false); } return FReply::Handled(); }) ]
					+ SWrapBox::Slot() [ SNew(SColorBlock).Size(FVector2D(18.0f, 18.0f)).Color(FLinearColor(0.94f, 0.27f, 0.30f, 1.0f)).ToolTipText(LOCTEXT("SwRed", "Crimson")).OnMouseButtonDown_Lambda([WeakSelf](const FGeometry&, const FPointerEvent& E){ if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled(); auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme()) return FReply::Handled(); FScopedTransaction Tx(LOCTEXT("PickSwRed", "UI Forge: Set Tint Color")); S->PreviewTheme->Modify(); if (auto* St = S->EnsureSelectedStyleMutable()) { St->TintColor = FLinearColor(0.94f, 0.27f, 0.30f, 1.0f); if (St->bUseProceduralFX) { St->ProceduralFX.TintColor = St->TintColor; } S->NotifyThemeEdited(false); } return FReply::Handled(); }) ]
					+ SWrapBox::Slot() [ SNew(SColorBlock).Size(FVector2D(18.0f, 18.0f)).Color(FLinearColor(0.16f, 0.80f, 0.44f, 1.0f)).ToolTipText(LOCTEXT("SwGreen", "Emerald")).OnMouseButtonDown_Lambda([WeakSelf](const FGeometry&, const FPointerEvent& E){ if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled(); auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme()) return FReply::Handled(); FScopedTransaction Tx(LOCTEXT("PickSwGreen", "UI Forge: Set Tint Color")); S->PreviewTheme->Modify(); if (auto* St = S->EnsureSelectedStyleMutable()) { St->TintColor = FLinearColor(0.16f, 0.80f, 0.44f, 1.0f); if (St->bUseProceduralFX) { St->ProceduralFX.TintColor = St->TintColor; } S->NotifyThemeEdited(false); } return FReply::Handled(); }) ]
					+ SWrapBox::Slot() [ SNew(SColorBlock).Size(FVector2D(18.0f, 18.0f)).Color(FLinearColor(0.68f, 0.38f, 0.96f, 1.0f)).ToolTipText(LOCTEXT("SwPurple", "Violet")).OnMouseButtonDown_Lambda([WeakSelf](const FGeometry&, const FPointerEvent& E){ if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled(); auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme()) return FReply::Handled(); FScopedTransaction Tx(LOCTEXT("PickSwPurple", "UI Forge: Set Tint Color")); S->PreviewTheme->Modify(); if (auto* St = S->EnsureSelectedStyleMutable()) { St->TintColor = FLinearColor(0.68f, 0.38f, 0.96f, 1.0f); if (St->bUseProceduralFX) { St->ProceduralFX.TintColor = St->TintColor; } S->NotifyThemeEdited(false); } return FReply::Handled(); }) ]
				]
			]
			// Universal Hue / Saturation / Brightness sliders
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
			[
				MakeColorSliderRow(
					LOCTEXT("HueLbl", "Hue °"), CurHue, -180.0f, 180.0f, 1.0f,
					LOCTEXT("EditHueTx", "UI Forge: Edit Hue Shift"),
					[](const FUIForgeElementStyle& S) { return S.HueShift; },
					[](FUIForgeElementStyle& S, float V) { S.HueShift = V; })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
			[
				MakeColorSliderRow(
					LOCTEXT("SatLbl", "Sat"), CurSat, 0.0f, 2.0f, 0.02f,
					LOCTEXT("EditSatTx", "UI Forge: Edit Saturation"),
					[](const FUIForgeElementStyle& S) { return S.Saturation; },
					[](FUIForgeElementStyle& S, float V) { S.Saturation = V; })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
			[
				MakeColorSliderRow(
					LOCTEXT("BrightLbl", "Bright"), CurBright, 0.2f, 2.0f, 0.02f,
					LOCTEXT("EditBrightTx", "UI Forge: Edit Brightness"),
					[](const FUIForgeElementStyle& S) { return S.Brightness; },
					[](FUIForgeElementStyle& S, float V) { S.Brightness = V; })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("ColorHueHint", "Tint + HSV color wash works on sprites, buttons, panels & MD_UI materials."))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
				.AutoWrapText(true)
			];

		// Advanced MD_UI shader FX sliders tucked cleanly behind bAdvancedFXMode ONLY when a valid MD_UI material is active.
		if (bAdvancedFXMode && bHasActiveProceduralMaterial)
		{
			const FUIFProceduralFXParams CurFX = Style ? Style->ProceduralFX : FUIFProceduralFXParams();
			auto MakeFXParamRow = [WeakSelf](const FText& Label, float Val, float MinV, float MaxV, float Delta, TFunction<void(FUIForgeElementStyle&, float)> Setter) -> TSharedRef<SWidget>
			{
				TSharedRef<TFunction<void(FUIForgeElementStyle&, float)>> SharedSetter = MakeShared<TFunction<void(FUIForgeElementStyle&, float)>>(MoveTemp(Setter));
				return SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
					[
						SNew(SBox).WidthOverride(54.0f)
						[
							SNew(STextBlock).Text(Label).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SNew(SBox).MinDesiredHeight(24.0f)
						[
							SNew(SSpinBox<float>)
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
							.MinValue(MinV).MaxValue(MaxV).Delta(Delta)
							.Value(Val)
							.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
							.OnBeginSliderMovement_Lambda([WeakSelf]()
							{
								auto Self = WeakSelf.Pin();
								if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
								Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditProcFX", "UI Forge: Edit Procedural FX"));
								Self->PreviewTheme->Modify();
							})
							.OnValueChanged_Lambda([WeakSelf, SharedSetter](float V)
							{
								auto Self = WeakSelf.Pin();
								if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { return; }
								if (!Self->PendingEditTx.IsValid())
								{
									Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditProcFX", "UI Forge: Edit Procedural FX"));
									Self->PreviewTheme->Modify();
								}
								if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
								{
									S->bUseProceduralFX = true;
									(*SharedSetter)(*S, V);
									Self->ApplyLivePreviewEdit();
								}
							})
							.OnEndSliderMovement_Lambda([WeakSelf](float)
							{
								auto Self = WeakSelf.Pin();
								if (!Self.IsValid()) { return; }
								Self->PendingEditTx.Reset();
								if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); }
							})
							.OnValueCommitted_Lambda([WeakSelf, SharedSetter](float V, ETextCommit::Type CommitType)
							{
								auto Self = WeakSelf.Pin();
								if (!Self.IsValid()) { return; }
								if (CommitType == ETextCommit::OnCleared || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { Self->PendingEditTx.Reset(); return; }
								if (!Self->PendingEditTx.IsValid())
								{
									Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditProcFX", "UI Forge: Edit Procedural FX"));
									Self->PreviewTheme->Modify();
								}
								if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
								{
									S->bUseProceduralFX = true;
									(*SharedSetter)(*S, V);
									Self->NotifyThemeEdited(false);
								}
								Self->PendingEditTx.Reset();
							})
						]
					];
			};

			ColorHueBody->AddSlot().AutoHeight().Padding(0, 10, 0, 4)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeSectionTitle(LOCTEXT("ProcFXAdvTitle", "MD_UI SHADER FX"), FUIForgeStyle::AccentAmber(), 10)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SCheckBox)
					.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
					.IsChecked((Style && Style->bUseProceduralFX) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
					.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState NewState)
					{
						const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
						if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
						FScopedTransaction Tx(LOCTEXT("ToggleProcFX", "UI Forge: Toggle Procedural FX"));
						Self->PreviewTheme->Modify();
						if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
						{
							S->bUseProceduralFX = (NewState == ECheckBoxState::Checked);
							Self->NotifyThemeEdited(false);
						}
					})
					[
						SNew(STextBlock).Text(LOCTEXT("EnableProcFX", "Enable")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
				]
			];
			ColorHueBody->AddSlot().AutoHeight().Padding(0, 2)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 8, 0) [ MakeFXParamRow(LOCTEXT("FXWave", "Wave"), CurFX.WaveAmplitude, 0.0f, 0.25f, 0.005f, [](FUIForgeElementStyle& S, float V){ S.ProceduralFX.WaveAmplitude = FMath::Clamp(V, 0.0f, 0.25f); }) ]
				+ SHorizontalBox::Slot().FillWidth(1.0f) [ MakeFXParamRow(LOCTEXT("FXSpeed", "Speed"), CurFX.LiquidSpeed, 0.0f, 8.0f, 0.05f, [](FUIForgeElementStyle& S, float V){ S.ProceduralFX.LiquidSpeed = FMath::Clamp(V, 0.0f, 8.0f); }) ]
			];
			ColorHueBody->AddSlot().AutoHeight().Padding(0, 2)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 8, 0) [ MakeFXParamRow(LOCTEXT("FXGlow", "Glow"), CurFX.GlowIntensity, 0.0f, 5.0f, 0.05f, [](FUIForgeElementStyle& S, float V){ S.ProceduralFX.GlowIntensity = FMath::Clamp(V, 0.0f, 5.0f); }) ]
				+ SHorizontalBox::Slot().FillWidth(1.0f) [ MakeFXParamRow(LOCTEXT("FXFroth", "Froth"), CurFX.FrothDensity, 0.0f, 2.0f, 0.05f, [](FUIForgeElementStyle& S, float V){ S.ProceduralFX.FrothDensity = FMath::Clamp(V, 0.0f, 2.0f); }) ]
			];
			ColorHueBody->AddSlot().AutoHeight().Padding(0, 2)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 8, 0) [ MakeFXParamRow(LOCTEXT("FXBorder", "Border"), CurFX.BorderThickness, 0.0f, 12.0f, 0.1f, [](FUIForgeElementStyle& S, float V){ S.ProceduralFX.BorderThickness = FMath::Clamp(V, 0.0f, 12.0f); }) ]
				+ SHorizontalBox::Slot().FillWidth(1.0f) [ MakeFXParamRow(LOCTEXT("FXBevel", "Bevel"), CurFX.BevelRadius, 0.0f, 64.0f, 0.5f, [](FUIForgeElementStyle& S, float V){ S.ProceduralFX.BevelRadius = FMath::Clamp(V, 0.0f, 64.0f); }) ]
			];
		}

		SelectedElementCardsContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
		[
			FUIForgeStyle::MakeCard(ColorHueBody, FMargin(12, 10))
		];
	}

	// 7. SOUND FX (ONE-SHOT) Card for all interactive controls (+ Focus/Double-Tap Guard for UButtons)
	if (bShowAudioCard)
	{
		UWidget* AudioWidgetPtr = (IsValid(PreviewWidget) && IsValid(PreviewWidget->WidgetTree))
			? PreviewWidget->WidgetTree->FindWidget(SelectedElementName)
			: nullptr;
		const bool bAudioBtn = IsValid(AudioWidgetPtr) && AudioWidgetPtr->IsA<UButton>();
		const bool bAudioCB = IsValid(AudioWidgetPtr) && AudioWidgetPtr->IsA<UCheckBox>();
		const bool bAudioSld = IsValid(AudioWidgetPtr) && AudioWidgetPtr->IsA<USlider>();
		const FText PrimaryLabel = bAudioCB ? LOCTEXT("SndToggleLbl", "Toggle Snd")
			: (bAudioSld ? LOCTEXT("SndSlideLbl", "Tick Snd")
			: (bAudioBtn ? LOCTEXT("SndPressLbl", "Click / Tap") : LOCTEXT("SndFocusLbl", "Focus Snd")));

		auto MakeSoundRow = [WeakSelf, bAudioCB, bAudioSld](const FText& Label, int32 SlotIdx) -> TSharedRef<SWidget>
		{
			return SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
				[
					SNew(SBox).WidthOverride(70.0f)
					[
						SNew(STextBlock).Text(Label).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(SObjectPropertyEntryBox)
					.AllowedClass(USoundBase::StaticClass())
					.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
					.ObjectPath_Lambda([WeakSelf, SlotIdx]() { auto S = WeakSelf.Pin(); return S.IsValid() ? S->GetSelectedSoundPath(SlotIdx) : FString(); })
					.OnObjectChanged_Lambda([WeakSelf, SlotIdx](const FAssetData& AD) { if (auto S = WeakSelf.Pin()) { S->OnSelectedSoundPicked(AD, SlotIdx); } })
					.AllowClear(true)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
				[
					FUIForgeStyle::MakeActionButton(
						LOCTEXT("SndPlayBtnGlyph", "▶"),
						FUIForgeStyle::DefaultButtonStyle(),
						FUIForgeStyle::AccentCyan(),
						FOnClicked::CreateLambda([WeakSelf, SlotIdx, bAudioCB, bAudioSld]()
						{
							if (auto S = WeakSelf.Pin())
							{
								const FString Path = S->GetSelectedSoundPath(SlotIdx);
								USoundBase* Snd = Path.IsEmpty() ? nullptr : LoadObject<USoundBase>(nullptr, *Path);
								if (!IsValid(Snd) && IsValid(S->PreviewTheme))
								{
									if (SlotIdx == 0) { Snd = S->PreviewTheme->DefaultHoverSound.Get(); }
									else if (SlotIdx == 2) { Snd = S->PreviewTheme->DefaultLockedSound.Get(); }
									else if (bAudioCB) { Snd = S->PreviewTheme->DefaultToggleSound.Get(); }
									else if (bAudioSld) { Snd = S->PreviewTheme->DefaultSliderTickSound.Get(); }
									else { Snd = S->PreviewTheme->DefaultClickSound.Get(); }
								}
								if (IsValid(Snd)) { S->AuditionSound(Snd, false); }
							}
							return FReply::Handled();
						}),
						true, FMargin(6, 2), 8, LOCTEXT("SndPlayBtnTip", "Preview this one-shot sound (falls back to Theme Default if empty)."))
				];
		};

		TSharedRef<SVerticalBox> AdvBody = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeSectionTitle(LOCTEXT("AdvAudioAccessTitle", "SOUND FX (ONE-SHOT)"), FUIForgeStyle::AccentCyan(), 11)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
				[
					FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoElemSfx", "Drag any SoundWave, SoundCue, or MetaSound from Content Browser (or pick from ASSETS -> Audio). Leave blank to inherit the Theme Default sound automatically."))
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeSoundRow(LOCTEXT("SndHover", "Hover Snd"), 0) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeSoundRow(PrimaryLabel, 1) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeSoundRow(LOCTEXT("SndLock", "Locked Snd"), 2) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, bAudioBtn ? 8 : 0, 0, 0)
			[
				SNew(SHorizontalBox)
				.Visibility(bAudioBtn ? EVisibility::Visible : EVisibility::Collapsed)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)
				[
					SNew(SCheckBox)
					.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
					.IsChecked((Style && Style->bEnableFocusRing) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
					.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState NewState)
					{
						const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
						if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
						FScopedTransaction Tx(LOCTEXT("ToggleFocusRing", "UI Forge: Toggle Focus Ring"));
						Self->PreviewTheme->Modify();
						if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable()) { S->bEnableFocusRing = (NewState == ECheckBoxState::Checked); Self->NotifyThemeEdited(false); }
					})
					[
						SNew(STextBlock).Text(LOCTEXT("FocusRingLbl", "Focus Ring")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
				[
					SNew(SCheckBox)
					.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
					.IsChecked((Style && Style->bEnableDoubleTapGuard) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
					.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState NewState)
					{
						const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
						if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
						FScopedTransaction Tx(LOCTEXT("ToggleDTGuard", "UI Forge: Toggle Double-Tap Guard"));
						Self->PreviewTheme->Modify();
						if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable()) { S->bEnableDoubleTapGuard = (NewState == ECheckBoxState::Checked); Self->NotifyThemeEdited(false); }
					})
					[
						SNew(STextBlock).Text(LOCTEXT("DTGuardLbl", "Double-Tap Guard")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f)
				[
					SNew(SSpinBox<float>)
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
					.MinValue(0.05f).MaxValue(2.0f).Delta(0.05f)
					.Value(Style ? Style->DoubleTapCooldownSec : 0.35f)
					.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
					.OnBeginSliderMovement_Lambda([WeakSelf]()
					{
						auto Self = WeakSelf.Pin();
						if (!Self.IsValid() || !Self->CanEditPreviewTheme()) { return; }
						Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditDTCooldown", "UI Forge: Double-Tap Cooldown"));
						Self->PreviewTheme->Modify();
					})
					.OnValueChanged_Lambda([WeakSelf](float V)
					{
						auto Self = WeakSelf.Pin();
						if (!Self.IsValid() || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { return; }
						if (!Self->PendingEditTx.IsValid())
						{
							Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditDTCooldown", "UI Forge: Double-Tap Cooldown"));
							Self->PreviewTheme->Modify();
						}
						if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
						{
							S->bEnableDoubleTapGuard = true;
							S->DoubleTapCooldownSec = FMath::Clamp(V, 0.05f, 2.0f);
							Self->ApplyLivePreviewEdit();
						}
					})
					.OnEndSliderMovement_Lambda([WeakSelf](float)
					{
						auto Self = WeakSelf.Pin();
						if (!Self.IsValid()) { return; }
						Self->PendingEditTx.Reset();
						if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); }
					})
					.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CommitType)
					{
						auto Self = WeakSelf.Pin();
						if (!Self.IsValid()) { return; }
						if (CommitType == ETextCommit::OnCleared || !FMath::IsFinite(V) || !Self->CanEditPreviewTheme()) { Self->PendingEditTx.Reset(); return; }
						if (!Self->PendingEditTx.IsValid())
						{
							Self->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("EditDTCooldown", "UI Forge: Double-Tap Cooldown"));
							Self->PreviewTheme->Modify();
						}
						if (FUIForgeElementStyle* S = Self->EnsureSelectedStyleMutable())
						{
							S->bEnableDoubleTapGuard = true;
							S->DoubleTapCooldownSec = FMath::Clamp(V, 0.05f, 2.0f);
							Self->NotifyThemeEdited(false);
						}
						Self->PendingEditTx.Reset();
					})
				]
			];

		SelectedElementCardsContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
		[
			FUIForgeStyle::MakeCard(AdvBody, FMargin(12, 10))
		];
	}

}

void SUIForgeThemePreviewTab::RebuildAIBridgePanel()
{
	if (!AIBridgeBodyContainer.IsValid())
	{
		return;
	}
	AIBridgeBodyContainer->ClearChildren();
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);

	UUIForgeMCPEditorSubsystem* Bridge = SUIForgeStudioPrivate::GetBridgeSubsystem();
	const bool bRunning = Bridge && Bridge->IsBridgeRunning();
	const int32 Port = Bridge ? Bridge->GetBoundPort() : 0;

	AIBridgeBodyContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
	[
		FUIForgeStyle::MakeCard(
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(FText::FromString(bRunning
						? FString::Printf(TEXT("ONLINE  127.0.0.1:%d"), Port)
						: TEXT("OFFLINE")))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
					.ColorAndOpacity(FSlateColor(bRunning ? FUIForgeStyle::StatusGreen() : FUIForgeStyle::StatusDanger()))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
				[
					FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoAIBridge", "AI AGENT / MCP BRIDGE: Local-only loopback server on 127.0.0.1:19880 so AI assistants can inspect and style your open screen. Incoming edits preview as a dry-run batch and commit as a single Ctrl+Z undo transaction."))
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				FUIForgeStyle::MakeActionButton(
					bRunning ? LOCTEXT("StopBridgeBtn", "Stop Bridge") : LOCTEXT("StartBridgeBtn", "Start Bridge"),
					bRunning ? FUIForgeStyle::DangerButtonStyle() : FUIForgeStyle::GreenButtonStyle(),
					FUIForgeStyle::TextOnAccent(),
					FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleToggleBridgeClicked),
					true, FMargin(12, 5), 9)
			],
			FMargin(10, 9), bRunning)
	];

	if (Bridge && Bridge->HasPendingBatch())
	{
		TSharedRef<SVerticalBox> BatchCard = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					FUIForgeStyle::MakeSectionTitle(
						FText::FromString(FString::Printf(TEXT("DRY-RUN BATCH (%d ops)"), Bridge->GetPendingBatchOps().Num())),
						FUIForgeStyle::AccentAmber(), 10)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
				[
					FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoDryRunBatch", "DRY-RUN BATCH: Queued edits sent by an AI agent. Review safely, then click APPLY BATCH to commit everything as one undoable Ctrl+Z action, or rollback to discard."))
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
				[
					FUIForgeStyle::MakeActionButton(LOCTEXT("CommitBatchBtn", "APPLY BATCH"), FUIForgeStyle::GreenButtonStyle(), FUIForgeStyle::TextOnAccent(),
						FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleCommitPendingBatchClicked),
						TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); }),
						FMargin(10, 5), 9)
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f)
				[
					FUIForgeStyle::MakeActionButton(LOCTEXT("RollbackBatchBtn", "ROLLBACK"), FUIForgeStyle::DangerButtonStyle(), FUIForgeStyle::TextOnAccent(),
						FOnClicked::CreateSP(this, &SUIForgeThemePreviewTab::HandleRollbackPendingBatchClicked), true, FMargin(10, 5), 9)
				]
			];

		for (int32 Idx = 0; Idx < Bridge->GetPendingBatchOps().Num(); ++Idx)
		{
			const FUIForgePendingBatchOp& Op = Bridge->GetPendingBatchOps()[Idx];
			BatchCard->AddSlot().AutoHeight().Padding(0, 2)
			[
				SNew(SBorder).BorderImage(FUIForgeStyle::DarkWellBrush()).Padding(FMargin(8, 5))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("#%d  %s"), Idx + 1, *Op.Summary))).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentCyan())).AutoWrapText(true)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 0)
					[
						SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("%s → %s"), *Op.BeforeText, *Op.AfterText))).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())).AutoWrapText(true)
					]
				]
			];
		}

		AIBridgeBodyContainer->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
		[
			FUIForgeStyle::MakeCard(BatchCard, FMargin(10, 9), true)
		];
	}

	TSharedRef<SVerticalBox> LogCard = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				FUIForgeStyle::MakeSectionTitle(LOCTEXT("BridgeLogTitle", "REQUEST LOG"), FUIForgeStyle::AccentCyan(), 10)
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				FUIForgeStyle::MakeActionButton(LOCTEXT("ClearLogBtn", "Clear"), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextMuted(),
					FOnClicked::CreateLambda([WeakSelf]()
					{
						if (WeakSelf.IsValid())
						{
							if (UUIForgeMCPEditorSubsystem* B = SUIForgeStudioPrivate::GetBridgeSubsystem()) { B->ClearRequestLogs(); }
						}
						return FReply::Handled();
					}), true, FMargin(8, 3), 9)
			]
		];

	if (Bridge && Bridge->GetRecentLogs().Num() > 0)
	{
		const int32 MaxLogs = FMath::Min(Bridge->GetRecentLogs().Num(), 30);
		for (int32 I = 0; I < MaxLogs; ++I)
		{
			const FUIForgeBridgeLogEntry& Entry = Bridge->GetRecentLogs()[I];
			const FLinearColor StatusCol = Entry.bIsError
				? FUIForgeStyle::StatusDanger()
				: (Entry.bIsDryRun ? FUIForgeStyle::AccentAmber() : FUIForgeStyle::StatusGreen());
			LogCard->AddSlot().AutoHeight().Padding(0, 2)
			[
				SNew(SBorder).BorderImage(FUIForgeStyle::DarkWellBrush()).Padding(FMargin(6, 4))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
						[
							SNew(STextBlock).Text(FText::FromString(Entry.Status)).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(StatusCol))
						]
						+ SHorizontalBox::Slot().FillWidth(1.0f)
						[
							SNew(STextBlock).Text(FText::FromString(Entry.Timestamp)).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						]
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("%s  %s"), *Entry.Path, *Entry.Detail))).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary())).AutoWrapText(true)
					]
				]
			];
		}
	}
	else
	{
		LogCard->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Text(LOCTEXT("EmptyLogMsg", "No agent requests yet.")).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
		];
	}

	AIBridgeBodyContainer->AddSlot().AutoHeight() [ FUIForgeStyle::MakeCard(LogCard, FMargin(10, 9)) ];
}

// ============================================================================
// Canvas Rects, Diagnostics & Snapshots
// ============================================================================

void SUIForgeThemePreviewTab::RefreshCanvasOverlayRects()
{
	if (!CanvasOverlay.IsValid() || bShowingThemeSheetOverlay)
	{
		return;
	}

	auto PushActiveDragContext = [this](const TArray<FUIForgeCanvasElementRect>& Rects)
	{
		FVector2D EffectiveSize = FVector2D::ZeroVector;
		FVector2D CurrentOffset = FVector2D::ZeroVector;
		if (const FUIForgeElementStyle* SelStyle = GetSelectedStyle())
		{
			CurrentOffset = SelStyle->PositionOffset;
			if (SelStyle->SizeOverride.X > 4.0f && SelStyle->SizeOverride.Y > 4.0f)
			{
				EffectiveSize = SelStyle->SizeOverride;
			}
		}
		if (EffectiveSize.X <= 4.0f || EffectiveSize.Y <= 4.0f)
		{
			for (const FUIForgeCanvasElementRect& R : Rects)
			{
				if (R.ElementName == SelectedElementName)
				{
					const double SafeSX = FMath::Max(FMath::Abs(R.RenderScale.X), 0.05);
					const double SafeSY = FMath::Max(FMath::Abs(R.RenderScale.Y), 0.05);
					EffectiveSize = FVector2D(R.Size.X / SafeSX, R.Size.Y / SafeSY);
					break;
				}
			}
		}
		CanvasOverlay->SetActiveDragContext(SelectedElementName, CurrentOffset, EffectiveSize);
	};

	if (!IsValid(PreviewWidget) || !IsValid(PreviewWidget->WidgetTree))
	{
		PushActiveDragContext(LastCanvasRects);
		return;
	}

	const FGeometry& OverlayGeo = CanvasOverlay->GetCachedGeometry();
	const FVector2D OverlayAbsSize = OverlayGeo.GetAbsoluteSize();
	if (OverlayAbsSize.X < 2.0f || OverlayAbsSize.Y < 2.0f)
	{
		// Always sync drag context even while hidden/unlaid-out so arrow keys & click #1 never use stale coords!
		PushActiveDragContext(LastCanvasRects);
		return;
	}

	const double FullBackdropThreshold = 0.90 * FMath::Max(1.0, ActiveCanvasDims.X) * FMath::Max(1.0, ActiveCanvasDims.Y);

	TArray<FUIForgeCanvasElementRect> Rects;
	PreviewWidget->WidgetTree->ForEachWidget([&](UWidget* W)
	{
		if (!IsValid(W)) { return; }
		if (W == PreviewWidget->WidgetTree->RootWidget) { return; }
		const FString NameStr = W->GetName();
		if (NameStr == TEXT("RootCanvas") || NameStr == TEXT("RootSafeZone") || NameStr == TEXT("SafeZone_Root")
			|| NameStr.StartsWith(TEXT("Size_")) || NameStr.StartsWith(TEXT("LabelSize_")) || NameStr.StartsWith(TEXT("UIF_FXOverlay_")) || NameStr.StartsWith(TEXT("UIF_SliderFill_")))
		{
			return;
		}
		const bool bIsSelectableWidget = W->IsA<UButton>() || W->IsA<UBorder>() || W->IsA<UImage>() || W->IsA<UProgressBar>() || W->IsA<UTextBlock>()
			|| W->IsA<USlider>() || W->IsA<UCheckBox>() || W->IsA<UEditableTextBox>()
			|| W->IsA<UOverlay>() || W->IsA<UHorizontalBox>() || W->IsA<UVerticalBox>() || W->IsA<USizeBox>() || W->IsA<UScrollBox>();
		if (!bIsSelectableWidget) { return; }

		// H9: Resolve TransformTarget BEFORE reading cached geometry so wrapped panels/buttons
		// measure exact outer SizeBox bounds (zero side-offset selection box).
		USizeBox* ParentSB = nullptr;
		UWidget* TransformTarget = UUIForgeController::ResolveTransformTarget(W, ParentSB);
		if (!IsValid(TransformTarget)) { TransformTarget = W; }
		TSharedPtr<SWidget> SlateW = (TransformTarget != W && TransformTarget->GetCachedWidget().IsValid())
			? TransformTarget->GetCachedWidget()
			: W->GetCachedWidget();
		if (!SlateW.IsValid()) { return; }

		// Transform all 4 local corners through WGeo.LocalToAbsolute so rotated widgets produce an accurate AABB!
		const FGeometry& WGeo = SlateW->GetCachedGeometry();
		const FVector2D LocalSz = WGeo.GetLocalSize();
		const FVector2D C0 = OverlayGeo.AbsoluteToLocal(WGeo.LocalToAbsolute(FVector2D(0.0, 0.0)));
		const FVector2D C1 = OverlayGeo.AbsoluteToLocal(WGeo.LocalToAbsolute(FVector2D(LocalSz.X, 0.0)));
		const FVector2D C2 = OverlayGeo.AbsoluteToLocal(WGeo.LocalToAbsolute(FVector2D(LocalSz.X, LocalSz.Y)));
		const FVector2D C3 = OverlayGeo.AbsoluteToLocal(WGeo.LocalToAbsolute(FVector2D(0.0, LocalSz.Y)));
		const FVector2D TopLeft(
			FMath::Min(FMath::Min(C0.X, C1.X), FMath::Min(C2.X, C3.X)),
			FMath::Min(FMath::Min(C0.Y, C1.Y), FMath::Min(C2.Y, C3.Y)));
		const FVector2D BottomRight(
			FMath::Max(FMath::Max(C0.X, C1.X), FMath::Max(C2.X, C3.X)),
			FMath::Max(FMath::Max(C0.Y, C1.Y), FMath::Max(C2.Y, C3.Y)));
		const FVector2D Size = BottomRight - TopLeft;
		if (Size.X < 1.0f || Size.Y < 1.0f) { return; }

		// Skip collapsed/hidden widgets (including any collapsed/hidden ancestor) and locate nearest enclosing UButton.
		TArray<int32> ReversedZPath;
		int32 Depth = 0;
		FName EnclosingButtonName = NAME_None;
		for (UWidget* Anc = W; IsValid(Anc) && Depth < 24; Anc = Anc->GetParent(), ++Depth)
		{
			const ESlateVisibility AncVis = Anc->GetVisibility();
			if (AncVis == ESlateVisibility::Collapsed || AncVis == ESlateVisibility::Hidden)
			{
				return;
			}
			if (Depth > 0 && EnclosingButtonName.IsNone() && Anc->IsA<UButton>())
			{
				EnclosingButtonName = Anc->GetFName();
			}
			if (const UCanvasPanelSlot* ACS = Cast<UCanvasPanelSlot>(Anc->Slot))
			{
				ReversedZPath.Add(ACS->GetZOrder());
			}
			else if (const UPanelWidget* ParentPanel = Anc->GetParent())
			{
				ReversedZPath.Add(ParentPanel->GetChildIndex(Anc));
			}
		}

		// Skip full-screen invisible/non-interactive backdrops (or named Backdrop overlays) so foreground widgets always win hit-tests.
		const ESlateVisibility Vis = W->GetVisibility();
		const double Area = FMath::Abs(Size.X * Size.Y);
		if (Area > FullBackdropThreshold && (Vis == ESlateVisibility::HitTestInvisible || Vis == ESlateVisibility::SelfHitTestInvisible || NameStr.Contains(TEXT("Backdrop"))))
		{
			return;
		}

		UCanvasPanelSlot* FoundCanvasSlot = Cast<UCanvasPanelSlot>(TransformTarget->Slot);

		FUIForgeCanvasElementRect R;
		R.ElementName = W->GetFName();
		if (!EnclosingButtonName.IsNone())
		{
			// Walked ancestor chain to handle UButton -> UOverlay/USizeBox -> UTextBlock cleanly!
			R.ParentElementName = EnclosingButtonName;
		}
		else if (UWidget* DirectParent = W->GetParent())
		{
			R.ParentElementName = DirectParent->GetFName();
		}
		R.TopLeft = TopLeft;
		R.Size = Size;
		R.HierarchyDepth = Depth;
		R.bHasSizeBox = IsValid(ParentSB);
		R.ZOrderPath.Reserve(ReversedZPath.Num());
		for (int32 i = ReversedZPath.Num() - 1; i >= 0; --i)
		{
			R.ZOrderPath.Add(ReversedZPath[i]);
		}

		if (FoundCanvasSlot)
		{
			const FAnchors Anchors = FoundCanvasSlot->GetAnchors();
			const bool bStretched = !FMath::IsNearlyEqual(Anchors.Minimum.X, Anchors.Maximum.X)
				|| !FMath::IsNearlyEqual(Anchors.Minimum.Y, Anchors.Maximum.Y);
			R.ZOrder = FoundCanvasSlot->GetZOrder();
			R.Alignment = FoundCanvasSlot->GetAlignment();
			R.bHasCanvasSlot = !bStretched;
		}
		else if (const UCanvasPanelSlot* DirectCS = Cast<UCanvasPanelSlot>(W->Slot))
		{
			const FAnchors Anchors = DirectCS->GetAnchors();
			const bool bStretched = !FMath::IsNearlyEqual(Anchors.Minimum.X, Anchors.Maximum.X)
				|| !FMath::IsNearlyEqual(Anchors.Minimum.Y, Anchors.Maximum.Y);
			R.ZOrder = DirectCS->GetZOrder();
			R.Alignment = DirectCS->GetAlignment();
			R.bHasCanvasSlot = !bStretched;
		}

		const FWidgetTransform WT = IsValid(TransformTarget) ? TransformTarget->GetRenderTransform() : W->GetRenderTransform();
		R.RenderScale = FVector2D(
			FMath::IsFinite(WT.Scale.X) ? FMath::Max(FMath::Abs(static_cast<double>(WT.Scale.X)), 0.05) : 1.0,
			FMath::IsFinite(WT.Scale.Y) ? FMath::Max(FMath::Abs(static_cast<double>(WT.Scale.Y)), 0.05) : 1.0);
		R.RenderPivot = IsValid(TransformTarget) ? TransformTarget->GetRenderTransformPivot() : W->GetRenderTransformPivot();
		R.UnscaledLocalSize = LocalSz;
		R.bIsRotated = !FMath::IsNearlyZero(WT.Angle, 0.25f);
		if (IsValid(PreviewTheme))
		{
			if (const FUIForgeElementStyle* ElemSt = PreviewTheme->FindElementStyle(R.ElementName))
			{
				const UTexture2D* SliceTex = IsValid(ElemSt->IdleSprite) ? ElemSt->IdleSprite.Get() : ElemSt->ActiveSprite.Get();
				if (ElemSt->bUse9Slice && IsValid(SliceTex))
				{
					const FMargin EffPx = UUIForgeController::ComputeEffectiveNineSliceBorderPx(
						SliceTex,
						LocalSz,
						*ElemSt,
						PreviewTheme->Default9SliceMargin);
					const float VisScaleX = (!R.bIsRotated && LocalSz.X > 1.0 && FMath::IsFinite(LocalSz.X))
						? static_cast<float>(R.Size.X / LocalSz.X)
						: static_cast<float>(R.RenderScale.X);
					const float VisScaleY = (!R.bIsRotated && LocalSz.Y > 1.0 && FMath::IsFinite(LocalSz.Y))
						? static_cast<float>(R.Size.Y / LocalSz.Y)
						: static_cast<float>(R.RenderScale.Y);
					R.NineSliceRenderedPx = FMargin(
						EffPx.Left * VisScaleX,
						EffPx.Top * VisScaleY,
						EffPx.Right * VisScaleX,
						EffPx.Bottom * VisScaleY);
					R.bHasActive9Slice = true;
				}
			}
		}
		R.bIsText = W->IsA<UTextBlock>();
		R.bIsButton = W->IsA<UButton>();
		R.bIsUnmapped = LastBindingReport.UnmappedWidgetNames.Contains(R.ElementName);
		const FUIForgeContrastResult* CR = ContrastResultsMap.Find(R.ElementName);
		R.bIsLowContrast = (CR && CR->bIsLowContrast);
		Rects.Add(R);
	});

	LastCanvasRects = Rects;
	CanvasOverlay->SetElementRects(Rects);
	PushActiveDragContext(Rects);

	LastOverlayAbsSize = OverlayAbsSize;
	LastOverlayCanvasDims = ActiveCanvasDims;
	LastOverlayPan = CanvasPanOffset;
	LastOverlayZoom = CanvasZoom;
	LastOverlaySelected = SelectedElementName;
	bLastOverlayTestClickMode = bTestClickMode;
	OverlayRectRefreshFrames = FMath::Max(OverlayRectRefreshFrames - 1, 0);
}

void SUIForgeThemePreviewTab::RefreshDiagnostics()
{
	UWidgetTree* LiveTree = IsValid(PreviewWidget) ? PreviewWidget->WidgetTree.Get() : nullptr;
	LastBindingReport = FUIForgeBindingAnalyzer::Analyze(CustomWidgetBlueprint, LiveTree, PreviewTheme);

	ContrastResultsMap.Reset();
	LowContrastCount = 0;
	TArray<FUIForgeContrastResult> Results;
	FUIForgeContrastAnalyzer::AnalyzeAllTextElements(PreviewTheme, LiveTree, Results, LowContrastCount);
	for (FUIForgeContrastResult& R : Results)
	{
		ContrastResultsMap.Add(R.ElementName, MoveTemp(R));
	}

	TMap<FName, FVector2D> LiveButtonSizes;
	if (IsValid(LiveTree) && CanvasOverlay.IsValid())
	{
		const FGeometry& OverlayGeo = CanvasOverlay->GetCachedGeometry();
		if (OverlayGeo.GetAbsoluteSize().X >= 2.0f && OverlayGeo.GetAbsoluteSize().Y >= 2.0f)
		{
			LiveTree->ForEachWidget([&](UWidget* W)
			{
				if (W && W->IsA<UButton>())
				{
					if (TSharedPtr<SWidget> SlateW = W->GetCachedWidget())
					{
						const FGeometry& WGeo = SlateW->GetCachedGeometry();
						const FVector2D TL = OverlayGeo.AbsoluteToLocal(WGeo.GetAbsolutePosition());
						const FVector2D BR = OverlayGeo.AbsoluteToLocal(WGeo.GetAbsolutePosition() + WGeo.GetAbsoluteSize());
						const FVector2D Sz = BR - TL;
						if (Sz.X > 1.0f && Sz.Y > 1.0f)
						{
							LiveButtonSizes.Add(W->GetFName(), Sz);
						}
					}
				}
			});
		}
	}
	LastChecklistReport = FUIForgeProChecklistAnalyzer::Analyze(CustomWidgetBlueprint, LiveTree, PreviewTheme, &LiveButtonSizes);
}

void SUIForgeThemePreviewTab::ClearBeforeToggleBackup()
{
	BeforeToggleBackup.Elements.Reset();
	BeforeToggleBackup.FullGroups.Reset();
	BeforeToggleBackup.bValid = false;
	bShowBeforeSnapshot = false;
}

void SUIForgeThemePreviewTab::CaptureSessionSnapshot()
{
	SessionSnapshot.Elements.Reset();
	SessionSnapshot.FullGroups.Reset();
	SessionSnapshot.bValid = false;
	if (!IsValid(PreviewTheme)) { return; }
	SessionSnapshot.FullGroups = PreviewTheme->ScreenGroups;
	for (const FUIForgeElementGroup& Group : PreviewTheme->ScreenGroups)
	{
		for (const TPair<FName, FUIForgeElementStyle>& Pair : Group.Elements)
		{
			SessionSnapshot.Elements.Add(Pair.Key, Pair.Value);
		}
	}
	SessionSnapshot.bValid = true;
}

void SUIForgeThemePreviewTab::RestoreThemeFromSnapshot(const FUIForgeSessionSnapshot& Snapshot)
{
	if (!IsValid(PreviewTheme) || !Snapshot.bValid) { return; }
	if (Snapshot.FullGroups.Num() > 0 || PreviewTheme->ScreenGroups.Num() > 0)
	{
		PreviewTheme->ScreenGroups = Snapshot.FullGroups;
	}
}

void SUIForgeThemePreviewTab::ApplySnapshotComparison(bool bShowBefore)
{
	if (!IsValid(PreviewTheme) || !SessionSnapshot.bValid || bShowBeforeSnapshot == bShowBefore)
	{
		return;
	}
	if (bShowBefore)
	{
		ExitCompareDefaultSkinIfActive(true);
	}

	if (bShowBefore)
	{
		BeforeToggleBackup.Elements.Reset();
		BeforeToggleBackup.FullGroups = PreviewTheme->ScreenGroups;
		for (const FUIForgeElementGroup& Group : PreviewTheme->ScreenGroups)
		{
			for (const TPair<FName, FUIForgeElementStyle>& Pair : Group.Elements)
			{
				BeforeToggleBackup.Elements.Add(Pair.Key, Pair.Value);
			}
		}
		BeforeToggleBackup.bValid = true;
		RestoreThemeFromSnapshot(SessionSnapshot);
	}
	else if (BeforeToggleBackup.bValid)
	{
		RestoreThemeFromSnapshot(BeforeToggleBackup);
	}

	bShowBeforeSnapshot = bShowBefore;
	if (IsValid(ActiveController))
	{
		ActiveController->SetAllowEditorAudioPreview(bTestClickMode);
		ActiveController->SetPseudoLocEnabled(bPseudoLocEnabled);
		ActiveController->SetColorblindMode(ActiveColorblindMode);
		ActiveController->RefreshAllElements();
	}
	RebuildWidgetTreeList();
	RebuildSelectedElementInspector();
}

// ============================================================================
// Element Selection & Helpers (Immediate Updates — Zero Flash)
// ============================================================================

void SUIForgeThemePreviewTab::SelectElement(FName ElementName)
{
	if (SelectedElementName == ElementName)
	{
		return;
	}
	const FName PrevElem = SelectedElementName;
	if (!PrevElem.IsNone() && IsValid(ActiveController))
	{
		ActiveController->ClearElementManualStates(PrevElem);
		ActiveController->ClearElementLockedStateOverride(PrevElem);
	}
	ResetPendingTransactions();
	SelectedElementName = ElementName;
	ActivePreviewState = EUIForgePreviewState::Idle;
	bPreviewActiveState = false;
	if (!SelectedElementName.IsNone() && IsValid(ActiveController))
	{
		bPreviewActiveState = ActiveController->IsElementActiveState(SelectedElementName);
	}
	RebuildWidgetTreeList();
	RebuildSelectedElementInspector();
	RefreshCanvasOverlayRects();
}

bool SUIForgeThemePreviewTab::SelectFirstElementOfType(bool bPreferText, bool bPreferButton, bool bPreferPanel)
{
	if (!IsValid(PreviewWidget) || !IsValid(PreviewWidget->WidgetTree))
	{
		return false;
	}

	FName FoundName = NAME_None;
	PreviewWidget->WidgetTree->ForEachWidget([&](UWidget* W)
	{
		if (!FoundName.IsNone() || !IsValid(W)) { return; }
		const FString NameStr = W->GetName();
		if (NameStr.StartsWith(TEXT("Size_")) || NameStr.StartsWith(TEXT("LabelSize_")) || NameStr.StartsWith(TEXT("UIF_FXOverlay_")) || NameStr.StartsWith(TEXT("UIF_SliderFill_")))
		{
			return;
		}
		if (bPreferText && W->IsA<UTextBlock>())      { FoundName = W->GetFName(); }
		else if (bPreferButton && W->IsA<UButton>())  { FoundName = W->GetFName(); }
		else if (bPreferPanel && W->IsA<UBorder>())   { FoundName = W->GetFName(); }
	});

	if (!FoundName.IsNone())
	{
		SelectElement(FoundName);
		return true;
	}
	return false;
}

FUIForgeElementStyle* SUIForgeThemePreviewTab::GetSelectedStyleMutable()
{
	return (IsValid(PreviewTheme) && !SelectedElementName.IsNone())
		? PreviewTheme->FindElementStyleMutable(SelectedElementName)
		: nullptr;
}

const FUIForgeElementStyle* SUIForgeThemePreviewTab::GetSelectedStyle() const
{
	return (IsValid(PreviewTheme) && !SelectedElementName.IsNone())
		? PreviewTheme->FindElementStyle(SelectedElementName)
		: nullptr;
}

FName SUIForgeThemePreviewTab::ResolveElementGroupName(const UWidget* Widget)
{
	if (!IsValid(Widget)) { return TEXT("01. Panels & Cards"); }
	if (Widget->IsA<UBorder>())           { return TEXT("01. Panels & Cards"); }
	if (Widget->IsA<UButton>())           { return TEXT("02. Buttons"); }
	if (Widget->IsA<UProgressBar>())      { return TEXT("03. Progress Bars"); }
	if (Widget->IsA<UImage>())            { return TEXT("04. Images & Icons"); }
	if (Widget->IsA<UTextBlock>())        { return TEXT("05. Text Labels"); }
	if (Widget->IsA<USlider>() || Widget->IsA<UCheckBox>() || Widget->IsA<UEditableTextBox>()) { return TEXT("06. Inputs & Controls"); }
	if (Widget->IsA<UOverlay>() || Widget->IsA<UHorizontalBox>() || Widget->IsA<UVerticalBox>() || Widget->IsA<USizeBox>() || Widget->IsA<UScrollBox>() || Widget->IsA<UCanvasPanel>()) { return TEXT("07. Layout Containers"); }
	return TEXT("01. Panels & Cards");
}

bool SUIForgeThemePreviewTab::CanMutateCustomWidgetTree() const
{
	return SUIForgeStudioPrivate::IsSafeObjects()
		&& IsValid(CustomWidgetBlueprint)
		&& IsValid(CustomWidgetBlueprint->WidgetTree)
		&& FUIForgeWidgetTreeHelper::IsMutableGamePackage(CustomWidgetBlueprint)
		&& !bShowBeforeSnapshot
		&& !bComparingDefaultSkin
		&& !bShowingThemeSheetOverlay;
}

bool SUIForgeThemePreviewTab::IsDemoThemeAsset() const
{
	return IsValid(PreviewTheme) && PreviewTheme->GetPathName().StartsWith(TEXT("/UIForgeStudio/"));
}

bool SUIForgeThemePreviewTab::CanEditPreviewTheme() const
{
	return SUIForgeStudioPrivate::IsSafeObjects()
		&& IsValid(PreviewTheme)
		&& !IsDemoThemeAsset()
		&& !bShowBeforeSnapshot
		&& !bComparingDefaultSkin
		&& !bShowingThemeSheetOverlay;
}

bool SUIForgeThemePreviewTab::IsSelectedElementResizable() const
{
	if (SelectedElementName.IsNone() || !IsValid(PreviewWidget) || !IsValid(PreviewWidget->WidgetTree))
	{
		return true;
	}
	UWidget* W = PreviewWidget->WidgetTree->FindWidget(SelectedElementName);
	if (!IsValid(W)) { return true; }
	USizeBox* ParentSB = nullptr;
	UWidget* TransformTarget = UUIForgeController::ResolveTransformTarget(W, ParentSB);
	if (!IsValid(TransformTarget)) { TransformTarget = W; }
	if (IsValid(ParentSB)) { return true; }
	if (const UCanvasPanelSlot* CS = Cast<UCanvasPanelSlot>(TransformTarget->Slot))
	{
		const FAnchors Anchors = CS->GetAnchors();
		return FMath::IsNearlyEqual(Anchors.Minimum.X, Anchors.Maximum.X)
			&& FMath::IsNearlyEqual(Anchors.Minimum.Y, Anchors.Maximum.Y);
	}
	if (const UCanvasPanelSlot* DirectCS = Cast<UCanvasPanelSlot>(W->Slot))
	{
		const FAnchors Anchors = DirectCS->GetAnchors();
		return FMath::IsNearlyEqual(Anchors.Minimum.X, Anchors.Maximum.X)
			&& FMath::IsNearlyEqual(Anchors.Minimum.Y, Anchors.Maximum.Y);
	}
	return false;
}

FUIForgeElementStyle* SUIForgeThemePreviewTab::EnsureSelectedStyleMutable(FName FallbackGroup)
{
	if (!IsValid(PreviewTheme) || SelectedElementName.IsNone())
	{
		return nullptr;
	}
	FName ResolvedGroup = FallbackGroup;
	if (ResolvedGroup.IsNone())
	{
		if (IsValid(PreviewWidget) && IsValid(PreviewWidget->WidgetTree))
		{
			ResolvedGroup = ResolveElementGroupName(PreviewWidget->WidgetTree->FindWidget(SelectedElementName));
		}
		else
		{
			ResolvedGroup = TEXT("01. Panels & Cards");
		}
	}
	return PreviewTheme->FindOrAddElementStyle(ResolvedGroup, SelectedElementName);
}

void SUIForgeThemePreviewTab::ApplyLivePreviewEdit()
{
	if (!IsValid(PreviewTheme) || SelectedElementName.IsNone()) { return; }
	PreviewTheme->MarkPackageDirty();
	if (IsValid(ActiveController))
	{
		EnsureElementRegisteredInController(SelectedElementName);
		ActiveController->RefreshElement(SelectedElementName);
	}
	RequestOverlayRectRefresh(2);
	RefreshCanvasOverlayRects();
}

void SUIForgeThemePreviewTab::NotifyThemeEdited(bool bForceDetailsRefresh)
{
	if (!IsValid(PreviewTheme)) { return; }
	PreviewTheme->MarkPackageDirty();
	PreviewTheme->OnThemeChanged.Broadcast(PreviewTheme);
	if (IsValid(ActiveController))
	{
		ActiveController->RefreshElement(SelectedElementName);
	}
	RequestOverlayRectRefresh(2);
	if (bForceDetailsRefresh && bShowRawDetailsView && ThemeDetailsView.IsValid())
	{
		ThemeDetailsView->ForceRefresh();
	}
}

void SUIForgeThemePreviewTab::ApplyPreviewStateToSelected(EUIForgePreviewState NewState)
{
	ActivePreviewState = NewState;
	if (!IsValid(ActiveController) || SelectedElementName.IsNone())
	{
		return;
	}

	ActiveController->SetElementActiveState(SelectedElementName, bPreviewActiveState);

	switch (NewState)
	{
	case EUIForgePreviewState::Idle:
		ActiveController->ClearElementManualStates(SelectedElementName);
		ActiveController->ClearElementLockedStateOverride(SelectedElementName);
		break;
	case EUIForgePreviewState::Hover:
		ActiveController->SetElementManualStates(SelectedElementName, 1.0f, 0.0f, 0.0f);
		break;
	case EUIForgePreviewState::Pressed:
		ActiveController->SetElementManualStates(SelectedElementName, 0.0f, 1.0f, 0.0f);
		break;
	case EUIForgePreviewState::Disabled:
		ActiveController->SetElementManualStates(SelectedElementName, 0.0f, 0.0f, 1.0f);
		break;
	}
}

bool SUIForgeThemePreviewTab::IsSelectedElementText() const
{
	if (SelectedElementName.IsNone()) { return false; }
	if (IsValid(PreviewWidget) && IsValid(PreviewWidget->WidgetTree))
	{
		if (UWidget* Found = PreviewWidget->WidgetTree->FindWidget(SelectedElementName))
		{
			if (Found->IsA<UTextBlock>())
			{
				return true;
			}
			// Keep QUICK SWAP / COLOR / STATE cards visible for interactive input controls even when typography/text overrides are set.
			if (Found->IsA<UEditableTextBox>() || Found->IsA<UCheckBox>() || Found->IsA<USlider>())
			{
				return false;
			}
		}
	}
	if (const FUIForgeElementStyle* S = GetSelectedStyle())
	{
		return S->bOverrideText || S->bOverrideFontSize || S->bOverrideTextColor || S->bOverrideTextOutline;
	}
	return SelectedElementName.ToString().StartsWith(TEXT("Txt_"));
}

FText SUIForgeThemePreviewTab::GetSelectedTextDisplayValue() const
{
	if (const FUIForgeElementStyle* S = GetSelectedStyle())
	{
		if (S->bOverrideText)
		{
			return S->TextOverride;
		}
	}
	if (IsValid(ActiveController))
	{
		FText RealBaseText;
		if (ActiveController->GetElementBaseText(SelectedElementName, RealBaseText))
		{
			return RealBaseText;
		}
	}
	if (IsValid(PreviewWidget) && IsValid(PreviewWidget->WidgetTree))
	{
		if (const UTextBlock* TB = Cast<UTextBlock>(PreviewWidget->WidgetTree->FindWidget(SelectedElementName)))
		{
			return TB->GetText();
		}
		if (const UEditableTextBox* ETB = Cast<UEditableTextBox>(PreviewWidget->WidgetTree->FindWidget(SelectedElementName)))
		{
			return ETB->GetText();
		}
	}
	return FText::GetEmpty();
}

// ============================================================================
// Theme Observers & Tick
// ============================================================================

void SUIForgeThemePreviewTab::UnbindObservedTheme()
{
	if (ObservedThemeChangedHandle.IsValid())
	{
		if (SUIForgeStudioPrivate::IsSafeObjects() && ObservedTheme.IsValid())
		{
			ObservedTheme->OnThemeChanged.Remove(ObservedThemeChangedHandle);
		}
		ObservedThemeChangedHandle.Reset();
	}
	ObservedTheme.Reset();
}

void SUIForgeThemePreviewTab::RefreshCachedThemeHeader(UUIForgeThemeDataAsset* ThemeToInspect)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || !IsValid(ThemeToInspect))
	{
		CachedThemeName.Reset();
		CachedThemeElementCount = 0;
		return;
	}
	CachedThemeName = ThemeToInspect->GetName();
	TArray<FName> ElementNames;
	ThemeToInspect->GetAllElementNames(ElementNames);
	CachedThemeElementCount = ElementNames.Num();
}

void SUIForgeThemePreviewTab::HandleObservedThemeChanged(UUIForgeThemeDataAsset* ChangedTheme)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects()) { return; }
	if (ChangedTheme == ObservedTheme.Get())
	{
		RefreshCachedThemeHeader(ChangedTheme);
		RequestOverlayRectRefresh(2);
		bNeedsWidgetTreeRefresh = true;
		if (!bSuppressNextInspectorRebuild)
		{
			bNeedsInspectorCardsRefresh = true;
		}
		if (ActiveDrawer == EUIForgeDrawerTab::Themes)
		{
			bNeedsThemeBoardRefresh = true;
		}
	}
}

void SUIForgeThemePreviewTab::HandleBridgeStateChanged()
{
	bNeedsAIBridgeRefresh = true;
}

void SUIForgeThemePreviewTab::SyncObservedThemeBinding(UUIForgeThemeDataAsset* ThemeToObserve)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects()) { return; }
	UUIForgeThemeDataAsset* SafeTheme = IsValid(ThemeToObserve) ? ThemeToObserve : nullptr;
	if (ObservedTheme.Get() != SafeTheme)
	{
		UnbindObservedTheme();
		if (SafeTheme)
		{
			ObservedTheme = SafeTheme;
			ObservedThemeChangedHandle = SafeTheme->OnThemeChanged.AddSP(this, &SUIForgeThemePreviewTab::HandleObservedThemeChanged);
		}
	}
	RefreshCachedThemeHeader(SafeTheme);
}

void SUIForgeThemePreviewTab::SyncDetailsViewObject(UUIForgeThemeDataAsset* ThemeToInspect)
{
	SyncObservedThemeBinding(ThemeToInspect);
	// Never populate or flash the 100+ row raw IDetailsView while it is collapsed!
	if (!bShowRawDetailsView || !ThemeDetailsView.IsValid() || bIsSyncingDetailsView || !SUIForgeStudioPrivate::IsSafeObjects())
	{
		return;
	}
	UUIForgeThemeDataAsset* SafeTheme = IsValid(ThemeToInspect) ? ThemeToInspect : nullptr;
	TGuardValue<bool> SyncGuard(bIsSyncingDetailsView, true);
	ThemeDetailsView->SetObject(SafeTheme);
}

void SUIForgeThemePreviewTab::SetTheme(UUIForgeThemeDataAsset* InTheme)
{
	if (bIsSyncingDetailsView || !SUIForgeStudioPrivate::IsSafeObjects())
	{
		return;
	}

	const bool bWasComparingDefault = bComparingDefaultSkin;
	ExitCompareDefaultSkinIfActive(false);

	if (!bWasComparingDefault && InTheme == PreviewTheme && IsValid(PreviewWidget) && IsValid(ActiveController) && !bShowingThemeSheetOverlay)
	{
		return;
	}

	ResetPendingTransactions();
	StopStudioMusicPreview();
	ActivePreviewState = EUIForgePreviewState::Idle;
	bPreviewActiveState = false;
	if (bShowingThemeSheetOverlay)
	{
		CloseThemeSheetPreview();
	}
	PreviewTheme = InTheme;
	ExtraRegisteredElements.Reset();
	ClearBeforeToggleBackup();
	ClearThemeBoardResources();
	CaptureSessionSnapshot();
	RequestOverlayRectRefresh(2);

	if (!IsValid(PreviewWidget))
	{
		RebuildPreviewWidget();
		return;
	}

	if (UUIForgeShowcaseWidget* Showcase = Cast<UUIForgeShowcaseWidget>(PreviewWidget))
	{
		Showcase->ApplyPreviewTheme(InTheme);
		ActiveController = Showcase->Controller;
	}
	else if (UUIForgeTemplateWidget* TemplateWidget = Cast<UUIForgeTemplateWidget>(PreviewWidget))
	{
		TemplateWidget->ApplyTemplateTheme(InTheme);
		ActiveController = TemplateWidget->Controller;
	}
	else
	{
		if (IsValid(CustomWidgetController))
		{
			CustomWidgetController->SwapTheme(InTheme);
		}
		else if (IsValid(InTheme))
		{
			CustomWidgetController = UUIForgeBlueprintLibrary::ApplyUIForgeTheme(PreviewWidget, InTheme, true);
		}
		ActiveController = CustomWidgetController;
		SyncAccessibilityToActiveController();
	}

	if (IsValid(ActiveController))
	{
		ActiveController->SetAllowEditorAudioPreview(bTestClickMode);
	}

	SyncDetailsViewObject(PreviewTheme);
	RefreshHasMatchingDefaultTheme();
	RebuildWidgetTreeList();
	RebuildSelectedElementInspector();
	if (ActiveDrawer == EUIForgeDrawerTab::Themes)
	{
		RebuildThemesPanel();
	}
}

void SUIForgeThemePreviewTab::SetActiveDrawer(EUIForgeDrawerTab NewDrawer)
{
	if (ActiveDrawer == NewDrawer)
	{
		return;
	}
	ActiveDrawer = NewDrawer;
	RebuildActiveDrawer();
}

void SUIForgeThemePreviewTab::RefreshPreview()
{
	RebuildPreviewWidget();
}

void SUIForgeThemePreviewTab::ResetToShowcase()
{
	if (!SUIForgeStudioPrivate::IsSafeObjects()) { return; }
	ExitCompareDefaultSkinIfActive(false);
	ResetPendingTransactions();
	StopStudioMusicPreview();
	CloseThemeSheetPreview();
	ClearBeforeToggleBackup();
	CustomWidgetBlueprint = nullptr;
	CustomWidgetClass = nullptr;
	ActiveQuickThemeKey = NAME_None;
	ActiveMode = EUIForgeStudioMode::MaterialLab;
	PreviewTheme = LoadObject<UUIForgeThemeDataAsset>(nullptr, SUIForgeStudioPrivate::DefaultShowcaseThemePath);
	RebuildPreviewWidget();
	CaptureSessionSnapshot();
}

void SUIForgeThemePreviewTab::SwitchCanvasScreen(EUIForgeStudioMode NewMode)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects()) { return; }
	if (NewMode == EUIForgeStudioMode::ThemeBoard)
	{
		SetActiveDrawer(EUIForgeDrawerTab::Themes);
		return;
	}

	ExitCompareDefaultSkinIfActive(false);
	ResetPendingTransactions();
	StopStudioMusicPreview();
	CloseThemeSheetPreview();
	ClearBeforeToggleBackup();
	CustomWidgetBlueprint = nullptr;
	CustomWidgetClass = nullptr;
	ActiveQuickThemeKey = NAME_None;

	ActiveMode = NewMode;
	if (NewMode == EUIForgeStudioMode::MaterialLab)
	{
		if (!IsValid(PreviewTheme) || PreviewTheme->GetPathName().StartsWith(TEXT("/UIForgeStudio/Templates/")))
		{
			PreviewTheme = LoadObject<UUIForgeThemeDataAsset>(nullptr, SUIForgeStudioPrivate::DefaultShowcaseThemePath);
		}
	}
	else
	{
		const FString ThemePath = GetTemplateThemePath(NewMode, ActiveTemplateVariantName);
		UUIForgeThemeDataAsset* Loaded = LoadObject<UUIForgeThemeDataAsset>(nullptr, *ThemePath);
		if (!IsValid(Loaded) && !ActiveTemplateVariantName.IsEmpty())
		{
			Loaded = LoadObject<UUIForgeThemeDataAsset>(nullptr, *GetTemplateThemePath(NewMode, TEXT("")));
			ActiveTemplateVariantName.Reset();
		}
		if (IsValid(Loaded))
		{
			PreviewTheme = Loaded;
		}
	}

	SelectedElementName = NAME_None;
	RebuildPreviewWidget();
	CaptureSessionSnapshot();
	SelectFirstElementOfType(true, true, true);
	RebuildActiveDrawer();
}

void SUIForgeThemePreviewTab::SetStudioMode(EUIForgeStudioMode NewMode)
{
	SwitchCanvasScreen(NewMode);
}

void SUIForgeThemePreviewTab::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	if (!SUIForgeStudioPrivate::IsSafeObjects() || !FSlateApplication::IsInitialized() || !GEditor)
	{
		return;
	}

	// Reveal PreviewHost cleanly after 1 settle frame so zero unstyled/unpositioned flash occurs!
	if (SettleFramesRemaining > 0)
	{
		SettleFramesRemaining--;
		if (SettleFramesRemaining == 0 && PreviewHost.IsValid())
		{
			PreviewHost->SetVisibility(bTestClickMode ? EVisibility::Visible : EVisibility::HitTestInvisible);
			RequestOverlayRectRefresh(2);
		}
	}

	if (bNeedsAIBridgeRefresh)
	{
		bNeedsAIBridgeRefresh = false;
		if (ActiveDrawer == EUIForgeDrawerTab::AI)
		{
			RebuildAIBridgePanel();
		}
	}

	if (bNeedsThemeBoardRefresh)
	{
		bNeedsThemeBoardRefresh = false;
		if (ActiveDrawer == EUIForgeDrawerTab::Themes)
		{
			RebuildThemesPanel();
		}
	}

	if (bNeedsWidgetTreeRefresh)
	{
		bNeedsWidgetTreeRefresh = false;
		if (ActiveDrawer == EUIForgeDrawerTab::Elements)
		{
			RebuildWidgetTreeList();
		}
	}

	if (bNeedsInspectorCardsRefresh)
	{
		bNeedsInspectorCardsRefresh = false;
		RebuildSelectedElementInspector();
	}

	if (!IsValid(PreviewWidget))
	{
		if (bNeedsLazyRebuild)
		{
			bNeedsLazyRebuild = false;
			RebuildPreviewWidget();
		}
		return;
	}

	UWorld* WidgetWorld = PreviewWidget->GetWorld();
	if (!IsValid(WidgetWorld) || WidgetWorld->bIsTearingDown)
	{
		ClearPreviewWidget();
		bNeedsLazyRebuild = true;
		return;
	}

	if (IsValid(ActiveController))
	{
		ActiveController->Tick(FMath::Clamp(InDeltaTime, 0.0f, 0.05f));
	}

	if (CanvasOverlay.IsValid() && !bShowingThemeSheetOverlay)
	{
		const FVector2D CurOverlayAbsSize = CanvasOverlay->GetCachedGeometry().GetAbsoluteSize();
		const bool bOverlayStateChanged = (OverlayRectRefreshFrames > 0)
			|| CanvasOverlay->IsDragging()
			|| DoesSelectedElementHaveMotionFX()
			|| !CurOverlayAbsSize.Equals(LastOverlayAbsSize, 0.5)
			|| !ActiveCanvasDims.Equals(LastOverlayCanvasDims, 0.5)
			|| !CanvasPanOffset.Equals(LastOverlayPan, 0.25)
			|| !FMath::IsNearlyEqual(CanvasZoom, LastOverlayZoom, 0.001f)
			|| SelectedElementName != LastOverlaySelected
			|| bTestClickMode != bLastOverlayTestClickMode;
		if (bOverlayStateChanged)
		{
			RefreshCanvasOverlayRects();
		}
	}
}

FReply SUIForgeThemePreviewTab::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	auto IsEditableTextFocused = []() -> bool
	{
		if (FSlateApplication::IsInitialized())
		{
			if (TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetKeyboardFocusedWidget())
			{
				const FName WidgetType = Focused->GetType();
				return WidgetType == TEXT("SEditableText")
					|| WidgetType == TEXT("SEditableTextBox")
					|| WidgetType == TEXT("SMultiLineEditableText")
					|| WidgetType == TEXT("SMultiLineEditableTextBox");
			}
		}
		return false;
	};

	if (InKeyEvent.GetKey() == EKeys::H
		&& !bTestClickMode
		&& !bShowingThemeSheetOverlay
		&& !InKeyEvent.IsControlDown()
		&& !InKeyEvent.IsAltDown()
		&& !InKeyEvent.IsCommandDown()
		&& !IsEditableTextFocused())
	{
		if (!CanvasOverlay.IsValid() || !CanvasOverlay->IsDragging())
		{
			bShowSelectionChrome = !bShowSelectionChrome;
			if (CanvasOverlay.IsValid())
			{
				CanvasOverlay->Invalidate(EInvalidateWidgetReason::Paint);
			}
			return FReply::Handled();
		}
	}

	if (InKeyEvent.GetKey() == EKeys::F2
		&& !SelectedElementName.IsNone()
		&& !bShowBeforeSnapshot
		&& !bShowingThemeSheetOverlay)
	{
		if (IsEditableTextFocused())
		{
			return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
		}
		HandleRenameWidgetClicked(SelectedElementName);
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

void SUIForgeThemePreviewTab::HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
{
	if (!IsValid(PreviewWidget) || PreviewWidget->GetWorld() == World || bSessionEnded || bCleanupResources)
	{
		StopStudioMusicPreview();
		if (IsValid(PreviewWidget))
		{
			bNeedsLazyRebuild = true;
		}
		ClearPreviewWidget();
	}
}

void SUIForgeThemePreviewTab::HandleMapOpened(const FString& Filename, bool bAsTemplate)
{
	if (bNeedsLazyRebuild || !IsValid(PreviewWidget))
	{
		bNeedsLazyRebuild = false;
		RebuildPreviewWidget();
	}
}

bool SUIForgeThemePreviewTab::TryGetTemplatePresetForMode(EUIForgeStudioMode Mode, EUIForgeLayoutTemplate& OutPreset) const
{
	switch (Mode)
	{
	case EUIForgeStudioMode::ActionRPGHUD:     OutPreset = EUIForgeLayoutTemplate::ActionRPGHUD; return true;
	case EUIForgeStudioMode::MainMenu:         OutPreset = EUIForgeLayoutTemplate::MainMenu; return true;
	case EUIForgeStudioMode::InventoryLoadout: OutPreset = EUIForgeLayoutTemplate::InventoryLoadout; return true;
	case EUIForgeStudioMode::VictoryLootModal: OutPreset = EUIForgeLayoutTemplate::VictoryLootModal; return true;
	default: return false;
	}
}

FString SUIForgeThemePreviewTab::GetTemplateAssetSuffix(EUIForgeStudioMode Mode) const
{
	switch (Mode)
	{
	case EUIForgeStudioMode::ActionRPGHUD:     return TEXT("ActionRPG_HUD");
	case EUIForgeStudioMode::MainMenu:         return TEXT("MainMenu");
	case EUIForgeStudioMode::InventoryLoadout: return TEXT("InventoryLoadout");
	case EUIForgeStudioMode::VictoryLootModal: return TEXT("VictoryLootModal");
	default: return FString();
	}
}

FString SUIForgeThemePreviewTab::GetTemplateThemePath(EUIForgeStudioMode Mode, const FString& VariantSuffix) const
{
	const FString Suffix = GetTemplateAssetSuffix(Mode);
	if (Suffix.IsEmpty())
	{
		return FString();
	}
	const FString CleanVar = VariantSuffix.TrimStartAndEnd();
	if (CleanVar.IsEmpty() || CleanVar.Equals(TEXT("Flame"), ESearchCase::IgnoreCase) || CleanVar.Equals(TEXT("Default"), ESearchCase::IgnoreCase))
	{
		return FString::Printf(TEXT("/UIForgeStudio/Templates/DA_UIF_Template_%s.DA_UIF_Template_%s"), *Suffix, *Suffix);
	}
	return FString::Printf(TEXT("/UIForgeStudio/Templates/DA_UIF_Template_%s_%s.DA_UIF_Template_%s_%s"), *Suffix, *CleanVar, *Suffix, *CleanVar);
}

void SUIForgeThemePreviewTab::ApplyTemplateVariant(EUIForgeStudioMode Mode, const FString& VariantSuffix)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects()) { return; }
	const FString CleanVar = (VariantSuffix.Equals(TEXT("Flame"), ESearchCase::IgnoreCase) || VariantSuffix.Equals(TEXT("Default"), ESearchCase::IgnoreCase))
		? FString() : VariantSuffix.TrimStartAndEnd();
	ActiveTemplateVariantName = CleanVar;

	if (IsValid(CustomWidgetBlueprint) || ActiveMode != Mode)
	{
		SwitchCanvasScreen(Mode);
		return;
	}

	FString ThemePath = GetTemplateThemePath(Mode, CleanVar);
	UUIForgeThemeDataAsset* Loaded = LoadObject<UUIForgeThemeDataAsset>(nullptr, *ThemePath);
	if (!IsValid(Loaded) && !CleanVar.IsEmpty())
	{
		ActiveTemplateVariantName.Reset();
		ThemePath = GetTemplateThemePath(Mode, TEXT(""));
		Loaded = LoadObject<UUIForgeThemeDataAsset>(nullptr, *ThemePath);
	}
	if (IsValid(Loaded))
	{
		SetTheme(Loaded);
		ShowStudioToast(FText::Format(LOCTEXT("TplVariantOK", "Template skin: {0}"),
			FText::FromString(ActiveTemplateVariantName.IsEmpty() ? TEXT("Flame") : ActiveTemplateVariantName)), true);
	}
	else
	{
		ShowStudioToast(LOCTEXT("TplVariantMissing", "Could not load template skin asset."), false);
	}
}

FString SUIForgeThemePreviewTab::GetScreenDisplayLabel(EUIForgeStudioMode Mode) const
{
	if (IsValid(CustomWidgetBlueprint))
	{
		return CustomWidgetBlueprint->GetName();
	}
	switch (Mode)
	{
	case EUIForgeStudioMode::MaterialLab:      return TEXT("Showcase Lab");
	case EUIForgeStudioMode::ActionRPGHUD:     return TEXT("Action RPG HUD");
	case EUIForgeStudioMode::MainMenu:         return TEXT("Main Menu");
	case EUIForgeStudioMode::InventoryLoadout: return TEXT("Inventory Loadout");
	case EUIForgeStudioMode::VictoryLootModal:
	default:                                   return TEXT("Victory Loot Modal");
	}
}

UClass* SUIForgeThemePreviewTab::ResolveTargetWidgetClass() const
{
	if (SUIForgeStudioPrivate::IsValidUserWidgetClass(CustomWidgetClass))
	{
		return CustomWidgetClass;
	}
	if (ActiveMode != EUIForgeStudioMode::MaterialLab && ActiveMode != EUIForgeStudioMode::ThemeBoard)
	{
		const FString Suffix = GetTemplateAssetSuffix(ActiveMode);
		const FString Path = FString::Printf(TEXT("/UIForgeStudio/Templates/WBP_UIF_Template_%s.WBP_UIF_Template_%s_C"), *Suffix, *Suffix);
		UClass* Cls = LoadClass<UUserWidget>(nullptr, *Path);
		return SUIForgeStudioPrivate::IsValidUserWidgetClass(Cls) ? Cls : UUIForgeTemplateWidget::StaticClass();
	}
	UClass* ShowcaseCls = LoadClass<UUserWidget>(nullptr, SUIForgeStudioPrivate::DefaultShowcaseWidgetPath);
	return SUIForgeStudioPrivate::IsValidUserWidgetClass(ShowcaseCls) ? ShowcaseCls : UUIForgeShowcaseWidget::StaticClass();
}

void SUIForgeThemePreviewTab::RebuildPreviewWidget()
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || !FSlateApplication::IsInitialized() || !GEditor)
	{
		return;
	}

	ClearPreviewWidget();
	bNeedsLazyRebuild = false;

	if (IsValid(CustomWidgetBlueprint))
	{
		UClass* RefreshedClass = Cast<UClass>(CustomWidgetBlueprint->GeneratedClass);
		CustomWidgetClass = SUIForgeStudioPrivate::IsValidUserWidgetClass(RefreshedClass) ? RefreshedClass : nullptr;
	}

	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (!IsValid(World) || World->bIsTearingDown) { return; }

	UClass* TargetClass = ResolveTargetWidgetClass();
	if (!SUIForgeStudioPrivate::IsValidUserWidgetClass(TargetClass)) { return; }

	PreviewWidget = CreateWidget<UUserWidget>(World, TargetClass);
	if (!IsValid(PreviewWidget)) { return; }

	if (UUIForgeShowcaseWidget* Showcase = Cast<UUIForgeShowcaseWidget>(PreviewWidget))
	{
		auto LoadIfNull = [](TObjectPtr<UUIForgeThemeDataAsset>& Slot, const TCHAR* AssetPath)
		{
			if (!IsValid(Slot)) { Slot = LoadObject<UUIForgeThemeDataAsset>(nullptr, AssetPath); }
		};
		LoadIfNull(Showcase->PrimaryTheme, TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_NeonCyber2026.DA_UIF_Theme_NeonCyber2026"));
		LoadIfNull(Showcase->AlternateTheme, TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_LiquidGlass.DA_UIF_Theme_LiquidGlass"));
		LoadIfNull(Showcase->ThemeInfernoWave, TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_InfernoWave.DA_UIF_Theme_InfernoWave"));
		LoadIfNull(Showcase->ThemeRoyalMythic, TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_RoyalMythic.DA_UIF_Theme_RoyalMythic"));
		LoadIfNull(Showcase->ThemeFantasyRPG, TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_FantasyRPG.DA_UIF_Theme_FantasyRPG"));
		LoadIfNull(Showcase->ThemeArcadeFighter, TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_ArcadeFighter.DA_UIF_Theme_ArcadeFighter"));
		LoadIfNull(Showcase->ThemePureSprites9Slice, TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_PureSprites9Slice.DA_UIF_Theme_PureSprites9Slice"));
	}
	else if (UUIForgeTemplateWidget* TemplateWidget = Cast<UUIForgeTemplateWidget>(PreviewWidget))
	{
		EUIForgeLayoutTemplate Preset = EUIForgeLayoutTemplate::ActionRPGHUD;
		if (TryGetTemplatePresetForMode(ActiveMode, Preset)) { TemplateWidget->SetTemplatePreset(Preset); }
		if (IsValid(PreviewTheme)) { TemplateWidget->DefaultTheme = PreviewTheme; }
	}

	// Anti-flash sequence: hide PreviewHost, build Slate tree, apply theme & refresh ALL elements, force prepass, reveal on next frame!
	if (PreviewHost.IsValid())
	{
		PreviewHost->SetVisibility(EVisibility::Hidden);
		PreviewHost->SetContent(PreviewWidget->TakeWidget());
	}

	if (UUIForgeShowcaseWidget* Showcase = Cast<UUIForgeShowcaseWidget>(PreviewWidget))
	{
		Showcase->ApplyPreviewTheme(PreviewTheme);
		ActiveController = Showcase->Controller;
	}
	else if (UUIForgeTemplateWidget* TemplateWidget = Cast<UUIForgeTemplateWidget>(PreviewWidget))
	{
		TemplateWidget->ApplyTemplateTheme(PreviewTheme);
		ActiveController = TemplateWidget->Controller;
	}
	else if (IsValid(PreviewTheme))
	{
		CustomWidgetController = UUIForgeBlueprintLibrary::ApplyUIForgeTheme(PreviewWidget, PreviewTheme, true);
		ActiveController = CustomWidgetController;
		SyncAccessibilityToActiveController();
	}

	if (IsValid(ActiveController))
	{
		ActiveController->SetAllowEditorAudioPreview(bTestClickMode);
		ActiveController->SetPseudoLocEnabled(bPseudoLocEnabled);
		ActiveController->SetColorblindMode(ActiveColorblindMode);
		ActiveController->RefreshAllElements();
	}

	if (PreviewHost.IsValid())
	{
		PreviewHost->SlatePrepass(1.0f);
		SettleFramesRemaining = 1;
	}

	if (!SelectedElementName.IsNone())
	{
		const bool bInWidgetTree = IsValid(PreviewWidget->WidgetTree)
			&& PreviewWidget->WidgetTree->FindWidget(SelectedElementName) != nullptr;
		if (!bInWidgetTree && !ExtraRegisteredElements.Contains(SelectedElementName))
		{
			SelectedElementName = NAME_None;
			bPreviewActiveState = false;
			ActivePreviewState = EUIForgePreviewState::Idle;
		}
	}

	SyncDetailsViewObject(PreviewTheme);
	RefreshHasMatchingDefaultTheme();
	RebuildWidgetTreeList();
	RebuildSelectedElementInspector();
	bNeedsWidgetTreeRefresh = false;
	bNeedsInspectorCardsRefresh = false;
}

void SUIForgeThemePreviewTab::ClearThemeBoardResources()
{
	ThemeBoardBrushes.Reset();
	ThemeBoardMIDs.Reset();
}

void SUIForgeThemePreviewTab::ClearMaterialCarouselResources()
{
	MaterialCarouselBrushes.Reset();
	MaterialCarouselMIDs.Reset();
}

void SUIForgeThemePreviewTab::ClearPreviewWidget()
{
	UnbindObservedTheme();
	const bool bObjectsSafe = SUIForgeStudioPrivate::IsSafeObjects();

	if (ThemeDetailsView.IsValid() && bObjectsSafe && !bIsSyncingDetailsView)
	{
		TGuardValue<bool> SyncGuard(bIsSyncingDetailsView, true);
		ThemeDetailsView->SetObject(nullptr);
	}
	if (FSlateApplication::IsInitialized() && PreviewHost.IsValid())
	{
		PreviewHost->SetContent(SNullWidget::NullWidget);
	}
	if (FSlateApplication::IsInitialized() && ThemeSheetOverlayHost.IsValid())
	{
		ThemeSheetOverlayHost->SetContent(SNullWidget::NullWidget);
	}
	bShowingThemeSheetOverlay = false;
	bPreviewActiveState = false;
	ClearThemeBoardResources();
	ExtraRegisteredElements.Reset();

	if (bObjectsSafe)
	{
		if (IsValid(CustomWidgetController)) { CustomWidgetController->Unbind(); }
		if (IsValid(PreviewWidget))
		{
			if (UUIForgeShowcaseWidget* S = Cast<UUIForgeShowcaseWidget>(PreviewWidget))
			{
				if (IsValid(S->Controller)) { S->Controller->Unbind(); S->Controller = nullptr; }
			}
			else if (UUIForgeTemplateWidget* T = Cast<UUIForgeTemplateWidget>(PreviewWidget))
			{
				if (IsValid(T->Controller)) { T->Controller->Unbind(); T->Controller = nullptr; }
			}
			PreviewWidget->RemoveFromParent();
			PreviewWidget->MarkAsGarbage();
		}
	}

	CustomWidgetController = nullptr;
	ActiveController = nullptr;
	PreviewWidget = nullptr;
	PreviewSheetTheme = nullptr;
	SavedLiveThemeBeforeSheet = nullptr;
	bComparingDefaultSkin = false;
	SavedVariantThemeBeforeCompare = nullptr;
	ActiveCompareDefaultTheme = nullptr;
}

// ============================================================================
// Asset Pickers & Status Helpers
// ============================================================================

FString SUIForgeThemePreviewTab::GetThemePath() const { return IsValid(PreviewTheme) ? PreviewTheme->GetPathName() : FString(); }
void SUIForgeThemePreviewTab::OnThemePicked(const FAssetData& AssetData)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects()) { return; }
	ExitCompareDefaultSkinIfActive(false);
	UUIForgeThemeDataAsset* PickedTheme = Cast<UUIForgeThemeDataAsset>(AssetData.GetAsset());

	// One-file auto-pairing: DA_UIF_Theme_<Name> -> WBP_<Name> in the same /Game/ folder.
	if (IsValid(PickedTheme))
	{
		const FString PkgName = PickedTheme->GetPackage() ? PickedTheme->GetPackage()->GetName() : FString();
		const FString Folder = FPackageName::GetLongPackagePath(PkgName);
		const FString AssetName = PickedTheme->GetName();
		if (Folder.StartsWith(TEXT("/Game/"), ESearchCase::CaseSensitive)
			&& !Folder.Contains(TEXT("..")) && !Folder.Contains(TEXT("\\"))
			&& AssetName.StartsWith(TEXT("DA_UIF_Theme_")) && AssetName.Len() > 13)
		{
			const FString Suffix = AssetName.Mid(13);
			const FString CandidateWBPPkg = Folder + TEXT("/WBP_") + Suffix;
			const FString CandidateWBPObj = CandidateWBPPkg + TEXT(".WBP_") + Suffix;
			auto IsSafeAutoPairObjPath = [](const FString& ObjPath, const FString& LongPkg) -> bool
			{
				if (!UUIForgeEditorSettings::IsValidSessionGameObjectPath(ObjPath)) { return false; }
				TArray<FString> Segs;
				LongPkg.ParseIntoArray(Segs, TEXT("/"), true);
				for (const FString& Seg : Segs)
				{
					if (FUIForgePresetCatalog::IsWindowsReservedName(Seg)) { return false; }
				}
				return FPackageName::DoesPackageExist(LongPkg);
			};
			if (IsSafeAutoPairObjPath(CandidateWBPObj, CandidateWBPPkg))
			{
				if (UWidgetBlueprint* PairedWBP = LoadObject<UWidgetBlueprint>(nullptr, *CandidateWBPObj))
				{
					CloseThemeSheetPreview();
					ClearBeforeToggleBackup();
					CustomWidgetBlueprint = PairedWBP;
					CustomWidgetClass = SUIForgeStudioPrivate::IsValidUserWidgetClass(Cast<UClass>(PairedWBP->GeneratedClass))
						? Cast<UClass>(PairedWBP->GeneratedClass) : nullptr;
					ActiveQuickThemeKey = NAME_None;
					SelectedElementName = NAME_None;
					PreviewTheme = PickedTheme;
					SyncObservedThemeBinding(PreviewTheme);
					RefreshCachedThemeHeader(PreviewTheme);
					RebuildPreviewWidget();
					CaptureSessionSnapshot();
					SelectFirstElementOfType(true, true, true);
					RebuildActiveDrawer();
					PersistLastSessionPaths();
					ShowStudioToast(FText::Format(LOCTEXT("AutoPairedWBP", "Auto-paired {0}!"), FText::FromString(PairedWBP->GetName())), true);
					return;
				}
			}
		}
	}

	SetTheme(PickedTheme);
	PersistLastSessionPaths();
}

FString SUIForgeThemePreviewTab::GetCustomWidgetPath() const { return IsValid(CustomWidgetBlueprint) ? CustomWidgetBlueprint->GetPathName() : FString(); }
void SUIForgeThemePreviewTab::OnCustomWidgetPicked(const FAssetData& AssetData)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects()) { return; }
	ExitCompareDefaultSkinIfActive(false);
	ResetPendingTransactions();
	// H6: Reset snapshot/sheet state cleanly when switching custom WBP.
	CloseThemeSheetPreview();
	ClearBeforeToggleBackup();
	UWidgetBlueprint* WidgetBP = Cast<UWidgetBlueprint>(AssetData.GetAsset());
	CustomWidgetBlueprint = WidgetBP;
	CustomWidgetClass = (IsValid(WidgetBP) && SUIForgeStudioPrivate::IsValidUserWidgetClass(Cast<UClass>(WidgetBP->GeneratedClass)))
		? Cast<UClass>(WidgetBP->GeneratedClass) : nullptr;
	ActiveQuickThemeKey = NAME_None;
	SelectedElementName = NAME_None;

	// One-file auto-pairing: WBP_<Name> -> DA_UIF_Theme_<Name> in the same /Game/ folder.
	bool bAutoPairedTheme = false;
	FString PairedThemeName;
	if (IsValid(WidgetBP))
	{
		const FString PkgName = WidgetBP->GetPackage() ? WidgetBP->GetPackage()->GetName() : FString();
		const FString Folder = FPackageName::GetLongPackagePath(PkgName);
		const FString AssetName = WidgetBP->GetName();
		if (Folder.StartsWith(TEXT("/Game/"), ESearchCase::CaseSensitive)
			&& !Folder.Contains(TEXT("..")) && !Folder.Contains(TEXT("\\"))
			&& AssetName.StartsWith(TEXT("WBP_")) && AssetName.Len() > 4)
		{
			const FString Suffix = AssetName.Mid(4);
			const FString CandidateThemePkg = Folder + TEXT("/DA_UIF_Theme_") + Suffix;
			const FString CandidateThemeObj = CandidateThemePkg + TEXT(".DA_UIF_Theme_") + Suffix;
			auto IsSafeAutoPairObjPath = [](const FString& ObjPath, const FString& LongPkg) -> bool
			{
				if (!UUIForgeEditorSettings::IsValidSessionGameObjectPath(ObjPath)) { return false; }
				TArray<FString> Segs;
				LongPkg.ParseIntoArray(Segs, TEXT("/"), true);
				for (const FString& Seg : Segs)
				{
					if (FUIForgePresetCatalog::IsWindowsReservedName(Seg)) { return false; }
				}
				return FPackageName::DoesPackageExist(LongPkg);
			};
			if (IsSafeAutoPairObjPath(CandidateThemeObj, CandidateThemePkg))
			{
				if (UUIForgeThemeDataAsset* PairedTheme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *CandidateThemeObj))
				{
					PreviewTheme = PairedTheme;
					SyncObservedThemeBinding(PreviewTheme);
					RefreshCachedThemeHeader(PreviewTheme);
					bAutoPairedTheme = true;
					PairedThemeName = PairedTheme->GetName();
				}
			}
		}
	}

	RebuildPreviewWidget();
	CaptureSessionSnapshot();
	SelectFirstElementOfType(true, true, true);
	RebuildActiveDrawer();
	PersistLastSessionPaths();

	if (bAutoPairedTheme)
	{
		ShowStudioToast(FText::Format(LOCTEXT("AutoPairedTheme", "Auto-paired {0}!"), FText::FromString(PairedThemeName)), true);
	}
	// Warn clearly if user has a custom /Game/ WBP open while editing a plugin /UIForgeStudio/ theme.
	else if (IsValid(WidgetBP) && WidgetBP->GetPathName().StartsWith(TEXT("/Game/"))
		&& IsValid(PreviewTheme) && PreviewTheme->GetPathName().StartsWith(TEXT("/UIForgeStudio/")))
	{
		ShowStudioToast(LOCTEXT("PluginThemeWithGameWBPWarn", "Heads up: Custom /Game/ WBP is paired with a plugin /UIForgeStudio/ theme. Use COPY & RENAME to save theme edits safely in /Game/."), false);
	}
}

FString SUIForgeThemePreviewTab::GetSelectedSpritePath() const
{
	const FUIForgeElementStyle* S = GetSelectedStyle();
	return (S && IsValid(S->IdleSprite)) ? S->IdleSprite->GetPathName() : FString();
}
void SUIForgeThemePreviewTab::OnSelectedSpritePicked(const FAssetData& AssetData)
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone()) { return; }
	FScopedTransaction Tx(LOCTEXT("PickSprite", "UI Forge: Swap Sprite"));
	PreviewTheme->Modify();
	if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable())
	{
		S->IdleSprite = Cast<UTexture2D>(AssetData.GetAsset());
		const bool bHasMatConflict = IsValid(S->IdleSprite) && IsValid(S->IdleMaterial);
		NotifyThemeEdited(true);
		bNeedsInspectorCardsRefresh = true;
		if (bHasMatConflict)
		{
			ShowStudioToast(PreviewTheme->bPreferSpritesOverMaterials
				? LOCTEXT("SpriteMatWarnPreferSprite", "Sprite set — IdleMaterial is still assigned (overridden by Sprite). Click 'Clear All Mats' if unneeded.")
				: LOCTEXT("SpriteMatWarnPreferMat", "Sprite set, but IdleMaterial is overriding it! Click 'Clear All Mats' to display the sprite."), false);
		}
	}
}

FString SUIForgeThemePreviewTab::GetSelectedMaterialPath() const
{
	const FUIForgeElementStyle* S = GetSelectedStyle();
	return (S && IsValid(S->IdleMaterial)) ? S->IdleMaterial->GetPathName() : FString();
}
void SUIForgeThemePreviewTab::OnSelectedMaterialPicked(const FAssetData& AssetData)
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone()) { return; }
	UMaterialInterface* Mat = Cast<UMaterialInterface>(AssetData.GetAsset());
	if (IsValid(Mat) && !UUIForgeThemeDataAsset::IsValidUIMaterial(Mat))
	{
		ShowStudioToast(LOCTEXT("NonUIMatWarn", "Material must be in Material Domain: User Interface (MD_UI)."), false);
		return;
	}
	FScopedTransaction Tx(LOCTEXT("PickMat", "UI Forge: Swap Material"));
	PreviewTheme->Modify();
	if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable())
	{
		S->IdleMaterial = Mat;
		NotifyThemeEdited(true);
		bNeedsInspectorCardsRefresh = true;
	}
}

namespace SUIForgeStudioPrivate
{
	TObjectPtr<UTexture2D>* ResolveButtonStateSpriteSlot(FUIForgeElementStyle& Style, int32 SlotIndex)
	{
		switch (SlotIndex)
		{
		case 0: return &Style.IdleSprite;
		case 1: return &Style.HoveredSprite;
		case 2: return &Style.PressedSprite;
		case 3: return &Style.DisabledSprite;
		case 4: return &Style.ActiveSprite;
		case 5: return &Style.ActiveHoveredSprite;
		case 6: return &Style.ActivePressedSprite;
		case 7: return &Style.ActiveDisabledSprite;
		default: return nullptr;
		}
	}

	const TObjectPtr<UTexture2D>* ResolveButtonStateSpriteSlotConst(const FUIForgeElementStyle& Style, int32 SlotIndex)
	{
		switch (SlotIndex)
		{
		case 0: return &Style.IdleSprite;
		case 1: return &Style.HoveredSprite;
		case 2: return &Style.PressedSprite;
		case 3: return &Style.DisabledSprite;
		case 4: return &Style.ActiveSprite;
		case 5: return &Style.ActiveHoveredSprite;
		case 6: return &Style.ActivePressedSprite;
		case 7: return &Style.ActiveDisabledSprite;
		default: return nullptr;
		}
	}
}

bool SUIForgeThemePreviewTab::ShouldShowButtonStatesCard() const
{
	if (SelectedElementName.IsNone())
	{
		return false;
	}
	if (IsValid(PreviewWidget) && IsValid(PreviewWidget->WidgetTree))
	{
		if (Cast<UButton>(PreviewWidget->WidgetTree->FindWidget(SelectedElementName)) != nullptr)
		{
			return true;
		}
	}
	if (const FUIForgeElementStyle* S = GetSelectedStyle())
	{
		return IsValid(S->IdleSprite)
			|| IsValid(S->HoveredSprite)
			|| IsValid(S->PressedSprite)
			|| IsValid(S->DisabledSprite)
			|| IsValid(S->ActiveSprite)
			|| IsValid(S->ActiveHoveredSprite)
			|| IsValid(S->ActivePressedSprite)
			|| IsValid(S->ActiveDisabledSprite);
	}
	return false;
}

FString SUIForgeThemePreviewTab::GetButtonStateSpritePath(int32 SlotIndex) const
{
	const FUIForgeElementStyle* S = GetSelectedStyle();
	if (!S)
	{
		return FString();
	}
	if (const TObjectPtr<UTexture2D>* SlotPtr = SUIForgeStudioPrivate::ResolveButtonStateSpriteSlotConst(*S, SlotIndex))
	{
		return IsValid(SlotPtr->Get()) ? (*SlotPtr)->GetPathName() : FString();
	}
	return FString();
}

void SUIForgeThemePreviewTab::OnButtonStateSpritePicked(const FAssetData& AssetData, int32 SlotIndex)
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone())
	{
		return;
	}
	UTexture2D* Tex = Cast<UTexture2D>(AssetData.GetAsset());
	if (const FUIForgeElementStyle* Existing = GetSelectedStyle())
	{
		const TObjectPtr<UTexture2D>* ExistingSlot = SUIForgeStudioPrivate::ResolveButtonStateSpriteSlotConst(*Existing, SlotIndex);
		if (!ExistingSlot || ExistingSlot->Get() == Tex)
		{
			return;
		}
	}
	FScopedTransaction Tx(LOCTEXT("PickBtnStateSprite", "UI Forge: Set Button State Sprite"));
	PreviewTheme->Modify();
	FUIForgeElementStyle* S = EnsureSelectedStyleMutable();
	TObjectPtr<UTexture2D>* SlotPtr = S ? SUIForgeStudioPrivate::ResolveButtonStateSpriteSlot(*S, SlotIndex) : nullptr;
	if (!S || !SlotPtr || SlotPtr->Get() == Tex)
	{
		Tx.Cancel();
		return;
	}
	*SlotPtr = Tex;
	NotifyThemeEdited(true);
	bNeedsInspectorCardsRefresh = true;
}

FReply SUIForgeThemePreviewTab::HandleClearButtonStateSprite(int32 SlotIndex)
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone())
	{
		return FReply::Handled();
	}
	FScopedTransaction Tx(LOCTEXT("ClearBtnStateSprite", "UI Forge: Clear Button State Sprite"));
	PreviewTheme->Modify();
	FUIForgeElementStyle* S = EnsureSelectedStyleMutable();
	TObjectPtr<UTexture2D>* SlotPtr = S ? SUIForgeStudioPrivate::ResolveButtonStateSpriteSlot(*S, SlotIndex) : nullptr;
	if (!S || !SlotPtr || !IsValid(SlotPtr->Get()))
	{
		Tx.Cancel();
		return FReply::Handled();
	}
	*SlotPtr = nullptr;
	NotifyThemeEdited(true);
	bNeedsInspectorCardsRefresh = true;
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleApplyTopNav5x2Clicked()
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone())
	{
		return FReply::Handled();
	}
	FScopedTransaction Tx(LOCTEXT("ApplyTopNav5x2Tx", "UI Forge: Apply TopNav 5x2 Sprite Set"));
	PreviewTheme->Modify();
	if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable())
	{
		FString Summary;
		const bool bOk = FUIForgePresetCatalog::ApplyTopNav5x2PresetToStyle(*S, Summary);
		if (bOk)
		{
			NotifyThemeEdited(true);
			RebuildSelectedElementInspector();
		}
		else
		{
			Tx.Cancel();
		}
		ShowStudioToast(FText::FromString(Summary), bOk);
	}
	else
	{
		Tx.Cancel();
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleAutoFillButtonStateFolderClicked()
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone())
	{
		return FReply::Handled();
	}
	FScopedTransaction Tx(LOCTEXT("AutoFillBtnStatesTx", "UI Forge: Auto-Fill Button State Sprites"));
	PreviewTheme->Modify();
	if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable())
	{
		FString Summary;
		const int32 FilledCount = FUIForgePresetCatalog::AutoFillButtonStateSpritesFromFolder(*S, Summary);
		if (FilledCount > 0)
		{
			NotifyThemeEdited(true);
			RebuildSelectedElementInspector();
		}
		else
		{
			Tx.Cancel();
		}
		ShowStudioToast(FText::FromString(Summary), FilledCount > 0);
	}
	else
	{
		Tx.Cancel();
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleSwapActiveInactiveSpritesClicked()
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone())
	{
		return FReply::Handled();
	}
	FScopedTransaction Tx(LOCTEXT("SwapBtnStatesTx", "UI Forge: Swap Active and Inactive Sprites"));
	PreviewTheme->Modify();
	if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable())
	{
		const bool bIdentical = (S->IdleSprite == S->ActiveSprite)
			&& (S->HoveredSprite == S->ActiveHoveredSprite)
			&& (S->PressedSprite == S->ActivePressedSprite)
			&& (S->DisabledSprite == S->ActiveDisabledSprite);
		if (bIdentical)
		{
			Tx.Cancel();
			ShowStudioToast(LOCTEXT("SwapBtnStatesNoOp", "Active and Inactive sprite slots are already identical."), false);
			return FReply::Handled();
		}
		Swap(S->IdleSprite, S->ActiveSprite);
		Swap(S->HoveredSprite, S->ActiveHoveredSprite);
		Swap(S->PressedSprite, S->ActivePressedSprite);
		Swap(S->DisabledSprite, S->ActiveDisabledSprite);
		NotifyThemeEdited(true);
		RebuildSelectedElementInspector();
		ShowStudioToast(LOCTEXT("SwapBtnStatesOk", "Swapped Inactive ↔ Active button state sprites."), true);
	}
	else
	{
		Tx.Cancel();
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleClearButtonStateSpritesClicked()
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone() || !GetSelectedStyle())
	{
		return FReply::Handled();
	}
	FScopedTransaction Tx(LOCTEXT("ClearBtnStatesTx", "UI Forge: Clear Button State Sprites"));
	PreviewTheme->Modify();
	if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable())
	{
		const bool bAllEmpty =
			(S->IdleSprite.Get() == nullptr) && (S->HoveredSprite.Get() == nullptr) && (S->PressedSprite.Get() == nullptr) && (S->DisabledSprite.Get() == nullptr)
			&& (S->ActiveSprite.Get() == nullptr) && (S->ActiveHoveredSprite.Get() == nullptr) && (S->ActivePressedSprite.Get() == nullptr) && (S->ActiveDisabledSprite.Get() == nullptr);
		if (bAllEmpty)
		{
			Tx.Cancel();
			ShowStudioToast(LOCTEXT("ClearBtnStatesNoOp", "All 8 button state sprite slots are already empty."), false);
			return FReply::Handled();
		}
		S->IdleSprite = nullptr;
		S->HoveredSprite = nullptr;
		S->PressedSprite = nullptr;
		S->DisabledSprite = nullptr;
		S->ActiveSprite = nullptr;
		S->ActiveHoveredSprite = nullptr;
		S->ActivePressedSprite = nullptr;
		S->ActiveDisabledSprite = nullptr;
		NotifyThemeEdited(true);
		RebuildSelectedElementInspector();
		ShowStudioToast(LOCTEXT("ClearBtnStatesOk", "Cleared all 8 button state sprite slots."), true);
	}
	else
	{
		Tx.Cancel();
	}
	return FReply::Handled();
}

void SUIForgeThemePreviewTab::ApplyLayerOrderDelta(int32 Mode)
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone())
	{
		return;
	}
	const FUIForgeElementStyle* CurStyle = GetSelectedStyle();
	const int32 CurZ = CurStyle ? CurStyle->ZOrder : 0;

	int32 MinZ = CurZ;
	int32 MaxZ = CurZ;

	if (IsValid(PreviewWidget) && IsValid(PreviewWidget->WidgetTree))
	{
		UWidget* TargetWidget = PreviewWidget->WidgetTree->FindWidget(SelectedElementName);
		UPanelWidget* ParentPanel = IsValid(TargetWidget) ? TargetWidget->GetParent() : nullptr;
		PreviewWidget->WidgetTree->ForEachWidget([&](UWidget* W)
		{
			if (!IsValid(W)) { return; }
			if (UCanvasPanelSlot* CSlot = Cast<UCanvasPanelSlot>(W->Slot))
			{
				if (!IsValid(ParentPanel) || W->GetParent() == ParentPanel)
				{
					const int32 Z = CSlot->GetZOrder();
					MinZ = FMath::Min(MinZ, Z);
					MaxZ = FMath::Max(MaxZ, Z);
				}
			}
		});
	}

	if (IsValid(PreviewTheme))
	{
		for (const FUIForgeElementGroup& Grp : PreviewTheme->ScreenGroups)
		{
			for (const TPair<FName, FUIForgeElementStyle>& Pair : Grp.Elements)
			{
				if (Pair.Value.bOverrideZOrder)
				{
					MinZ = FMath::Min(MinZ, Pair.Value.ZOrder);
					MaxZ = FMath::Max(MaxZ, Pair.Value.ZOrder);
				}
			}
		}
	}

	int64 NewZ64 = static_cast<int64>(CurZ);
	if (Mode <= -2)      { NewZ64 = static_cast<int64>(MinZ) - 1; }
	else if (Mode == -1) { NewZ64 = static_cast<int64>(CurZ) - 1; }
	else if (Mode == 1)  { NewZ64 = static_cast<int64>(CurZ) + 1; }
	else if (Mode >= 2)  { NewZ64 = static_cast<int64>(MaxZ) + 1; }
	const int32 NewZ = static_cast<int32>(FMath::Clamp<int64>(NewZ64, -100, 1000));

	FScopedTransaction Tx(LOCTEXT("LayerOrderTx", "UI Forge: Change Layer Order"));
	PreviewTheme->Modify();
	if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable())
	{
		if (S->bOverrideZOrder && S->ZOrder == NewZ)
		{
			Tx.Cancel();
			return;
		}
		S->bOverrideZOrder = true;
		S->ZOrder = NewZ;
		NotifyThemeEdited(false);
		RefreshCanvasOverlayRects();
		RebuildSelectedElementInspector();
	}
	else
	{
		Tx.Cancel();
	}
}

void SUIForgeThemePreviewTab::PersistLastSessionPaths() const
{
	if (!SUIForgeStudioPrivate::IsSafeObjects())
	{
		return;
	}
	auto ExtractGameAssetPath = [](const UObject* Obj) -> FString
	{
		if (!IsValid(Obj))
		{
			return FString();
		}
		const UPackage* Pkg = Obj->GetOutermost();
		if (!Pkg || Pkg == GetTransientPackage() || Pkg->HasAnyFlags(RF_Transient))
		{
			return FString();
		}
		const FString ObjPath = Obj->GetPathName();
		if (!UUIForgeEditorSettings::IsValidSessionGameObjectPath(ObjPath))
		{
			return FString();
		}
		const FString PkgName = FPackageName::ObjectPathToPackageName(ObjPath);
		TArray<FString> Segments;
		PkgName.ParseIntoArray(Segments, TEXT("/"), true);
		for (const FString& Seg : Segments)
		{
			if (FUIForgePresetCatalog::IsWindowsReservedName(Seg))
			{
				return FString();
			}
		}
		return ObjPath;
	};

	const FString WBPPath = ExtractGameAssetPath(CustomWidgetBlueprint);
	const FString ThemePath = ExtractGameAssetPath(PreviewTheme);
	if (WBPPath.IsEmpty() && ThemePath.IsEmpty())
	{
		return;
	}
	if (UUIForgeEditorSettings* Settings = GetMutableDefault<UUIForgeEditorSettings>())
	{
		Settings->SaveLastSessionPaths(WBPPath, ThemePath);
	}
}

void SUIForgeThemePreviewTab::TryRestoreLastSession()
{
	if (!SUIForgeStudioPrivate::IsSafeObjects())
	{
		return;
	}
	const UUIForgeEditorSettings* Settings = GetDefault<UUIForgeEditorSettings>();
	if (!Settings)
	{
		return;
	}

	auto IsSafeGameObjectPath = [](const FString& Path, FString& OutPkgName) -> bool
	{
		if (!UUIForgeEditorSettings::IsValidSessionGameObjectPath(Path))
		{
			return false;
		}
		OutPkgName = FPackageName::ObjectPathToPackageName(Path);
		TArray<FString> Segments;
		OutPkgName.ParseIntoArray(Segments, TEXT("/"), true);
		for (const FString& Seg : Segments)
		{
			if (FUIForgePresetCatalog::IsWindowsReservedName(Seg))
			{
				return false;
			}
		}
		return FPackageName::DoesPackageExist(OutPkgName);
	};

	FString ThemePkgName;
	if (IsSafeGameObjectPath(Settings->LastThemePath, ThemePkgName))
	{
		if (UUIForgeThemeDataAsset* LoadedTheme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *Settings->LastThemePath))
		{
			PreviewTheme = LoadedTheme;
		}
	}

	FString WBPPkgName;
	if (IsSafeGameObjectPath(Settings->LastCustomWBPPath, WBPPkgName))
	{
		if (UWidgetBlueprint* LoadedWBP = LoadObject<UWidgetBlueprint>(nullptr, *Settings->LastCustomWBPPath))
		{
			UClass* GenClass = Cast<UClass>(LoadedWBP->GeneratedClass);
			if (SUIForgeStudioPrivate::IsValidUserWidgetClass(GenClass))
			{
				CustomWidgetBlueprint = LoadedWBP;
				CustomWidgetClass = GenClass;
			}
		}
	}
}

void SUIForgeThemePreviewTab::OpenTintColorPicker()
{
	if (!FSlateApplication::IsInitialized() || !CanEditPreviewTheme() || SelectedElementName.IsNone())
	{
		return;
	}

	PendingColorTx.Reset();
	if (TSharedPtr<SWindow> OldWin = ActiveColorPickerWindow.Pin())
	{
		OldWin->RequestDestroyWindow();
		ActiveColorPickerWindow.Reset();
	}

	const FName PinnedElem = SelectedElementName;
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	auto CanEditAttr = TAttribute<bool>::CreateLambda([WeakSelf, PinnedElem]()
	{
		const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
		return Self.IsValid() && Self->CanEditPreviewTheme() && !PinnedElem.IsNone() && Self->SelectedElementName == PinnedElem;
	});
	auto GetCurrentTint = [WeakSelf, PinnedElem]() -> FLinearColor
	{
		const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
		const FUIForgeElementStyle* S = (Self.IsValid() && IsValid(Self->PreviewTheme)) ? Self->PreviewTheme->FindElementStyle(PinnedElem) : nullptr;
		return S ? S->TintColor : FLinearColor::White;
	};
	auto BeginTintTx = [WeakSelf, PinnedElem]()
	{
		const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
		if (!Self.IsValid() || !Self->CanEditPreviewTheme() || PinnedElem.IsNone()) { return; }
		Self->PendingColorTx = MakeUnique<FScopedTransaction>(LOCTEXT("PickTintColorTx", "UI Forge: Pick Tint Color"));
		Self->PreviewTheme->Modify();
	};
	auto SetLiveTint = [WeakSelf, PinnedElem](const FLinearColor& NewColor)
	{
		const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
		if (!Self.IsValid() || !Self->CanEditPreviewTheme() || PinnedElem.IsNone()) { return; }
		FName GroupName = TEXT("01. Panels & Cards");
		if (IsValid(Self->PreviewWidget) && IsValid(Self->PreviewWidget->WidgetTree))
		{
			GroupName = Self->ResolveElementGroupName(Self->PreviewWidget->WidgetTree->FindWidget(PinnedElem));
		}
		if (FUIForgeElementStyle* S = Self->PreviewTheme->FindOrAddElementStyle(GroupName, PinnedElem))
		{
			S->TintColor = FLinearColor(
				FMath::IsFinite(NewColor.R) ? FMath::Clamp(NewColor.R, 0.0f, 4.0f) : 1.0f,
				FMath::IsFinite(NewColor.G) ? FMath::Clamp(NewColor.G, 0.0f, 4.0f) : 1.0f,
				FMath::IsFinite(NewColor.B) ? FMath::Clamp(NewColor.B, 0.0f, 4.0f) : 1.0f,
				FMath::IsFinite(NewColor.A) ? FMath::Clamp(NewColor.A, 0.0f, 1.0f) : 1.0f);
			if (S->bUseProceduralFX)
			{
				S->ProceduralFX.TintColor = S->TintColor;
			}
			Self->PreviewTheme->MarkPackageDirty();
			if (IsValid(Self->ActiveController))
			{
				Self->EnsureElementRegisteredInController(PinnedElem);
				Self->ActiveController->RefreshElement(PinnedElem);
			}
		}
	};
	auto EndTintTx = [WeakSelf]()
	{
		const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
		if (!Self.IsValid()) { return; }
		Self->PendingColorTx.Reset();
		if (Self->CanEditPreviewTheme())
		{
			Self->NotifyThemeEdited(false);
		}
	};
	auto CommitSpinTint = [WeakSelf, PinnedElem](const FLinearColor& NewColor)
	{
		const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
		if (!Self.IsValid() || !Self->CanEditPreviewTheme() || PinnedElem.IsNone()) { return; }
		FScopedTransaction Tx(LOCTEXT("PickTintColorTx", "UI Forge: Pick Tint Color"));
		Self->PreviewTheme->Modify();
		FName GroupName = TEXT("01. Panels & Cards");
		if (IsValid(Self->PreviewWidget) && IsValid(Self->PreviewWidget->WidgetTree))
		{
			GroupName = Self->ResolveElementGroupName(Self->PreviewWidget->WidgetTree->FindWidget(PinnedElem));
		}
		if (FUIForgeElementStyle* S = Self->PreviewTheme->FindOrAddElementStyle(GroupName, PinnedElem))
		{
			S->TintColor = FLinearColor(
				FMath::IsFinite(NewColor.R) ? FMath::Clamp(NewColor.R, 0.0f, 4.0f) : 1.0f,
				FMath::IsFinite(NewColor.G) ? FMath::Clamp(NewColor.G, 0.0f, 4.0f) : 1.0f,
				FMath::IsFinite(NewColor.B) ? FMath::Clamp(NewColor.B, 0.0f, 4.0f) : 1.0f,
				FMath::IsFinite(NewColor.A) ? FMath::Clamp(NewColor.A, 0.0f, 1.0f) : 1.0f);
			if (S->bUseProceduralFX)
			{
				S->ProceduralFX.TintColor = S->TintColor;
			}
			Self->NotifyThemeEdited(false);
		}
		else
		{
			Tx.Cancel();
		}
	};

	TSharedRef<SWindow> PickerWindow = SNew(SWindow)
		.Title(LOCTEXT("TintPickerWinTitle", "Tint Color Picker"))
		.ClientSize(FVector2D(300.0f, 340.0f))
		.SupportsMaximize(false)
		.SupportsMinimize(false)
		.SizingRule(ESizingRule::FixedSize)
		[
			SNew(SBorder)
			.BorderImage(FUIForgeStyle::SolidWhiteBrush())
			.BorderBackgroundColor(FSlateColor(FUIForgeStyle::BgDark()))
			.Padding(FMargin(12.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().FillHeight(1.0f).HAlign(HAlign_Center).Padding(0, 0, 0, 10)
				[
					SNew(SBox).WidthOverride(196.0f).HeightOverride(196.0f)
					[
						SNew(SColorWheel)
						.IsEnabled(CanEditAttr)
						.SelectedColor_Lambda([GetCurrentTint]()
						{
							return GetCurrentTint().LinearRGBToHSV();
						})
						.OnMouseCaptureBegin_Lambda([BeginTintTx]() { BeginTintTx(); })
						.OnValueChanged_Lambda([GetCurrentTint, SetLiveTint](FLinearColor NewHSV)
						{
							FLinearColor NewRGB = NewHSV.HSVToLinearRGB();
							NewRGB.A = GetCurrentTint().A;
							SetLiveTint(NewRGB);
						})
						.OnMouseCaptureEnd_Lambda([EndTintTx]() { EndTintTx(); })
					]
				]
				// R / G / B / A Spinboxes
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
					[
						SNew(SSpinBox<float>).IsEnabled(CanEditAttr).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).MinValue(0.0f).MaxValue(1.0f).Delta(0.01f)
						.Value_Lambda([GetCurrentTint]() { return GetCurrentTint().R; })
						.OnValueChanged_Lambda([GetCurrentTint, SetLiveTint](float V) { FLinearColor C = GetCurrentTint(); C.R = V; SetLiveTint(C); })
						.OnValueCommitted_Lambda([GetCurrentTint, CommitSpinTint](float V, ETextCommit::Type T) { if (T != ETextCommit::OnCleared && FMath::IsFinite(V)) { FLinearColor C = GetCurrentTint(); C.R = V; CommitSpinTint(C); } })
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
					[
						SNew(SSpinBox<float>).IsEnabled(CanEditAttr).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).MinValue(0.0f).MaxValue(1.0f).Delta(0.01f)
						.Value_Lambda([GetCurrentTint]() { return GetCurrentTint().G; })
						.OnValueChanged_Lambda([GetCurrentTint, SetLiveTint](float V) { FLinearColor C = GetCurrentTint(); C.G = V; SetLiveTint(C); })
						.OnValueCommitted_Lambda([GetCurrentTint, CommitSpinTint](float V, ETextCommit::Type T) { if (T != ETextCommit::OnCleared && FMath::IsFinite(V)) { FLinearColor C = GetCurrentTint(); C.G = V; CommitSpinTint(C); } })
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
					[
						SNew(SSpinBox<float>).IsEnabled(CanEditAttr).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).MinValue(0.0f).MaxValue(1.0f).Delta(0.01f)
						.Value_Lambda([GetCurrentTint]() { return GetCurrentTint().B; })
						.OnValueChanged_Lambda([GetCurrentTint, SetLiveTint](float V) { FLinearColor C = GetCurrentTint(); C.B = V; SetLiveTint(C); })
						.OnValueCommitted_Lambda([GetCurrentTint, CommitSpinTint](float V, ETextCommit::Type T) { if (T != ETextCommit::OnCleared && FMath::IsFinite(V)) { FLinearColor C = GetCurrentTint(); C.B = V; CommitSpinTint(C); } })
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SNew(SSpinBox<float>).IsEnabled(CanEditAttr).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).MinValue(0.0f).MaxValue(1.0f).Delta(0.01f)
						.Value_Lambda([GetCurrentTint]() { return GetCurrentTint().A; })
						.OnValueChanged_Lambda([GetCurrentTint, SetLiveTint](float V) { FLinearColor C = GetCurrentTint(); C.A = V; SetLiveTint(C); })
						.OnValueCommitted_Lambda([GetCurrentTint, CommitSpinTint](float V, ETextCommit::Type T) { if (T != ETextCommit::OnCleared && FMath::IsFinite(V)) { FLinearColor C = GetCurrentTint(); C.A = V; CommitSpinTint(C); } })
					]
				]
				// Alpha slider
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
					[
						SNew(STextBlock).Text(LOCTEXT("PickerAlphaLbl", "Alpha")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SSlider).IsEnabled(CanEditAttr).MinValue(0.0f).MaxValue(1.0f).StepSize(0.01f)
						.Value_Lambda([GetCurrentTint]() { return GetCurrentTint().A; })
						.OnMouseCaptureBegin_Lambda([BeginTintTx]() { BeginTintTx(); })
						.OnValueChanged_Lambda([GetCurrentTint, SetLiveTint](float V) { FLinearColor C = GetCurrentTint(); C.A = V; SetLiveTint(C); })
						.OnMouseCaptureEnd_Lambda([EndTintTx]() { EndTintTx(); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SColorBlock).Size(FVector2D(120.0f, 22.0f)).ShowBackgroundForAlpha(true).Color_Lambda([GetCurrentTint]() { return GetCurrentTint(); })
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("PickerDoneBtn", "Done"),
							FUIForgeStyle::CyanButtonStyle(),
							FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateLambda([WeakSelf]()
							{
								if (auto Self = WeakSelf.Pin())
								{
									Self->PendingColorTx.Reset();
									if (TSharedPtr<SWindow> Win = Self->ActiveColorPickerWindow.Pin())
									{
										Win->RequestDestroyWindow();
									}
									Self->ActiveColorPickerWindow.Reset();
								}
								return FReply::Handled();
							}),
							true, FMargin(12.0f, 4.0f), 9)
					]
				]
			]
		];

	PickerWindow->SetOnWindowClosed(FOnWindowClosed::CreateLambda([WeakSelf](const TSharedRef<SWindow>&)
	{
		if (const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
		{
			Self->PendingColorTx.Reset();
			Self->ActiveColorPickerWindow.Reset();
		}
	}));

	ActiveColorPickerWindow = PickerWindow;
	if (TSharedPtr<SWindow> ParentWin = FSlateApplication::Get().FindWidgetWindow(AsShared()))
	{
		FSlateApplication::Get().AddWindowAsNativeChild(PickerWindow, ParentWin.ToSharedRef());
	}
	else
	{
		FSlateApplication::Get().AddWindow(PickerWindow);
	}
}

FString SUIForgeThemePreviewTab::GetSelectedSoundPath(int32 SlotIndex) const
{
	const FUIForgeElementStyle* S = GetSelectedStyle();
	if (!S)
	{
		return FString();
	}
	const USoundBase* Sound = nullptr;
	if (SlotIndex == 0) { Sound = S->HoveredSound; }
	else if (SlotIndex == 1) { Sound = S->PressedSound; }
	else if (SlotIndex == 2) { Sound = S->LockedClickSound; }
	return IsValid(Sound) ? Sound->GetPathName() : FString();
}

void SUIForgeThemePreviewTab::OnSelectedSoundPicked(const FAssetData& AssetData, int32 SlotIndex)
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone()) { return; }
	USoundBase* Sound = Cast<USoundBase>(AssetData.GetAsset());
	FScopedTransaction Tx(LOCTEXT("PickSound", "UI Forge: Assign Element Sound"));
	PreviewTheme->Modify();
	if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable())
	{
		if (SlotIndex == 0) { S->HoveredSound = Sound; }
		else if (SlotIndex == 1) { S->PressedSound = Sound; }
		else if (SlotIndex == 2) { S->LockedClickSound = Sound; }
		NotifyThemeEdited(false);
	}
	else { Tx.Cancel(); }
}

FString SUIForgeThemePreviewTab::GetThemeAudioPath(int32 SlotIndex) const
{
	if (!IsValid(PreviewTheme)) { return FString(); }
	const USoundBase* Snd = nullptr;
	switch (SlotIndex)
	{
	case 0: Snd = PreviewTheme->ScreenMusic.Get(); break;
	case 1: Snd = PreviewTheme->ScreenOpenSound.Get(); break;
	case 2: Snd = PreviewTheme->ScreenCloseSound.Get(); break;
	case 3: Snd = PreviewTheme->DefaultHoverSound.Get(); break;
	case 4: Snd = PreviewTheme->DefaultClickSound.Get(); break;
	case 5: Snd = PreviewTheme->DefaultToggleSound.Get(); break;
	case 6: Snd = PreviewTheme->DefaultSliderTickSound.Get(); break;
	case 7: Snd = PreviewTheme->DefaultLockedSound.Get(); break;
	default: break;
	}
	return IsValid(Snd) ? Snd->GetPathName() : FString();
}

void SUIForgeThemePreviewTab::OnThemeAudioPicked(const FAssetData& AssetData, int32 SlotIndex)
{
	if (!CanEditPreviewTheme()) { return; }
	USoundBase* Snd = Cast<USoundBase>(AssetData.GetAsset());
	FScopedTransaction Tx(LOCTEXT("PickThemeAudioTx", "UI Forge: Assign Screen Audio"));
	PreviewTheme->Modify();
	switch (SlotIndex)
	{
	case 0: PreviewTheme->ScreenMusic = Snd; break;
	case 1: PreviewTheme->ScreenOpenSound = Snd; break;
	case 2: PreviewTheme->ScreenCloseSound = Snd; break;
	case 3: PreviewTheme->DefaultHoverSound = Snd; break;
	case 4: PreviewTheme->DefaultClickSound = Snd; break;
	case 5: PreviewTheme->DefaultToggleSound = Snd; break;
	case 6: PreviewTheme->DefaultSliderTickSound = Snd; break;
	case 7: PreviewTheme->DefaultLockedSound = Snd; break;
	default: Tx.Cancel(); return;
	}
	NotifyThemeEdited(false);
}

void SUIForgeThemePreviewTab::AuditionSound(USoundBase* Sound, bool bAsMusicLoop)
{
	if (!GEditor || !IsValid(Sound) || IsEngineExitRequested() || IsGarbageCollecting() || IsRunningCommandlet())
	{
		return;
	}
	if (!GEditor->CanPlayEditorSound())
	{
		return;
	}
	if (bAsMusicLoop)
	{
		const FString SoundPath = Sound->GetPathName();
		if (bMusicPreviewPlaying && ActivePreviewMusicPath == SoundPath)
		{
			StopStudioMusicPreview();
			return;
		}
		if (bMusicPreviewPlaying)
		{
			StopStudioMusicPreview();
		}
		if (UAudioComponent* Comp = GEditor->PlayPreviewSound(Sound))
		{
			Comp->bIsUISound = true;
			bMusicPreviewPlaying = true;
			ActivePreviewMusicPath = SoundPath;
		}
	}
	else
	{
		GEditor->PlayEditorSound(Sound);
	}
}

void SUIForgeThemePreviewTab::StopStudioMusicPreview()
{
	if (bMusicPreviewPlaying && GEditor && !IsEngineExitRequested() && !IsGarbageCollecting())
	{
		GEditor->ResetPreviewAudioComponent(nullptr);
	}
	bMusicPreviewPlaying = false;
	ActivePreviewMusicPath.Reset();
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildScreenAudioCard(const TWeakPtr<SUIForgeThemePreviewTab>& WeakSelf)
{
	auto MakeThemeSndRow = [WeakSelf](const FText& Label, int32 SlotIdx, bool bIsMusicRow = false) -> TSharedRef<SWidget>
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
			[
				SNew(SBox).WidthOverride(76.0f)
				[
					SNew(STextBlock).Text(Label).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(SObjectPropertyEntryBox)
				.AllowedClass(USoundBase::StaticClass())
				.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
				.ObjectPath_Lambda([WeakSelf, SlotIdx]() { auto S = WeakSelf.Pin(); return S.IsValid() ? S->GetThemeAudioPath(SlotIdx) : FString(); })
				.OnObjectChanged_Lambda([WeakSelf, SlotIdx](const FAssetData& AD) { if (auto S = WeakSelf.Pin()) { S->OnThemeAudioPicked(AD, SlotIdx); } })
				.AllowClear(true)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
			[
				SNew(SButton)
				.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
				.ContentPadding(FMargin(6, 2))
				.ToolTipText(bIsMusicRow ? LOCTEXT("PlayMusicTip", "Play or stop Screen Music preview.") : LOCTEXT("PlayThemeSndTip", "Preview this sound live."))
				.OnClicked_Lambda([WeakSelf, SlotIdx, bIsMusicRow]()
				{
					if (auto S = WeakSelf.Pin())
					{
						if (bIsMusicRow && S->bMusicPreviewPlaying)
						{
							S->StopStudioMusicPreview();
							return FReply::Handled();
						}
						const FString Path = S->GetThemeAudioPath(SlotIdx);
						if (!Path.IsEmpty())
						{
							if (USoundBase* Snd = LoadObject<USoundBase>(nullptr, *Path))
							{
								S->AuditionSound(Snd, bIsMusicRow);
							}
						}
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 8))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentCyan()))
					.Text_Lambda([WeakSelf, bIsMusicRow]()
					{
						auto S = WeakSelf.Pin();
						return (bIsMusicRow && S.IsValid() && S->bMusicPreviewPlaying) ? LOCTEXT("StopGlyph", "■") : LOCTEXT("PlayGlyph", "▶");
					})
				]
			];
	};

	return FUIForgeStyle::MakeCard(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				FUIForgeStyle::MakeSectionTitle(LOCTEXT("ScreenAudioHdr", "SCREEN AUDIO (MUSIC & OPEN SFX)"), FUIForgeStyle::AccentAmber(), 11)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
			[
				FUIForgeStyle::MakeInfoBadge(LOCTEXT("InfoScreenAudio", "Assign background looping music or jingle, screen/box/tooltip open & close sounds, and Theme-wide default button/checkbox/slider one-shots."))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f) [ SNullWidget::NullWidget ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SCheckBox)
				.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
				.IsChecked_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && IsValid(S->PreviewTheme) && S->PreviewTheme->bEnableUIAudio) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState NS)
				{
					auto S = WeakSelf.Pin();
					if (!S.IsValid() || !S->CanEditPreviewTheme()) { return; }
					FScopedTransaction Tx(LOCTEXT("ToggleUIAudioTx", "UI Forge: Toggle UI Audio"));
					S->PreviewTheme->Modify();
					S->PreviewTheme->bEnableUIAudio = (NS == ECheckBoxState::Checked);
					if (!S->PreviewTheme->bEnableUIAudio) { S->StopStudioMusicPreview(); }
					S->NotifyThemeEdited(false);
				})
				[
					SNew(STextBlock).Text(LOCTEXT("UIAudioOnLbl", "Enabled")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeThemeSndRow(LOCTEXT("ThSndMusic", "Screen Music"), 0, true) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 6)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
			[
				SNew(SCheckBox)
				.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
				.IsChecked_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && IsValid(S->PreviewTheme) && S->PreviewTheme->bLoopScreenMusic) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([WeakSelf](ECheckBoxState NS)
				{
					auto S = WeakSelf.Pin();
					if (!S.IsValid() || !S->CanEditPreviewTheme()) { return; }
					FScopedTransaction Tx(LOCTEXT("ToggleLoopMusicTx", "UI Forge: Toggle Loop Screen Music"));
					S->PreviewTheme->Modify();
					S->PreviewTheme->bLoopScreenMusic = (NS == ECheckBoxState::Checked);
					S->NotifyThemeEdited(false);
				})
				[
					SNew(STextBlock).Text(LOCTEXT("LoopMusicLbl", "Loop")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 3, 0)
			[
				SNew(STextBlock).Text(LOCTEXT("MusVolLbl", "Vol")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 6, 0)
			[
				SNew(SSpinBox<float>)
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
				.MinValue(0.0f).MaxValue(2.0f).Delta(0.05f)
				.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
				.Value_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && IsValid(S->PreviewTheme)) ? S->PreviewTheme->ScreenMusicVolume : 0.45f; })
				.OnBeginSliderMovement_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); if (S.IsValid() && S->CanEditPreviewTheme()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("MusVolTx", "UI Forge: Edit Music Volume")); S->PreviewTheme->Modify(); } })
				.OnValueChanged_Lambda([WeakSelf](float V) { auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) return; if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("MusVolTx", "UI Forge: Edit Music Volume")); S->PreviewTheme->Modify(); } S->PreviewTheme->ScreenMusicVolume = FMath::Clamp(V, 0.0f, 2.0f); })
				.OnEndSliderMovement_Lambda([WeakSelf](float) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; S->PendingEditTx.Reset(); if (S->CanEditPreviewTheme()) S->NotifyThemeEdited(false); })
				.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CT) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; if (CT == ETextCommit::OnCleared || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) { if (S->PendingEditTx.IsValid()) { S->PendingEditTx->Cancel(); S->PendingEditTx.Reset(); } return; } if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("MusVolTx", "UI Forge: Edit Music Volume")); S->PreviewTheme->Modify(); } S->PreviewTheme->ScreenMusicVolume = FMath::Clamp(V, 0.0f, 2.0f); S->NotifyThemeEdited(false); S->PendingEditTx.Reset(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 3, 0)
			[
				SNew(STextBlock).Text(LOCTEXT("MusFadeLbl", "Fade")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				SNew(SSpinBox<float>)
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
				.MinValue(0.0f).MaxValue(4.0f).Delta(0.05f)
				.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
				.Value_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && IsValid(S->PreviewTheme)) ? S->PreviewTheme->ScreenMusicFadeSec : 0.35f; })
				.OnBeginSliderMovement_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); if (S.IsValid() && S->CanEditPreviewTheme()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("MusFadeTx", "UI Forge: Edit Music Fade")); S->PreviewTheme->Modify(); } })
				.OnValueChanged_Lambda([WeakSelf](float V) { auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) return; if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("MusFadeTx", "UI Forge: Edit Music Fade")); S->PreviewTheme->Modify(); } S->PreviewTheme->ScreenMusicFadeSec = FMath::Clamp(V, 0.0f, 4.0f); })
				.OnEndSliderMovement_Lambda([WeakSelf](float) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; S->PendingEditTx.Reset(); if (S->CanEditPreviewTheme()) S->NotifyThemeEdited(false); })
				.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CT) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; if (CT == ETextCommit::OnCleared || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) { if (S->PendingEditTx.IsValid()) { S->PendingEditTx->Cancel(); S->PendingEditTx.Reset(); } return; } if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("MusFadeTx", "UI Forge: Edit Music Fade")); S->PreviewTheme->Modify(); } S->PreviewTheme->ScreenMusicFadeSec = FMath::Clamp(V, 0.0f, 4.0f); S->NotifyThemeEdited(false); S->PendingEditTx.Reset(); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeThemeSndRow(LOCTEXT("ThSndOpen", "Open Box/Tip"), 1) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeThemeSndRow(LOCTEXT("ThSndClose", "Close Sound"), 2) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 3)
		[
			SNew(STextBlock).Text(LOCTEXT("ThDefSfxHdr", "THEME DEFAULT ONE-SHOTS")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentCyan()))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeThemeSndRow(LOCTEXT("ThSndHover", "Def. Hover"), 3) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeThemeSndRow(LOCTEXT("ThSndClick", "Def. Click"), 4) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeThemeSndRow(LOCTEXT("ThSndToggle", "Def. Toggle"), 5) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeThemeSndRow(LOCTEXT("ThSndTick", "Slider Tick"), 6) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2) [ MakeThemeSndRow(LOCTEXT("ThSndLock", "Def. Locked"), 7) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
			[
				SNew(STextBlock).Text(LOCTEXT("SfxVolLbl", "SFX Vol")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 6, 0)
			[
				SNew(SSpinBox<float>)
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
				.MinValue(0.0f).MaxValue(2.0f).Delta(0.05f)
				.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
				.Value_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && IsValid(S->PreviewTheme)) ? S->PreviewTheme->UIAudioVolume : 0.85f; })
				.OnBeginSliderMovement_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); if (S.IsValid() && S->CanEditPreviewTheme()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SfxVolTx", "UI Forge: Edit SFX Volume")); S->PreviewTheme->Modify(); } })
				.OnValueChanged_Lambda([WeakSelf](float V) { auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) return; if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SfxVolTx", "UI Forge: Edit SFX Volume")); S->PreviewTheme->Modify(); } S->PreviewTheme->UIAudioVolume = FMath::Clamp(V, 0.0f, 2.0f); })
				.OnEndSliderMovement_Lambda([WeakSelf](float) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; S->PendingEditTx.Reset(); if (S->CanEditPreviewTheme()) S->NotifyThemeEdited(false); })
				.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CT) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; if (CT == ETextCommit::OnCleared || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) { if (S->PendingEditTx.IsValid()) { S->PendingEditTx->Cancel(); S->PendingEditTx.Reset(); } return; } if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SfxVolTx", "UI Forge: Edit SFX Volume")); S->PreviewTheme->Modify(); } S->PreviewTheme->UIAudioVolume = FMath::Clamp(V, 0.0f, 2.0f); S->NotifyThemeEdited(false); S->PendingEditTx.Reset(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
			[
				SNew(STextBlock).Text(LOCTEXT("SfxJitterLbl", "Jitter")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				SNew(SSpinBox<float>)
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
				.MinValue(0.0f).MaxValue(0.25f).Delta(0.01f)
				.ToolTipText(LOCTEXT("SfxJitterTip", "Subtle random pitch variation (±range) for tactile one-shots."))
				.IsEnabled_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme(); })
				.Value_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); return (S.IsValid() && IsValid(S->PreviewTheme)) ? S->PreviewTheme->UIAudioPitchJitter : 0.04f; })
				.OnBeginSliderMovement_Lambda([WeakSelf]() { auto S = WeakSelf.Pin(); if (S.IsValid() && S->CanEditPreviewTheme()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SfxJitterTx", "UI Forge: Edit SFX Pitch Jitter")); S->PreviewTheme->Modify(); } })
				.OnValueChanged_Lambda([WeakSelf](float V) { auto S = WeakSelf.Pin(); if (!S.IsValid() || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) return; if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SfxJitterTx", "UI Forge: Edit SFX Pitch Jitter")); S->PreviewTheme->Modify(); } S->PreviewTheme->UIAudioPitchJitter = FMath::Clamp(V, 0.0f, 0.25f); })
				.OnEndSliderMovement_Lambda([WeakSelf](float) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; S->PendingEditTx.Reset(); if (S->CanEditPreviewTheme()) S->NotifyThemeEdited(false); })
				.OnValueCommitted_Lambda([WeakSelf](float V, ETextCommit::Type CT) { auto S = WeakSelf.Pin(); if (!S.IsValid()) return; if (CT == ETextCommit::OnCleared || !S->CanEditPreviewTheme() || !FMath::IsFinite(V)) { if (S->PendingEditTx.IsValid()) { S->PendingEditTx->Cancel(); S->PendingEditTx.Reset(); } return; } if (!S->PendingEditTx.IsValid()) { S->PendingEditTx = MakeUnique<FScopedTransaction>(LOCTEXT("SfxJitterTx", "UI Forge: Edit SFX Pitch Jitter")); S->PreviewTheme->Modify(); } S->PreviewTheme->UIAudioPitchJitter = FMath::Clamp(V, 0.0f, 0.25f); S->NotifyThemeEdited(false); S->PendingEditTx.Reset(); })
			]
		],
		FMargin(12, 10));
}

void SUIForgeThemePreviewTab::SyncAccessibilityToActiveController()
{
	if (IsValid(ActiveController))
	{
		ActiveController->SetPseudoLocEnabled(bPseudoLocEnabled);
		ActiveController->SetColorblindMode(ActiveColorblindMode);
	}
}

FReply SUIForgeThemePreviewTab::HandleWrapSafeZoneClicked()
{
	if (!CanMutateCustomWidgetTree())
	{
		ShowStudioToast(LOCTEXT("NoCustomWBPForSafeZone", "Pick a custom WBP_* asset first (and exit Before/Sheet preview) to wrap its root in USafeZone."), false);
		return FReply::Handled();
	}

	FString Msg;
	const bool bOk = FUIForgeProChecklistAnalyzer::WrapWidgetBlueprintRootInSafeZone(CustomWidgetBlueprint, Msg);
	ShowStudioToast(FText::FromString(Msg), bOk);
	if (bOk && !Msg.StartsWith(TEXT("Already wrapped")))
	{
		RebuildPreviewWidget();
	}
	return FReply::Handled();
}

bool SUIForgeThemePreviewTab::IsShowcaseActive() const { return Cast<UUIForgeShowcaseWidget>(PreviewWidget) != nullptr; }

FText SUIForgeThemePreviewTab::GetInspectorHeaderText() const
{
	if (CachedThemeName.IsEmpty()) { return LOCTEXT("NoThemeHdr", "No Theme Selected"); }
	return FText::Format(LOCTEXT("ThemeHdrFmt", "{0} ({1} elements)"), FText::FromString(CachedThemeName), FText::AsNumber(CachedThemeElementCount));
}

FText SUIForgeThemePreviewTab::GetBridgeStatusText() const
{
	if (UUIForgeMCPEditorSubsystem* B = SUIForgeStudioPrivate::GetBridgeSubsystem())
	{
		if (B->IsBridgeRunning())
		{
			return FText::FromString(FString::Printf(TEXT("AI :%d"), B->GetBoundPort()));
		}
	}
	return LOCTEXT("BridgeOfflinePill", "AI :OFF");
}

FSlateColor SUIForgeThemePreviewTab::GetBridgeStatusColor() const
{
	if (UUIForgeMCPEditorSubsystem* B = SUIForgeStudioPrivate::GetBridgeSubsystem())
	{
		return FSlateColor(B->IsBridgeRunning() ? FUIForgeStyle::StatusGreen() : FUIForgeStyle::StatusDanger());
	}
	return FSlateColor(FUIForgeStyle::TextMuted());
}

// ============================================================================
// Canvas Overlay Callbacks
// ============================================================================

void SUIForgeThemePreviewTab::EnsureElementRegisteredInController(FName ElementName)
{
	if (ElementName.IsNone() || !IsValid(ActiveController) || !IsValid(PreviewWidget) || !IsValid(PreviewWidget->WidgetTree))
	{
		return;
	}
	if (ExtraRegisteredElements.Contains(ElementName))
	{
		return;
	}

	UWidget* ChildWidget = PreviewWidget->WidgetTree->FindWidget(ElementName);
	if (!IsValid(ChildWidget))
	{
		return;
	}

	// H9: Use shared UUIForgeController::ResolveTransformTarget rule identically across discovery, overlay & registration.
	USizeBox* ParentSB = nullptr;
	UWidget* TransformTarget = UUIForgeController::ResolveTransformTarget(ChildWidget, ParentSB);
	if (!IsValid(TransformTarget)) { TransformTarget = ChildWidget; }

	ActiveController->RegisterWidgetElement(ElementName, TransformTarget, ChildWidget, ParentSB);
	ExtraRegisteredElements.Add(ElementName);
}

void SUIForgeThemePreviewTab::HandleCanvasSelectElement(FName ElementName)
{
	SelectElement(ElementName);
}

void SUIForgeThemePreviewTab::HandleCanvasOffsetChanged(FName ElementName, FVector2D NewOffset)
{
	if (!CanEditPreviewTheme() || ElementName.IsNone()) { return; }
	if (!FMath::IsFinite(NewOffset.X) || !FMath::IsFinite(NewOffset.Y)) { return; }
	PreviewTheme->Modify();
	const FName GroupName = (IsValid(PreviewWidget) && IsValid(PreviewWidget->WidgetTree))
		? ResolveElementGroupName(PreviewWidget->WidgetTree->FindWidget(ElementName))
		: TEXT("01. Panels & Cards");
	if (FUIForgeElementStyle* S = PreviewTheme->FindOrAddElementStyle(GroupName, ElementName))
	{
		S->PositionOffset = FVector2D(FMath::Clamp(NewOffset.X, -4000.0, 4000.0), FMath::Clamp(NewOffset.Y, -4000.0, 4000.0));
		PreviewTheme->MarkPackageDirty();
		if (IsValid(ActiveController))
		{
			EnsureElementRegisteredInController(ElementName);
			ActiveController->RefreshElement(ElementName);
		}
		RequestOverlayRectRefresh(2);
	}
}

void SUIForgeThemePreviewTab::HandleCanvasSizeChanged(FName ElementName, FVector2D NewSize)
{
	if (!CanEditPreviewTheme() || ElementName.IsNone()) { return; }
	if (!FMath::IsFinite(NewSize.X) || !FMath::IsFinite(NewSize.Y)) { return; }
	PreviewTheme->Modify();
	const FName GroupName = (IsValid(PreviewWidget) && IsValid(PreviewWidget->WidgetTree))
		? ResolveElementGroupName(PreviewWidget->WidgetTree->FindWidget(ElementName))
		: TEXT("01. Panels & Cards");
	if (FUIForgeElementStyle* S = PreviewTheme->FindOrAddElementStyle(GroupName, ElementName))
	{
		S->SizeOverride = FVector2D(FMath::Clamp(NewSize.X, 8.0, 4096.0), FMath::Clamp(NewSize.Y, 8.0, 4096.0));
		PreviewTheme->MarkPackageDirty();
		if (IsValid(ActiveController))
		{
			EnsureElementRegisteredInController(ElementName);
			ActiveController->RefreshElement(ElementName);
		}
		RequestOverlayRectRefresh(2);
	}
}

void SUIForgeThemePreviewTab::HandleCanvasDragEnded(FName ElementName)
{
	if (!CanEditPreviewTheme()) { return; }
	if (IsValid(PreviewTheme))
	{
		PreviewTheme->OnThemeChanged.Broadcast(PreviewTheme);
	}
	// Let OnThemeChanged coalesce inspector rebuild via bNeedsInspectorCardsRefresh (zero redundant rebuild flicker!).
}

void SUIForgeThemePreviewTab::HandleCanvasDeleteElement(FName ElementName)
{
	HandleDeleteWidget(ElementName);
}

void SUIForgeThemePreviewTab::HandleCanvasRenameElement(FName ElementName)
{
	HandleRenameWidgetClicked(ElementName);
}

void SUIForgeThemePreviewTab::HandleCanvasElementContextMenu(FName ElementName, const FVector2D& ScreenPos)
{
	OpenElementContextMenu(ElementName, ScreenPos);
}

void SUIForgeThemePreviewTab::OpenThemeSheetPreview(UUIForgeThemeDataAsset* SheetTheme)
{
	if (!IsValid(SheetTheme) || !ThemeSheetOverlayHost.IsValid() || !SUIForgeStudioPrivate::IsSafeObjects())
	{
		return;
	}

	ExitCompareDefaultSkinIfActive(true);
	ResetPendingTransactions();
	if (!bShowingThemeSheetOverlay)
	{
		SavedLiveThemeBeforeSheet = PreviewTheme;
	}
	PreviewSheetTheme = SheetTheme;
	bShowingThemeSheetOverlay = true;

	// Hold previous sheet brushes alive across SetContent() so old SImage widgets never read freed pointers.
	TArray<TSharedPtr<FSlateBrush>> OldBrushes = MoveTemp(ThemeBoardBrushes);
	TArray<TObjectPtr<UMaterialInstanceDynamic>> OldMIDs = MoveTemp(ThemeBoardMIDs);
	ThemeBoardBrushes.Reset();
	ThemeBoardMIDs.Reset();

	ThemeSheetOverlayHost->SetContent(BuildThemeSheetPreviewWidget(SheetTheme));
	OldBrushes.Reset();
	OldMIDs.Reset();

	if (ActiveDrawer == EUIForgeDrawerTab::Themes)
	{
		RebuildThemesPanel();
	}
}

void SUIForgeThemePreviewTab::CloseThemeSheetPreview()
{
	if (!bShowingThemeSheetOverlay && !IsValid(PreviewSheetTheme))
	{
		return;
	}
	bShowingThemeSheetOverlay = false;

	TArray<TSharedPtr<FSlateBrush>> OldBrushes = MoveTemp(ThemeBoardBrushes);
	TArray<TObjectPtr<UMaterialInstanceDynamic>> OldMIDs = MoveTemp(ThemeBoardMIDs);
	ThemeBoardBrushes.Reset();
	ThemeBoardMIDs.Reset();

	if (FSlateApplication::IsInitialized() && ThemeSheetOverlayHost.IsValid())
	{
		ThemeSheetOverlayHost->SetContent(SNullWidget::NullWidget);
	}
	OldBrushes.Reset();
	OldMIDs.Reset();

	if (IsValid(SavedLiveThemeBeforeSheet))
	{
		PreviewTheme = SavedLiveThemeBeforeSheet;
	}
	PreviewSheetTheme = nullptr;
	SavedLiveThemeBeforeSheet = nullptr;

	if (ActiveDrawer == EUIForgeDrawerTab::Themes)
	{
		RebuildThemesPanel();
	}
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildThemeSheetPreviewWidget(UUIForgeThemeDataAsset* SheetTheme)
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	TSharedRef<SWrapBox> CardsWrap = SNew(SWrapBox)
		.UseAllottedSize(true)
		.InnerSlotPadding(FVector2D(10.0f, 10.0f));

	if (IsValid(SheetTheme))
	{
		int32 Count = 0;
		for (const FUIForgeElementGroup& Group : SheetTheme->ScreenGroups)
		{
			if (Count >= 40) { break; }
			for (const TPair<FName, FUIForgeElementStyle>& Pair : Group.Elements)
			{
				if (Count >= 40) { break; }
				const FName& ElemName = Pair.Key;
				const FUIForgeElementStyle& Elem = Pair.Value;
				TSharedPtr<FSlateBrush> SwatchBrush;
				if (IsValid(Elem.IdleMaterial) && UUIForgeThemeDataAsset::IsValidUIMaterial(Elem.IdleMaterial))
				{
					if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Elem.IdleMaterial, GetTransientPackage()))
					{
						MID->SetScalarParameterValue(TEXT("bEnableAnim"), 1.0f);
						MID->SetScalarParameterValue(TEXT("AnimSpeed"), 1.0f);
						MID->SetScalarParameterValue(TEXT("FillPercent"), 0.75f);
						ThemeBoardMIDs.Add(MID);
						SwatchBrush = MakeShared<FSlateBrush>();
						SwatchBrush->SetResourceObject(MID);
						SwatchBrush->DrawAs = ESlateBrushDrawType::Image;
						SwatchBrush->ImageSize = FVector2D(168.0f, 54.0f);
						ThemeBoardBrushes.Add(SwatchBrush);
					}
				}
				else if (IsValid(Elem.IdleSprite))
				{
					SwatchBrush = MakeShared<FSlateBrush>();
					SwatchBrush->SetResourceObject(Elem.IdleSprite);
					SwatchBrush->DrawAs = ESlateBrushDrawType::Image;
					SwatchBrush->ImageSize = FVector2D(168.0f, 54.0f);
					ThemeBoardBrushes.Add(SwatchBrush);
				}

				const FString DisplayStr = (Elem.bOverrideText && !Elem.TextOverride.IsEmpty())
					? Elem.TextOverride.ToString()
					: ElemName.ToString();
				const int32 PreviewFontSize = Elem.bOverrideFontSize
					? FMath::Clamp(static_cast<int32>(Elem.FontSize * 0.65f), 9, 16)
					: 10;
				const FLinearColor PreviewTextColor = Elem.bOverrideTextColor
					? Elem.TextColor
					: FUIForgeStyle::TextPrimary();

				CardsWrap->AddSlot()
				[
					SNew(SBox).WidthOverride(196.0f)
					[
						FUIForgeStyle::MakeCard(
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
							[
								SNew(STextBlock)
								.Text(FText::FromName(ElemName))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentCyan()))
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)
							[
								SNew(SBox).HeightOverride(54.0f)
								[
									SwatchBrush.IsValid()
										? StaticCastSharedRef<SWidget>(SNew(SImage).Image(SwatchBrush.Get()))
										: StaticCastSharedRef<SWidget>(
											SNew(SBorder)
											.BorderImage(FUIForgeStyle::SolidWhiteBrush())
											.BorderBackgroundColor(FSlateColor(Elem.TintColor))
											.HAlign(HAlign_Center)
											.VAlign(VAlign_Center)
											[
												SNew(STextBlock)
												.Text(FText::FromString(DisplayStr.Left(20)))
												.Font(FCoreStyle::GetDefaultFontStyle("Bold", PreviewFontSize))
												.ColorAndOpacity(FSlateColor(PreviewTextColor))
											])
								]
							]
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(STextBlock)
								.Text(FText::FromString(FString::Printf(TEXT("%s • %d FX"), *Group.GroupName.ToString(), Elem.FXLayers.Num())))
								.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
								.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
							],
							FMargin(9, 8))
					]
				];
				Count++;
			}
		}
	}

	return SNew(SBorder)
		.BorderImage(FUIForgeStyle::SolidWhiteBrush())
		.BorderBackgroundColor(FSlateColor(FUIForgeStyle::BgDark()))
		.Padding(FMargin(14.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
			[
				FUIForgeStyle::MakeCard(
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("BackToLiveScreenBtn", "← Back to Live Screen"),
							FUIForgeStyle::AmberButtonStyle(),
							FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateLambda([WeakSelf]()
							{
								if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
								{
									Self->CloseThemeSheetPreview();
								}
								return FReply::Handled();
							}),
							true, FMargin(12, 6), 10)
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(FText::Format(LOCTEXT("SheetTitleFmt", "THEME SHEET: {0}"), FText::FromString(IsValid(SheetTheme) ? SheetTheme->GetName() : TEXT("None"))))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(LOCTEXT("SheetSafeSub", "Theme-only asset preview. Your open screen and its theme are untouched."))
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("ApplySheetToOpenBtn", "Apply to Open Screen"),
							FUIForgeStyle::CyanButtonStyle(),
							FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateLambda([WeakSelf, WeakTheme = TWeakObjectPtr<UUIForgeThemeDataAsset>(SheetTheme)]()
							{
								if (TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
								{
									if (WeakTheme.IsValid())
									{
										Self->SetTheme(WeakTheme.Get());
										Self->ShowStudioToast(FText::Format(LOCTEXT("SheetAppliedToast", "Applied {0} to open screen."), FText::FromString(WeakTheme->GetName())), true);
									}
								}
								return FReply::Handled();
							}),
							true, FMargin(10, 6), 9)
					],
					FMargin(12, 10), true)
			]
			+ SVerticalBox::Slot().FillHeight(1.0f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					CardsWrap
				]
			]
		];
}

FReply SUIForgeThemePreviewTab::HandleOpenThemeSheetClicked(FString ObjectPath)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects())
	{
		return FReply::Handled();
	}
	if (UUIForgeThemeDataAsset* Loaded = LoadObject<UUIForgeThemeDataAsset>(nullptr, *ObjectPath))
	{
		OpenThemeSheetPreview(Loaded);
	}
	else
	{
		ShowStudioToast(FText::Format(LOCTEXT("SheetLoadFail", "Failed to load theme asset: {0}"), FText::FromString(ObjectPath)), false);
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleImportPNGClicked()
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || !FSlateApplication::IsInitialized() || IsRunningCommandlet())
	{
		return FReply::Handled();
	}
	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::TryGet();
	if (!DesktopPlatform)
	{
		ShowStudioToast(LOCTEXT("NoDesktopPlat", "OS file dialog is unavailable."), false);
		return FReply::Handled();
	}

	const void* ParentWindowHandle = FSlateApplication::IsInitialized() ? FSlateApplication::Get().FindBestParentWindowHandleForDialogs(nullptr) : nullptr;
	TArray<FString> SelectedFiles;
	const bool bPicked = DesktopPlatform->OpenFileDialog(
		ParentWindowHandle,
		TEXT("Import PNG Sprite into UI Forge Library"),
		FPaths::ProjectDir(),
		TEXT(""),
		TEXT("PNG Images (*.png)|*.png"),
		EFileDialogFlags::None,
		SelectedFiles);
	if (!bPicked || SelectedFiles.Num() == 0)
	{
		return FReply::Handled();
	}

	const FString SourceFile = SelectedFiles[0];
	if (!FPaths::GetExtension(SourceFile).Equals(TEXT("png"), ESearchCase::IgnoreCase))
	{
		ShowStudioToast(LOCTEXT("OnlyPNGAllowed", "Only .png image files are supported."), false);
		return FReply::Handled();
	}

	const int64 FileSize = IFileManager::Get().FileSize(*SourceFile);
	constexpr int64 MaxPNGBytes = 32LL * 1024LL * 1024LL;
	if (FileSize <= 8 || FileSize > MaxPNGBytes)
	{
		ShowStudioToast(LOCTEXT("BadPNGSize", "PNG file must be between 9 bytes and 32 MiB."), false);
		return FReply::Handled();
	}

	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *SourceFile) || Bytes.Num() <= 8 || static_cast<int64>(Bytes.Num()) > MaxPNGBytes)
	{
		ShowStudioToast(LOCTEXT("ReadPNGFail", "Failed to read selected PNG file (or file exceeds 32 MiB)."), false);
		return FReply::Handled();
	}

	// Verify PNG signature magic bytes.
	const uint8 PngSig[8] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
	if (FMemory::Memcmp(Bytes.GetData(), PngSig, 8) != 0)
	{
		ShowStudioToast(LOCTEXT("BadPNGHeader", "Selected file is not a valid PNG image."), false);
		return FReply::Handled();
	}

	const FString BaseName = FUIForgePresetCatalog::SanitizeSafePackageName(FPaths::GetBaseFilename(SourceFile), TEXT("UIF_Sprite"));
	const FString DestFolder = TEXT("/Game/UIForgeAssets/Textures");
	FString AssetName = BaseName;
	FString PackagePath = DestFolder + TEXT("/") + AssetName;
	int32 Suffix = 1;
	while ((FPackageName::DoesPackageExist(PackagePath) || FindPackage(nullptr, *PackagePath) != nullptr) && Suffix < 1000)
	{
		AssetName = FString::Printf(TEXT("%s_%d"), *BaseName, Suffix++);
		PackagePath = DestFolder + TEXT("/") + AssetName;
	}
	if (Suffix >= 1000 || !FPackageName::IsValidLongPackageName(PackagePath))
	{
		ShowStudioToast(LOCTEXT("TooManySameNamePNG", "Could not allocate a unique package name for this PNG."), false);
		return FReply::Handled();
	}

	const bool bPackageAlreadyExisted = (FindPackage(nullptr, *PackagePath) != nullptr);
	UPackage* Package = CreatePackage(*PackagePath);
	if (!IsValid(Package))
	{
		ShowStudioToast(LOCTEXT("CreatePkgFail", "Failed to create destination texture package."), false);
		return FReply::Handled();
	}
	Package->FullyLoad();
	if (FindObject<UObject>(Package, *AssetName) != nullptr)
	{
		ShowStudioToast(LOCTEXT("PkgObjCollision", "An object with that name already exists in the target package."), false);
		return FReply::Handled();
	}

	FScopedTransaction Tx(LOCTEXT("ImportPNGTx", "UI Forge: Import PNG Sprite"));
	UTextureFactory* TexFactory = NewObject<UTextureFactory>(GetTransientPackage());
	TexFactory->SuppressImportOverwriteDialog();
	TexFactory->bCreateMaterial = false;
	TexFactory->LODGroup = TEXTUREGROUP_UI;
	TexFactory->CompressionSettings = TC_EditorIcon;

	const uint8* BufferPtr = Bytes.GetData();
	const uint8* BufferEnd = BufferPtr + Bytes.Num();
	UTexture2D* NewTex = Cast<UTexture2D>(TexFactory->FactoryCreateBinary(
		UTexture2D::StaticClass(),
		Package,
		*AssetName,
		RF_Public | RF_Standalone | RF_Transactional,
		nullptr,
		TEXT("png"),
		BufferPtr,
		BufferEnd,
		GWarn));

	if (!IsValid(NewTex))
	{
		Tx.Cancel();
		if (!bPackageAlreadyExisted)
		{
			Package->MarkAsGarbage();
		}
		ShowStudioToast(LOCTEXT("ImportTexFail", "Unreal TextureFactory failed to import the PNG."), false);
		return FReply::Handled();
	}

	// Crisp mobile/desktop UI texture settings.
	NewTex->CompressionSettings = TC_EditorIcon;
	NewTex->MipGenSettings = TMGS_NoMipmaps;
	NewTex->NeverStream = true;
	NewTex->SRGB = true;
	NewTex->LODGroup = TEXTUREGROUP_UI;
	NewTex->UpdateResource();
	NewTex->PostEditChange();

	FAssetRegistryModule::AssetCreated(NewTex);
	Package->MarkPackageDirty();

	const FString PackageFilename = FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetAssetPackageExtension());
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(PackageFilename), true);
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	SaveArgs.Error = GError;
	const bool bSaved = UPackage::SavePackage(Package, NewTex, *PackageFilename, SaveArgs);

	bTextureCacheValid = false;
	ActiveAssetTab = EUIForgeAssetLibraryTab::Sprites;
	if (ActiveAssetScope == EUIForgeAssetScope::Plugin)
	{
		ActiveAssetScope = EUIForgeAssetScope::All;
	}
	MaterialSearchText.Reset();
	AssetsPageIndex = 0;
	RebuildMaterialSwatches();

	ShowStudioToast(
		bSaved
			? FText::Format(LOCTEXT("PNGImportOK", "Imported & saved {0} to {1}!"), FText::FromString(AssetName), FText::FromString(DestFolder))
			: FText::Format(LOCTEXT("PNGImportUnsaved", "Imported {0} (unsaved — Ctrl+S to save)."), FText::FromString(AssetName)),
		true);
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleImportFontClicked()
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || !FSlateApplication::IsInitialized() || IsRunningCommandlet() || !CanEditPreviewTheme())
	{
		return FReply::Handled();
	}

	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::TryGet();
	if (!DesktopPlatform)
	{
		ShowStudioToast(LOCTEXT("NoDesktopPlatFont", "OS file dialog is unavailable."), false);
		return FReply::Handled();
	}

	const void* ParentWindowHandle = FSlateApplication::Get().FindBestParentWindowHandleForDialogs(nullptr);
	TArray<FString> SelectedFiles;
	const bool bPicked = DesktopPlatform->OpenFileDialog(
		ParentWindowHandle,
		TEXT("Import TTF/OTF Font into UI Forge Library"),
		FPaths::ProjectDir(),
		TEXT(""),
		TEXT("Font Files (*.ttf;*.otf)|*.ttf;*.otf"),
		EFileDialogFlags::None,
		SelectedFiles);
	if (!bPicked || SelectedFiles.Num() == 0)
	{
		return FReply::Handled();
	}

	const FString SourceFile = SelectedFiles[0];
	if (!IFileManager::Get().FileExists(*SourceFile))
	{
		ShowStudioToast(LOCTEXT("FontFileMissing", "Selected font file does not exist."), false);
		return FReply::Handled();
	}

	const FString Ext = FPaths::GetExtension(SourceFile).ToLower();
	if (Ext != TEXT("ttf") && Ext != TEXT("otf"))
	{
		ShowStudioToast(LOCTEXT("OnlyFontExtAllowed", "Only .ttf and .otf font files are supported."), false);
		return FReply::Handled();
	}

	const int64 FileSize = IFileManager::Get().FileSize(*SourceFile);
	constexpr int64 MaxFontBytes = 64LL * 1024LL * 1024LL;
	if (FileSize <= 0 || FileSize >= MaxFontBytes)
	{
		ShowStudioToast(LOCTEXT("BadFontSize", "Font file must be larger than 0 bytes and smaller than 64 MiB."), false);
		return FReply::Handled();
	}

	const FString DestFolder = TEXT("/Game/UIForgeAssets/Fonts");
	const FString DestDiskDir = FPaths::ProjectContentDir() / TEXT("UIForgeAssets/Fonts");
	IFileManager::Get().MakeDirectory(*DestDiskDir, true);

	FString BaseName = FUIForgePresetCatalog::SanitizeSafePackageName(FPaths::GetBaseFilename(SourceFile), TEXT("UIF_Font"));
	BaseName = BaseName.Left(59);
	if (!FPackageName::IsValidLongPackageName(DestFolder + TEXT("/") + BaseName))
	{
		ShowStudioToast(LOCTEXT("BadFontPkgName", "Could not generate a valid package name for this font."), false);
		return FReply::Handled();
	}

	TStrongObjectPtr<UAssetImportTask> Task(NewObject<UAssetImportTask>(GetTransientPackage()));
	if (!Task.IsValid())
	{
		ShowStudioToast(LOCTEXT("FontTaskFail", "Failed to create AssetImportTask for font import."), false);
		return FReply::Handled();
	}
	Task->Filename = SourceFile;
	Task->DestinationPath = DestFolder;
	Task->DestinationName = BaseName;
	Task->bAutomated = true;
	Task->bReplaceExisting = false;
	Task->bSave = true;

	IAssetTools::Get().ImportAssetTasks({ Task.Get() });

	UFont* ImportedFont = nullptr;
	UFontFace* ImportedFontFace = nullptr;
	for (UObject* Obj : Task->GetObjects())
	{
		if (!IsValid(Obj)) { continue; }
		if (!ImportedFont)
		{
			ImportedFont = Cast<UFont>(Obj);
		}
		if (!ImportedFontFace)
		{
			ImportedFontFace = Cast<UFontFace>(Obj);
		}
	}

	// Automated UFontFileImportFactory imports a UFontFace without prompting to wrap it in a UFont.
	// Create/save a companion composite UFont asset so UTextBlock / FSlateFontInfo can reference it directly.
	bool bFontSavedOk = true;
	if (!IsValid(ImportedFont) && IsValid(ImportedFontFace))
	{
		const FString FontAssetName = BaseName + TEXT("_Font");
		const FString FontPackagePath = DestFolder + TEXT("/") + FontAssetName;
		if (FPackageName::IsValidLongPackageName(FontPackagePath))
		{
			UPackage* FontPackage = CreatePackage(*FontPackagePath);
			if (IsValid(FontPackage))
			{
				FontPackage->FullyLoad();
				UObject* ExistingObj = FindObject<UObject>(FontPackage, *FontAssetName);
				if (IsValid(ExistingObj) && !ExistingObj->IsA<UFont>())
				{
					ShowStudioToast(LOCTEXT("FontCollisionFail", "Cannot create font wrapper: a different asset already uses that name."), false);
					return FReply::Handled();
				}
				UFont* ExistingFont = Cast<UFont>(ExistingObj);
				if (IsValid(ExistingFont))
				{
					ExistingFont->Modify();
					ImportedFont = ExistingFont;
				}
				else
				{
					TStrongObjectPtr<UFontFactory> FontFactory(NewObject<UFontFactory>(GetTransientPackage()));
					if (FontFactory.IsValid())
					{
						FontFactory->bEditAfterNew = false;
						ImportedFont = Cast<UFont>(FontFactory->FactoryCreateNew(
							UFont::StaticClass(),
							FontPackage,
							*FontAssetName,
							RF_Public | RF_Standalone | RF_Transactional,
							nullptr,
							GWarn));
					}
				}
				if (IsValid(ImportedFont))
				{
					ImportedFont->FontCacheType = EFontCacheType::Runtime;
#if ENGINE_MAJOR_VERSION > 5 || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 7)
					FCompositeFont& MutableCompositeFont = ImportedFont->GetMutableInternalCompositeFont();
#else
					FCompositeFont& MutableCompositeFont = ImportedFont->CompositeFont;
#endif
					MutableCompositeFont.DefaultTypeface.Fonts.Reset();
					FTypefaceEntry& DefaultEntry = MutableCompositeFont.DefaultTypeface.Fonts.AddDefaulted_GetRef();
					DefaultEntry.Name = FName(TEXT("Default"));
					DefaultEntry.Font = FFontData(ImportedFontFace);
					FAssetRegistryModule::AssetCreated(ImportedFont);
					FontPackage->MarkPackageDirty();

					const FString PackageFilename = FPackageName::LongPackageNameToFilename(FontPackagePath, FPackageName::GetAssetPackageExtension());
					IFileManager::Get().MakeDirectory(*FPaths::GetPath(PackageFilename), true);
					FSavePackageArgs SaveArgs;
					SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
					SaveArgs.Error = GError;
					bFontSavedOk = UPackage::SavePackage(FontPackage, ImportedFont, *PackageFilename, SaveArgs);
				}
			}
		}
	}

	if (!IsValid(ImportedFont) || !ImportedFont->GetPathName().StartsWith(TEXT("/Game/UIForgeAssets/Fonts/")))
	{
		ShowStudioToast(LOCTEXT("FontImportFail", "Font import failed or did not produce a valid UFont asset."), false);
		return FReply::Handled();
	}
	if (!bFontSavedOk)
	{
		ShowStudioToast(LOCTEXT("FontSaveFail", "Font imported in memory, but failed to save to disk. Check disk space or file permissions."), false);
	}

	if (!SelectedElementName.IsNone() && CanEditPreviewTheme())
	{
		FScopedTransaction Tx(LOCTEXT("AssignImportedFontTx", "UI Forge: Import & Assign Font"));
		PreviewTheme->Modify();
		if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable(TEXT("05. Text Labels")))
		{
			S->FontObject = ImportedFont;
			S->TypefaceName = NAME_None;
			NotifyThemeEdited(false);
			RebuildSelectedElementInspector();
			ShowStudioToast(
				FText::Format(LOCTEXT("FontImportAssignedOK", "Imported & assigned font {0}."), FText::FromString(ImportedFont->GetName())),
				true);
			return FReply::Handled();
		}
	}

	ShowStudioToast(
		FText::Format(LOCTEXT("FontImportSavedOK", "Imported font {0} to {1}."), FText::FromString(ImportedFont->GetName()), FText::FromString(DestFolder)),
		true);
	return FReply::Handled();
}

// ============================================================================
// Actions & Modals
// ============================================================================

void SUIForgeThemePreviewTab::ShowStudioToast(const FText& Message, bool bSuccess) const
{
	if (IsEngineExitRequested() || !FSlateApplication::IsInitialized()) { return; }
	FNotificationInfo Info(Message);
	Info.ExpireDuration = 4.5f;
	Info.bUseSuccessFailIcons = true;
	Info.bFireAndForget = true;
	if (TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
	{
		Item->SetCompletionState(bSuccess ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
	}
}

void SUIForgeThemePreviewTab::LoadQuickThemeAsset(FName Key, const TCHAR* PackagePath, const TCHAR* ObjectPath)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects()) { return; }
	if (!PackagePath || !ObjectPath || !FPackageName::DoesPackageExist(PackagePath))
	{
		ShowStudioToast(FText::Format(LOCTEXT("QuickThemeMissing", "Theme package not found: {0}"), FText::FromString(PackagePath ? PackagePath : TEXT(""))), false);
		return;
	}
	UUIForgeThemeDataAsset* LoadedTheme = LoadObject<UUIForgeThemeDataAsset>(nullptr, ObjectPath);
	if (!IsValid(LoadedTheme))
	{
		ShowStudioToast(FText::Format(LOCTEXT("QuickThemeLoadFail", "Failed to load theme: {0}"), FText::FromString(ObjectPath)), false);
		return;
	}
	ActiveQuickThemeKey = Key;
	SetTheme(LoadedTheme);
	ShowStudioToast(FText::Format(LOCTEXT("QuickThemeLoaded", "Applied {0} on live canvas."), FText::FromString(LoadedTheme->GetName())), true);
}

int32 SUIForgeThemePreviewTab::SyncWidgetsIntoTheme(UWidgetTree* WidgetTree, UUIForgeThemeDataAsset* Theme, int32& OutTextCount)
{
	OutTextCount = 0;
	if (!IsValid(WidgetTree) || !IsValid(Theme)) { return 0; }

	int32 AddedCount = 0;
	WidgetTree->ForEachWidget([Theme, &AddedCount, &OutTextCount](UWidget* ChildWidget)
	{
		if (!IsValid(ChildWidget)) { return; }
		const bool bIsLeaf = ChildWidget->IsA<UBorder>()
			|| ChildWidget->IsA<UButton>()
			|| ChildWidget->IsA<UProgressBar>()
			|| ChildWidget->IsA<UImage>()
			|| ChildWidget->IsA<UTextBlock>();
		if (!bIsLeaf) { return; }
		const FName GroupName = ResolveElementGroupName(ChildWidget);

		const FName ElemName = ChildWidget->GetFName();
		const FString NameStr = ElemName.ToString();
		if (ElemName.IsNone() || NameStr.StartsWith(TEXT("Size_")) || NameStr.StartsWith(TEXT("LabelSize_")) || NameStr.StartsWith(TEXT("UIF_FXOverlay_")) || NameStr.StartsWith(TEXT("UIF_SliderFill_")))
		{
			return;
		}
		if (Theme->FindElementStyle(ElemName) != nullptr) { return; }

		FUIForgeElementStyle* NewStyle = Theme->FindOrAddElementStyle(GroupName, ElemName);
		if (!NewStyle) { return; }

		if (const UTextBlock* TextBlock = Cast<UTextBlock>(ChildWidget))
		{
			const FSlateFontInfo LiveFont = TextBlock->GetFont();
			NewStyle->FontSize = FMath::Clamp(FMath::RoundToInt(LiveFont.Size), 6, 140);
			NewStyle->TextOverride = TextBlock->GetText();
			NewStyle->bOverrideText = !NewStyle->TextOverride.IsEmpty();
			const FSlateColor FG = TextBlock->GetColorAndOpacity();
			if (FG.IsColorSpecified()) { NewStyle->TextColor = FG.GetSpecifiedColor(); }
			if (const FByteProperty* JustProp = FindFProperty<FByteProperty>(UTextLayoutWidget::StaticClass(), TEXT("Justification")))
			{
				NewStyle->TextJustification = static_cast<ETextJustify::Type>(JustProp->GetPropertyValue_InContainer(TextBlock));
			}
			OutTextCount++;
		}
		AddedCount++;
	});
	return AddedCount;
}

FReply SUIForgeThemePreviewTab::HandleSyncWidgetsClicked()
{
	if (!CanEditPreviewTheme()) { return FReply::Handled(); }
	if (!IsValid(PreviewTheme) || !IsValid(PreviewWidget) || !IsValid(PreviewWidget->WidgetTree))
	{
		ShowStudioToast(LOCTEXT("SyncWidgetsMissing", "Select both an active Theme and a live Widget screen first."), false);
		return FReply::Handled();
	}

	const bool bWasPseudoLoc = IsValid(ActiveController) && ActiveController->IsPseudoLocEnabled();
	if (bWasPseudoLoc)
	{
		ActiveController->SetPseudoLocEnabled(false);
	}

	FScopedTransaction Tx(LOCTEXT("SyncWidgetsTx", "UI Forge: Sync Widgets Into Theme"));
	PreviewTheme->Modify();
	int32 AddedTextCount = 0;
	const int32 AddedTotal = SyncWidgetsIntoTheme(PreviewWidget->WidgetTree, PreviewTheme, AddedTextCount);

	if (bWasPseudoLoc && IsValid(ActiveController))
	{
		ActiveController->SetPseudoLocEnabled(true);
	}
	if (AddedTotal > 0)
	{
		PreviewTheme->MarkPackageDirty();
		PreviewTheme->OnThemeChanged.Broadcast(PreviewTheme);
		RefreshCachedThemeHeader(PreviewTheme);
		if (bShowRawDetailsView && ThemeDetailsView.IsValid()) { ThemeDetailsView->ForceRefresh(); }
		if (IsValid(ActiveController)) { ActiveController->RefreshAllElements(); }
		ShowStudioToast(FText::Format(LOCTEXT("SyncSuccess", "Synced +{0} new elements ({1} editable text labels)."), FText::AsNumber(AddedTotal), FText::AsNumber(AddedTextCount)), true);
	}
	else
	{
		ShowStudioToast(LOCTEXT("SyncNoop", "Theme already includes every named widget."), true);
	}

	if (SelectedElementName.IsNone())
	{
		SelectFirstElementOfType(true, true, true);
	}
	SetActiveDrawer(EUIForgeDrawerTab::Elements);
	RebuildWidgetTreeList();
	RebuildSelectedElementInspector();
	return FReply::Handled();
}

// ============================================================================
// Real Widget Tree CRUD
// ============================================================================

void SUIForgeThemePreviewTab::HandleToggleElementVisibility(FName ElementName)
{
	if (!CanEditPreviewTheme() || ElementName.IsNone())
	{
		return;
	}

	FScopedTransaction Tx(LOCTEXT("ToggleElemVisTx", "UI Forge: Toggle Element Visibility"));
	PreviewTheme->Modify();

	FName GroupName = TEXT("01. Panels & Cards");
	if (IsValid(PreviewWidget) && IsValid(PreviewWidget->WidgetTree))
	{
		GroupName = ResolveElementGroupName(PreviewWidget->WidgetTree->FindWidget(ElementName));
	}
	if (FUIForgeElementStyle* S = PreviewTheme->FindOrAddElementStyle(GroupName, ElementName))
	{
		S->bVisible = !S->bVisible;
		PreviewTheme->MarkPackageDirty();
		PreviewTheme->OnThemeChanged.Broadcast(PreviewTheme);
		if (IsValid(ActiveController))
		{
			EnsureElementRegisteredInController(ElementName);
			ActiveController->RefreshElement(ElementName);
		}
		RefreshCanvasOverlayRects();
		RebuildWidgetTreeList();
		RebuildSelectedElementInspector();
	}
}

void SUIForgeThemePreviewTab::HandleAddWidgetClicked(EUIForgeAddWidgetKind Kind)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || bShowBeforeSnapshot || bShowingThemeSheetOverlay)
	{
		return;
	}
	if (!IsValid(CustomWidgetBlueprint) || !IsValid(CustomWidgetBlueprint->WidgetTree))
	{
		ShowStudioToast(LOCTEXT("AddNeedsCustomWBP", "Built-in screens are read-only. Click '+ NEW SCREEN' or pick a custom WBP_* first."), false);
		return;
	}

	auto MapKind = [](EUIForgeAddWidgetKind InKind) -> EUIForgeWidgetKind
	{
		switch (InKind)
		{
		case EUIForgeAddWidgetKind::Panel:         return EUIForgeWidgetKind::Panel;
		case EUIForgeAddWidgetKind::Button:        return EUIForgeWidgetKind::Button;
		case EUIForgeAddWidgetKind::Text:          return EUIForgeWidgetKind::Text;
		case EUIForgeAddWidgetKind::Image:         return EUIForgeWidgetKind::Image;
		case EUIForgeAddWidgetKind::Bar:           return EUIForgeWidgetKind::Bar;
		case EUIForgeAddWidgetKind::Overlay:       return EUIForgeWidgetKind::Overlay;
		case EUIForgeAddWidgetKind::HorizontalBox: return EUIForgeWidgetKind::HorizontalBox;
		case EUIForgeAddWidgetKind::VerticalBox:   return EUIForgeWidgetKind::VerticalBox;
		case EUIForgeAddWidgetKind::SizeBox:       return EUIForgeWidgetKind::SizeBox;
		case EUIForgeAddWidgetKind::ScrollBox:     return EUIForgeWidgetKind::ScrollBox;
		case EUIForgeAddWidgetKind::Slider:        return EUIForgeWidgetKind::Slider;
		case EUIForgeAddWidgetKind::CheckBox:      return EUIForgeWidgetKind::CheckBox;
		case EUIForgeAddWidgetKind::TextInput:     return EUIForgeWidgetKind::TextInput;
		default:                                   return EUIForgeWidgetKind::Panel;
		}
	};

	FUIForgeWidgetSlotSpec Spec;
	// Only attach inside the selected widget if it is a UCanvasPanel; otherwise attach to RootCanvas
	// so every newly added widget gets a real UCanvasPanelSlot with 8-handle resize & drag.
	if (!SelectedElementName.IsNone())
	{
		if (UCanvasPanel* SelCanvas = Cast<UCanvasPanel>(CustomWidgetBlueprint->WidgetTree->FindWidget(SelectedElementName)))
		{
			if (SelCanvas->CanAddMoreChildren())
			{
				Spec.ParentName = SelCanvas->GetName();
			}
		}
	}

	const int32 StepIdx = AddWidgetStaggerIndex++ % 7;
	Spec.PosX = FMath::GridSnap(static_cast<float>((StepIdx - 3) * 32), 8.0f);
	Spec.PosY = FMath::GridSnap(static_cast<float>(((StepIdx % 5) - 2) * 24), 8.0f);

	UUIForgeThemeDataAsset* EditableTheme = CanEditPreviewTheme() ? PreviewTheme.Get() : nullptr;
	const FUIForgeWidgetCRUDResult Res = FUIForgeWidgetTreeHelper::AddWidget(
		CustomWidgetBlueprint,
		EditableTheme,
		NAME_None,
		MapKind(Kind),
		FString(),
		Spec);

	if (!Res.bOk)
	{
		ShowStudioToast(FText::FromString(Res.Error), false);
		return;
	}

	// Ensure EDIT mode is active so the new widget's selection outline and 8 resize handles are immediately visible.
	if (bTestClickMode)
	{
		bTestClickMode = false;
		if (PreviewHost.IsValid() && SettleFramesRemaining == 0)
		{
			PreviewHost->SetVisibility(EVisibility::HitTestInvisible);
		}
	}

	RebuildPreviewWidget();
	SelectElement(Res.ElementName);
	ShowStudioToast(FText::Format(LOCTEXT("AddedWidgetOK", "Added {0} to {1}"), FText::FromName(Res.ElementName), FText::FromString(CustomWidgetBlueprint->GetName())), true);
}

void SUIForgeThemePreviewTab::HandleDeleteWidget(FName ElementName)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || ElementName.IsNone() || bShowBeforeSnapshot || bComparingDefaultSkin || bShowingThemeSheetOverlay)
	{
		return;
	}

	const bool bWidgetInCustomTree = IsValid(CustomWidgetBlueprint)
		&& IsValid(CustomWidgetBlueprint->WidgetTree)
		&& IsValid(CustomWidgetBlueprint->WidgetTree->FindWidget(ElementName));

	UUIForgeThemeDataAsset* EditableTheme = CanEditPreviewTheme() ? PreviewTheme.Get() : nullptr;
	if (!bWidgetInCustomTree && !IsValid(EditableTheme))
	{
		ShowStudioToast(IsDemoThemeAsset()
			? LOCTEXT("DelReadOnlyDemo", "Plugin demo themes are read-only. Duplicate into /Game/ before removing entries.")
			: LOCTEXT("DelNeedsCustomWBP", "Pick a custom WBP_* (or click '+ NEW SCREEN') to delete widgets."), false);
		return;
	}

	const FUIForgeWidgetCRUDResult Res = FUIForgeWidgetTreeHelper::RemoveWidget(
		bWidgetInCustomTree ? CustomWidgetBlueprint.Get() : nullptr,
		EditableTheme,
		ElementName);

	if (!Res.bOk)
	{
		ShowStudioToast(FText::FromString(Res.Error), false);
		return;
	}

	if (Res.RemovedNames.Contains(SelectedElementName))
	{
		SelectedElementName = NAME_None;
	}

	if (bWidgetInCustomTree)
	{
		RebuildPreviewWidget();
		ShowStudioToast(FText::Format(LOCTEXT("DeleteWidgetOK", "Deleted '{0}' from {1}"), FText::FromName(ElementName), FText::FromString(CustomWidgetBlueprint->GetName())), true);
	}
	else
	{
		if (IsValid(ActiveController)) { ActiveController->RefreshAllElements(); }
		RebuildWidgetTreeList();
		RebuildSelectedElementInspector();
		ShowStudioToast(FText::Format(LOCTEXT("DelThemeEntryOK", "Removed theme entry '{0}'."), FText::FromName(ElementName)), true);
	}
}

void SUIForgeThemePreviewTab::HandleDuplicateWidget(FName ElementName)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || ElementName.IsNone() || !CanMutateCustomWidgetTree())
	{
		ShowStudioToast(LOCTEXT("DupNeedsCustomWBP", "Pick a custom WBP_* and select a widget to duplicate."), false);
		return;
	}

	UUIForgeThemeDataAsset* EditableTheme = CanEditPreviewTheme() ? PreviewTheme.Get() : nullptr;
	const FUIForgeWidgetCRUDResult Res = FUIForgeWidgetTreeHelper::DuplicateWidget(
		CustomWidgetBlueprint,
		EditableTheme,
		ElementName,
		FString(),
		24.0f,
		24.0f,
		IsValid(EditableTheme));

	if (!Res.bOk)
	{
		ShowStudioToast(FText::FromString(Res.Error), false);
		return;
	}

	RebuildPreviewWidget();
	SelectElement(Res.ElementName);
	ShowStudioToast(FText::Format(LOCTEXT("DupWidgetOK", "Duplicated '{0}' -> '{1}'"), FText::FromName(ElementName), FText::FromName(Res.ElementName)), true);
}

void SUIForgeThemePreviewTab::OpenElementContextMenu(FName ElementName, const FVector2D& ScreenPos)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects()
		|| !FSlateApplication::IsInitialized()
		|| ElementName.IsNone()
		|| bShowBeforeSnapshot
		|| bShowingThemeSheetOverlay)
	{
		return;
	}

	SelectElement(ElementName);

	const bool bIsProtected = FUIForgeWidgetTreeHelper::IsProtectedSubtreeNode(
		(IsValid(CustomWidgetBlueprint) ? CustomWidgetBlueprint->WidgetTree.Get() : nullptr),
		(IsValid(CustomWidgetBlueprint) && IsValid(CustomWidgetBlueprint->WidgetTree)) ? CustomWidgetBlueprint->WidgetTree->FindWidget(ElementName) : nullptr)
		|| FUIForgeWidgetTreeHelper::IsReservedRootWidgetName(ElementName.ToString());
	const bool bCanMutateNonRoot = CanMutateCustomWidgetTree() && !bIsProtected;

	const FUIForgeElementStyle* ElemStyle = IsValid(PreviewTheme) ? PreviewTheme->FindElementStyle(ElementName) : nullptr;
	const bool bIsHidden = (ElemStyle && !ElemStyle->bVisible);
	const bool bCanToggleVis = IsValid(PreviewTheme) && !bShowBeforeSnapshot && !bShowingThemeSheetOverlay;

	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	FMenuBuilder MenuBuilder(/*bInShouldCloseWindowAfterMenuSelection=*/true, /*InCommandList=*/nullptr);

	MenuBuilder.BeginSection(TEXT("UIForgeElementActions"), FText::FromName(ElementName));
	{
		MenuBuilder.AddMenuEntry(
			LOCTEXT("CtxRename", "Rename (F2)"),
			LOCTEXT("CtxRenameTip", "Rename this widget in the custom WidgetBlueprint and migrate its Theme style."),
			FSlateIcon(),
			FUIAction(
				FExecuteAction::CreateLambda([WeakSelf, ElementName]()
				{
					if (auto S = WeakSelf.Pin()) { S->HandleRenameWidgetClicked(ElementName); }
				}),
				FCanExecuteAction::CreateLambda([WeakSelf, bCanMutateNonRoot]()
				{
					auto S = WeakSelf.Pin();
					return S.IsValid() && bCanMutateNonRoot && S->CanMutateCustomWidgetTree();
				})));

		MenuBuilder.AddMenuEntry(
			LOCTEXT("CtxDuplicate", "Duplicate"),
			LOCTEXT("CtxDuplicateTip", "Duplicate this widget and its Theme style inside the custom WidgetBlueprint."),
			FSlateIcon(),
			FUIAction(
				FExecuteAction::CreateLambda([WeakSelf, ElementName]()
				{
					if (auto S = WeakSelf.Pin()) { S->HandleDuplicateWidget(ElementName); }
				}),
				FCanExecuteAction::CreateLambda([WeakSelf, bCanMutateNonRoot]()
				{
					auto S = WeakSelf.Pin();
					return S.IsValid() && bCanMutateNonRoot && S->CanMutateCustomWidgetTree();
				})));

		MenuBuilder.AddMenuEntry(
			bIsHidden ? LOCTEXT("CtxShow", "Show") : LOCTEXT("CtxHide", "Hide"),
			bIsHidden ? LOCTEXT("CtxShowTip", "Make this element visible in the active Theme.") : LOCTEXT("CtxHideTip", "Hide this element in the active Theme."),
			FSlateIcon(),
			FUIAction(
				FExecuteAction::CreateLambda([WeakSelf, ElementName]()
				{
					if (auto S = WeakSelf.Pin()) { S->HandleToggleElementVisibility(ElementName); }
				}),
				FCanExecuteAction::CreateLambda([WeakSelf, bCanToggleVis]()
				{
					auto S = WeakSelf.Pin();
					return S.IsValid() && bCanToggleVis && IsValid(S->PreviewTheme);
				})));

		MenuBuilder.AddMenuSeparator();

		MenuBuilder.AddMenuEntry(
			LOCTEXT("CtxDelete", "Delete (Del)"),
			LOCTEXT("CtxDeleteTip", "Delete this widget from the custom WidgetBlueprint and Theme."),
			FSlateIcon(),
			FUIAction(
				FExecuteAction::CreateLambda([WeakSelf, ElementName]()
				{
					if (auto S = WeakSelf.Pin()) { S->HandleDeleteWidget(ElementName); }
				}),
				FCanExecuteAction::CreateLambda([WeakSelf, bCanMutateNonRoot]()
				{
					auto S = WeakSelf.Pin();
					return S.IsValid() && bCanMutateNonRoot && S->CanMutateCustomWidgetTree();
				})));
	}
	MenuBuilder.EndSection();

	FWidgetPath WidgetPath;
	FSlateApplication::Get().GeneratePathToWidgetUnchecked(AsShared(), WidgetPath);
	FSlateApplication::Get().PushMenu(
		AsShared(),
		WidgetPath,
		MenuBuilder.MakeWidget(),
		ScreenPos,
		FPopupTransitionEffect(FPopupTransitionEffect::ContextMenu));
}

void SUIForgeThemePreviewTab::HandleRenameWidgetClicked(FName ElementName)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || !FSlateApplication::IsInitialized() || ElementName.IsNone() || !CanMutateCustomWidgetTree())
	{
		ShowStudioToast(LOCTEXT("RenameNeedsCustomWBP", "Pick a custom WBP_* and select a widget to rename."), false);
		return;
	}

	UWidgetTree* Tree = CustomWidgetBlueprint->WidgetTree;
	UWidget* TargetWidget = Tree->FindWidget(ElementName);
	if (!IsValid(TargetWidget))
	{
		ShowStudioToast(LOCTEXT("RenameMissingWidget", "Selected widget was not found in the custom WidgetBlueprint."), false);
		return;
	}
	if (TargetWidget == Tree->RootWidget || ElementName == TEXT("RootCanvas") || ElementName == TEXT("SafeZone_Root"))
	{
		ShowStudioToast(LOCTEXT("RenameCannotRoot", "Cannot rename the structural root widget."), false);
		return;
	}

	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	TSharedRef<FString> NewNameVal = MakeShared<FString>(ElementName.ToString());
	TSharedRef<bool> bConfirmed = MakeShared<bool>(false);

	const FVector2D CursorPos = FSlateApplication::Get().GetCursorPos();
	const FSlateRect WorkArea = FSlateApplication::Get().GetWorkArea(FSlateRect(CursorPos.X, CursorPos.Y, CursorPos.X, CursorPos.Y));
	const FVector2D ApproxSize(360.0f, 126.0f);
	const FVector2D SpawnPos(
		FMath::Clamp(CursorPos.X - ApproxSize.X * 0.5f, WorkArea.Left + 16.0f, FMath::Max(WorkArea.Left + 16.0f, WorkArea.Right - ApproxSize.X - 16.0f)),
		FMath::Clamp(CursorPos.Y - 40.0f, WorkArea.Top + 16.0f, FMath::Max(WorkArea.Top + 16.0f, WorkArea.Bottom - ApproxSize.Y - 16.0f)));

	TSharedRef<SWindow> Dialog = SNew(SWindow)
		.Title(LOCTEXT("RenameWidgetTitle", "Rename Widget"))
		.AutoCenter(EAutoCenter::None)
		.ScreenPosition(SpawnPos)
		.SizingRule(ESizingRule::Autosized)
		.SupportsMaximize(false)
		.SupportsMinimize(false)
		.IsTopmostWindow(true);

	TWeakPtr<SWindow> WeakDialog = Dialog;
	TSharedPtr<SEditableTextBox> NameBox;

	auto CancelDialog = [WeakDialog, bConfirmed]()
	{
		*bConfirmed = false;
		if (auto W = WeakDialog.Pin()) { W->RequestDestroyWindow(); }
	};

	SAssignNew(NameBox, SEditableTextBox)
		.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
		.Text(FText::FromString(*NewNameVal))
		.SelectAllTextWhenFocused(true)
		.OnTextCommitted_Lambda([bConfirmed, WeakDialog, NewNameVal](const FText& NewText, ETextCommit::Type CommitType)
		{
			if (CommitType == ETextCommit::OnEnter)
			{
				*NewNameVal = NewText.ToString();
				*bConfirmed = true;
				if (auto W = WeakDialog.Pin()) { W->RequestDestroyWindow(); }
			}
		})
		.OnKeyDownHandler_Lambda([CancelDialog](const FGeometry&, const FKeyEvent& InKeyEvent) -> FReply
		{
			if (InKeyEvent.GetKey() == EKeys::Escape)
			{
				CancelDialog();
				return FReply::Handled();
			}
			return FReply::Unhandled();
		});

	TWeakPtr<SEditableTextBox> WeakNB = NameBox;

	Dialog->SetContent(
		SNew(SUIForgeStudioPrivate::SUIForgeEscapeCloseWrapper)
		.OnEscape_Lambda(CancelDialog)
		[
			SNew(SBorder)
			.BorderImage(FUIForgeStyle::CardBrush())
			.ForegroundColor(FSlateColor(FUIForgeStyle::TextPrimary()))
			.Padding(FMargin(14.0f))
			[
				SNew(SBox).WidthOverride(332.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("RenameHint", "New widget name (Enter to apply, Esc to cancel):"))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
					[
						SNew(SBox).MinDesiredHeight(28.0f)
						[
							NameBox.ToSharedRef()
						]
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
						[
							FUIForgeStyle::MakeActionButton(LOCTEXT("RenCancel", "Cancel"), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(),
								FOnClicked::CreateLambda([CancelDialog]() { CancelDialog(); return FReply::Handled(); }), true, FMargin(12, 4), 9)
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							FUIForgeStyle::MakeActionButton(LOCTEXT("RenApply", "Rename"), FUIForgeStyle::CyanButtonStyle(), FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateLambda([bConfirmed, WeakDialog, NewNameVal, WeakNB]()
								{
									if (auto NB = WeakNB.Pin()) { *NewNameVal = NB->GetText().ToString(); }
									*bConfirmed = true;
									if (auto W = WeakDialog.Pin()) { W->RequestDestroyWindow(); }
									return FReply::Handled();
								}), true, FMargin(14, 4), 9)
						]
					]
				]
			]
		]);

	Dialog->RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateLambda([WeakSelf, WeakNB](double, float) -> EActiveTimerReturnType
	{
		if (WeakSelf.IsValid() && SUIForgeStudioPrivate::IsSafeObjects() && FSlateApplication::IsInitialized())
		{
			if (auto NB = WeakNB.Pin())
			{
				FSlateApplication::Get().SetKeyboardFocus(NB, EFocusCause::SetDirectly);
			}
		}
		return EActiveTimerReturnType::Stop;
	}));

	TWeakObjectPtr<UWidgetBlueprint> WeakBP = CustomWidgetBlueprint;
	TWeakObjectPtr<UWidgetTree> WeakTree = Tree;
	TWeakObjectPtr<UWidget> WeakTarget = TargetWidget;

	FSlateApplication::Get().AddModalWindow(Dialog, SharedThis(this));
	if (!WeakSelf.IsValid() || !SUIForgeStudioPrivate::IsSafeObjects() || !*bConfirmed || !CanMutateCustomWidgetTree()) { return; }
	if (!WeakBP.IsValid() || WeakBP.Get() != CustomWidgetBlueprint.Get() || !WeakTree.IsValid() || !WeakTarget.IsValid() || WeakTree.Get() != WeakBP->WidgetTree)
	{
		ShowStudioToast(LOCTEXT("RenameStaleState", "WidgetBlueprint changed while renaming. Rename cancelled."), false);
		return;
	}

	UWidgetBlueprint* LiveBP = WeakBP.Get();
	const FString SanitizedName = FUIForgePresetCatalog::SanitizeSafePackageName(*NewNameVal, TEXT(""));
	UUIForgeThemeDataAsset* EditableTheme = CanEditPreviewTheme() ? PreviewTheme.Get() : nullptr;

	const FUIForgeWidgetCRUDResult Res = FUIForgeWidgetTreeHelper::RenameWidget(LiveBP, EditableTheme, ElementName, SanitizedName);
	if (!Res.bOk)
	{
		ShowStudioToast(FText::FromString(Res.Error), false);
		return;
	}
	if (Res.ElementName == ElementName)
	{
		return;
	}

	RebuildPreviewWidget();
	SelectElement(Res.ElementName);
	ShowStudioToast(FText::Format(LOCTEXT("RenameWidgetOK", "Renamed '{0}' -> '{1}'"), FText::FromName(ElementName), FText::FromName(Res.ElementName)), true);
}

FReply SUIForgeThemePreviewTab::HandleCleanOrphansClicked()
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || !CanEditPreviewTheme() || !IsValid(PreviewWidget) || !IsValid(PreviewWidget->WidgetTree))
	{
		if (IsDemoThemeAsset())
		{
			ShowStudioToast(LOCTEXT("CleanOrphansReadOnlyDemo", "Plugin demo themes are read-only. Duplicate into /Game/ before cleaning entries."), false);
		}
		return FReply::Handled();
	}

	UWidgetTree* Tree = PreviewWidget->WidgetTree;
	TArray<FName> Orphans;
	for (const FUIForgeElementGroup& Group : PreviewTheme->ScreenGroups)
	{
		for (const TPair<FName, FUIForgeElementStyle>& Pair : Group.Elements)
		{
			if (!IsValid(Tree->FindWidget(Pair.Key)))
			{
				Orphans.AddUnique(Pair.Key);
			}
		}
	}

	if (Orphans.Num() == 0)
	{
		ShowStudioToast(LOCTEXT("NoOrphansFound", "No orphaned Theme entries found — every style matches a live widget."), true);
		return FReply::Handled();
	}

	// Build preview list for confirmation dialog so shared-theme users never lose other-screen styles by accident.
	TArray<FString> PreviewNames;
	const int32 MaxList = FMath::Min(Orphans.Num(), 12);
	for (int32 i = 0; i < MaxList; ++i)
	{
		PreviewNames.Add(Orphans[i].ToString());
	}
	if (Orphans.Num() > MaxList)
	{
		PreviewNames.Add(FString::Printf(TEXT("... and %d more"), Orphans.Num() - MaxList));
	}
	const FText Msg = FText::Format(
		LOCTEXT("ConfirmCleanOrphansMsg", "Remove {0} entry(ies) from '{1}' that do not exist in the currently open WidgetTree?\n\nWARNING: Shared themes may contain styles used by other screens.\n\nEntries:\n{2}"),
		FText::AsNumber(Orphans.Num()),
		FText::FromString(PreviewTheme->GetName()),
		FText::FromString(FString::Join(PreviewNames, TEXT(", "))));
	if (FMessageDialog::Open(EAppMsgType::YesNo, Msg) != EAppReturnType::Yes)
	{
		return FReply::Handled();
	}

	FScopedTransaction Tx(LOCTEXT("CleanOrphansTx", "UI Forge: Clean Orphaned Theme Entries"));
	PreviewTheme->Modify();
	int32 RemovedCount = 0;
	for (FUIForgeElementGroup& Group : PreviewTheme->ScreenGroups)
	{
		for (const FName& K : Orphans)
		{
			RemovedCount += Group.Elements.Remove(K);
		}
	}
	// Prune empty FUIForgeElementGroup shells left behind.
	PreviewTheme->ScreenGroups.RemoveAll([](const FUIForgeElementGroup& G) { return G.Elements.Num() == 0; });
	PreviewTheme->MarkPackageDirty();
	PreviewTheme->OnThemeChanged.Broadcast(PreviewTheme);
	if (Orphans.Contains(SelectedElementName))
	{
		SelectedElementName = NAME_None;
		ActivePreviewState = EUIForgePreviewState::Idle;
		bPreviewActiveState = false;
	}
	if (IsValid(ActiveController)) { ActiveController->RefreshAllElements(); }
	RebuildWidgetTreeList();
	RebuildSelectedElementInspector();
	ShowStudioToast(FText::Format(LOCTEXT("CleanOrphansOK", "Removed {0} orphaned Theme entry(ies)."), FText::AsNumber(RemovedCount)), true);
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleBuildFromThemeClicked()
{
	if (!CanMutateCustomWidgetTree() || !IsValid(PreviewTheme))
	{
		return FReply::Handled();
	}

	UWidgetTree* Tree = CustomWidgetBlueprint->WidgetTree;
	TSet<FName> ExistingNames;
	Tree->ForEachWidget([&ExistingNames](UWidget* W)
	{
		if (IsValid(W))
		{
			ExistingNames.Add(W->GetFName());
		}
	});

	const int32 SpawnedCount = UUIForgePreviewCaptureLibrary::PopulateWidgetBlueprintFromTheme(
		CustomWidgetBlueprint, PreviewTheme, FVector2D::ZeroVector, true);

	if (SpawnedCount <= 0)
	{
		ShowStudioToast(LOCTEXT("BuildFromThemeNone", "All theme elements already exist on screen."), true);
		return FReply::Handled();
	}

	FName FirstSpawned = NAME_None;
	for (const FUIForgeElementGroup& Group : PreviewTheme->ScreenGroups)
	{
		for (const TPair<FName, FUIForgeElementStyle>& Pair : Group.Elements)
		{
			if (!ExistingNames.Contains(Pair.Key) && IsValid(Tree->FindWidget(Pair.Key)))
			{
				FirstSpawned = Pair.Key;
				break;
			}
		}
		if (!FirstSpawned.IsNone())
		{
			break;
		}
	}

	RebuildPreviewWidget();
	RebuildWidgetTreeList();
	if (SelectedElementName.IsNone() && !FirstSpawned.IsNone())
	{
		SelectElement(FirstSpawned);
	}
	else
	{
		RebuildSelectedElementInspector();
	}

	ShowStudioToast(
		FText::Format(LOCTEXT("BuildFromThemeOK", "+{0} widgets built from theme!"), FText::AsNumber(SpawnedCount)),
		true);
	return FReply::Handled();
}

void SUIForgeThemePreviewTab::OpenCopyAndRenameModal(UUIForgeThemeDataAsset* SourceTheme, const FString& SuggestedName)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || !FSlateApplication::IsInitialized() || !IsValid(SourceTheme))
	{
		return;
	}

	const FString DefaultName = SuggestedName.IsEmpty() ? (SourceTheme->GetName() + TEXT("_Custom")) : SuggestedName;
	TSharedRef<FString> NewNameVal = MakeShared<FString>(DefaultName);
	TSharedRef<FString> FolderVal = MakeShared<FString>(TEXT("/Game/UIForgeThemes"));
	TSharedRef<bool> bConfirmed = MakeShared<bool>(false);

	TSharedRef<SWindow> Dialog = SNew(SWindow)
		.Title(LOCTEXT("CopyRenameTitle", "Copy & Rename Theme"))
		.SizingRule(ESizingRule::Autosized)
		.SupportsMaximize(false)
		.SupportsMinimize(false)
		.IsTopmostWindow(true);

	TWeakPtr<SWindow> WeakDialog = Dialog;
	TSharedPtr<SEditableTextBox> NameBox;
	TSharedPtr<SEditableTextBox> FolderBox;

	Dialog->SetContent(
		SNew(SBorder)
		.BorderImage(FUIForgeStyle::CardBrush())
		.Padding(FMargin(20.0f))
		[
			SNew(SBox).WidthOverride(440.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
				[
					SNew(STextBlock).Text(LOCTEXT("CRDesc", "Creates an editable copy inside your project's /Game/ folder (plugin demo stays untouched).")).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())).AutoWrapText(true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock).Text(LOCTEXT("CRNameLbl", "New Asset Name")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
				[
					SNew(SBox).MinDesiredHeight(30.0f)
					[
						SAssignNew(NameBox, SEditableTextBox).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10)).Text(FText::FromString(*NewNameVal))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock).Text(LOCTEXT("CRFolderLbl", "Destination Folder (/Game/...)")) .Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)
				[
					SNew(SBox).MinDesiredHeight(30.0f)
					[
						SAssignNew(FolderBox, SEditableTextBox).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10)).Text(FText::FromString(*FolderVal))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
					[
						FUIForgeStyle::MakeActionButton(LOCTEXT("CRCancel", "Cancel"), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(),
							FOnClicked::CreateLambda([WeakDialog]() { if (auto W = WeakDialog.Pin()) { W->RequestDestroyWindow(); } return FReply::Handled(); }), true, FMargin(14, 6), 10)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						FUIForgeStyle::MakeActionButton(LOCTEXT("CRConfirm", "Copy & Open"), FUIForgeStyle::AmberButtonStyle(), FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateLambda([bConfirmed, WeakDialog, NewNameVal, FolderVal, WeakNB = TWeakPtr<SEditableTextBox>(NameBox), WeakFB = TWeakPtr<SEditableTextBox>(FolderBox)]()
							{
								if (auto NB = WeakNB.Pin()) { *NewNameVal = NB->GetText().ToString(); }
								if (auto FB = WeakFB.Pin()) { *FolderVal = FB->GetText().ToString(); }
								*bConfirmed = true;
								if (auto W = WeakDialog.Pin()) { W->RequestDestroyWindow(); }
								return FReply::Handled();
							}), true, FMargin(16, 6), 10)
					]
				]
			]
		]);

	TWeakObjectPtr<UUIForgeThemeDataAsset> WeakSource = SourceTheme;
	FSlateApplication::Get().AddModalWindow(Dialog, SharedThis(this));
	if (!*bConfirmed || !SUIForgeStudioPrivate::IsSafeObjects() || !WeakSource.IsValid()) { return; }

	const FString SafeName = FUIForgePresetCatalog::SanitizeSafePackageName(*NewNameVal, TEXT("DA_UIF_CustomTheme"));
	FString SafeFolder;
	if (!FUIForgePresetCatalog::IsSafeUserPackageFolder(*FolderVal, SafeFolder))
	{
		ShowStudioToast(LOCTEXT("CRBadFolder", "Destination folder must be a valid /Game/... path with no '..' traversal or reserved names."), false);
		return;
	}

	IAssetTools& AssetTools = FAssetToolsModule::GetModule().Get();
	FString UniquePkg, UniqueName;
	AssetTools.CreateUniqueAssetName(SafeFolder / SafeName, FString(), UniquePkg, UniqueName);
	if (UUIForgeThemeDataAsset* Cloned = Cast<UUIForgeThemeDataAsset>(AssetTools.DuplicateAsset(UniqueName, SafeFolder, WeakSource.Get())))
	{
		SetTheme(Cloned);
		ShowStudioToast(FText::Format(LOCTEXT("CRSuccess", "Created editable theme {0}/{1}"), FText::FromString(SafeFolder), FText::FromString(UniqueName)), true);
	}
	else
	{
		ShowStudioToast(LOCTEXT("CRFail", "Failed to duplicate theme asset."), false);
	}
}

FReply SUIForgeThemePreviewTab::HandleCopyRenameClicked()
{
	OpenCopyAndRenameModal(PreviewTheme);
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleNewScreenClicked()
{
	return OpenNewScreenWizardWithParent(FString(), FString());
}

FReply SUIForgeThemePreviewTab::OpenNewScreenWizardWithParent(const FString& OptionalParentWBPPath, const FString& OptionalLinkLabel, const FString& SuggestedName, const FString& SuggestedStarter, const FString& ExplicitProjectRootPath)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || !FSlateApplication::IsInitialized()) { return FReply::Handled(); }

	const FString TargetProjectRoot = !ExplicitProjectRootPath.IsEmpty() ? ExplicitProjectRootPath : ActiveUIProjectPath;
	const FString DefaultFolder = !TargetProjectRoot.IsEmpty()
		? (TargetProjectRoot + TEXT("/Screens"))
		: TEXT("/Game/UI/Screens");
	const FString InitialName = SuggestedName.IsEmpty() ? TEXT("MyNewScreen") : SuggestedName;
	TSharedRef<FString> ScreenNameValue = MakeShared<FString>(InitialName);
	TSharedRef<FString> SaveFolderValue = MakeShared<FString>(DefaultFolder);
	TSharedRef<TArray<TSharedPtr<FString>>> StarterOptions = MakeShared<TArray<TSharedPtr<FString>>>();
	StarterOptions->Add(MakeShared<FString>(TEXT("Blank Canvas")));
	StarterOptions->Add(MakeShared<FString>(TEXT("HUD")));
	StarterOptions->Add(MakeShared<FString>(TEXT("Menu")));
	StarterOptions->Add(MakeShared<FString>(TEXT("Inventory")));
	StarterOptions->Add(MakeShared<FString>(TEXT("Modal")));
	TSharedPtr<FString> DefaultStarterItem = (*StarterOptions)[0];
	if (!SuggestedStarter.IsEmpty())
	{
		for (const TSharedPtr<FString>& Opt : *StarterOptions)
		{
			if (Opt.IsValid() && Opt->Equals(SuggestedStarter, ESearchCase::IgnoreCase))
			{
				DefaultStarterItem = Opt;
				break;
			}
		}
	}
	TSharedRef<TSharedPtr<FString>> SelectedStarter = MakeShared<TSharedPtr<FString>>(DefaultStarterItem);
	TSharedRef<bool> bConfirmed = MakeShared<bool>(false);

	TSharedRef<SWindow> DialogWindow = SNew(SWindow)
		.Title(LOCTEXT("NewScreenWizardTitle", "Create New UI Screen"))
		.SizingRule(ESizingRule::Autosized)
		.SupportsMaximize(false)
		.SupportsMinimize(false)
		.IsTopmostWindow(true);

	TWeakPtr<SWindow> WeakDialog = DialogWindow;
	TSharedPtr<SEditableTextBox> NameBox;
	TSharedPtr<SEditableTextBox> FolderBox;

	DialogWindow->SetContent(
		SNew(SBorder)
		.BorderImage(FUIForgeStyle::CardBrush())
		.Padding(FMargin(20.0f))
		[
			SNew(SBox).WidthOverride(440.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
				[
					SNew(STextBlock).Text(LOCTEXT("NewScreenHeader", "Creates a Widget Blueprint (WBP_*) + linked Theme (DA_UIF_Theme_*) and opens it live.")).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())).AutoWrapText(true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock).Text(LOCTEXT("NSNameLbl", "Screen Name")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
				[
					SNew(SBox).MinDesiredHeight(30.0f)
					[
						SAssignNew(NameBox, SEditableTextBox).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10)).Text(FText::FromString(*ScreenNameValue))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock).Text(LOCTEXT("NSFolderLbl", "Save Folder (/Game/...)")) .Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
				[
					SNew(SBox).MinDesiredHeight(30.0f)
					[
						SAssignNew(FolderBox, SEditableTextBox).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10)).Text(FText::FromString(*SaveFolderValue))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock).Text(LOCTEXT("NSStarterLbl", "Starter Layout")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)
				[
					SNew(SBox).MinDesiredHeight(30.0f)
					[
						SNew(SComboBox<TSharedPtr<FString>>)
						.OptionsSource(&StarterOptions.Get())
						.InitiallySelectedItem(*SelectedStarter)
						.OnGenerateWidget_Lambda([](TSharedPtr<FString> Item) -> TSharedRef<SWidget>
						{
							return SNew(SBox).Padding(FMargin(6, 4))
							[
								SNew(STextBlock).Text(FText::FromString(Item.IsValid() ? *Item : TEXT(""))).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
							];
						})
						.OnSelectionChanged_Lambda([SelectedStarter, StarterOptions](TSharedPtr<FString> Item, ESelectInfo::Type)
						{
							if (Item.IsValid()) { *SelectedStarter = Item; }
						})
						.Content()
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10)).Text_Lambda([SelectedStarter]() { return FText::FromString(SelectedStarter->IsValid() ? **SelectedStarter : TEXT("Blank Canvas")); })
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
					[
						FUIForgeStyle::MakeActionButton(LOCTEXT("NSCancel", "Cancel"), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(),
							FOnClicked::CreateLambda([WeakDialog]() { if (auto W = WeakDialog.Pin()) { W->RequestDestroyWindow(); } return FReply::Handled(); }), true, FMargin(14, 6), 10)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						FUIForgeStyle::MakeActionButton(LOCTEXT("NSCreate", "Create & Open"), FUIForgeStyle::GreenButtonStyle(), FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateLambda([bConfirmed, WeakDialog, ScreenNameValue, SaveFolderValue, WeakNB = TWeakPtr<SEditableTextBox>(NameBox), WeakFB = TWeakPtr<SEditableTextBox>(FolderBox)]()
							{
								if (auto NB = WeakNB.Pin()) { *ScreenNameValue = NB->GetText().ToString(); }
								if (auto FB = WeakFB.Pin()) { *SaveFolderValue = FB->GetText().ToString(); }
								*bConfirmed = true;
								if (auto W = WeakDialog.Pin()) { W->RequestDestroyWindow(); }
								return FReply::Handled();
							}), true, FMargin(16, 6), 10)
					]
				]
			]
		]);

	FSlateApplication::Get().AddModalWindow(DialogWindow, SharedThis(this));
	if (!*bConfirmed || !SUIForgeStudioPrivate::IsSafeObjects()) { return FReply::Handled(); }

	const FString CleanScreenName = FUIForgePresetCatalog::SanitizeSafePackageName(*ScreenNameValue, TEXT("MyNewScreen"));
	FString FolderPath;
	if (!FUIForgePresetCatalog::IsSafeUserPackageFolder(*SaveFolderValue, FolderPath))
	{
		ShowStudioToast(LOCTEXT("NSBadFolder", "Save folder must be a valid /Game/... path with no '..' traversal or reserved names."), false);
		return FReply::Handled();
	}

	FString ThemeFolderPath;
	const FString RawThemeFolderPath = !TargetProjectRoot.IsEmpty()
		? (TargetProjectRoot + TEXT("/Themes"))
		: FolderPath;
	if (!FUIForgePresetCatalog::IsSafeUserPackageFolder(RawThemeFolderPath, ThemeFolderPath))
	{
		ShowStudioToast(LOCTEXT("NSBadThemeFolder", "Theme save folder must be a valid /Game/... path with no '..' traversal or reserved names."), false);
		return FReply::Handled();
	}

	IAssetTools& AssetTools = FAssetToolsModule::GetModule().Get();
	FString WBPPackageName, WBPAssetName;
	AssetTools.CreateUniqueAssetName(FolderPath + TEXT("/WBP_") + CleanScreenName, FString(), WBPPackageName, WBPAssetName);
	FString ThemePackageName, ThemeAssetName;
	AssetTools.CreateUniqueAssetName(ThemeFolderPath + TEXT("/DA_UIF_Theme_") + CleanScreenName, FString(), ThemePackageName, ThemeAssetName);

	if (!FPackageName::IsValidLongPackageName(WBPPackageName) || !FPackageName::IsValidLongPackageName(ThemePackageName))
	{
		ShowStudioToast(LOCTEXT("NSBadPkgNames", "Generated package paths are invalid. Try a simpler screen name."), false);
		return FReply::Handled();
	}

	// Create Theme FIRST (pinned with TStrongObjectPtr) so we can cleanly roll it back if WBP creation fails.
	UDataAssetFactory* ThemeFactory = NewObject<UDataAssetFactory>();
	if (!IsValid(ThemeFactory))
	{
		ShowStudioToast(LOCTEXT("NSThemeFactoryFail", "Failed to create Theme factory."), false);
		return FReply::Handled();
	}
	ThemeFactory->DataAssetClass = UUIForgeThemeDataAsset::StaticClass();
	TStrongObjectPtr<UUIForgeThemeDataAsset> NewThemeStrong(Cast<UUIForgeThemeDataAsset>(AssetTools.CreateAsset(ThemeAssetName, ThemeFolderPath, UUIForgeThemeDataAsset::StaticClass(), ThemeFactory)));
	if (!NewThemeStrong.IsValid())
	{
		ShowStudioToast(LOCTEXT("NSThemeFailFirst", "Failed to create Theme Data Asset (no WidgetBlueprint was created)."), false);
		return FReply::Handled();
	}

	UWidgetBlueprintFactory* WBPFactory = NewObject<UWidgetBlueprintFactory>();
	if (!IsValid(WBPFactory))
	{
		ObjectTools::DeleteSingleObject(NewThemeStrong.Get(), false);
		NewThemeStrong.Reset();
		ShowStudioToast(LOCTEXT("NSWBPFactoryFail", "Failed to create Widget Blueprint factory (rolled back Theme asset)."), false);
		return FReply::Handled();
	}
	WBPFactory->ParentClass = UUserWidget::StaticClass();
	UWidgetBlueprint* NewWBP = Cast<UWidgetBlueprint>(AssetTools.CreateAsset(WBPAssetName, FolderPath, UWidgetBlueprint::StaticClass(), WBPFactory));
	if (!IsValid(NewWBP))
	{
		ObjectTools::DeleteSingleObject(NewThemeStrong.Get(), false);
		NewThemeStrong.Reset();
		ShowStudioToast(LOCTEXT("NSWBPFail", "Failed to create Widget Blueprint (rolled back Theme asset)."), false);
		return FReply::Handled();
	}

	UUIForgeThemeDataAsset* NewTheme = NewThemeStrong.Get();
	SUIForgeStudioPrivate::PopulateStarterWidgetTree(NewWBP, CleanScreenName, SelectedStarter->IsValid() ? **SelectedStarter : TEXT("Blank Canvas"));
	SUIForgeStudioPrivate::SyncMissingWidgetGuids(NewWBP);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(NewWBP);
	FKismetEditorUtilities::CompileBlueprint(NewWBP);

	int32 TextCount = 0;
	SyncWidgetsIntoTheme(NewWBP->WidgetTree, NewTheme, TextCount);
	NewTheme->MarkPackageDirty();
	NewWBP->MarkPackageDirty();

	bool bSavedOK = true;
	TArray<UPackage*> ToSave;
	if (UPackage* P1 = NewWBP->GetOutermost()) { ToSave.AddUnique(P1); }
	if (UPackage* P2 = NewTheme->GetOutermost()) { ToSave.AddUnique(P2); }
	if (ToSave.Num() > 0)
	{
		bSavedOK = UEditorLoadingAndSavingUtils::SavePackages(ToSave, true);
	}

	if (!SUIForgeStudioPrivate::IsSafeObjects() || !IsValid(NewWBP) || !IsValid(NewTheme))
	{
		NewThemeStrong.Reset();
		return FReply::Handled();
	}

	if (!ExplicitProjectRootPath.IsEmpty() && bSavedOK)
	{
		ActiveUIProjectPath = ExplicitProjectRootPath;
	}
	if (!OptionalParentWBPPath.IsEmpty() && !TargetProjectRoot.IsEmpty() && bSavedOK)
	{
		const FString EffectiveLabel = OptionalLinkLabel.IsEmpty() ? TEXT("Popup") : OptionalLinkLabel;
		SetScreenHierarchyLink(TargetProjectRoot, NewWBP->GetPathName(), OptionalParentWBPPath, EffectiveLabel);
	}

	NewThemeStrong.Reset();
	ClearBeforeToggleBackup();
	CustomWidgetBlueprint = NewWBP;
	CustomWidgetClass = SUIForgeStudioPrivate::IsValidUserWidgetClass(Cast<UClass>(NewWBP->GeneratedClass)) ? Cast<UClass>(NewWBP->GeneratedClass) : nullptr;
	PreviewTheme = NewTheme;
	SelectedElementName = NAME_None;
	ActivePreviewState = EUIForgePreviewState::Idle;
	PersistLastSessionPaths();
	RebuildPreviewWidget();
	CaptureSessionSnapshot();
	SelectFirstElementOfType(true, true, true);
	SetActiveDrawer(EUIForgeDrawerTab::Elements);
	if (bSavedOK)
	{
		ShowStudioToast(FText::Format(LOCTEXT("NSSuccess", "Created {0} + {1}"), FText::FromString(WBPAssetName), FText::FromString(ThemeAssetName)), true);
	}
	else
	{
		ShowStudioToast(FText::Format(LOCTEXT("NSSavePartialWarn", "Created {0} + {1} in memory, but initial save was cancelled or failed."), FText::FromString(WBPAssetName), FText::FromString(ThemeAssetName)), false);
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleDuplicateThemeClicked() { OpenCopyAndRenameModal(PreviewTheme); return FReply::Handled(); }

FReply SUIForgeThemePreviewTab::HandleSaveThemeClicked()
{
	if (!SUIForgeStudioPrivate::IsSafeObjects()) { return FReply::Handled(); }
	if (bShowBeforeSnapshot || bComparingDefaultSkin || bShowingThemeSheetOverlay)
	{
		ShowStudioToast(LOCTEXT("CannotSaveWhileBefore", "Exit 'Compare Default', 'SHOWING: BEFORE', or Theme Sheet Preview before saving."), false);
		return FReply::Handled();
	}

	ResetPendingTransactions();

	auto IsSaveablePkg = [](UPackage* Pkg) -> bool
	{
		return Pkg
			&& Pkg != GetTransientPackage()
			&& !Pkg->HasAnyFlags(RF_Transient)
			&& FPackageName::IsValidLongPackageName(Pkg->GetName())
			&& Pkg->GetName().StartsWith(TEXT("/Game/"), ESearchCase::CaseSensitive);
	};

	TArray<UPackage*> ToSave;
	TArray<FString> SavedNames;
	int32 SkippedTransient = 0;

	if (IsValid(PreviewTheme))
	{
		UPackage* ThemePkg = PreviewTheme->GetOutermost();
		if (IsSaveablePkg(ThemePkg))
		{
			ToSave.AddUnique(ThemePkg);
			SavedNames.Add(PreviewTheme->GetName());
		}
		else
		{
			SkippedTransient++;
		}
	}

	bool bCompiledWBP = false;
	if (IsValid(CustomWidgetBlueprint))
	{
		UPackage* WBPPkg = CustomWidgetBlueprint->GetOutermost();
		if (IsSaveablePkg(WBPPkg))
		{
			if (CustomWidgetBlueprint->Status == BS_Dirty || WBPPkg->IsDirty())
			{
				SUIForgeStudioPrivate::SyncMissingWidgetGuids(CustomWidgetBlueprint);
				FKismetEditorUtilities::CompileBlueprint(CustomWidgetBlueprint);
				bCompiledWBP = true;
			}
			ToSave.AddUnique(WBPPkg);
			SavedNames.Add(CustomWidgetBlueprint->GetName());
		}
		else
		{
			SkippedTransient++;
		}
	}

	if (ToSave.Num() == 0)
	{
		ShowStudioToast(SkippedTransient > 0
			? LOCTEXT("SaveSkippedReadOnly", "Nothing saved — plugin demo assets are read-only. Use 'Clone Demo to /Game/UI/' or 'COPY & RENAME' to save editable copies.")
			: LOCTEXT("SaveNothingOpen", "No saveable /Game/ Theme or WidgetBlueprint is currently open."), false);
		return FReply::Handled();
	}

	const bool bOk = UEditorLoadingAndSavingUtils::SavePackages(ToSave, true);
	if (!SUIForgeStudioPrivate::IsSafeObjects())
	{
		return FReply::Handled();
	}
	if (bOk || bCompiledWBP)
	{
		// Rebuild preview after compiling/saving so reinstanced WBP widgets, animations & ELEMENTS list never go stale.
		const FName PrevSel = SelectedElementName;
		ActivePreviewState = EUIForgePreviewState::Idle;
		bPreviewActiveState = false;
		RebuildPreviewWidget();
		if (!PrevSel.IsNone() && IsValid(PreviewWidget) && IsValid(PreviewWidget->WidgetTree) && PreviewWidget->WidgetTree->FindWidget(PrevSel))
		{
			if (SelectedElementName != PrevSel)
			{
				SelectedElementName = PrevSel;
				RebuildWidgetTreeList();
				RebuildSelectedElementInspector();
			}
		}
		else
		{
			SelectedElementName = NAME_None;
			RebuildWidgetTreeList();
			RebuildSelectedElementInspector();
		}
	}
	if (bOk)
	{
		PersistLastSessionPaths();
		ShowStudioToast(FText::Format(LOCTEXT("SavedBothMsg", "Saved {0} ({1})"),
			FText::AsNumber(ToSave.Num()), FText::FromString(FString::Join(SavedNames, TEXT(", ")))), true);
	}
	else
	{
		ShowStudioToast(LOCTEXT("SaveFailedOrCancelled", "Save failed or was cancelled. Check Output Log for details."), false);
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleRefreshClicked() { RefreshPreview(); return FReply::Handled(); }
FReply SUIForgeThemePreviewTab::HandleResetClicked() { ResetToShowcase(); return FReply::Handled(); }
FReply SUIForgeThemePreviewTab::HandleScreenSwitchClicked(EUIForgeStudioMode Mode) { SwitchCanvasScreen(Mode); return FReply::Handled(); }
FReply SUIForgeThemePreviewTab::HandleQuickThemeClicked(FName Key, FString Pkg, FString Obj) { LoadQuickThemeAsset(Key, *Pkg, *Obj); return FReply::Handled(); }

FReply SUIForgeThemePreviewTab::HandleTabJumpClicked(int32 TabIndex)
{
	if (SUIForgeStudioPrivate::IsSafeObjects())
	{
		if (UUIForgeShowcaseWidget* Showcase = Cast<UUIForgeShowcaseWidget>(PreviewWidget))
		{
			Showcase->SelectShowcaseTab(TabIndex);
		}
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleAutoFixAllContrastClicked()
{
	if (!CanEditPreviewTheme()) { return FReply::Handled(); }
	FScopedTransaction Tx(LOCTEXT("AutoFixAllTx", "UI Forge: Auto-Fix All Low-Contrast Text"));
	PreviewTheme->Modify();
	int32 Fixed = 0;
	for (const TPair<FName, FUIForgeContrastResult>& Pair : ContrastResultsMap)
	{
		if (Pair.Value.bIsLowContrast && FUIForgeContrastAnalyzer::ApplyAutoOutlineFix(PreviewTheme, Pair.Key, Pair.Value))
		{
			Fixed++;
		}
	}
	if (Fixed == 0)
	{
		Tx.Cancel();
	}
	if (IsValid(ActiveController)) { ActiveController->RefreshAllElements(); }
	RebuildWidgetTreeList();
	RebuildSelectedElementInspector();
	ShowStudioToast(FText::Format(LOCTEXT("AutoFixAllDone", "Auto-fixed {0} low-contrast text label(s)."), FText::AsNumber(Fixed)), true);
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleAutoFixSelectedContrastClicked()
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone()) { return FReply::Handled(); }
	if (const FUIForgeContrastResult* CR = ContrastResultsMap.Find(SelectedElementName))
	{
		FScopedTransaction Tx(LOCTEXT("AutoFixOneTx", "UI Forge: Auto-Fix Selected Low-Contrast Text"));
		PreviewTheme->Modify();
		if (FUIForgeContrastAnalyzer::ApplyAutoOutlineFix(PreviewTheme, SelectedElementName, *CR))
		{
			if (IsValid(ActiveController)) { ActiveController->RefreshElement(SelectedElementName); }
			RebuildWidgetTreeList();
			RebuildSelectedElementInspector();
			ShowStudioToast(FText::Format(LOCTEXT("AutoFixOneDone", "Applied high-contrast outline fix to {0}."), FText::FromName(SelectedElementName)), true);
		}
		else
		{
			Tx.Cancel();
		}
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleRevertSelectedClicked()
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone() || !SessionSnapshot.bValid) { return FReply::Handled(); }
	ResetPendingTransactions();
	StopStudioMusicPreview();
	ActivePreviewState = EUIForgePreviewState::Idle;
	bPreviewActiveState = false;
	if (const FUIForgeElementStyle* Snap = SessionSnapshot.Elements.Find(SelectedElementName))
	{
		FScopedTransaction Tx(LOCTEXT("RevertElemTx", "UI Forge: Revert Element to Snapshot"));
		PreviewTheme->Modify();
		if (FUIForgeElementStyle* Live = EnsureSelectedStyleMutable())
		{
			*Live = *Snap;
			NotifyThemeEdited(true);
			RebuildWidgetTreeList();
			RebuildSelectedElementInspector();
			ShowStudioToast(FText::Format(LOCTEXT("RevertedMsg", "Reverted {0} to snapshot."), FText::FromName(SelectedElementName)), true);
		}
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleResetThemeToSnapshotClicked()
{
	if (!CanEditPreviewTheme() || !SessionSnapshot.bValid) { return FReply::Handled(); }
	ResetPendingTransactions();
	FScopedTransaction Tx(LOCTEXT("ResetThemeTx", "UI Forge: Reset Theme to Snapshot"));
	PreviewTheme->Modify();
	RestoreThemeFromSnapshot(SessionSnapshot);
	ClearBeforeToggleBackup();
	PreviewTheme->MarkPackageDirty();
	PreviewTheme->OnThemeChanged.Broadcast(PreviewTheme);
	if (IsValid(ActiveController)) { ActiveController->RefreshAllElements(); }
	RebuildWidgetTreeList();
	RebuildSelectedElementInspector();
	ShowStudioToast(LOCTEXT("ResetThemeDone", "Theme reset to session snapshot."), true);
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleSaveSnapshotClicked()
{
	if (bShowBeforeSnapshot)
	{
		ShowStudioToast(LOCTEXT("CannotSnapWhileBefore", "Exit 'SHOWING: BEFORE' mode before updating the snapshot."), false);
		return FReply::Handled();
	}
	CaptureSessionSnapshot();
	ClearBeforeToggleBackup();
	ShowStudioToast(LOCTEXT("SavedSnapMsg", "Saved new Before/After session snapshot."), true);
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleApplyQuickPreset(FName PresetId)
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone()) { return FReply::Handled(); }
	FScopedTransaction Tx(LOCTEXT("ApplyQuickPresetTx", "UI Forge: Apply Quick Preset"));
	PreviewTheme->Modify();
	if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable())
	{
		FString Summary;
		if (FUIForgePresetCatalog::ApplyQuickPresetToStyle(*S, PresetId, Summary))
		{
			NotifyThemeEdited(true);
			RebuildSelectedElementInspector();
			ShowStudioToast(FText::FromString(Summary), true);
		}
		else
		{
			Tx.Cancel();
		}
	}
	else
	{
		Tx.Cancel();
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleAddFXLayerPreset(FName PresetId)
{
	if (!CanEditPreviewTheme()) { return FReply::Handled(); }
	if (SelectedElementName.IsNone())
	{
		ShowStudioToast(LOCTEXT("NoElemForFX", "Select a widget first before adding an FX layer."), false);
		return FReply::Handled();
	}
	FUIForgeFXLayer NewLayer;
	if (!FUIForgePresetCatalog::BuildFXLayerFromPreset(PresetId, NewLayer))
	{
		return FReply::Handled();
	}
	if (const FUIForgeElementStyle* Existing = GetSelectedStyle())
	{
		if (Existing->FXLayers.Num() >= 16)
		{
			ShowStudioToast(LOCTEXT("MaxFXLayers", "Maximum 16 FX layers per element."), false);
			return FReply::Handled();
		}
		// Deduplicate layer names cleanly (append _2, _3, ...).
		const FString BaseName = NewLayer.LayerName.ToString();
		FName Candidate = NewLayer.LayerName;
		int32 Suffix = 2;
		auto NameTaken = [Existing](FName Name)
		{
			for (const FUIForgeFXLayer& L : Existing->FXLayers)
			{
				if (L.LayerName == Name) { return true; }
			}
			return false;
		};
		while (NameTaken(Candidate) && Suffix < 99)
		{
			Candidate = FName(*FString::Printf(TEXT("%s_%d"), *BaseName, Suffix++));
		}
		NewLayer.LayerName = Candidate;
	}
	FScopedTransaction Tx(LOCTEXT("AddFXLayerTx", "UI Forge: Add FX Animation Layer"));
	PreviewTheme->Modify();
	if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable())
	{
		S->FXLayers.Add(MoveTemp(NewLayer));
		NotifyThemeEdited(false);
		RebuildSelectedElementInspector();
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleMoveFXLayer(int32 LayerIndex, int32 Direction)
{
	if (!CanEditPreviewTheme() || Direction == 0) { return FReply::Handled(); }
	const int32 NewIndex = LayerIndex + Direction;
	const FUIForgeElementStyle* Existing = GetSelectedStyle();
	if (!Existing || !Existing->FXLayers.IsValidIndex(LayerIndex) || !Existing->FXLayers.IsValidIndex(NewIndex)
		|| Existing->FXLayers[LayerIndex].bIsOverlayEffect != Existing->FXLayers[NewIndex].bIsOverlayEffect)
	{
		return FReply::Handled();
	}
	FScopedTransaction Tx(LOCTEXT("MoveFXLayerTx", "UI Forge: Reorder FX Layer"));
	PreviewTheme->Modify();
	if (FUIForgeElementStyle* S = GetSelectedStyleMutable())
	{
		S->FXLayers.Swap(LayerIndex, NewIndex);
		NotifyThemeEdited(false);
		RebuildSelectedElementInspector();
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleDeleteFXLayer(int32 LayerIndex)
{
	if (!CanEditPreviewTheme()) { return FReply::Handled(); }
	const FUIForgeElementStyle* Existing = GetSelectedStyle();
	if (!Existing || !Existing->FXLayers.IsValidIndex(LayerIndex))
	{
		return FReply::Handled();
	}
	if (TSharedPtr<SWindow> PickerWin = ActiveColorPickerWindow.Pin())
	{
		PickerWin->RequestDestroyWindow();
		ActiveColorPickerWindow.Reset();
	}
	ResetPendingTransactions();
	FScopedTransaction Tx(LOCTEXT("DelFXLayerTx", "UI Forge: Remove FX Layer"));
	PreviewTheme->Modify();
	if (FUIForgeElementStyle* S = GetSelectedStyleMutable())
	{
		S->FXLayers.RemoveAt(LayerIndex);
		NotifyThemeEdited(false);
		RebuildSelectedElementInspector();
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleCommitPendingBatchClicked()
{
	if (!CanEditPreviewTheme())
	{
		ShowStudioToast(LOCTEXT("CannotCommitWhileBefore", "Exit 'SHOWING: BEFORE' or Theme Sheet Preview before applying an AI batch."), false);
		return FReply::Handled();
	}
	if (UUIForgeMCPEditorSubsystem* B = SUIForgeStudioPrivate::GetBridgeSubsystem())
	{
		FString Err;
		int32 Count = 0;
		if (B->CommitPendingBatch(Err, Count))
		{
			ShowStudioToast(FText::Format(LOCTEXT("BatchCommitOK", "Applied staged batch ({0} ops) in one undo step."), FText::AsNumber(Count)), true);
			if (IsValid(ActiveController)) { ActiveController->RefreshAllElements(); }
			RebuildWidgetTreeList();
			RebuildSelectedElementInspector();
		}
		else
		{
			ShowStudioToast(FText::FromString(Err), false);
		}
		RebuildAIBridgePanel();
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleRollbackPendingBatchClicked()
{
	if (UUIForgeMCPEditorSubsystem* B = SUIForgeStudioPrivate::GetBridgeSubsystem())
	{
		B->RollbackPendingBatch();
		ShowStudioToast(LOCTEXT("BatchRollbackOK", "Discarded staged dry-run batch."), true);
		RebuildAIBridgePanel();
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleToggleBridgeClicked()
{
	if (UUIForgeMCPEditorSubsystem* B = SUIForgeStudioPrivate::GetBridgeSubsystem())
	{
		if (B->IsBridgeRunning()) { B->StopBridge(); }
		else { B->StartBridge(); }
		RebuildAIBridgePanel();
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleCycleUnmappedClicked()
{
	if (LastBindingReport.UnmappedWidgetNames.Num() == 0)
	{
		ShowStudioToast(LOCTEXT("NoUnmappedToast", "All named widgets are already mapped in the active Theme!"), true);
		return FReply::Handled();
	}
	UnmappedCycleIndex %= LastBindingReport.UnmappedWidgetNames.Num();
	const FName NextUnmapped = LastBindingReport.UnmappedWidgetNames[UnmappedCycleIndex++];
	SelectElement(NextUnmapped);
	return FReply::Handled();
}

bool SUIForgeThemePreviewTab::ExportThemeToJsonFile(UUIForgeThemeDataAsset* Theme)
{
	if (!IsValid(Theme)) { return false; }

	TSharedPtr<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("name"), Theme->GetName());
	Root->SetStringField(TEXT("genre_pack"), FUIForgePresetCatalog::GenreToString(Theme->GenrePack));
	Root->SetStringField(TEXT("display_badge"), Theme->DisplayBadge);
	Root->SetNumberField(TEXT("global_anim_speed"), Theme->GlobalAnimSpeed);

	TArray<TSharedPtr<FJsonValue>> Groups;
	for (const FUIForgeElementGroup& G : Theme->ScreenGroups)
	{
		TSharedPtr<FJsonObject> GObj = MakeShared<FJsonObject>();
		GObj->SetStringField(TEXT("group_name"), G.GroupName.ToString());
		TSharedPtr<FJsonObject> ElemsObj = MakeShared<FJsonObject>();
		for (const TPair<FName, FUIForgeElementStyle>& P : G.Elements)
		{
			TSharedPtr<FJsonObject> SObj = MakeShared<FJsonObject>();
			SObj->SetBoolField(TEXT("bVisible"), P.Value.bVisible);
			SObj->SetNumberField(TEXT("OffsetX"), P.Value.PositionOffset.X);
			SObj->SetNumberField(TEXT("OffsetY"), P.Value.PositionOffset.Y);
			SObj->SetNumberField(TEXT("SizeW"), P.Value.SizeOverride.X);
			SObj->SetNumberField(TEXT("SizeH"), P.Value.SizeOverride.Y);
			SObj->SetBoolField(TEXT("bOverrideText"), P.Value.bOverrideText);
			SObj->SetStringField(TEXT("TextOverride"), P.Value.TextOverride.ToString());
			SObj->SetNumberField(TEXT("FXLayerCount"), P.Value.FXLayers.Num());
			ElemsObj->SetObjectField(P.Key.ToString(), SObj);
		}
		GObj->SetObjectField(TEXT("elements"), ElemsObj);
		Groups.Add(MakeShared<FJsonValueObject>(GObj));
	}
	Root->SetArrayField(TEXT("groups"), Groups);

	FString OutJson;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJson);
	FJsonSerializer::Serialize(Root.ToSharedRef(), Writer);

	const FString SafeFileName = FUIForgePresetCatalog::SanitizeSafePackageName(Theme->GetName(), TEXT("UIForgeTheme")) + TEXT(".json");
	const FString ExportDir = FPaths::ProjectSavedDir() / TEXT("UIForgeExports");
	IFileManager::Get().MakeDirectory(*ExportDir, true);
	const FString FullPath = ExportDir / SafeFileName;
	if (FFileHelper::SaveStringToFile(OutJson, *FullPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		ShowStudioToast(FText::Format(LOCTEXT("ExportedJsonOK", "Exported theme JSON to: {0}"), FText::FromString(FullPath)), true);
		return true;
	}
	ShowStudioToast(LOCTEXT("ExportedJsonFail", "Failed to write theme JSON export."), false);
	return false;
}

FReply SUIForgeThemePreviewTab::HandleExportThemeJsonClicked()
{
	ExportThemeToJsonFile(PreviewTheme);
	return FReply::Handled();
}

// ============================================================================
// Guides, Step, Align, Menus, Projects & Agent Motion
// ============================================================================

void SUIForgeThemePreviewTab::ResetPendingTransactions()
{
	PendingColorTx.Reset();
	PendingLayoutTx.Reset();
	PendingEditTx.Reset();
}

void SUIForgeThemePreviewTab::HandleCustomMotionPresetsChanged()
{
	ReloadCustomMotionPresets();
	bNeedsInspectorCardsRefresh = true;
}

void SUIForgeThemePreviewTab::ReloadCustomMotionPresets()
{
	CustomMotionPresets.Reset();
	FUIForgePresetCatalog::LoadCustomMotionPresets(CustomMotionPresets);
}

void SUIForgeThemePreviewTab::HandleCustomOverlayPresetsChanged()
{
	ReloadCustomOverlayPresets();
	bNeedsInspectorCardsRefresh = true;
}

void SUIForgeThemePreviewTab::ReloadCustomOverlayPresets()
{
	CustomOverlayPresets.Reset();
	FUIForgePresetCatalog::LoadCustomOverlayPresets(CustomOverlayPresets);
}

bool SUIForgeThemePreviewTab::WriteJsonFileAtomically(const FString& FilePath, const FString& JsonText, FString& OutError) const
{
	if (FilePath.IsEmpty() || JsonText.IsEmpty())
	{
		OutError = TEXT("Invalid file path or empty JSON content.");
		return false;
	}
	const FString Dir = FPaths::GetPath(FilePath);
	if (!Dir.IsEmpty())
	{
		IFileManager::Get().MakeDirectory(*Dir, true);
	}
	const FString TmpPath = FilePath + TEXT(".tmp");
	if (!FFileHelper::SaveStringToFile(JsonText, *TmpPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		IFileManager::Get().Delete(*TmpPath, /*RequireExists=*/false, /*EvenReadOnly=*/true, /*Quiet=*/true);
		OutError = FString::Printf(TEXT("Failed to write temporary file '%s'."), *TmpPath);
		return false;
	}
	if (!IFileManager::Get().Move(*FilePath, *TmpPath, /*bReplace=*/true, /*bEvenIfReadOnly=*/true))
	{
		IFileManager::Get().Delete(*TmpPath, /*RequireExists=*/false, /*EvenReadOnly=*/true, /*Quiet=*/true);
		OutError = FString::Printf(TEXT("Failed to atomically replace '%s'."), *FilePath);
		return false;
	}
	return true;
}

void SUIForgeThemePreviewTab::LoadCanvasSettingsFromConfig()
{
	if (!SUIForgeStudioPrivate::IsSafeObjects()) { return; }
	if (const UUIForgeEditorSettings* Settings = GetDefault<UUIForgeEditorSettings>())
	{
		ActivePixelStep = FMath::IsFinite(Settings->ActivePixelStep)
			? FMath::Clamp(Settings->ActivePixelStep, 1.0f, 128.0f)
			: 8.0f;
		bLightTheme = Settings->bLightTheme;
		CanvasZoom = FMath::IsFinite(Settings->CanvasZoom)
			? FMath::Clamp(Settings->CanvasZoom, 0.25f, 2.0f)
			: 1.0f;
		FUIForgeStyle::SetLightTheme(bLightTheme);
		if (UUIForgeEditorSettings::IsValidProjectFolderPath(Settings->ActiveUIProjectPath))
		{
			ActiveUIProjectPath = Settings->ActiveUIProjectPath;
			while (ActiveUIProjectPath.EndsWith(TEXT("/")))
			{
				ActiveUIProjectPath.LeftChopInline(1);
			}
		}
		CachedVerticalGuides = Settings->VerticalGuideXs;
		CachedHorizontalGuides = Settings->HorizontalGuideYs;
	}
}

void SUIForgeThemePreviewTab::SaveGuidesToConfig(const TArray<float>& InVGuides, const TArray<float>& InHGuides) const
{
	if (!SUIForgeStudioPrivate::IsSafeObjects()) { return; }
	if (UUIForgeEditorSettings* Settings = GetMutableDefault<UUIForgeEditorSettings>())
	{
		Settings->VerticalGuideXs = InVGuides;
		Settings->HorizontalGuideYs = InHGuides;
		Settings->SaveConfig();
	}
}

void SUIForgeThemePreviewTab::ApplyPixelStep(float NewStepPx)
{
	ActivePixelStep = FMath::Clamp(FMath::IsFinite(NewStepPx) ? NewStepPx : 8.0f, 1.0f, 128.0f);
	if (CanvasOverlay.IsValid())
	{
		CanvasOverlay->SetSnapStep(ActivePixelStep);
	}
	if (SUIForgeStudioPrivate::IsSafeObjects())
	{
		if (UUIForgeEditorSettings* Settings = GetMutableDefault<UUIForgeEditorSettings>())
		{
			Settings->ActivePixelStep = ActivePixelStep;
			Settings->SaveConfig();
		}
	}
}

void SUIForgeThemePreviewTab::HandleCanvasGuidesChanged(const TArray<float>& InVGuides, const TArray<float>& InHGuides)
{
	CachedVerticalGuides = InVGuides;
	CachedHorizontalGuides = InHGuides;
	SaveGuidesToConfig(InVGuides, InHGuides);
}

bool SUIForgeThemePreviewTab::DoesSelectedElementHaveMotionFX() const
{
	if (SelectedElementName.IsNone() || !IsValid(PreviewTheme))
	{
		return false;
	}
	const FUIForgeElementStyle* Style = PreviewTheme->FindElementStyle(SelectedElementName);
	if (!Style)
	{
		return false;
	}
	for (const FUIForgeFXLayer& Layer : Style->FXLayers)
	{
		if (Layer.bEnabled && !Layer.bIsOverlayEffect && Layer.LayerType != EUIForgeFXLayerType::MaterialOverlay)
		{
			return true;
		}
	}
	return false;
}

bool SUIForgeThemePreviewTab::HandleQueryCanvasDragMetrics(FName ElementName, FVector2D& OutOffset, FVector2D& OutSize)
{
	OutOffset = FVector2D::ZeroVector;
	OutSize = FVector2D::ZeroVector;
	if (ElementName.IsNone())
	{
		return false;
	}
	bool bFoundAny = false;
	if (IsValid(PreviewTheme))
	{
		if (const FUIForgeElementStyle* S = PreviewTheme->FindElementStyle(ElementName))
		{
			OutOffset = S->PositionOffset;
			OutSize = S->SizeOverride;
			bFoundAny = true;
		}
	}
	// Per-axis fallback to live unscaled LastCanvasRects size when SizeOverride axis is unset (<= 4.0).
	if (OutSize.X <= 4.0 || OutSize.Y <= 4.0)
	{
		for (const FUIForgeCanvasElementRect& R : LastCanvasRects)
		{
			if (R.ElementName == ElementName)
			{
				const double SX = FMath::IsFinite(R.RenderScale.X) ? FMath::Max(FMath::Abs(R.RenderScale.X), 0.05) : 1.0;
				const double SY = FMath::IsFinite(R.RenderScale.Y) ? FMath::Max(FMath::Abs(R.RenderScale.Y), 0.05) : 1.0;
				if (!FMath::IsFinite(OutSize.X) || OutSize.X <= 4.0) { OutSize.X = (FMath::IsFinite(R.UnscaledLocalSize.X) && R.UnscaledLocalSize.X > 4.0) ? R.UnscaledLocalSize.X : (R.Size.X / SX); }
				if (!FMath::IsFinite(OutSize.Y) || OutSize.Y <= 4.0) { OutSize.Y = (FMath::IsFinite(R.UnscaledLocalSize.Y) && R.UnscaledLocalSize.Y > 4.0) ? R.UnscaledLocalSize.Y : (R.Size.Y / SY); }
				bFoundAny = true;
				break;
			}
		}
	}
	return bFoundAny;
}

bool SUIForgeThemePreviewTab::IsSelectedElementStretchedCanvas() const
{
	if (SelectedElementName.IsNone()) { return false; }
	if (const FUIForgeElementStyle* Style = GetSelectedStyle())
	{
		if (Style->bOverrideAnchor && Style->AnchorPreset == EUIForgeAnchorPreset::StretchFill)
		{
			return true;
		}
	}
	if (!IsValid(PreviewWidget) || !IsValid(PreviewWidget->WidgetTree)) { return false; }
	UWidget* W = PreviewWidget->WidgetTree->FindWidget(SelectedElementName);
	if (!IsValid(W)) { return false; }
	USizeBox* ParentSB = nullptr;
	UWidget* TransformTarget = UUIForgeController::ResolveTransformTarget(W, ParentSB);
	if (IsValid(ParentSB)) { return false; }
	const UCanvasPanelSlot* CS = Cast<UCanvasPanelSlot>(IsValid(TransformTarget) ? TransformTarget->Slot : W->Slot);
	if (!CS) { CS = Cast<UCanvasPanelSlot>(W->Slot); }
	if (!CS) { return false; }
	const FAnchors A = CS->GetAnchors();
	return !FMath::IsNearlyEqual(A.Minimum.X, A.Maximum.X) || !FMath::IsNearlyEqual(A.Minimum.Y, A.Maximum.Y);
}

void SUIForgeThemePreviewTab::AlignSelectedElementToCanvas(int32 AlignAxis, int32 AlignDir)
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone()) { return; }
	const FUIForgeCanvasElementRect* FoundRect = nullptr;
	for (const FUIForgeCanvasElementRect& R : LastCanvasRects)
	{
		if (R.ElementName == SelectedElementName) { FoundRect = &R; break; }
	}
	if (!FoundRect)
	{
		ShowStudioToast(LOCTEXT("AlignNeedLayout", "Element bounds not ready yet — wait a frame and retry."), false);
		return;
	}

	double TargetPos = 0.0;
	double CurPos = 0.0;
	if (AlignAxis == 0)
	{
		CurPos = FoundRect->TopLeft.X;
		if (AlignDir < 0)      { TargetPos = 0.0; }
		else if (AlignDir == 0){ TargetPos = (ActiveCanvasDims.X - FoundRect->Size.X) * 0.5; }
		else                   { TargetPos = ActiveCanvasDims.X - FoundRect->Size.X; }
	}
	else
	{
		CurPos = FoundRect->TopLeft.Y;
		if (AlignDir < 0)      { TargetPos = 0.0; }
		else if (AlignDir == 0){ TargetPos = (ActiveCanvasDims.Y - FoundRect->Size.Y) * 0.5; }
		else                   { TargetPos = ActiveCanvasDims.Y - FoundRect->Size.Y; }
	}

	const double Delta = TargetPos - CurPos;
	if (!FMath::IsFinite(Delta)) { return; }
	FScopedTransaction Tx(LOCTEXT("AlignCanvasTx", "UI Forge: Align Element"));
	PreviewTheme->Modify();
	if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable())
	{
		if (AlignAxis == 0) { S->PositionOffset.X = FMath::Clamp(S->PositionOffset.X + Delta, -4000.0, 4000.0); }
		else                { S->PositionOffset.Y = FMath::Clamp(S->PositionOffset.Y + Delta, -4000.0, 4000.0); }
		NotifyThemeEdited(false);
		RefreshCanvasOverlayRects();
	}
	else { Tx.Cancel(); }
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildScreenContextMenuContent()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	if (!ActiveUIProjectPath.IsEmpty() && SUIForgeStudioPrivate::IsSafeObjects())
	{
		TArray<FUIForgeProjectInfo> Projects;
		FUIForgePresetCatalog::ListUIProjects(Projects);
		for (const FUIForgeProjectInfo& Proj : Projects)
		{
			if (!Proj.RootPath.Equals(ActiveUIProjectPath, ESearchCase::IgnoreCase) || Proj.ScreenWBPs.Num() == 0)
			{
				continue;
			}
			Box->AddSlot().AutoHeight().Padding(6, 3, 6, 2)
			[
				SNew(STextBlock)
				.Text(FText::FromString(FString::Printf(TEXT("PROJECT SCREENS (%s)"), *Proj.Name)))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 8))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
			];

			TMap<FString, FString> LowerToCanon;
			for (const FString& W : Proj.ScreenWBPs) { LowerToCanon.Add(W.ToLower(), W); }
			TMap<FString, FString> ChildToParent;
			TMap<FString, FString> ChildToLabel;
			TMap<FString, TArray<FString>> ParentToChildren;
			if (const UUIForgeEditorSettings* Settings = GetDefault<UUIForgeEditorSettings>())
			{
				for (const FUIForgeScreenHierarchyEntry& E : Settings->ScreenHierarchy)
				{
					if (!E.ProjectRootPath.Equals(Proj.RootPath, ESearchCase::IgnoreCase)) { continue; }
					const FString* CC = LowerToCanon.Find(E.ChildWBPPath.ToLower());
					const FString* CP = LowerToCanon.Find(E.ParentWBPPath.ToLower());
					if (!CC || !CP || CC->Equals(*CP, ESearchCase::IgnoreCase) || ChildToParent.Contains(*CC)) { continue; }
					ChildToParent.Add(*CC, *CP);
					ChildToLabel.Add(*CC, E.LinkLabel.IsEmpty() ? TEXT("POPUP") : E.LinkLabel);
					ParentToChildren.FindOrAdd(*CP).Add(*CC);
				}
			}

			TSet<FString> Visited;
			TFunction<void(const FString&, int32)> EmitNode = [&](const FString& WBPPath, int32 Depth)
			{
				if (Visited.Contains(WBPPath.ToLower()) || Depth > 4) { return; }
				Visited.Add(WBPPath.ToLower());
				const FString Clean = FSoftObjectPath(WBPPath).GetAssetName();
				const bool bIsCur = IsValid(CustomWidgetBlueprint) && CustomWidgetBlueprint->GetPathName().Equals(WBPPath, ESearchCase::IgnoreCase);
				const FString* LblPtr = ChildToLabel.Find(WBPPath);
				const FString Prefix = Depth > 0 ? TEXT("|- ") : (bIsCur ? TEXT("> ") : TEXT("- "));
				Box->AddSlot().AutoHeight().Padding(FMargin(6.0f + 12.0f * static_cast<float>(Depth), 1.0f, 6.0f, 1.0f))
				[
					SNew(SButton)
					.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
					.ContentPadding(FMargin(6.0f, 3.0f))
					.OnClicked_Lambda([WeakSelf, WBPPath, Root = Proj.RootPath]()
					{
						if (auto S = WeakSelf.Pin()) { S->OpenProjectScreenAsset(WBPPath, Root); }
						FSlateApplication::Get().DismissAllMenus();
						return FReply::Handled();
					})
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(FText::FromString(Prefix + Clean))
							.Font(FCoreStyle::GetDefaultFontStyle(bIsCur ? "Bold" : "Regular", 9))
							.ColorAndOpacity(FSlateColor(bIsCur ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextPrimary()))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
						[
							SNew(SBox).Visibility((Depth > 0 && LblPtr && !LblPtr->IsEmpty()) ? EVisibility::Visible : EVisibility::Collapsed)
							[
								FUIForgeStyle::MakeBadgePill(
									FText::FromString(LblPtr ? LblPtr->ToUpper() : FString()),
									FUIForgeStyle::AccentAmber() * FLinearColor(1, 1, 1, 0.16f),
									FUIForgeStyle::AccentAmber(),
									FUIForgeStyle::AccentAmber() * FLinearColor(1, 1, 1, 0.45f), 8)
							]
						]
					]
				];
				if (const TArray<FString>* Kids = ParentToChildren.Find(WBPPath))
				{
					for (const FString& K : *Kids) { EmitNode(K, Depth + 1); }
				}
			};
			for (const FString& W : Proj.ScreenWBPs) { if (!ChildToParent.Contains(W)) { EmitNode(W, 0); } }
			for (const FString& W : Proj.ScreenWBPs) { if (!Visited.Contains(W.ToLower())) { EmitNode(W, ChildToParent.Contains(W) ? 2 : 0); } }
			break;
		}
	}

	Box->AddSlot().AutoHeight().Padding(6, 6, 6, 2)
	[
		SNew(STextBlock)
		.Text(LOCTEXT("MenuBuiltinTemplates", "BUILT-IN TEMPLATES"))
		.Font(FCoreStyle::GetDefaultFontStyle("Bold", 8))
		.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
	];
	auto AddTemplateItem = [&](const FText& Label, EUIForgeStudioMode Mode)
	{
		Box->AddSlot().AutoHeight().Padding(6, 1)
		[
			SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
			.ContentPadding(FMargin(6.0f, 3.0f))
			.OnClicked_Lambda([WeakSelf, Mode]()
			{
				if (auto S = WeakSelf.Pin()) { S->SwitchCanvasScreen(Mode); }
				FSlateApplication::Get().DismissAllMenus();
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(FCoreStyle::GetDefaultFontStyle((!IsValid(CustomWidgetBlueprint) && ActiveMode == Mode) ? "Bold" : "Regular", 9))
				.ColorAndOpacity(FSlateColor((!IsValid(CustomWidgetBlueprint) && ActiveMode == Mode) ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextPrimary()))
			]
		];
	};
	AddTemplateItem(LOCTEXT("MenuTmplARPG", "Action RPG HUD"), EUIForgeStudioMode::ActionRPGHUD);
	AddTemplateItem(LOCTEXT("MenuTmplShow", "Showcase Lab"), EUIForgeStudioMode::MaterialLab);
	AddTemplateItem(LOCTEXT("MenuTmplMenu", "Main Menu"), EUIForgeStudioMode::MainMenu);
	AddTemplateItem(LOCTEXT("MenuTmplInv", "Inventory Loadout"), EUIForgeStudioMode::InventoryLoadout);
	AddTemplateItem(LOCTEXT("MenuTmplLoot", "Victory Loot Modal"), EUIForgeStudioMode::VictoryLootModal);

	Box->AddSlot().AutoHeight().Padding(6, 8, 6, 2)
	[
		SNew(STextBlock)
		.Text(LOCTEXT("MenuPickCustomWBP", "PICK / BROWSE CUSTOM WBP..."))
		.Font(FCoreStyle::GetDefaultFontStyle("Bold", 8))
		.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
	];
	Box->AddSlot().AutoHeight().Padding(6, 2, 6, 4)
	[
		SNew(SBox).MinDesiredWidth(260.0f)
		[
			SNew(SObjectPropertyEntryBox)
			.AllowedClass(UWidgetBlueprint::StaticClass())
			.ObjectPath(this, &SUIForgeThemePreviewTab::GetCustomWidgetPath)
			.OnObjectChanged(this, &SUIForgeThemePreviewTab::OnCustomWidgetPicked)
			.AllowClear(true)
			.DisplayUseSelected(true)
			.DisplayBrowse(true)
		]
	];

	return SNew(SBorder)
		.BorderImage(FUIForgeStyle::CardBrush())
		.Padding(FMargin(4.0f))
		[
			SNew(SBox).MinDesiredWidth(280.0f)
			[
				Box
			]
		];
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildSkinContextMenuContent()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	if (!ActiveUIProjectPath.IsEmpty() && SUIForgeStudioPrivate::IsSafeObjects())
	{
		Box->AddSlot().AutoHeight().Padding(6, 3, 6, 2)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("MenuProjectSkins", "PROJECT SKINS (Swappable Themes)"))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 8))
			.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentCyan()))
		];

		auto AddSkinItem = [&](const FString& VarName, const FString& Label, bool bIsDefault)
		{
			const bool bSelected = (!IsDemoThemeAsset()) && (bIsDefault ? ActiveProjectVariantName.IsEmpty() : ActiveProjectVariantName.Equals(VarName, ESearchCase::IgnoreCase));
			Box->AddSlot().AutoHeight().Padding(6, 1)
			[
				SNew(SButton)
				.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
				.ContentPadding(FMargin(6.0f, 3.0f))
				.OnClicked_Lambda([WeakSelf, VarName]()
				{
					if (auto S = WeakSelf.Pin()) { S->SelectProjectVariant(VarName); }
					FSlateApplication::Get().DismissAllMenus();
					return FReply::Handled();
				})
				[
					SNew(STextBlock)
					.Text(FText::FromString((bSelected ? TEXT("> ") : TEXT("  ")) + Label))
					.Font(FCoreStyle::GetDefaultFontStyle(bSelected ? "Bold" : "Regular", 9))
					.ColorAndOpacity(FSlateColor(bSelected ? (bIsDefault ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::AccentAmber()) : FUIForgeStyle::TextPrimary()))
				]
			];
		};

		AddSkinItem(FString(), TEXT("Default"), true);
		TArray<FUIForgeProjectInfo> Projects;
		FUIForgePresetCatalog::ListUIProjects(Projects);
		for (const FUIForgeProjectInfo& Proj : Projects)
		{
			if (Proj.RootPath.Equals(ActiveUIProjectPath, ESearchCase::IgnoreCase))
			{
				for (const FString& Var : Proj.VariantNames)
				{
					AddSkinItem(Var, Var, false);
				}
				break;
			}
		}

		Box->AddSlot().AutoHeight().Padding(6, 4, 6, 2)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("MenuCreateEventSkin", "+ Create Event Skin..."),
				FUIForgeStyle::AmberButtonStyle(),
				FUIForgeStyle::TextOnAccent(),
				FOnClicked::CreateLambda([WeakSelf]()
				{
					FSlateApplication::Get().DismissAllMenus();
					if (auto S = WeakSelf.Pin()) { S->OpenDuplicateVariantModal(S->ActiveUIProjectPath); }
					return FReply::Handled();
				}),
				!bComparingDefaultSkin, FMargin(8.0f, 4.0f), 9)
		];
	}

	Box->AddSlot().AutoHeight().Padding(6, 8, 6, 2)
	[
		SNew(STextBlock)
		.Text(LOCTEXT("MenuPickCustomTheme", "PICK / BROWSE THEME ASSET..."))
		.Font(FCoreStyle::GetDefaultFontStyle("Bold", 8))
		.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
	];
	Box->AddSlot().AutoHeight().Padding(6, 2, 6, 4)
	[
		SNew(SBox).MinDesiredWidth(260.0f)
		[
			SNew(SObjectPropertyEntryBox)
			.AllowedClass(UUIForgeThemeDataAsset::StaticClass())
			.ObjectPath(this, &SUIForgeThemePreviewTab::GetThemePath)
			.OnObjectChanged(this, &SUIForgeThemePreviewTab::OnThemePicked)
			.AllowClear(true)
			.DisplayUseSelected(true)
			.DisplayBrowse(true)
		]
	];

	return SNew(SBorder)
		.BorderImage(FUIForgeStyle::CardBrush())
		.Padding(FMargin(4.0f))
		[
			SNew(SBox).MinDesiredWidth(280.0f)
			[
				Box
			]
		];
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildEventSkinCanvasStrip()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	return SNew(SBorder)
		.Visibility_Lambda([WeakSelf]()
		{
			auto S = WeakSelf.Pin();
			const bool bShow = S.IsValid() && !S->ActiveUIProjectPath.IsEmpty() && !S->ActiveProjectVariantName.IsEmpty() && !S->IsDemoThemeAsset();
			return bShow ? EVisibility::Visible : EVisibility::Collapsed;
		})
		.BorderImage(FUIForgeStyle::SolidWhiteBrush())
		.BorderBackgroundColor(FSlateColor(FUIForgeStyle::CardBg()))
		.Padding(FMargin(0.0f))
		[
			SNew(SHorizontalBox)
			// 2px Amber Accent Bar
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(3.0f)
				[
					SNew(SBorder)
					.BorderImage(FUIForgeStyle::SolidWhiteBrush())
					.BorderBackgroundColor(FSlateColor(FUIForgeStyle::AccentAmber()))
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(10.0f, 4.0f)
			[
				SNew(STextBlock)
				.Text_Lambda([WeakSelf]()
				{
					auto S = WeakSelf.Pin();
					if (!S.IsValid()) { return FText::GetEmpty(); }
					if (S->bComparingDefaultSkin)
					{
						return FText::Format(LOCTEXT("ComparingDefaultStripTxt", "PREVIEWING DEFAULT SKIN (Read-Only)  •  Active variant '{0}' is safe"), FText::FromString(S->ActiveProjectVariantName));
					}
					return FText::Format(LOCTEXT("EventSkinStripTxt", "Styling SKIN: {0}  •  Default skin is untouched"), FText::FromString(S->ActiveProjectVariantName));
				})
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 3.0f, 8.0f, 3.0f)
			[
				SNew(SButton)
				.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
				.ContentPadding(FMargin(9.0f, 3.0f))
				.IsEnabled_Lambda([WeakSelf]()
				{
					auto S = WeakSelf.Pin();
					return S.IsValid() && (S->bComparingDefaultSkin || S->bHasMatchingDefaultTheme);
				})
				.ToolTipText_Lambda([WeakSelf]()
				{
					auto S = WeakSelf.Pin();
					if (!S.IsValid() || S->bComparingDefaultSkin)
					{
						return LOCTEXT("ExitCompareDefTip", "Return to editing your Event / Variant skin.");
					}
					return S->bHasMatchingDefaultTheme
						? LOCTEXT("CompareDefTipOK", "Temporarily preview the matching Default skin (non-destructive — SAVE & editing are locked while comparing).")
						: LOCTEXT("CompareDefTipNone", "No matching Default theme found for this screen.");
				})
				.OnClicked_Lambda([WeakSelf]()
				{
					if (auto S = WeakSelf.Pin())
					{
						S->SetCompareDefaultSkin(!S->bComparingDefaultSkin);
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock)
					.Text_Lambda([WeakSelf]()
					{
						auto S = WeakSelf.Pin();
						return (S.IsValid() && S->bComparingDefaultSkin) ? LOCTEXT("ShowingDefaultBtn", "Showing: Default") : LOCTEXT("CompareDefaultBtn", "Compare Default");
					})
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					.ColorAndOpacity_Lambda([WeakSelf]()
					{
						auto S = WeakSelf.Pin();
						return FSlateColor((S.IsValid() && S->bComparingDefaultSkin) ? FUIForgeStyle::AccentAmber() : FUIForgeStyle::TextPrimary());
					})
				]
			]
		];
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildThemeActionsMenuContent()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	auto MakeMenuBtn = [WeakSelf](const FText& Label, const FText& Tip, TFunction<void(SUIForgeThemePreviewTab&)> Action, TAttribute<bool> EnabledAttr = true) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
			.ContentPadding(FMargin(10.0f, 5.0f))
			.IsEnabled(EnabledAttr)
			.ToolTipText(Tip)
			.OnClicked_Lambda([WeakSelf, Action = MoveTemp(Action)]()
			{
				if (auto S = WeakSelf.Pin()) { Action(*S); }
				FSlateApplication::Get().DismissAllMenus();
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text(Label).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
			];
	};

	const TAttribute<bool> HasThemeAttr = TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && IsValid(S->PreviewTheme); });
	const TAttribute<bool> CanSyncAttr = TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanEditPreviewTheme() && IsValid(S->PreviewWidget); });
	const TAttribute<bool> CanBuildAttr = TAttribute<bool>::CreateLambda([WeakSelf]() { auto S = WeakSelf.Pin(); return S.IsValid() && S->CanMutateCustomWidgetTree() && IsValid(S->PreviewTheme); });

	return SNew(SBorder)
		.BorderImage(FUIForgeStyle::CardBrush())
		.Padding(FMargin(6.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight() [ MakeMenuBtn(LOCTEXT("MenuSyncWidgets", "SYNC WIDGETS"), LOCTEXT("MenuSyncTip", "Discover all named widgets into the active theme."), [](SUIForgeThemePreviewTab& S){ S.HandleSyncWidgetsClicked(); }, CanSyncAttr) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeMenuBtn(LOCTEXT("MenuCopyRename", "COPY & RENAME"), LOCTEXT("MenuCopyTip", "Duplicate and rename the active theme asset."), [](SUIForgeThemePreviewTab& S){ S.HandleCopyRenameClicked(); }, HasThemeAttr) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeMenuBtn(LOCTEXT("MenuBuildFromTheme", "Build From Theme"), LOCTEXT("MenuBuildTip", "Spawn missing theme widgets into the open custom WBP."), [](SUIForgeThemePreviewTab& S){ S.HandleBuildFromThemeClicked(); }, CanBuildAttr) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeMenuBtn(LOCTEXT("MenuExportJson", "Export JSON"), LOCTEXT("MenuExportTip", "Export active theme summary to Saved/UIForgeExports/."), [](SUIForgeThemePreviewTab& S){ S.HandleExportThemeJsonClicked(); }, HasThemeAttr) ]
		];
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildGuidesMenuContent()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	auto MakeToggleRow = [WeakSelf](const FText& Label, TFunction<bool(const SUIForgeThemePreviewTab&)> Getter, TFunction<void(SUIForgeThemePreviewTab&)> Toggler) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
			.ContentPadding(FMargin(10.0f, 4.0f))
			.OnClicked_Lambda([WeakSelf, Toggler = MoveTemp(Toggler)]()
			{
				if (auto S = WeakSelf.Pin()) { Toggler(*S); }
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text_Lambda([WeakSelf, Label, Getter = MoveTemp(Getter)]()
				{
					auto S = WeakSelf.Pin();
					const bool bOn = S.IsValid() && Getter(*S);
					return FText::FromString(FString::Printf(TEXT("%s  %s"), bOn ? TEXT("✓") : TEXT("  "), *Label.ToString()));
				})
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
			];
	};
	auto MakeGuideAction = [WeakSelf](const FText& Label, const FLinearColor& Color, TFunction<void(SUIForgeThemePreviewTab&)> Action) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
			.ContentPadding(FMargin(10.0f, 4.0f))
			.OnClicked_Lambda([WeakSelf, Action = MoveTemp(Action)]()
			{
				if (auto S = WeakSelf.Pin()) { Action(*S); }
				FSlateApplication::Get().DismissAllMenus();
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text(Label).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(Color))
			];
	};

	return SNew(SBorder)
		.BorderImage(FUIForgeStyle::CardBrush())
		.Padding(FMargin(6.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight() [ MakeToggleRow(LOCTEXT("GThirds", "Rule of Thirds"), [](const SUIForgeThemePreviewTab& S){ return S.bShowRuleOfThirds; }, [](SUIForgeThemePreviewTab& S){ S.bShowRuleOfThirds = !S.bShowRuleOfThirds; }) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeToggleRow(LOCTEXT("GThumb", "Thumb Zones"), [](const SUIForgeThemePreviewTab& S){ return S.bShowThumbZones; }, [](SUIForgeThemePreviewTab& S){ S.bShowThumbZones = !S.bShowThumbZones; }) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeToggleRow(LOCTEXT("GWire", "Wireframe Bounds"), [](const SUIForgeThemePreviewTab& S){ return S.bShowWireframe; }, [](SUIForgeThemePreviewTab& S){ S.bShowWireframe = !S.bShowWireframe; }) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeToggleRow(LOCTEXT("GFine", "4/8/16px Fine Grid"), [](const SUIForgeThemePreviewTab& S){ return S.bUseFine4px8pxGrid; }, [](SUIForgeThemePreviewTab& S){ S.bUseFine4px8pxGrid = !S.bUseFine4px8pxGrid; }) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(4, 5, 4, 2)
			[
				SNew(STextBlock).Text(LOCTEXT("GSafeAreaHdr", "SAFE AREA")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(4, 0, 4, 6)
			[
				SNew(SBox).WidthOverride(140.0f)
				[
					SNew(SComboBox<TSharedPtr<FString>>)
					.OptionsSource(&SafeAreaOptions)
					.InitiallySelectedItem(SelectedSafeAreaOption)
					.OnGenerateWidget_Lambda([](TSharedPtr<FString> Item) -> TSharedRef<SWidget>
					{
						return SNew(SBox).Padding(FMargin(6, 3)) [ SNew(STextBlock).Text(FText::FromString(Item.IsValid() ? *Item : TEXT(""))).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)) ];
					})
					.OnSelectionChanged_Lambda([WeakSelf](TSharedPtr<FString> Item, ESelectInfo::Type)
					{
						if (auto S = WeakSelf.Pin(); S.IsValid() && Item.IsValid())
						{
							S->SelectedSafeAreaOption = Item;
							S->ActiveSafeAreaGuide = SUIForgeStudioPrivate::ParseSafeAreaOption(*Item);
						}
					})
					.Content()
					[
						SNew(STextBlock)
						.Text_Lambda([WeakSelf](){ auto S = WeakSelf.Pin(); return FText::FromString((S.IsValid() && S->SelectedSafeAreaOption.IsValid()) ? *S->SelectedSafeAreaOption : TEXT("Safe Area: None")); })
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(4, 3, 4, 2)
			[
				SNew(STextBlock).Text(LOCTEXT("GRulerGuidesHdr", "RULER GUIDES (Drag / Right-click to remove)")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
			+ SVerticalBox::Slot().AutoHeight() [ MakeGuideAction(LOCTEXT("AddVGuideBtn", "+ V Guide (Center X)"), FUIForgeStyle::AccentCyan(), [](SUIForgeThemePreviewTab& S){ if (S.CanvasOverlay.IsValid()) { S.CanvasOverlay->AddVerticalGuideAt(static_cast<float>(S.ActiveCanvasDims.X * 0.5)); } }) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeGuideAction(LOCTEXT("AddHGuideBtn", "+ H Guide (Center Y)"), FUIForgeStyle::AccentAmber(), [](SUIForgeThemePreviewTab& S){ if (S.CanvasOverlay.IsValid()) { S.CanvasOverlay->AddHorizontalGuideAt(static_cast<float>(S.ActiveCanvasDims.Y * 0.5)); } }) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeGuideAction(LOCTEXT("ClearGuidesBtn", "Clear Guides"), FUIForgeStyle::StatusDanger(), [](SUIForgeThemePreviewTab& S){ if (S.CanvasOverlay.IsValid()) { S.CanvasOverlay->ClearGuides(); } }) ]
		];
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildQAMenuContent()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	return SNew(SBorder)
		.BorderImage(FUIForgeStyle::CardBrush())
		.Padding(FMargin(8.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				SNew(SButton)
				.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
				.ContentPadding(FMargin(8.0f, 4.0f))
				.OnClicked_Lambda([WeakSelf]()
				{
					if (auto S = WeakSelf.Pin())
					{
						S->bPseudoLocEnabled = !S->bPseudoLocEnabled;
						S->SyncAccessibilityToActiveController();
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock)
					.Text_Lambda([WeakSelf](){ auto S = WeakSelf.Pin(); return (S.IsValid() && S->bPseudoLocEnabled) ? LOCTEXT("QAPseudoOn", "✓  Pseudo-Loc +40%") : LOCTEXT("QAPseudoOff", "   Pseudo-Loc +40%"); })
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(4, 2, 4, 2)
			[
				SNew(STextBlock).Text(LOCTEXT("QACBHdr", "COLORBLIND PREVIEW")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
			[
				SNew(SBox).WidthOverride(140.0f)
				[
					SNew(SComboBox<TSharedPtr<FString>>)
					.OptionsSource(&ColorblindOptions)
					.InitiallySelectedItem(SelectedColorblindOption)
					.OnGenerateWidget_Lambda([](TSharedPtr<FString> Item) -> TSharedRef<SWidget>
					{
						return SNew(SBox).Padding(FMargin(6, 3)) [ SNew(STextBlock).Text(FText::FromString(Item.IsValid() ? *Item : TEXT(""))).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)) ];
					})
					.OnSelectionChanged_Lambda([WeakSelf](TSharedPtr<FString> Item, ESelectInfo::Type)
					{
						if (auto S = WeakSelf.Pin(); S.IsValid() && Item.IsValid())
						{
							S->SelectedColorblindOption = Item;
							S->ActiveColorblindMode = SUIForgeStudioPrivate::ParseColorblindOption(*Item);
							S->SyncAccessibilityToActiveController();
							if (S->ActiveDrawer == EUIForgeDrawerTab::Themes) { S->RebuildThemesPanel(); }
						}
					})
					.Content()
					[
						SNew(STextBlock)
						.Text_Lambda([WeakSelf](){ auto S = WeakSelf.Pin(); return FText::FromString((S.IsValid() && S->SelectedColorblindOption.IsValid()) ? *S->SelectedColorblindOption : TEXT("CB: Normal")); })
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("QAWrapSafeZoneBtn", "Wrap SafeZone"),
					FUIForgeStyle::DefaultButtonStyle(),
					FUIForgeStyle::AccentCyan(),
					FOnClicked::CreateLambda([WeakSelf]()
					{
						if (auto S = WeakSelf.Pin()) { S->HandleWrapSafeZoneClicked(); }
						FSlateApplication::Get().DismissAllMenus();
						return FReply::Handled();
					}),
					TAttribute<bool>::CreateLambda([WeakSelf]()
					{
						auto S = WeakSelf.Pin();
						return S.IsValid() && IsValid(S->CustomWidgetBlueprint) && !S->bShowBeforeSnapshot && !S->bShowingThemeSheetOverlay;
					}),
					FMargin(8, 4), 9)
			]
		];
}

TSharedRef<SWidget> SUIForgeThemePreviewTab::BuildMoreWidgetsMenuContent()
{
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	auto MakeItem = [WeakSelf](const FText& Label, EUIForgeAddWidgetKind Kind) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
			.ContentPadding(FMargin(10.0f, 4.0f))
			.OnClicked_Lambda([WeakSelf, Kind]()
			{
				if (auto S = WeakSelf.Pin()) { S->HandleAddWidgetClicked(Kind); }
				FSlateApplication::Get().DismissAllMenus();
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text(Label).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentCyan()))
			];
	};

	return SNew(SBorder)
		.BorderImage(FUIForgeStyle::CardBrush())
		.Padding(FMargin(6.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(6, 2) [ SNew(STextBlock).Text(LOCTEXT("MoreContainersHdr", "CONTAINERS")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeItem(LOCTEXT("AddOverlay", "+ Overlay"), EUIForgeAddWidgetKind::Overlay) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeItem(LOCTEXT("AddHBox", "+ Horizontal Box"), EUIForgeAddWidgetKind::HorizontalBox) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeItem(LOCTEXT("AddVBox", "+ Vertical Box"), EUIForgeAddWidgetKind::VerticalBox) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeItem(LOCTEXT("AddSizeBox", "+ Size Box"), EUIForgeAddWidgetKind::SizeBox) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeItem(LOCTEXT("AddScrollBox", "+ Scroll Box"), EUIForgeAddWidgetKind::ScrollBox) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(6, 6, 6, 2) [ SNew(STextBlock).Text(LOCTEXT("MoreInputsHdr", "INPUTS")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 8)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeItem(LOCTEXT("AddSlider", "+ Slider"), EUIForgeAddWidgetKind::Slider) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeItem(LOCTEXT("AddCheckBox", "+ Check Box"), EUIForgeAddWidgetKind::CheckBox) ]
			+ SVerticalBox::Slot().AutoHeight() [ MakeItem(LOCTEXT("AddTextInput", "+ Text Input"), EUIForgeAddWidgetKind::TextInput) ]
		];
}

void SUIForgeThemePreviewTab::OpenAskAgentMotionModal()
{
	if (!FSlateApplication::IsInitialized()) { return; }
	if (TSharedPtr<SWindow> OldWin = ActiveMotionModalWindow.Pin())
	{
		OldWin->RequestDestroyWindow();
		ActiveMotionModalWindow.Reset();
	}

	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	TSharedRef<int32> CountVal = MakeShared<int32>(3);
	TSharedRef<bool> bLivePreviewFirst = MakeShared<bool>(true);
	TSharedRef<bool> bShowManualJson = MakeShared<bool>(false);
	TSharedRef<bool> bSuppressLocalChange = MakeShared<bool>(false);
	TSharedRef<FString> StatusTextStr = MakeShared<FString>();
	TSharedRef<int32> BaselinePresetCount = MakeShared<int32>(CustomMotionPresets.Num());
	TSharedRef<FDelegateHandle> MotionAddedHandle = MakeShared<FDelegateHandle>();
	TSharedPtr<SMultiLineEditableTextBox> PromptBox;
	TSharedPtr<SMultiLineEditableTextBox> JsonBox;
	TSharedPtr<STextBlock> StatusText;

	UUIForgeMCPEditorSubsystem* InitBridge = SUIForgeStudioPrivate::GetBridgeSubsystem();
	const bool bBridgeOnline = (InitBridge && InitBridge->IsBridgeRunning());

	TSharedRef<SWindow> ModalWin = SNew(SWindow)
		.Title(LOCTEXT("AskAgentMotionWinTitle", "Ask Agent For More Animations"))
		.SizingRule(ESizingRule::Autosized)
		.SupportsMaximize(false)
		.SupportsMinimize(false);

	TWeakPtr<SWindow> WeakWin = ModalWin;

	SAssignNew(PromptBox, SMultiLineEditableTextBox)
		.HintText(LOCTEXT("MotionPromptHint", "Describe the motion you want (or click a random idea above)..."))
		.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10));

	SAssignNew(JsonBox, SMultiLineEditableTextBox)
		.HintText(LOCTEXT("MotionJsonHint", "Paste JSON array or object returned by your AI agent..."))
		.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9));

	SAssignNew(StatusText, STextBlock)
		.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
		.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
		.AutoWrapText(true);

	TWeakPtr<SMultiLineEditableTextBox> WeakPB = PromptBox;
	TWeakPtr<SMultiLineEditableTextBox> WeakJB = JsonBox;
	TWeakPtr<STextBlock> WeakST = StatusText;

	auto MakeChip = [WeakPB](const FString& Label, const FString& PromptText) -> TSharedRef<SWidget>
	{
		return FUIForgeStyle::MakeActionButton(
			FText::FromString(Label),
			FUIForgeStyle::DefaultButtonStyle(),
			FUIForgeStyle::TextPrimary(),
			FOnClicked::CreateLambda([WeakPB, PromptText]()
			{
				if (auto PB = WeakPB.Pin()) { PB->SetText(FText::FromString(PromptText)); }
				return FReply::Handled();
			}),
			true, FMargin(6, 2), 9);
	};

	TSharedRef<SWrapBox> ChipWrap = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4, 3));
	auto RebuildRandomChips = [ChipWrap, MakeChip]()
	{
		constexpr int32 BankCount = UE_ARRAY_COUNT(SUIForgeStudioPrivate::MotionIdeaBank);
		TArray<int32> Indices;
		Indices.Reserve(BankCount);
		for (int32 i = 0; i < BankCount; ++i) { Indices.Add(i); }
		for (int32 i = Indices.Num() - 1; i > 0; --i)
		{
			const int32 j = FMath::RandRange(0, i);
			Indices.Swap(i, j);
		}
		ChipWrap->ClearChildren();
		const int32 ShowCount = FMath::Min(5, Indices.Num());
		for (int32 k = 0; k < ShowCount; ++k)
		{
			const SUIForgeStudioPrivate::FPromptChipIdea& Idea = SUIForgeStudioPrivate::MotionIdeaBank[Indices[k]];
			ChipWrap->AddSlot() [ MakeChip(Idea.Label, Idea.Prompt) ];
		}
	};
	RebuildRandomChips();

	auto MakeCountPill = [CountVal](int32 N) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
			.ContentPadding(FMargin(8, 3))
			.OnClicked_Lambda([CountVal, N]() { *CountVal = N; return FReply::Handled(); })
			[
				SNew(STextBlock)
				.Text(FText::AsNumber(N))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity_Lambda([CountVal, N]() { return FSlateColor((*CountVal == N) ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextMuted()); })
			];
	};

	auto EnsureExternalListenerBound = [WeakSelf, WeakST, StatusTextStr, BaselinePresetCount, bLivePreviewFirst, bSuppressLocalChange, MotionAddedHandle]()
	{
		if (MotionAddedHandle->IsValid()) { return; }
		if (UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem())
		{
			*MotionAddedHandle = Sub->OnCustomMotionPresetsChanged.AddLambda([WeakSelf, WeakST, StatusTextStr, BaselinePresetCount, bLivePreviewFirst, bSuppressLocalChange]()
			{
				if (*bSuppressLocalChange || !SUIForgeStudioPrivate::IsSafeObjects()) { return; }
				auto S = WeakSelf.Pin();
				if (!S.IsValid()) { return; }
				const int32 PrevCount = *BaselinePresetCount;
				S->ReloadCustomMotionPresets();
				const int32 NewCount = S->CustomMotionPresets.Num();
				const int32 Delta = NewCount - PrevCount;
				*BaselinePresetCount = NewCount;
				*StatusTextStr = (Delta > 0)
					? FString::Printf(TEXT("Received %d preset(s) from AI Agent!"), Delta)
					: TEXT("Updated preset(s) from AI Agent!");
				if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
				bool bApplied = false;
				if (*bLivePreviewFirst && NewCount > 0 && S->CanEditPreviewTheme() && !S->SelectedElementName.IsNone())
				{
					S->HandleApplyCustomMotionPreset(S->CustomMotionPresets.Last().PresetId);
					bApplied = true;
				}
				if (!bApplied)
				{
					S->RebuildSelectedElementInspector();
				}
			});
		}
	};

	if (bBridgeOnline)
	{
		EnsureExternalListenerBound();
	}

	TSharedRef<SHorizontalBox> ActionButtonsRow = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("InstantGenerateMotionBtn", "Instant Generate"),
				FUIForgeStyle::GreenButtonStyle(),
				FUIForgeStyle::TextOnAccent(),
				FOnClicked::CreateLambda([WeakSelf, WeakPB, WeakST, CountVal, bLivePreviewFirst, bSuppressLocalChange, StatusTextStr, BaselinePresetCount]()
				{
					auto Self = WeakSelf.Pin();
					if (!Self.IsValid()) { return FReply::Handled(); }
					const FString RawPrompt = WeakPB.IsValid() ? WeakPB.Pin()->GetText().ToString().TrimStartAndEnd() : FString();
					const FString EffectivePrompt = RawPrompt.IsEmpty() ? TEXT("5 random creative UI motions") : RawPrompt;
					TArray<FUIForgeCustomMotionRecipe> Generated;
					FUIForgePresetCatalog::GenerateLocalMotionPresets(EffectivePrompt, *CountVal, Generated);
					if (Generated.Num() == 0)
					{
						*StatusTextStr = TEXT("No presets generated.");
						if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
						return FReply::Handled();
					}
					*bSuppressLocalChange = true;
					int32 Added = 0, Updated = 0;
					FString Err;
					const bool bSaved = FUIForgePresetCatalog::UpsertCustomMotionPresets(Generated, Added, Updated, Err);
					*bSuppressLocalChange = false;
					if (!bSaved)
					{
						*StatusTextStr = FString::Printf(TEXT("Save error: %s"), *Err);
						if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
						return FReply::Handled();
					}
					Self->ReloadCustomMotionPresets();
					*BaselinePresetCount = Self->CustomMotionPresets.Num();
					bool bApplied = false;
					if (*bLivePreviewFirst && Self->CanEditPreviewTheme() && !Self->SelectedElementName.IsNone())
					{
						Self->HandleApplyCustomMotionPreset(Generated[0].PresetId);
						bApplied = true;
					}
					if (!bApplied)
					{
						Self->RebuildSelectedElementInspector();
					}
					*StatusTextStr = FString::Printf(TEXT("Generated & added %d preset(s)!"), Generated.Num());
					if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
					return FReply::Handled();
				}),
				true, FMargin(12, 5), 9,
				LOCTEXT("InstantGenerateMotionTip", "Built-in offline generator (18 motion archetypes) - instant, no AI required."))
		];

	if (bBridgeOnline)
	{
		ActionButtonsRow->AddSlot().AutoWidth().Padding(0, 0, 6, 0)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("QueueAgentMotionBtn", "Add to Agent Queue"),
				FUIForgeStyle::AmberButtonStyle(),
				FUIForgeStyle::TextOnAccent(),
				FOnClicked::CreateLambda([WeakSelf, WeakPB, WeakST, CountVal, StatusTextStr, BaselinePresetCount, EnsureExternalListenerBound]()
				{
					auto Self = WeakSelf.Pin();
					if (!Self.IsValid()) { return FReply::Handled(); }
					UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem();
					if (!Sub || !Sub->IsBridgeRunning())
					{
						*StatusTextStr = TEXT("AI bridge is offline. Start the bridge in the AI drawer or use Instant Generate.");
						if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
						return FReply::Handled();
					}
					const FString RawPrompt = WeakPB.IsValid() ? WeakPB.Pin()->GetText().ToString().TrimStartAndEnd() : FString();
					const FString EffectivePrompt = RawPrompt.IsEmpty() ? TEXT("5 random creative UI motions") : RawPrompt;
					const FString ElemNameStr = !Self->SelectedElementName.IsNone() ? Self->SelectedElementName.ToString() : FString();
					const FString ThemePathStr = IsValid(Self->PreviewTheme) ? Self->PreviewTheme->GetPathName() : FString();
					*BaselinePresetCount = Self->CustomMotionPresets.Num();
					EnsureExternalListenerBound();
					FString FullPrompt;
					Sub->QueueMotionPresetRequest(EffectivePrompt, *CountVal, FullPrompt, ElemNameStr, ThemePathStr);
					const int32 TotalPending = Sub->GetTotalPendingAgentRequestCount();
					*StatusTextStr = FString::Printf(TEXT("Added to AI Queue (%d total pending). Queue more widgets or nudge your AI chat!"), TotalPending);
					if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
					return FReply::Handled();
				}),
				true, FMargin(12, 5), 9,
				LOCTEXT("QueueAgentMotionTip", "Add this prompt (with current widget) to the local 127.0.0.1:19880 queue so your AI agent can generate presets for multiple widgets in one go."))
		];
	}

	ActionButtonsRow->AddSlot().FillWidth(1.0f) [ SNullWidget::NullWidget ];
	ActionButtonsRow->AddSlot().AutoWidth().VAlign(VAlign_Center)
	[
		SNew(SButton)
		.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
		.ContentPadding(FMargin(6, 4))
		.ToolTipText(LOCTEXT("ToggleManualJsonMotionTip", "Show or hide manual Copy Prompt and JSON paste fields."))
		.OnClicked_Lambda([bShowManualJson]()
		{
			*bShowManualJson = !(*bShowManualJson);
			return FReply::Handled();
		})
		[
			SNew(STextBlock)
			.Text_Lambda([bShowManualJson]()
			{
				return (*bShowManualJson)
					? LOCTEXT("ManualJsonOpenMotion", "v Manual JSON")
					: LOCTEXT("ManualJsonClosedMotion", "> Manual JSON");
			})
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
			.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
		]
	];

	TSharedRef<SWidget> QueueNudgeStrip = SNew(SBorder)
		.BorderImage(FUIForgeStyle::CardHighlightBrush())
		.ForegroundColor(FSlateColor(FUIForgeStyle::TextPrimary()))
		.Padding(FMargin(10.0f, 7.0f))
		.Visibility_Lambda([]()
		{
			UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem();
			return (Sub && Sub->GetTotalPendingAgentRequestCount() > 0) ? EVisibility::Visible : EVisibility::Collapsed;
		})
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0, 0, 8, 0)
			[
				SNew(STextBlock)
				.AutoWrapText(true)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				.Text_Lambda([]()
				{
					UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem();
					const int32 Total = Sub ? Sub->GetTotalPendingAgentRequestCount() : 0;
					const int32 M = Sub ? Sub->GetPendingMotionRequests().Num() : 0;
					const int32 O = Sub ? Sub->GetPendingOverlayRequests().Num() : 0;
					return FText::Format(
						LOCTEXT("MotionModalQueueNudgeFmt", "AI Queue: {0} pending ({1} motion, {2} overlay) - Tell your AI chat: \"Fulfill my UI Forge Studio queue\""),
						FText::AsNumber(Total), FText::AsNumber(M), FText::AsNumber(O));
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("CopyNudgeMotionBtn", "Copy Nudge"),
					FUIForgeStyle::CyanButtonStyle(),
					FUIForgeStyle::TextOnAccent(),
					FOnClicked::CreateLambda([WeakSelf]()
					{
						const FString NudgeText = SUIForgeStudioPrivate::BuildAgentQueueNudgePrompt(SUIForgeStudioPrivate::GetBridgeSubsystem());
						FPlatformApplicationMisc::ClipboardCopy(*NudgeText);
						if (auto S = WeakSelf.Pin())
						{
							S->ShowStudioToast(LOCTEXT("CopiedNudgeMotionToast", "Copied AI chat nudge to clipboard!"), true);
						}
						return FReply::Handled();
					}),
					true, FMargin(9, 4), 9,
					LOCTEXT("CopyNudgeMotionTip", "Copy a 1-line prompt to paste into your AI chat so it fulfills every queued widget."))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("ClearQueueMotionBtn", "Clear"),
					FUIForgeStyle::GhostButtonStyle(),
					FUIForgeStyle::TextMuted(),
					FOnClicked::CreateLambda([WeakST, StatusTextStr, bSuppressLocalChange]()
					{
						if (UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem())
						{
							*bSuppressLocalChange = true;
							Sub->ClearPendingMotionRequests();
							Sub->ClearPendingOverlayRequests();
							*bSuppressLocalChange = false;
						}
						*StatusTextStr = TEXT("Cleared pending AI queue.");
						if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
						return FReply::Handled();
					}),
					true, FMargin(7, 4), 9,
					LOCTEXT("ClearQueueMotionTip", "Clear all pending motion & overlay requests from the local queue."))
			]
		];

	ModalWin->SetContent(
		SNew(SBorder)
		.BorderImage(FUIForgeStyle::SolidWhiteBrush())
		.BorderBackgroundColor(FSlateColor(FUIForgeStyle::BgDark()))
		.ForegroundColor(FSlateColor(FUIForgeStyle::TextPrimary()))
		.Padding(FMargin(14.0f))
		[
			SNew(SBox).WidthOverride(520.0f)
			[
				SNew(SVerticalBox)
				// 1. Header Row: Hint + Shuffle
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("MotionIdeaHeaderHint", "Pick a random idea below or type your own:"))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("ShuffleMotionChipsBtn", "Shuffle"),
							FUIForgeStyle::DefaultButtonStyle(),
							FUIForgeStyle::TextPrimary(),
							FOnClicked::CreateLambda([RebuildRandomChips]()
							{
								RebuildRandomChips();
								return FReply::Handled();
							}),
							true, FMargin(8, 3), 9,
							LOCTEXT("ShuffleMotionChipsTip", "Roll 5 fresh random motion inspiration prompts."))
					]
				]
				// 2. 5 Random Idea Chips
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					ChipWrap
				]
				// 3. Single Prompt Box + Compact Options Row
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(SBox).HeightOverride(64.0f) [ PromptBox.ToSharedRef() ]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
					[
						SNew(STextBlock).Text(LOCTEXT("MotionCountLbl", "Count:")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(1, 0) [ MakeCountPill(1) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(1, 0) [ MakeCountPill(3) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(1, 0) [ MakeCountPill(5) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)
					[
						SNew(SCheckBox)
						.IsChecked(ECheckBoxState::Checked)
						.OnCheckStateChanged_Lambda([bLivePreviewFirst](ECheckBoxState St) { *bLivePreviewFirst = (St == ECheckBoxState::Checked); })
						[
							SNew(STextBlock).Text(LOCTEXT("LivePreviewFirstLbl", "Preview first")).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f) [ SNullWidget::NullWidget ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)
					[
						SNew(STextBlock)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						.Visibility_Lambda([WeakSelf]()
						{
							auto S = WeakSelf.Pin();
							return (S.IsValid() && !S->SelectedElementName.IsNone()) ? EVisibility::Visible : EVisibility::Collapsed;
						})
						.Text_Lambda([WeakSelf]()
						{
							auto S = WeakSelf.Pin();
							return (S.IsValid() && !S->SelectedElementName.IsNone())
								? FText::Format(LOCTEXT("MotionTargetElemFmt", "Target: {0}"), FText::FromName(S->SelectedElementName))
								: FText::GetEmpty();
						})
					]
				]
				// 4. Clean Primary Action Row
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					ActionButtonsRow
				]
				// Status Line (collapsed when empty)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(SBox)
					.Visibility_Lambda([StatusTextStr]() { return StatusTextStr->IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
					[
						StatusText.ToSharedRef()
					]
				]
				// 5. Honest AI Queue Nudge Strip (visible when queued requests > 0)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					QueueNudgeStrip
				]
				// 6. Collapsible Manual JSON Drawer (default collapsed)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(SBorder)
					.BorderImage(FUIForgeStyle::DarkWellBrush())
					.ForegroundColor(FSlateColor(FUIForgeStyle::TextPrimary()))
					.Padding(FMargin(8.0f, 7.0f))
					.Visibility_Lambda([bShowManualJson]() { return (*bShowManualJson) ? EVisibility::Visible : EVisibility::Collapsed; })
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(STextBlock).Text(LOCTEXT("PasteJsonHdr", "MANUAL COPY / PASTE JSON")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentCyan()))
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								FUIForgeStyle::MakeActionButton(
									LOCTEXT("CopyPromptBtn", "Copy Prompt"),
									FUIForgeStyle::DefaultButtonStyle(),
									FUIForgeStyle::TextPrimary(),
									FOnClicked::CreateLambda([WeakSelf, WeakPB, WeakST, CountVal, StatusTextStr]()
									{
										if (!WeakSelf.IsValid()) { return FReply::Handled(); }
										const FString RawPrompt = WeakPB.IsValid() ? WeakPB.Pin()->GetText().ToString().TrimStartAndEnd() : FString();
										const FString EffectivePrompt = RawPrompt.IsEmpty() ? TEXT("5 random creative UI motions") : RawPrompt;
										const FString FullPrompt = FUIForgePresetCatalog::BuildMotionAgentPrompt(EffectivePrompt, *CountVal);
										FPlatformApplicationMisc::ClipboardCopy(*FullPrompt);
										*StatusTextStr = TEXT("Prompt copied to clipboard! Paste JSON below when ready.");
										if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
										return FReply::Handled();
									}),
									true, FMargin(9, 3), 9,
									LOCTEXT("CopyPromptTip", "Copy a structured prompt to paste into Claude, Cursor, ChatGPT, or another AI chat."))
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							SNew(SBox).HeightOverride(108.0f) [ JsonBox.ToSharedRef() ]
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
						[
							FUIForgeStyle::MakeActionButton(LOCTEXT("SaveMotionJsonBtn", "Save & Add Presets"), FUIForgeStyle::CyanButtonStyle(), FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateLambda([WeakSelf, WeakJB, WeakST, bLivePreviewFirst, bSuppressLocalChange, StatusTextStr, BaselinePresetCount]()
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid()) { return FReply::Handled(); }
									const FString JsonText = WeakJB.IsValid() ? WeakJB.Pin()->GetText().ToString() : FString();
									TArray<FUIForgeCustomMotionRecipe> Parsed;
									FString Err;
									if (!FUIForgePresetCatalog::ParseCustomMotionPresetsJson(JsonText, Parsed, Err))
									{
										*StatusTextStr = FString::Printf(TEXT("Parse error: %s"), *Err);
										if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
										return FReply::Handled();
									}
									*bSuppressLocalChange = true;
									int32 Added = 0, Updated = 0;
									const bool bSaved = FUIForgePresetCatalog::UpsertCustomMotionPresets(Parsed, Added, Updated, Err);
									*bSuppressLocalChange = false;
									if (!bSaved)
									{
										*StatusTextStr = FString::Printf(TEXT("Save error: %s"), *Err);
										if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
										return FReply::Handled();
									}
									Self->ReloadCustomMotionPresets();
									*BaselinePresetCount = Self->CustomMotionPresets.Num();
									bool bApplied = false;
									if (*bLivePreviewFirst && Parsed.Num() > 0 && Self->CanEditPreviewTheme() && !Self->SelectedElementName.IsNone())
									{
										Self->HandleApplyCustomMotionPreset(Parsed[0].PresetId);
										bApplied = true;
									}
									if (!bApplied)
									{
										Self->RebuildSelectedElementInspector();
									}
									*StatusTextStr = FString::Printf(TEXT("Saved! Added %d, updated %d."), Added, Updated);
									if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
									return FReply::Handled();
								}), true, FMargin(11, 4), 9)
						]
					]
				]
				// Bottom Close Row
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
				[
					FUIForgeStyle::MakeActionButton(LOCTEXT("CloseMotionModalBtn", "Close"), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(),
						FOnClicked::CreateLambda([WeakSelf, WeakWin]()
						{
							if (!WeakSelf.IsValid()) { return FReply::Handled(); }
							if (auto W = WeakWin.Pin()) { W->RequestDestroyWindow(); }
							return FReply::Handled();
						}),
						true, FMargin(12, 4), 9)
				]
			]
		]);

	ModalWin->SetOnWindowClosed(FOnWindowClosed::CreateLambda([WeakSelf, MotionAddedHandle](const TSharedRef<SWindow>&)
	{
		if (MotionAddedHandle->IsValid())
		{
			if (UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem())
			{
				Sub->OnCustomMotionPresetsChanged.Remove(*MotionAddedHandle);
			}
			MotionAddedHandle->Reset();
		}
		if (auto S = WeakSelf.Pin()) { S->ActiveMotionModalWindow.Reset(); }
	}));
	ActiveMotionModalWindow = ModalWin;
	if (TSharedPtr<SWindow> ParentWin = FSlateApplication::Get().FindWidgetWindow(AsShared()))
	{
		FSlateApplication::Get().AddWindowAsNativeChild(ModalWin, ParentWin.ToSharedRef());
	}
	else
	{
		FSlateApplication::Get().AddWindow(ModalWin);
	}
}

FReply SUIForgeThemePreviewTab::HandleApplyCustomMotionPreset(FName PresetId)
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone()) { return FReply::Handled(); }
	for (const FUIForgeCustomMotionRecipe& R : CustomMotionPresets)
	{
		if (R.PresetId == PresetId)
		{
			FScopedTransaction Tx(LOCTEXT("ApplyCustomMotionTx", "UI Forge: Apply Custom Motion Preset"));
			PreviewTheme->Modify();
			if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable())
			{
				if (FUIForgePresetCatalog::ApplyCustomMotionPresetToStyle(*S, R))
				{
					NotifyThemeEdited(false);
					RebuildSelectedElementInspector();
					ShowStudioToast(FText::Format(LOCTEXT("AppliedCustomMotionOK", "Applied motion preset '{0}'"), FText::FromString(R.DisplayName)), true);
					return FReply::Handled();
				}
			}
			Tx.Cancel();
			break;
		}
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleDeleteCustomMotionPreset(FName PresetId)
{
	FString Err;
	if (FUIForgePresetCatalog::DeleteCustomMotionPreset(PresetId, Err))
	{
		ReloadCustomMotionPresets();
		RebuildSelectedElementInspector();
		ShowStudioToast(FText::Format(LOCTEXT("DeletedCustomMotionOK", "Deleted preset '{0}'"), FText::FromName(PresetId)), true);
	}
	else
	{
		ShowStudioToast(FText::FromString(Err), false);
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleClearCustomMotionPresetsClicked()
{
	if (CustomMotionPresets.Num() == 0) { return FReply::Handled(); }
	if (FMessageDialog::Open(EAppMsgType::YesNo, LOCTEXT("ConfirmClearCustomMotions", "Delete ALL custom agent motion presets from Saved/UIForgeStudio/CustomMotionPresets.json?")) != EAppReturnType::Yes)
	{
		return FReply::Handled();
	}
	FString Err;
	if (FUIForgePresetCatalog::ClearCustomMotionPresets(Err))
	{
		ReloadCustomMotionPresets();
		RebuildSelectedElementInspector();
		ShowStudioToast(LOCTEXT("ClearedCustomMotionsOK", "Cleared all custom agent motion presets."), true);
	}
	else
	{
		ShowStudioToast(FText::FromString(Err), false);
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleSaveMotionPackClicked()
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || !FSlateApplication::IsInitialized() || IsRunningCommandlet())
	{
		return FReply::Handled();
	}
	if (CustomMotionPresets.Num() == 0)
	{
		ShowStudioToast(LOCTEXT("NoMotionPresetsToExport", "No custom motion presets to export yet."), false);
		return FReply::Handled();
	}
	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::TryGet();
	if (!DesktopPlatform)
	{
		ShowStudioToast(LOCTEXT("NoDesktopPlatMotionSave", "OS file dialog is unavailable."), false);
		return FReply::Handled();
	}
	const void* ParentWindowHandle = FSlateApplication::IsInitialized()
		? FSlateApplication::Get().FindBestParentWindowHandleForDialogs(AsShared())
		: nullptr;
	TArray<FString> SelectedFiles;
	const bool bPicked = DesktopPlatform->SaveFileDialog(
		ParentWindowHandle,
		TEXT("Save Custom Motion Preset Pack"),
		FPaths::ProjectSavedDir() / TEXT("UIForgeStudio"),
		TEXT("UIForgeMotionPresets.json"),
		TEXT("JSON Preset Pack (*.json)|*.json"),
		EFileDialogFlags::None,
		SelectedFiles);
	if (!bPicked || SelectedFiles.Num() == 0)
	{
		return FReply::Handled();
	}
	FString DestFile = SelectedFiles[0];
	if (!FPaths::GetExtension(DestFile).Equals(TEXT("json"), ESearchCase::IgnoreCase))
	{
		DestFile += TEXT(".json");
	}
	const FString JsonText = FUIForgePresetCatalog::SerializeCustomMotionPresetsJson(CustomMotionPresets);
	FString Err;
	if (WriteJsonFileAtomically(DestFile, JsonText, Err))
	{
		ShowStudioToast(FText::Format(
			LOCTEXT("SavedMotionPackOK", "Saved {0} motion preset(s) to {1}"),
			FText::AsNumber(CustomMotionPresets.Num()),
			FText::FromString(DestFile)), true);
	}
	else
	{
		ShowStudioToast(FText::FromString(Err), false);
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleLoadMotionPackClicked()
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || !FSlateApplication::IsInitialized() || IsRunningCommandlet())
	{
		return FReply::Handled();
	}
	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::TryGet();
	if (!DesktopPlatform)
	{
		ShowStudioToast(LOCTEXT("NoDesktopPlatMotionLoad", "OS file dialog is unavailable."), false);
		return FReply::Handled();
	}
	const void* ParentWindowHandle = FSlateApplication::IsInitialized()
		? FSlateApplication::Get().FindBestParentWindowHandleForDialogs(AsShared())
		: nullptr;
	TArray<FString> SelectedFiles;
	const bool bPicked = DesktopPlatform->OpenFileDialog(
		ParentWindowHandle,
		TEXT("Load Custom Motion Preset Pack"),
		FPaths::ProjectSavedDir() / TEXT("UIForgeStudio"),
		TEXT(""),
		TEXT("JSON Preset Pack (*.json)|*.json"),
		EFileDialogFlags::None,
		SelectedFiles);
	if (!bPicked || SelectedFiles.Num() == 0)
	{
		return FReply::Handled();
	}
	const FString SourceFile = SelectedFiles[0];
	constexpr int64 MaxPackBytes = 1024LL * 1024LL; // 1 MiB cap
	const int64 FileSize = IFileManager::Get().FileSize(*SourceFile);
	if (FileSize <= 0 || FileSize > MaxPackBytes)
	{
		ShowStudioToast(LOCTEXT("MotionPackSizeErr", "Preset pack must be a non-empty .json file up to 1 MiB."), false);
		return FReply::Handled();
	}
	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *SourceFile))
	{
		ShowStudioToast(LOCTEXT("MotionPackReadErr", "Failed to read selected preset pack file."), false);
		return FReply::Handled();
	}
	TArray<FUIForgeCustomMotionRecipe> Parsed;
	FString Err;
	if (!FUIForgePresetCatalog::ParseCustomMotionPresetsJson(JsonText, Parsed, Err))
	{
		ShowStudioToast(FText::Format(LOCTEXT("MotionPackParseErr", "Invalid motion preset pack: {0}"), FText::FromString(Err)), false);
		return FReply::Handled();
	}
	int32 Added = 0, Updated = 0;
	if (!FUIForgePresetCatalog::UpsertCustomMotionPresets(Parsed, Added, Updated, Err))
	{
		ShowStudioToast(FText::FromString(Err), false);
		return FReply::Handled();
	}
	ReloadCustomMotionPresets();
	RebuildSelectedElementInspector();
	ShowStudioToast(FText::Format(
		LOCTEXT("LoadedMotionPackOK", "Loaded motion pack: added {0}, updated {1}."),
		FText::AsNumber(Added),
		FText::AsNumber(Updated)), true);
	return FReply::Handled();
}

void SUIForgeThemePreviewTab::OpenAskAgentOverlayModal()
{
	if (!FSlateApplication::IsInitialized()) { return; }
	if (TSharedPtr<SWindow> OldWin = ActiveOverlayModalWindow.Pin())
	{
		OldWin->RequestDestroyWindow();
		ActiveOverlayModalWindow.Reset();
	}

	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	TSharedRef<int32> CountVal = MakeShared<int32>(3);
	TSharedRef<bool> bLivePreviewFirst = MakeShared<bool>(true);
	TSharedRef<bool> bShowManualJson = MakeShared<bool>(false);
	TSharedRef<bool> bSuppressLocalChange = MakeShared<bool>(false);
	TSharedRef<FString> StatusTextStr = MakeShared<FString>();
	TSharedRef<int32> BaselinePresetCount = MakeShared<int32>(CustomOverlayPresets.Num());
	TSharedRef<FDelegateHandle> OverlayAddedHandle = MakeShared<FDelegateHandle>();
	TSharedPtr<SMultiLineEditableTextBox> PromptBox;
	TSharedPtr<SMultiLineEditableTextBox> JsonBox;
	TSharedPtr<STextBlock> StatusText;

	UUIForgeMCPEditorSubsystem* InitBridge = SUIForgeStudioPrivate::GetBridgeSubsystem();
	const bool bBridgeOnline = (InitBridge && InitBridge->IsBridgeRunning());

	TSharedRef<SWindow> ModalWin = SNew(SWindow)
		.Title(LOCTEXT("AskAgentOverlayWinTitle", "Ask Agent For More Overlays & Auras"))
		.SizingRule(ESizingRule::Autosized)
		.SupportsMaximize(false)
		.SupportsMinimize(false);

	TWeakPtr<SWindow> WeakWin = ModalWin;

	SAssignNew(PromptBox, SMultiLineEditableTextBox)
		.HintText(LOCTEXT("OverlayPromptHint", "Describe the overlay or aura you want (or click a random idea above)..."))
		.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10));

	SAssignNew(JsonBox, SMultiLineEditableTextBox)
		.HintText(LOCTEXT("OverlayJsonHint", "Paste JSON array or object returned by your AI agent..."))
		.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9));

	SAssignNew(StatusText, STextBlock)
		.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
		.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
		.AutoWrapText(true);

	TWeakPtr<SMultiLineEditableTextBox> WeakPB = PromptBox;
	TWeakPtr<SMultiLineEditableTextBox> WeakJB = JsonBox;
	TWeakPtr<STextBlock> WeakST = StatusText;

	auto MakeChip = [WeakPB](const FString& Label, const FString& PromptText) -> TSharedRef<SWidget>
	{
		return FUIForgeStyle::MakeActionButton(
			FText::FromString(Label),
			FUIForgeStyle::DefaultButtonStyle(),
			FUIForgeStyle::TextPrimary(),
			FOnClicked::CreateLambda([WeakPB, PromptText]()
			{
				if (auto PB = WeakPB.Pin()) { PB->SetText(FText::FromString(PromptText)); }
				return FReply::Handled();
			}),
			true, FMargin(6, 2), 9);
	};

	TSharedRef<SWrapBox> ChipWrap = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4, 3));
	auto RebuildRandomChips = [ChipWrap, MakeChip]()
	{
		constexpr int32 BankCount = UE_ARRAY_COUNT(SUIForgeStudioPrivate::OverlayIdeaBank);
		TArray<int32> Indices;
		Indices.Reserve(BankCount);
		for (int32 i = 0; i < BankCount; ++i) { Indices.Add(i); }
		for (int32 i = Indices.Num() - 1; i > 0; --i)
		{
			const int32 j = FMath::RandRange(0, i);
			Indices.Swap(i, j);
		}
		ChipWrap->ClearChildren();
		const int32 ShowCount = FMath::Min(5, Indices.Num());
		for (int32 k = 0; k < ShowCount; ++k)
		{
			const SUIForgeStudioPrivate::FPromptChipIdea& Idea = SUIForgeStudioPrivate::OverlayIdeaBank[Indices[k]];
			ChipWrap->AddSlot() [ MakeChip(Idea.Label, Idea.Prompt) ];
		}
	};
	RebuildRandomChips();

	auto MakeCountPill = [CountVal](int32 N) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::DefaultButtonStyle())
			.ContentPadding(FMargin(8, 3))
			.OnClicked_Lambda([CountVal, N]() { *CountVal = N; return FReply::Handled(); })
			[
				SNew(STextBlock)
				.Text(FText::AsNumber(N))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity_Lambda([CountVal, N]() { return FSlateColor((*CountVal == N) ? FUIForgeStyle::AccentCyan() : FUIForgeStyle::TextMuted()); })
			];
	};

	auto EnsureExternalListenerBound = [WeakSelf, WeakST, StatusTextStr, BaselinePresetCount, bLivePreviewFirst, bSuppressLocalChange, OverlayAddedHandle]()
	{
		if (OverlayAddedHandle->IsValid()) { return; }
		if (UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem())
		{
			*OverlayAddedHandle = Sub->OnCustomOverlayPresetsChanged.AddLambda([WeakSelf, WeakST, StatusTextStr, BaselinePresetCount, bLivePreviewFirst, bSuppressLocalChange]()
			{
				if (*bSuppressLocalChange || !SUIForgeStudioPrivate::IsSafeObjects()) { return; }
				auto S = WeakSelf.Pin();
				if (!S.IsValid()) { return; }
				const int32 PrevCount = *BaselinePresetCount;
				S->ReloadCustomOverlayPresets();
				const int32 NewCount = S->CustomOverlayPresets.Num();
				const int32 Delta = NewCount - PrevCount;
				*BaselinePresetCount = NewCount;
				*StatusTextStr = (Delta > 0)
					? FString::Printf(TEXT("Received %d preset(s) from AI Agent!"), Delta)
					: TEXT("Updated preset(s) from AI Agent!");
				if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
				bool bApplied = false;
				if (*bLivePreviewFirst && NewCount > 0 && S->CanEditPreviewTheme() && !S->SelectedElementName.IsNone())
				{
					S->HandleApplyCustomOverlayPreset(S->CustomOverlayPresets.Last().PresetId);
					bApplied = true;
				}
				if (!bApplied)
				{
					S->RebuildSelectedElementInspector();
				}
			});
		}
	};

	if (bBridgeOnline)
	{
		EnsureExternalListenerBound();
	}

	TSharedRef<SHorizontalBox> ActionButtonsRow = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("InstantGenerateOverlayBtn", "Instant Generate"),
				FUIForgeStyle::GreenButtonStyle(),
				FUIForgeStyle::TextOnAccent(),
				FOnClicked::CreateLambda([WeakSelf, WeakPB, WeakST, CountVal, bLivePreviewFirst, bSuppressLocalChange, StatusTextStr, BaselinePresetCount]()
				{
					auto Self = WeakSelf.Pin();
					if (!Self.IsValid()) { return FReply::Handled(); }
					const FString RawPrompt = WeakPB.IsValid() ? WeakPB.Pin()->GetText().ToString().TrimStartAndEnd() : FString();
					const FString EffectivePrompt = RawPrompt.IsEmpty() ? TEXT("5 random creative UI overlays") : RawPrompt;
					TArray<FUIForgeCustomOverlayPreset> Generated;
					FUIForgePresetCatalog::GenerateLocalOverlayPresets(EffectivePrompt, *CountVal, Generated);
					if (Generated.Num() == 0)
					{
						*StatusTextStr = TEXT("No presets generated.");
						if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
						return FReply::Handled();
					}
					*bSuppressLocalChange = true;
					int32 Added = 0, Updated = 0;
					FString Err;
					const bool bSaved = FUIForgePresetCatalog::UpsertCustomOverlayPresets(Generated, Added, Updated, Err);
					*bSuppressLocalChange = false;
					if (!bSaved)
					{
						*StatusTextStr = FString::Printf(TEXT("Save error: %s"), *Err);
						if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
						return FReply::Handled();
					}
					Self->ReloadCustomOverlayPresets();
					*BaselinePresetCount = Self->CustomOverlayPresets.Num();
					bool bApplied = false;
					if (*bLivePreviewFirst && Self->CanEditPreviewTheme() && !Self->SelectedElementName.IsNone())
					{
						Self->HandleApplyCustomOverlayPreset(Generated[0].PresetId);
						bApplied = true;
					}
					if (!bApplied)
					{
						Self->RebuildSelectedElementInspector();
					}
					*StatusTextStr = FString::Printf(TEXT("Generated & added %d preset(s)!"), Generated.Num());
					if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
					return FReply::Handled();
				}),
				true, FMargin(12, 5), 9,
				LOCTEXT("InstantGenerateOverlayTip", "Built-in offline generator (11 overlay shaders) - instant, no AI required."))
		];

	if (bBridgeOnline)
	{
		ActionButtonsRow->AddSlot().AutoWidth().Padding(0, 0, 6, 0)
		[
			FUIForgeStyle::MakeActionButton(
				LOCTEXT("QueueOverlayAgentBtn", "Add to Agent Queue"),
				FUIForgeStyle::AmberButtonStyle(),
				FUIForgeStyle::TextOnAccent(),
				FOnClicked::CreateLambda([WeakSelf, WeakPB, WeakST, CountVal, StatusTextStr, BaselinePresetCount, EnsureExternalListenerBound]()
				{
					auto Self = WeakSelf.Pin();
					if (!Self.IsValid()) { return FReply::Handled(); }
					UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem();
					if (!Sub || !Sub->IsBridgeRunning())
					{
						*StatusTextStr = TEXT("AI bridge is offline. Start the bridge in the AI drawer or use Instant Generate.");
						if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
						return FReply::Handled();
					}
					const FString RawPrompt = WeakPB.IsValid() ? WeakPB.Pin()->GetText().ToString().TrimStartAndEnd() : FString();
					const FString EffectivePrompt = RawPrompt.IsEmpty() ? TEXT("5 random creative UI overlays") : RawPrompt;
					const FString ElemNameStr = !Self->SelectedElementName.IsNone() ? Self->SelectedElementName.ToString() : FString();
					const FString ThemePathStr = IsValid(Self->PreviewTheme) ? Self->PreviewTheme->GetPathName() : FString();
					*BaselinePresetCount = Self->CustomOverlayPresets.Num();
					EnsureExternalListenerBound();
					FString FullPrompt;
					Sub->QueueOverlayPresetRequest(EffectivePrompt, *CountVal, FullPrompt, ElemNameStr, ThemePathStr);
					const int32 TotalPending = Sub->GetTotalPendingAgentRequestCount();
					*StatusTextStr = FString::Printf(TEXT("Added to AI Queue (%d total pending). Queue more widgets or nudge your AI chat!"), TotalPending);
					if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
					return FReply::Handled();
				}),
				true, FMargin(12, 5), 9,
				LOCTEXT("QueueOverlayAgentTip", "Add this prompt (with current widget) to the local 127.0.0.1:19880 queue so your AI agent can generate presets for multiple widgets in one go."))
		];
	}

	ActionButtonsRow->AddSlot().FillWidth(1.0f) [ SNullWidget::NullWidget ];
	ActionButtonsRow->AddSlot().AutoWidth().VAlign(VAlign_Center)
	[
		SNew(SButton)
		.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
		.ContentPadding(FMargin(6, 4))
		.ToolTipText(LOCTEXT("ToggleManualJsonOverlayTip", "Show or hide manual Copy Prompt and JSON paste fields."))
		.OnClicked_Lambda([bShowManualJson]()
		{
			*bShowManualJson = !(*bShowManualJson);
			return FReply::Handled();
		})
		[
			SNew(STextBlock)
			.Text_Lambda([bShowManualJson]()
			{
				return (*bShowManualJson)
					? LOCTEXT("ManualJsonOpenOverlay", "v Manual JSON")
					: LOCTEXT("ManualJsonClosedOverlay", "> Manual JSON");
			})
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
			.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
		]
	];

	TSharedRef<SWidget> QueueNudgeStrip = SNew(SBorder)
		.BorderImage(FUIForgeStyle::CardHighlightBrush())
		.ForegroundColor(FSlateColor(FUIForgeStyle::TextPrimary()))
		.Padding(FMargin(10.0f, 7.0f))
		.Visibility_Lambda([]()
		{
			UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem();
			return (Sub && Sub->GetTotalPendingAgentRequestCount() > 0) ? EVisibility::Visible : EVisibility::Collapsed;
		})
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0, 0, 8, 0)
			[
				SNew(STextBlock)
				.AutoWrapText(true)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				.Text_Lambda([]()
				{
					UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem();
					const int32 Total = Sub ? Sub->GetTotalPendingAgentRequestCount() : 0;
					const int32 M = Sub ? Sub->GetPendingMotionRequests().Num() : 0;
					const int32 O = Sub ? Sub->GetPendingOverlayRequests().Num() : 0;
					return FText::Format(
						LOCTEXT("OverlayModalQueueNudgeFmt", "AI Queue: {0} pending ({1} motion, {2} overlay) - Tell your AI chat: \"Fulfill my UI Forge Studio queue\""),
						FText::AsNumber(Total), FText::AsNumber(M), FText::AsNumber(O));
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("CopyNudgeOverlayBtn", "Copy Nudge"),
					FUIForgeStyle::CyanButtonStyle(),
					FUIForgeStyle::TextOnAccent(),
					FOnClicked::CreateLambda([WeakSelf]()
					{
						const FString NudgeText = SUIForgeStudioPrivate::BuildAgentQueueNudgePrompt(SUIForgeStudioPrivate::GetBridgeSubsystem());
						FPlatformApplicationMisc::ClipboardCopy(*NudgeText);
						if (auto S = WeakSelf.Pin())
						{
							S->ShowStudioToast(LOCTEXT("CopiedNudgeOverlayToast", "Copied AI chat nudge to clipboard!"), true);
						}
						return FReply::Handled();
					}),
					true, FMargin(9, 4), 9,
					LOCTEXT("CopyNudgeOverlayTip", "Copy a 1-line prompt to paste into your AI chat so it fulfills every queued widget."))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				FUIForgeStyle::MakeActionButton(
					LOCTEXT("ClearQueueOverlayBtn", "Clear"),
					FUIForgeStyle::GhostButtonStyle(),
					FUIForgeStyle::TextMuted(),
					FOnClicked::CreateLambda([WeakST, StatusTextStr, bSuppressLocalChange]()
					{
						if (UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem())
						{
							*bSuppressLocalChange = true;
							Sub->ClearPendingMotionRequests();
							Sub->ClearPendingOverlayRequests();
							*bSuppressLocalChange = false;
						}
						*StatusTextStr = TEXT("Cleared pending AI queue.");
						if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
						return FReply::Handled();
					}),
					true, FMargin(7, 4), 9,
					LOCTEXT("ClearQueueOverlayTip", "Clear all pending motion & overlay requests from the local queue."))
			]
		];

	ModalWin->SetContent(
		SNew(SBorder)
		.BorderImage(FUIForgeStyle::SolidWhiteBrush())
		.BorderBackgroundColor(FSlateColor(FUIForgeStyle::BgDark()))
		.ForegroundColor(FSlateColor(FUIForgeStyle::TextPrimary()))
		.Padding(FMargin(14.0f))
		[
			SNew(SBox).WidthOverride(520.0f)
			[
				SNew(SVerticalBox)
				// 1. Header Row: Hint + Shuffle
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("OverlayIdeaHeaderHint", "Pick a random idea below or type your own:"))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("ShuffleOverlayChipsBtn", "Shuffle"),
							FUIForgeStyle::DefaultButtonStyle(),
							FUIForgeStyle::TextPrimary(),
							FOnClicked::CreateLambda([RebuildRandomChips]()
							{
								RebuildRandomChips();
								return FReply::Handled();
							}),
							true, FMargin(8, 3), 9,
							LOCTEXT("ShuffleOverlayChipsTip", "Roll 5 fresh random overlay & aura inspiration prompts."))
					]
				]
				// 2. 5 Random Idea Chips
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					ChipWrap
				]
				// 3. Single Prompt Box + Compact Options Row
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(SBox).HeightOverride(64.0f) [ PromptBox.ToSharedRef() ]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
					[
						SNew(STextBlock).Text(LOCTEXT("OverlayCountLbl", "Count:")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(1, 0) [ MakeCountPill(1) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(1, 0) [ MakeCountPill(3) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(1, 0) [ MakeCountPill(5) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)
					[
						SNew(SCheckBox)
						.IsChecked(ECheckBoxState::Checked)
						.OnCheckStateChanged_Lambda([bLivePreviewFirst](ECheckBoxState St) { *bLivePreviewFirst = (St == ECheckBoxState::Checked); })
						[
							SNew(STextBlock).Text(LOCTEXT("LivePreviewOverlayFirstLbl", "Preview first")).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f) [ SNullWidget::NullWidget ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)
					[
						SNew(STextBlock)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						.Visibility_Lambda([WeakSelf]()
						{
							auto S = WeakSelf.Pin();
							return (S.IsValid() && !S->SelectedElementName.IsNone()) ? EVisibility::Visible : EVisibility::Collapsed;
						})
						.Text_Lambda([WeakSelf]()
						{
							auto S = WeakSelf.Pin();
							return (S.IsValid() && !S->SelectedElementName.IsNone())
								? FText::Format(LOCTEXT("OverlayTargetElemFmt", "Target: {0}"), FText::FromName(S->SelectedElementName))
								: FText::GetEmpty();
						})
					]
				]
				// 4. Clean Primary Action Row
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					ActionButtonsRow
				]
				// Status Line (collapsed when empty)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(SBox)
					.Visibility_Lambda([StatusTextStr]() { return StatusTextStr->IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
					[
						StatusText.ToSharedRef()
					]
				]
				// 5. Honest AI Queue Nudge Strip (visible when queued requests > 0)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					QueueNudgeStrip
				]
				// 6. Collapsible Manual JSON Drawer (default collapsed)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(SBorder)
					.BorderImage(FUIForgeStyle::DarkWellBrush())
					.ForegroundColor(FSlateColor(FUIForgeStyle::TextPrimary()))
					.Padding(FMargin(8.0f, 7.0f))
					.Visibility_Lambda([bShowManualJson]() { return (*bShowManualJson) ? EVisibility::Visible : EVisibility::Collapsed; })
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(STextBlock).Text(LOCTEXT("PasteOverlayJsonHdr", "MANUAL COPY / PASTE JSON")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentCyan()))
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								FUIForgeStyle::MakeActionButton(
									LOCTEXT("CopyOverlayPromptBtn", "Copy Prompt"),
									FUIForgeStyle::DefaultButtonStyle(),
									FUIForgeStyle::TextPrimary(),
									FOnClicked::CreateLambda([WeakSelf, WeakPB, WeakST, CountVal, StatusTextStr]()
									{
										if (!WeakSelf.IsValid()) { return FReply::Handled(); }
										const FString RawPrompt = WeakPB.IsValid() ? WeakPB.Pin()->GetText().ToString().TrimStartAndEnd() : FString();
										const FString EffectivePrompt = RawPrompt.IsEmpty() ? TEXT("5 random creative UI overlays") : RawPrompt;
										const FString FullPrompt = FUIForgePresetCatalog::BuildOverlayAgentPrompt(EffectivePrompt, *CountVal);
										FPlatformApplicationMisc::ClipboardCopy(*FullPrompt);
										*StatusTextStr = TEXT("Prompt copied to clipboard! Paste JSON below when ready.");
										if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
										return FReply::Handled();
									}),
									true, FMargin(9, 3), 9,
									LOCTEXT("CopyOverlayPromptTip", "Copy a structured prompt to paste into Claude, Cursor, ChatGPT, or another AI chat."))
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							SNew(SBox).HeightOverride(108.0f) [ JsonBox.ToSharedRef() ]
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
						[
							FUIForgeStyle::MakeActionButton(LOCTEXT("SaveOverlayJsonBtn", "Save & Add Presets"), FUIForgeStyle::CyanButtonStyle(), FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateLambda([WeakSelf, WeakJB, WeakST, bLivePreviewFirst, bSuppressLocalChange, StatusTextStr, BaselinePresetCount]()
								{
									auto Self = WeakSelf.Pin();
									if (!Self.IsValid()) { return FReply::Handled(); }
									const FString JsonText = WeakJB.IsValid() ? WeakJB.Pin()->GetText().ToString() : FString();
									TArray<FUIForgeCustomOverlayPreset> Parsed;
									FString Err;
									if (!FUIForgePresetCatalog::ParseCustomOverlayPresetsJson(JsonText, Parsed, Err))
									{
										*StatusTextStr = FString::Printf(TEXT("Parse error: %s"), *Err);
										if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
										return FReply::Handled();
									}
									*bSuppressLocalChange = true;
									int32 Added = 0, Updated = 0;
									const bool bSaved = FUIForgePresetCatalog::UpsertCustomOverlayPresets(Parsed, Added, Updated, Err);
									*bSuppressLocalChange = false;
									if (!bSaved)
									{
										*StatusTextStr = FString::Printf(TEXT("Save error: %s"), *Err);
										if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
										return FReply::Handled();
									}
									Self->ReloadCustomOverlayPresets();
									*BaselinePresetCount = Self->CustomOverlayPresets.Num();
									bool bApplied = false;
									if (*bLivePreviewFirst && Parsed.Num() > 0 && Self->CanEditPreviewTheme() && !Self->SelectedElementName.IsNone())
									{
										Self->HandleApplyCustomOverlayPreset(Parsed[0].PresetId);
										bApplied = true;
									}
									if (!bApplied)
									{
										Self->RebuildSelectedElementInspector();
									}
									*StatusTextStr = FString::Printf(TEXT("Saved! Added %d, updated %d."), Added, Updated);
									if (auto ST = WeakST.Pin()) { ST->SetText(FText::FromString(*StatusTextStr)); }
									return FReply::Handled();
								}), true, FMargin(11, 4), 9)
						]
					]
				]
				// Bottom Close Row
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
				[
					FUIForgeStyle::MakeActionButton(LOCTEXT("CloseOverlayModalBtn", "Close"), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(),
						FOnClicked::CreateLambda([WeakSelf, WeakWin]()
						{
							if (!WeakSelf.IsValid()) { return FReply::Handled(); }
							if (auto W = WeakWin.Pin()) { W->RequestDestroyWindow(); }
							return FReply::Handled();
						}),
						true, FMargin(12, 4), 9)
				]
			]
		]);

	ModalWin->SetOnWindowClosed(FOnWindowClosed::CreateLambda([WeakSelf, OverlayAddedHandle](const TSharedRef<SWindow>&)
	{
		if (OverlayAddedHandle->IsValid())
		{
			if (UUIForgeMCPEditorSubsystem* Sub = SUIForgeStudioPrivate::GetBridgeSubsystem())
			{
				Sub->OnCustomOverlayPresetsChanged.Remove(*OverlayAddedHandle);
			}
			OverlayAddedHandle->Reset();
		}
		if (auto S = WeakSelf.Pin()) { S->ActiveOverlayModalWindow.Reset(); }
	}));
	ActiveOverlayModalWindow = ModalWin;
	if (TSharedPtr<SWindow> ParentWin = FSlateApplication::Get().FindWidgetWindow(AsShared()))
	{
		FSlateApplication::Get().AddWindowAsNativeChild(ModalWin, ParentWin.ToSharedRef());
	}
	else
	{
		FSlateApplication::Get().AddWindow(ModalWin);
	}
}

void SUIForgeThemePreviewTab::OpenSaveOverlayPresetModal(int32 LayerIndex)
{
	if (!FSlateApplication::IsInitialized() || SelectedElementName.IsNone()) { return; }
	const FUIForgeElementStyle* InitStyle = GetSelectedStyle();
	if (!InitStyle || !InitStyle->FXLayers.IsValidIndex(LayerIndex) || !InitStyle->FXLayers[LayerIndex].bIsOverlayEffect)
	{
		return;
	}

	if (TSharedPtr<SWindow> OldWin = ActiveSavePresetModalWindow.Pin())
	{
		OldWin->RequestDestroyWindow();
		ActiveSavePresetModalWindow.Reset();
	}

	const FName PinnedElem = SelectedElementName;
	const FName PinnedLayerName = InitStyle->FXLayers[LayerIndex].LayerName;
	const FString DefaultName = FString::Printf(TEXT("%s Custom"), *PinnedLayerName.ToString());
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	TSharedPtr<SEditableTextBox> NameBox;

	TSharedRef<SWindow> SaveWin = SNew(SWindow)
		.Title(LOCTEXT("SaveOverlayPresetWinTitle", "Save Overlay Preset"))
		.ClientSize(FVector2D(360.0f, 136.0f))
		.SupportsMaximize(false)
		.SupportsMinimize(false)
		.SizingRule(ESizingRule::FixedSize);

	TWeakPtr<SWindow> WeakWin = SaveWin;

	auto DoSavePreset = [WeakSelf, WeakWin, PinnedElem, PinnedLayerName](const FString& RawName) -> bool
	{
		auto Self = WeakSelf.Pin();
		if (!Self.IsValid()) { return false; }
		const FString TrimmedName = RawName.TrimStartAndEnd();
		if (TrimmedName.IsEmpty())
		{
			Self->ShowStudioToast(LOCTEXT("EmptyOverlayPresetName", "Enter a preset name before saving."), false);
			return false;
		}
		if (Self->SelectedElementName != PinnedElem)
		{
			Self->ShowStudioToast(LOCTEXT("OverlayElemChanged", "Selected widget changed — reopen Save Preset."), false);
			return false;
		}
		const FUIForgeElementStyle* S = Self->GetSelectedStyle();
		const int32 LiveIdx = SUIForgeStudioPrivate::FindOverlayLayerIndexByName(S, PinnedLayerName);
		if (!S || !S->FXLayers.IsValidIndex(LiveIdx))
		{
			Self->ShowStudioToast(LOCTEXT("OverlayLayerMissing", "Overlay layer no longer exists."), false);
			return false;
		}
		const FUIForgeFXLayer& Layer = S->FXLayers[LiveIdx];
		UMaterialInterface* SaveMat = Layer.Material.Get();
		if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(SaveMat))
		{
			SaveMat = MID->Parent;
		}
		if (!IsValid(SaveMat))
		{
			Self->ShowStudioToast(LOCTEXT("OverlayLayerNoMat", "Cannot save preset: overlay layer has no valid material."), false);
			return false;
		}
		const FString MatPath = SaveMat->GetPathName();
		if (!MatPath.StartsWith(TEXT("/UIForgeStudio/")) && !MatPath.StartsWith(TEXT("/Game/")))
		{
			Self->ShowStudioToast(LOCTEXT("OverlayLayerBadMatPath", "Material path must live under /UIForgeStudio/ or /Game/."), false);
			return false;
		}

		const FString SafeIdStr = FUIForgePresetCatalog::SanitizeSafePackageName(TrimmedName, TEXT("CustomOverlay"));
		FUIForgeCustomOverlayPreset NewPreset;
		NewPreset.PresetId = FName(*SafeIdStr);
		NewPreset.DisplayName = TrimmedName;
		NewPreset.Description = FString::Printf(TEXT("Saved from %s (%s)"), *PinnedElem.ToString(), *PinnedLayerName.ToString());
		NewPreset.Prompt = FString::Printf(TEXT("User-saved from %s"), *PinnedLayerName.ToString());
		NewPreset.MaterialPath = MatPath;
		NewPreset.Color = Layer.OverlayColor;
		NewPreset.Padding = FVector2D(
			FMath::IsFinite(Layer.OverlayPadding.X) ? FMath::Clamp(static_cast<float>(Layer.OverlayPadding.X), -256.0f, 512.0f) : 0.0f,
			FMath::IsFinite(Layer.OverlayPadding.Y) ? FMath::Clamp(static_cast<float>(Layer.OverlayPadding.Y), -256.0f, 512.0f) : 0.0f);
		NewPreset.Speed = Layer.Speed;
		NewPreset.Intensity = Layer.Intensity;
		NewPreset.Opacity = Layer.Opacity;
		NewPreset.Scale = Layer.OverlayScale;
		NewPreset.Feather = Layer.OverlayFeather;
		NewPreset.CornerRadius = FMath::IsFinite(Layer.OverlayCornerRadius) ? FMath::Clamp(Layer.OverlayCornerRadius, 0.0f, 0.50f) : 0.0f;
		NewPreset.ZOffset = Layer.ZOffset;

		TArray<FUIForgeCustomOverlayPreset> Incoming;
		Incoming.Add(MoveTemp(NewPreset));
		int32 Added = 0, Updated = 0;
		FString Err;
		if (!FUIForgePresetCatalog::UpsertCustomOverlayPresets(Incoming, Added, Updated, Err))
		{
			Self->ShowStudioToast(FText::FromString(Err), false);
			return false;
		}

		Self->ReloadCustomOverlayPresets();
		Self->RebuildSelectedElementInspector();
		Self->ShowStudioToast(FText::Format(
			LOCTEXT("SavedOverlayPresetOK", "Saved overlay preset '{0}'"),
			FText::FromString(TrimmedName)), true);
		if (auto W = WeakWin.Pin()) { W->RequestDestroyWindow(); }
		return true;
	};

	SAssignNew(NameBox, SEditableTextBox)
		.Text(FText::FromString(DefaultName))
		.HintText(LOCTEXT("SaveOverlayPresetHint", "Preset display name..."))
		.OnTextCommitted_Lambda([DoSavePreset](const FText& NewText, ETextCommit::Type CommitType)
		{
			if (CommitType == ETextCommit::OnEnter)
			{
				DoSavePreset(NewText.ToString());
			}
		});

	TWeakPtr<SEditableTextBox> WeakNB = NameBox;

	SaveWin->SetContent(
		SNew(SBorder)
		.BorderImage(FUIForgeStyle::SolidWhiteBrush())
		.BorderBackgroundColor(FSlateColor(FUIForgeStyle::BgDark()))
		.ForegroundColor(FSlateColor(FUIForgeStyle::TextPrimary()))
		.Padding(FMargin(14.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("SaveOverlayPresetPrompt", "Preset name (saved to CustomOverlayPresets.json):"))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
				.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
			[
				NameBox.ToSharedRef()
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
				[
					FUIForgeStyle::MakeActionButton(
						LOCTEXT("SaveOverlayPresetConfirmBtn", "Save Preset"),
						FUIForgeStyle::GreenButtonStyle(),
						FUIForgeStyle::TextOnAccent(),
						FOnClicked::CreateLambda([WeakNB, DoSavePreset]()
						{
							const FString Raw = WeakNB.IsValid() ? WeakNB.Pin()->GetText().ToString() : FString();
							DoSavePreset(Raw);
							return FReply::Handled();
						}),
						true, FMargin(12, 5), 9)
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					FUIForgeStyle::MakeActionButton(
						LOCTEXT("SaveOverlayPresetCancelBtn", "Cancel"),
						FUIForgeStyle::DefaultButtonStyle(),
						FUIForgeStyle::TextPrimary(),
						FOnClicked::CreateLambda([WeakWin]()
						{
							if (auto W = WeakWin.Pin()) { W->RequestDestroyWindow(); }
							return FReply::Handled();
						}),
						true, FMargin(12, 5), 9)
				]
			]
		]);

	SaveWin->SetOnWindowClosed(FOnWindowClosed::CreateLambda([WeakSelf](const TSharedRef<SWindow>&)
	{
		if (auto S = WeakSelf.Pin()) { S->ActiveSavePresetModalWindow.Reset(); }
	}));
	ActiveSavePresetModalWindow = SaveWin;
	if (TSharedPtr<SWindow> ParentWin = FSlateApplication::Get().FindWidgetWindow(AsShared()))
	{
		FSlateApplication::Get().AddWindowAsNativeChild(SaveWin, ParentWin.ToSharedRef());
	}
	else
	{
		FSlateApplication::Get().AddWindow(SaveWin);
	}
}

FReply SUIForgeThemePreviewTab::HandleApplyCustomOverlayPreset(FName PresetId)
{
	if (!CanEditPreviewTheme() || SelectedElementName.IsNone()) { return FReply::Handled(); }
	for (const FUIForgeCustomOverlayPreset& P : CustomOverlayPresets)
	{
		if (P.PresetId == PresetId)
		{
			if (const FUIForgeElementStyle* Existing = GetSelectedStyle())
			{
				const bool bWillReplace = (SUIForgeStudioPrivate::FindOverlayLayerIndexByName(Existing, PresetId) != INDEX_NONE);
				if (!bWillReplace && Existing->FXLayers.Num() >= 16)
				{
					ShowStudioToast(LOCTEXT("MaxFXLayersCustomOv", "Maximum 16 FX layers per element."), false);
					return FReply::Handled();
				}
			}
			FScopedTransaction Tx(LOCTEXT("ApplyCustomOverlayTx", "UI Forge: Apply Custom Overlay Preset"));
			PreviewTheme->Modify();
			if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable())
			{
				if (FUIForgePresetCatalog::ApplyCustomOverlayPresetToStyle(*S, P))
				{
					NotifyThemeEdited(false);
					RebuildSelectedElementInspector();
					ShowStudioToast(FText::Format(LOCTEXT("AppliedCustomOverlayOK", "Applied overlay preset '{0}'"), FText::FromString(P.DisplayName)), true);
					return FReply::Handled();
				}
			}
			Tx.Cancel();
			ShowStudioToast(FText::Format(LOCTEXT("AppliedCustomOverlayFail", "Failed to apply overlay preset '{0}'"), FText::FromString(P.DisplayName)), false);
			break;
		}
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleDeleteCustomOverlayPreset(FName PresetId)
{
	FString Err;
	if (FUIForgePresetCatalog::DeleteCustomOverlayPreset(PresetId, Err))
	{
		ReloadCustomOverlayPresets();
		RebuildSelectedElementInspector();
		ShowStudioToast(FText::Format(LOCTEXT("DeletedCustomOverlayOK", "Deleted overlay preset '{0}'"), FText::FromName(PresetId)), true);
	}
	else
	{
		ShowStudioToast(FText::FromString(Err), false);
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleClearCustomOverlayPresetsClicked()
{
	if (CustomOverlayPresets.Num() == 0) { return FReply::Handled(); }
	if (FMessageDialog::Open(EAppMsgType::YesNo, LOCTEXT("ConfirmClearCustomOverlays", "Delete ALL custom overlay & aura presets from Saved/UIForgeStudio/CustomOverlayPresets.json?")) != EAppReturnType::Yes)
	{
		return FReply::Handled();
	}
	FString Err;
	if (FUIForgePresetCatalog::ClearCustomOverlayPresets(Err))
	{
		ReloadCustomOverlayPresets();
		RebuildSelectedElementInspector();
		ShowStudioToast(LOCTEXT("ClearedCustomOverlaysOK", "Cleared all custom overlay & aura presets."), true);
	}
	else
	{
		ShowStudioToast(FText::FromString(Err), false);
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleSaveOverlayPackClicked()
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || !FSlateApplication::IsInitialized() || IsRunningCommandlet())
	{
		return FReply::Handled();
	}
	if (CustomOverlayPresets.Num() == 0)
	{
		ShowStudioToast(LOCTEXT("NoOverlayPresetsToExport", "No custom overlay presets to export yet."), false);
		return FReply::Handled();
	}
	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::TryGet();
	if (!DesktopPlatform)
	{
		ShowStudioToast(LOCTEXT("NoDesktopPlatOverlaySave", "OS file dialog is unavailable."), false);
		return FReply::Handled();
	}
	const void* ParentWindowHandle = FSlateApplication::IsInitialized()
		? FSlateApplication::Get().FindBestParentWindowHandleForDialogs(AsShared())
		: nullptr;
	TArray<FString> SelectedFiles;
	const bool bPicked = DesktopPlatform->SaveFileDialog(
		ParentWindowHandle,
		TEXT("Save Custom Overlay Preset Pack"),
		FPaths::ProjectSavedDir() / TEXT("UIForgeStudio"),
		TEXT("UIForgeOverlayPresets.json"),
		TEXT("JSON Preset Pack (*.json)|*.json"),
		EFileDialogFlags::None,
		SelectedFiles);
	if (!bPicked || SelectedFiles.Num() == 0)
	{
		return FReply::Handled();
	}
	FString DestFile = SelectedFiles[0];
	if (!FPaths::GetExtension(DestFile).Equals(TEXT("json"), ESearchCase::IgnoreCase))
	{
		DestFile += TEXT(".json");
	}
	const FString JsonText = FUIForgePresetCatalog::SerializeCustomOverlayPresetsJson(CustomOverlayPresets);
	FString Err;
	if (WriteJsonFileAtomically(DestFile, JsonText, Err))
	{
		ShowStudioToast(FText::Format(
			LOCTEXT("SavedOverlayPackOK", "Saved {0} overlay preset(s) to {1}"),
			FText::AsNumber(CustomOverlayPresets.Num()),
			FText::FromString(DestFile)), true);
	}
	else
	{
		ShowStudioToast(FText::FromString(Err), false);
	}
	return FReply::Handled();
}

FReply SUIForgeThemePreviewTab::HandleLoadOverlayPackClicked()
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || !FSlateApplication::IsInitialized() || IsRunningCommandlet())
	{
		return FReply::Handled();
	}
	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::TryGet();
	if (!DesktopPlatform)
	{
		ShowStudioToast(LOCTEXT("NoDesktopPlatOverlayLoad", "OS file dialog is unavailable."), false);
		return FReply::Handled();
	}
	const void* ParentWindowHandle = FSlateApplication::IsInitialized()
		? FSlateApplication::Get().FindBestParentWindowHandleForDialogs(AsShared())
		: nullptr;
	TArray<FString> SelectedFiles;
	const bool bPicked = DesktopPlatform->OpenFileDialog(
		ParentWindowHandle,
		TEXT("Load Custom Overlay Preset Pack"),
		FPaths::ProjectSavedDir() / TEXT("UIForgeStudio"),
		TEXT(""),
		TEXT("JSON Preset Pack (*.json)|*.json"),
		EFileDialogFlags::None,
		SelectedFiles);
	if (!bPicked || SelectedFiles.Num() == 0)
	{
		return FReply::Handled();
	}
	const FString SourceFile = SelectedFiles[0];
	constexpr int64 MaxPackBytes = 1024LL * 1024LL; // 1 MiB cap
	const int64 FileSize = IFileManager::Get().FileSize(*SourceFile);
	if (FileSize <= 0 || FileSize > MaxPackBytes)
	{
		ShowStudioToast(LOCTEXT("OverlayPackSizeErr", "Preset pack must be a non-empty .json file up to 1 MiB."), false);
		return FReply::Handled();
	}
	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *SourceFile))
	{
		ShowStudioToast(LOCTEXT("OverlayPackReadErr", "Failed to read selected preset pack file."), false);
		return FReply::Handled();
	}
	TArray<FUIForgeCustomOverlayPreset> Parsed;
	FString Err;
	if (!FUIForgePresetCatalog::ParseCustomOverlayPresetsJson(JsonText, Parsed, Err))
	{
		ShowStudioToast(FText::Format(LOCTEXT("OverlayPackParseErr", "Invalid overlay preset pack: {0}"), FText::FromString(Err)), false);
		return FReply::Handled();
	}
	int32 Added = 0, Updated = 0;
	if (!FUIForgePresetCatalog::UpsertCustomOverlayPresets(Parsed, Added, Updated, Err))
	{
		ShowStudioToast(FText::FromString(Err), false);
		return FReply::Handled();
	}
	ReloadCustomOverlayPresets();
	RebuildSelectedElementInspector();
	ShowStudioToast(FText::Format(
		LOCTEXT("LoadedOverlayPackOK", "Loaded overlay pack: added {0}, updated {1}."),
		FText::AsNumber(Added),
		FText::AsNumber(Updated)), true);
	return FReply::Handled();
}

void SUIForgeThemePreviewTab::OpenCreateProjectModal()
{
	if (!FSlateApplication::IsInitialized()) { return; }
	TSharedRef<FString> NameVal = MakeShared<FString>(TEXT("MyGame"));
	TSharedRef<bool> bOk = MakeShared<bool>(false);
	TSharedPtr<SEditableTextBox> NameBox;

	TSharedRef<SWindow> Win = SNew(SWindow)
		.Title(LOCTEXT("CreateProjTitle", "New UI Project"))
		.SizingRule(ESizingRule::Autosized)
		.SupportsMaximize(false)
		.SupportsMinimize(false)
		.IsTopmostWindow(true);
	TWeakPtr<SWindow> WeakWin = Win;

	Win->SetContent(
		SNew(SBorder).BorderImage(FUIForgeStyle::CardBrush()).Padding(FMargin(18.0f))
		[
			SNew(SBox).WidthOverride(360.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6) [ SNew(STextBlock).Text(LOCTEXT("CreateProjPrompt", "Creates /Game/UI/<Name>/ with Screens, Themes, and Variants folders.")).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted())).AutoWrapText(true) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12) [ SAssignNew(NameBox, SEditableTextBox).Text(FText::FromString(*NameVal)).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10)) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0) [ FUIForgeStyle::MakeActionButton(LOCTEXT("ProjCancel", "Cancel"), FUIForgeStyle::DefaultButtonStyle(), FUIForgeStyle::TextPrimary(), FOnClicked::CreateLambda([WeakWin](){ if (auto W = WeakWin.Pin()){ W->RequestDestroyWindow(); } return FReply::Handled(); }), true, FMargin(12, 5), 9) ]
					+ SHorizontalBox::Slot().AutoWidth() [ FUIForgeStyle::MakeActionButton(LOCTEXT("ProjCreate", "Create"), FUIForgeStyle::GreenButtonStyle(), FUIForgeStyle::TextOnAccent(), FOnClicked::CreateLambda([bOk, WeakWin, NameVal, WeakNB = TWeakPtr<SEditableTextBox>(NameBox)](){ if (auto NB = WeakNB.Pin()){ *NameVal = NB->GetText().ToString(); } *bOk = true; if (auto W = WeakWin.Pin()){ W->RequestDestroyWindow(); } return FReply::Handled(); }), true, FMargin(14, 5), 9) ]
				]
			]
		]);

	FSlateApplication::Get().AddModalWindow(Win, SharedThis(this));
	if (!*bOk || !SUIForgeStudioPrivate::IsSafeObjects()) { return; }

	FString RootPath, Err;
	if (FUIForgePresetCatalog::CreateUIProject(*NameVal, RootPath, Err))
	{
		SelectUIProject(RootPath);
		ShowStudioToast(FText::Format(LOCTEXT("ProjCreatedOK", "Created UI project at {0}"), FText::FromString(RootPath)), true);
	}
	else
	{
		ShowStudioToast(FText::FromString(Err), false);
	}
}

UUIForgeThemeDataAsset* SUIForgeThemePreviewTab::ResolveMatchingDefaultTheme() const
{
	if (ActiveUIProjectPath.IsEmpty() || !SUIForgeStudioPrivate::IsSafeObjects())
	{
		return nullptr;
	}
	TArray<FString> DefaultPaths;
	FUIForgePresetCatalog::ListProjectThemes(ActiveUIProjectPath, FString(), DefaultPaths);
	if (DefaultPaths.Num() == 0)
	{
		return nullptr;
	}

	FString TargetName;
	if (IsValid(PreviewTheme))
	{
		TargetName = PreviewTheme->GetName();
	}
	else if (IsValid(CustomWidgetBlueprint))
	{
		const FString WBPName = CustomWidgetBlueprint->GetName();
		const FString Suffix = (WBPName.StartsWith(TEXT("WBP_")) && WBPName.Len() > 4) ? WBPName.Mid(4) : WBPName;
		TargetName = TEXT("DA_UIF_Theme_") + Suffix;
	}

	if (!TargetName.IsEmpty())
	{
		for (const FString& Path : DefaultPaths)
		{
			if (FSoftObjectPath(Path).GetAssetName().Equals(TargetName, ESearchCase::IgnoreCase))
			{
				return LoadObject<UUIForgeThemeDataAsset>(nullptr, *Path);
			}
		}
	}
	return nullptr;
}

void SUIForgeThemePreviewTab::RefreshHasMatchingDefaultTheme()
{
	const bool bAllowSampleCompare = UUIForgeEditorSettings::IsBuiltInSampleProjectPath(ActiveUIProjectPath);
	bHasMatchingDefaultTheme = (!ActiveUIProjectPath.IsEmpty() && !ActiveProjectVariantName.IsEmpty() && (!IsDemoThemeAsset() || bAllowSampleCompare) && ResolveMatchingDefaultTheme() != nullptr);
}

void SUIForgeThemePreviewTab::ApplyLivePreviewThemeOnly(UUIForgeThemeDataAsset* DisplayTheme)
{
	if (!IsValid(PreviewWidget) || !SUIForgeStudioPrivate::IsSafeObjects())
	{
		return;
	}
	if (UUIForgeShowcaseWidget* Showcase = Cast<UUIForgeShowcaseWidget>(PreviewWidget))
	{
		Showcase->ApplyPreviewTheme(DisplayTheme);
		ActiveController = Showcase->Controller;
	}
	else if (UUIForgeTemplateWidget* TemplateWidget = Cast<UUIForgeTemplateWidget>(PreviewWidget))
	{
		TemplateWidget->ApplyTemplateTheme(DisplayTheme);
		ActiveController = TemplateWidget->Controller;
	}
	else
	{
		if (IsValid(CustomWidgetController))
		{
			CustomWidgetController->SwapTheme(DisplayTheme);
		}
		else if (IsValid(DisplayTheme))
		{
			CustomWidgetController = UUIForgeBlueprintLibrary::ApplyUIForgeTheme(PreviewWidget, DisplayTheme, true);
		}
		ActiveController = CustomWidgetController;
		SyncAccessibilityToActiveController();
	}
	RequestOverlayRectRefresh(2);
}

void SUIForgeThemePreviewTab::SetCompareDefaultSkin(bool bEnable)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || bComparingDefaultSkin == bEnable)
	{
		return;
	}
	if (bEnable)
	{
		const bool bAllowSampleCompare = UUIForgeEditorSettings::IsBuiltInSampleProjectPath(ActiveUIProjectPath);
		if (ActiveProjectVariantName.IsEmpty() || !IsValid(PreviewTheme) || (IsDemoThemeAsset() && !bAllowSampleCompare))
		{
			return;
		}
		UUIForgeThemeDataAsset* DefaultTheme = ResolveMatchingDefaultTheme();
		if (!IsValid(DefaultTheme))
		{
			ShowStudioToast(LOCTEXT("NoDefaultThemeToCompare", "No matching Default theme found for this screen."), false);
			return;
		}
		if (bShowBeforeSnapshot)
		{
			ApplySnapshotComparison(false);
		}
		ResetPendingTransactions();
		SavedVariantThemeBeforeCompare = PreviewTheme;
		ActiveCompareDefaultTheme = DefaultTheme;
		bComparingDefaultSkin = true;
		// Non-destructive: PreviewTheme stays pinned to the variant; ONLY the live display swaps!
		ApplyLivePreviewThemeOnly(ActiveCompareDefaultTheme);
		RebuildWidgetTreeList();
		RebuildSelectedElementInspector();
	}
	else
	{
		ExitCompareDefaultSkinIfActive(true);
	}
}

void SUIForgeThemePreviewTab::ExitCompareDefaultSkinIfActive(bool bRestoreLiveDisplay)
{
	if (!bComparingDefaultSkin && !IsValid(SavedVariantThemeBeforeCompare) && !IsValid(ActiveCompareDefaultTheme))
	{
		return;
	}
	UUIForgeThemeDataAsset* RestoreTheme = IsValid(SavedVariantThemeBeforeCompare) ? SavedVariantThemeBeforeCompare.Get() : PreviewTheme.Get();
	bComparingDefaultSkin = false;
	SavedVariantThemeBeforeCompare = nullptr;
	ActiveCompareDefaultTheme = nullptr;

	if (bRestoreLiveDisplay && SUIForgeStudioPrivate::IsSafeObjects() && IsValid(PreviewWidget))
	{
		ApplyLivePreviewThemeOnly(RestoreTheme);
		RebuildWidgetTreeList();
		RebuildSelectedElementInspector();
	}
}

void SUIForgeThemePreviewTab::OpenDuplicateVariantModal(const FString& ProjectRootPath)
{
	if (!FSlateApplication::IsInitialized() || ProjectRootPath.IsEmpty() || !SUIForgeStudioPrivate::IsSafeObjects()) { return; }
	FString NormRoot = ProjectRootPath;
	while (NormRoot.EndsWith(TEXT("/"))) { NormRoot.LeftChopInline(1); }
	if (!UUIForgeEditorSettings::IsValidProjectFolderPath(NormRoot))
	{
		ShowStudioToast(LOCTEXT("DupVarBadProjRoot", "Invalid project root path."), false);
		return;
	}

	if (TSharedPtr<SWindow> Prev = ActiveDuplicateVariantModalWindow.Pin())
	{
		Prev->RequestDestroyWindow();
	}
	ActiveDuplicateVariantModalWindow.Reset();

	const FString ProjectName = FPaths::GetCleanFilename(NormRoot);
	const bool bCanSingleScreen = IsValid(PreviewTheme) && !IsDemoThemeAsset()
		&& PreviewTheme->GetPathName().StartsWith(NormRoot + TEXT("/"), ESearchCase::IgnoreCase);
	const FString ActiveScreenName = GetScreenDisplayLabel(ActiveMode);

	TSharedRef<FString> VarVal = MakeShared<FString>(TEXT("Winter"));
	TSharedRef<bool> bAllScreensScope = MakeShared<bool>(true);
	TSharedRef<bool> bOk = MakeShared<bool>(false);
	TSharedPtr<SEditableTextBox> VarBox;

	TSharedRef<SWindow> Win = SNew(SWindow)
		.Title(LOCTEXT("DupVarTitleV2", "Create New Event Skin"))
		.SizingRule(ESizingRule::Autosized)
		.SupportsMaximize(false)
		.SupportsMinimize(false)
		.IsTopmostWindow(true);
	TWeakPtr<SWindow> WeakWin = Win;
	ActiveDuplicateVariantModalWindow = Win;

	auto MakeScopeOption = [bAllScreensScope](bool bThisIsAll, const FText& TitleText, const FText& SubText, bool bEnabled) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&FUIForgeStyle::GhostButtonStyle())
			.ContentPadding(FMargin(0.0f))
			.IsEnabled(bEnabled)
			.OnClicked_Lambda([bAllScreensScope, bThisIsAll]()
			{
				*bAllScreensScope = bThisIsAll;
				return FReply::Handled();
			})
			[
				SNew(SBorder)
				.BorderImage(FUIForgeStyle::DarkWellBrush())
				.BorderBackgroundColor_Lambda([bAllScreensScope, bThisIsAll]()
				{
					return FSlateColor((*bAllScreensScope == bThisIsAll)
						? (FUIForgeStyle::AccentAmber() * FLinearColor(1, 1, 1, 0.25f))
						: FUIForgeStyle::BorderSteel() * FLinearColor(1, 1, 1, 0.2f));
				})
				.Padding(FMargin(10.0f, 7.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
					[
						SNew(STextBlock)
						.Text_Lambda([bAllScreensScope, bThisIsAll]() { return (*bAllScreensScope == bThisIsAll) ? FText::FromString(TEXT("◉")) : FText::FromString(TEXT("○")); })
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
						.ColorAndOpacity_Lambda([bAllScreensScope, bThisIsAll]() { return FSlateColor((*bAllScreensScope == bThisIsAll) ? FUIForgeStyle::AccentAmber() : FUIForgeStyle::TextMuted()); })
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(TitleText)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 1, 0, 0)
						[
							SNew(STextBlock)
							.Text(SubText)
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
							.AutoWrapText(true)
						]
					]
				]
			];
	};

	Win->SetContent(
		SNew(SBorder)
		.BorderImage(FUIForgeStyle::CardBrush())
		.Padding(FMargin(18.0f))
		[
			SNew(SBox).WidthOverride(430.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("DupVarHdrV2", "CREATE NEW EVENT SKIN"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("DupVarNameLbl", "Event / Skin Name (e.g. Winter, Halloween, Void):"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
				[
					SAssignNew(VarBox, SEditableTextBox)
					.Text(FText::FromString(*VarVal))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
					.OnTextChanged_Lambda([VarVal](const FText& NewText) { *VarVal = NewText.ToString(); })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("DupVarScopeLbl", "Scope:"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)
				[
					MakeScopeOption(
						true,
						FText::Format(LOCTEXT("ScopeAllTitle", "All screens in {0} (Recommended — 1-click swap)"), FText::FromString(ProjectName)),
						LOCTEXT("ScopeAllSub", "Duplicates every Default Theme Data Asset into /Variants/<Name>/."),
						true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
				[
					MakeScopeOption(
						false,
						FText::Format(LOCTEXT("ScopeOneTitle", "Only this screen ({0})"), FText::FromString(ActiveScreenName)),
						bCanSingleScreen
							? LOCTEXT("ScopeOneSubOK", "Duplicates only the active theme into /Variants/<Name>/.")
							: LOCTEXT("ScopeOneSubDis", "Open a project /Game/ theme to duplicate a single screen."),
						bCanSingleScreen)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
				[
					SNew(SBorder)
					.BorderImage(FUIForgeStyle::DarkWellBrush())
					.Padding(FMargin(10.0f, 7.0f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 2)
						[
							SNew(STextBlock)
							.Text_Lambda([VarVal]()
							{
								const FString Clean = FUIForgePresetCatalog::SanitizeSafePackageName(*VarVal, TEXT("Event"));
								return FText::FromString(FString::Printf(TEXT("• Clones colors, sprites, fonts & FX into /Variants/%s/"), *Clean));
							})
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(LOCTEXT("DupVarBullet2", "• Blueprint layout stays shared — Default skin stays untouched"))
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("VarCancel", "Cancel"),
							FUIForgeStyle::DefaultButtonStyle(),
							FUIForgeStyle::TextPrimary(),
							FOnClicked::CreateLambda([WeakWin]()
							{
								if (auto W = WeakWin.Pin()) { W->RequestDestroyWindow(); }
								return FReply::Handled();
							}),
							true, FMargin(12, 5), 9)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("VarCreateSwitch", "Create & Switch ->"),
							FUIForgeStyle::AmberButtonStyle(),
							FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateLambda([bOk, WeakWin, VarVal, WeakVB = TWeakPtr<SEditableTextBox>(VarBox)]()
							{
								if (auto VB = WeakVB.Pin()) { *VarVal = VB->GetText().ToString(); }
								*bOk = true;
								if (auto W = WeakWin.Pin()) { W->RequestDestroyWindow(); }
								return FReply::Handled();
							}),
							TAttribute<bool>::CreateLambda([VarVal, WeakVB = TWeakPtr<SEditableTextBox>(VarBox)]()
							{
								const FString Raw = WeakVB.IsValid() ? WeakVB.Pin()->GetText().ToString() : *VarVal;
								const FString Clean = FUIForgePresetCatalog::SanitizeSafePackageName(Raw, TEXT(""));
								return !Clean.IsEmpty() && !FUIForgePresetCatalog::IsWindowsReservedName(Clean);
							}),
							FMargin(14, 5), 9)
					]
				]
			]
		]);

	FSlateApplication::Get().AddModalWindow(Win, SharedThis(this));
	ActiveDuplicateVariantModalWindow.Reset();
	if (!*bOk || !SUIForgeStudioPrivate::IsSafeObjects()) { return; }

	const FString SafeVariant = FUIForgePresetCatalog::SanitizeSafePackageName(*VarVal, TEXT(""));
	const FString TargetVarFolder = NormRoot / TEXT("Variants") / SafeVariant;
	if (SafeVariant.IsEmpty() || FUIForgePresetCatalog::IsWindowsReservedName(SafeVariant) || !UUIForgeEditorSettings::IsValidProjectFolderPath(TargetVarFolder))
	{
		ShowStudioToast(LOCTEXT("DupVarInvalidName", "Invalid event skin name. Use letters, numbers, or underscores."), false);
		return;
	}

	ExitCompareDefaultSkinIfActive(false);

	if (*bAllScreensScope)
	{
		int32 CopiedCount = 0;
		FString VarFolder, Err;
		if (FUIForgePresetCatalog::DuplicateProjectAsVariant(NormRoot, SafeVariant, CopiedCount, VarFolder, Err))
		{
			ActiveUIProjectPath = NormRoot;
			SelectProjectVariant(SafeVariant);
			if (CopiedCount == 0)
			{
				ShowStudioToast(FText::Format(LOCTEXT("DupVarZeroSwitch", "Switched to existing '{0}' skin (0 new themes overwritten)."), FText::FromString(SafeVariant)), false);
			}
			else
			{
				ShowStudioToast(FText::Format(LOCTEXT("DupVarOK", "Created & switched to '{0}' skin ({1} theme(s) cloned)."), FText::FromString(SafeVariant), FText::AsNumber(CopiedCount)), true);
			}
		}
		else
		{
			ShowStudioToast(FText::FromString(Err), false);
		}
	}
	else if (bCanSingleScreen)
	{
		const FString AssetName = PreviewTheme->GetName();
		const FString TargetPkg = TargetVarFolder / AssetName;
		const FString TargetObj = TargetPkg + TEXT(".") + AssetName;
		UUIForgeThemeDataAsset* ResultTheme = nullptr;
		if (FPackageName::DoesPackageExist(TargetPkg))
		{
			ResultTheme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *TargetObj);
			if (IsValid(ResultTheme))
			{
				ActiveUIProjectPath = NormRoot;
				ActiveProjectVariantName = SafeVariant;
				SetTheme(ResultTheme);
				RebuildThemesPanel();
				ShowStudioToast(FText::Format(LOCTEXT("SingleVarExists", "Skin '{0}/{1}' already exists — switched without overwriting."), FText::FromString(SafeVariant), FText::FromString(AssetName)), false);
			}
			else
			{
				ShowStudioToast(LOCTEXT("SingleVarLoadFail", "Variant package exists but failed to load."), false);
			}
		}
		else
		{
			IAssetTools& AssetTools = FAssetToolsModule::GetModule().Get();
			if (UObject* Dup = AssetTools.DuplicateAsset(AssetName, TargetVarFolder, PreviewTheme))
			{
				Dup->MarkPackageDirty();
				ResultTheme = Cast<UUIForgeThemeDataAsset>(Dup);
			}
			if (IsValid(ResultTheme))
			{
				ActiveUIProjectPath = NormRoot;
				ActiveProjectVariantName = SafeVariant;
				SetTheme(ResultTheme);
				RebuildThemesPanel();
				ShowStudioToast(FText::Format(LOCTEXT("SingleVarOK", "Created & switched to '{0}' skin for {1}."), FText::FromString(SafeVariant), FText::FromString(AssetName)), true);
			}
			else
			{
				ShowStudioToast(LOCTEXT("SingleVarCreateFail", "Failed to duplicate theme asset into Variants folder."), false);
			}
		}
	}
}

void SUIForgeThemePreviewTab::SelectUIProject(const FString& ProjectRootPath)
{
	ExitCompareDefaultSkinIfActive(true);
	ActiveUIProjectPath = ProjectRootPath;
	ActiveProjectVariantName.Reset();
	if (SUIForgeStudioPrivate::IsSafeObjects() && UUIForgeEditorSettings::IsValidProjectFolderPath(ActiveUIProjectPath))
	{
		if (UUIForgeEditorSettings* Settings = GetMutableDefault<UUIForgeEditorSettings>())
		{
			Settings->ActiveUIProjectPath = ActiveUIProjectPath;
			Settings->SaveConfig();
		}
	}
	RefreshHasMatchingDefaultTheme();
	RebuildThemesPanel();
}

void SUIForgeThemePreviewTab::SelectProjectVariant(const FString& VariantName)
{
	if (ActiveUIProjectPath.IsEmpty()) { return; }
	ActiveProjectVariantName = VariantName;

	TArray<FString> ThemePaths;
	FUIForgePresetCatalog::ListProjectThemes(ActiveUIProjectPath, ActiveProjectVariantName, ThemePaths);
	bool bLoadedTheme = false;
	if (ThemePaths.Num() > 0 && SUIForgeStudioPrivate::IsSafeObjects())
	{
		// Prefer matching active theme name if present inside this variant pack.
		FString ChosenPath = ThemePaths[0];
		if (IsValid(PreviewTheme))
		{
			const FString CurName = PreviewTheme->GetName();
			for (const FString& TP : ThemePaths)
			{
				if (FSoftObjectPath(TP).GetAssetName() == CurName)
				{
					ChosenPath = TP;
					break;
				}
			}
		}
		if (UUIForgeThemeDataAsset* Loaded = LoadObject<UUIForgeThemeDataAsset>(nullptr, *ChosenPath))
		{
			SetTheme(Loaded);
			bLoadedTheme = true;
			ShowStudioToast(FText::Format(LOCTEXT("SwappedVariantOK", "Swapped to {0} theme: {1}"),
				FText::FromString(ActiveProjectVariantName.IsEmpty() ? TEXT("Default") : ActiveProjectVariantName),
				FText::FromString(Loaded->GetName())), true);
		}
	}
	if (!bLoadedTheme)
	{
		ExitCompareDefaultSkinIfActive(true);
	}
	RefreshHasMatchingDefaultTheme();
	if (!bLoadedTheme || ActiveDrawer != EUIForgeDrawerTab::Themes)
	{
		RebuildThemesPanel();
	}
}

void SUIForgeThemePreviewTab::SyncScreenPickerWithActiveScreen()
{
	if (!IsValid(CustomWidgetBlueprint))
	{
		if (CustomScreenPickerOption.IsValid())
		{
			ScreenPickerOptions.Remove(CustomScreenPickerOption);
			CustomScreenPickerOption.Reset();
		}
		const FString DisplayLabel = GetScreenDisplayLabel(ActiveMode);
		for (const TSharedPtr<FString>& Opt : ScreenPickerOptions)
		{
			if (Opt.IsValid() && Opt->Equals(DisplayLabel, ESearchCase::IgnoreCase))
			{
				SelectedScreenPickerOption = Opt;
				break;
			}
		}
	}
	else
	{
		const FString WBPName = CustomWidgetBlueprint->GetName();
		if (CustomScreenPickerOption.IsValid())
		{
			*CustomScreenPickerOption = WBPName;
		}
		else
		{
			CustomScreenPickerOption = MakeShared<FString>(WBPName);
			ScreenPickerOptions.Insert(CustomScreenPickerOption, 0);
		}
		SelectedScreenPickerOption = CustomScreenPickerOption;
	}

	if (ScreenPickerComboBox.IsValid())
	{
		ScreenPickerComboBox->RefreshOptions();
		if (SelectedScreenPickerOption.IsValid())
		{
			ScreenPickerComboBox->SetSelectedItem(SelectedScreenPickerOption);
		}
	}
}

void SUIForgeThemePreviewTab::SwitchLeftDrawerTab(int32 TabIndex)
{
	switch (TabIndex)
	{
	case 0: SetActiveDrawer(EUIForgeDrawerTab::Themes); break;    // PROJECTS
	case 1: SetActiveDrawer(EUIForgeDrawerTab::Elements); break;  // ELEMENTS
	case 2: SetActiveDrawer(EUIForgeDrawerTab::Materials); break; // ASSETS
	case 3: SetActiveDrawer(EUIForgeDrawerTab::Presets); break;   // PRESETS
	case 4: SetActiveDrawer(EUIForgeDrawerTab::AI); break;        // AI
	default: break;
	}
}

bool SUIForgeThemePreviewTab::WouldCreateScreenCycle(const FString& ProjectRootPath, const FString& ChildWBPPath, const FString& CandidateParentWBPPath) const
{
	if (ChildWBPPath.IsEmpty() || CandidateParentWBPPath.IsEmpty())
	{
		return false;
	}
	if (ChildWBPPath.Equals(CandidateParentWBPPath, ESearchCase::IgnoreCase))
	{
		return true;
	}
	if (!SUIForgeStudioPrivate::IsSafeObjects())
	{
		return false;
	}
	const UUIForgeEditorSettings* Settings = GetDefault<UUIForgeEditorSettings>();
	if (!Settings)
	{
		return false;
	}

	FString NormProjectRoot = ProjectRootPath;
	while (NormProjectRoot.EndsWith(TEXT("/"))) { NormProjectRoot.LeftChopInline(1); }

	FString Current = CandidateParentWBPPath;
	for (int32 Step = 0; Step < 32; ++Step)
	{
		FString NextParent;
		for (const FUIForgeScreenHierarchyEntry& Entry : Settings->ScreenHierarchy)
		{
			FString EntryRoot = Entry.ProjectRootPath;
			while (EntryRoot.EndsWith(TEXT("/"))) { EntryRoot.LeftChopInline(1); }
			if (EntryRoot.Equals(NormProjectRoot, ESearchCase::IgnoreCase)
				&& Entry.ChildWBPPath.Equals(Current, ESearchCase::IgnoreCase))
			{
				NextParent = Entry.ParentWBPPath;
				break;
			}
		}
		if (NextParent.IsEmpty())
		{
			return false;
		}
		if (NextParent.Equals(ChildWBPPath, ESearchCase::IgnoreCase))
		{
			return true;
		}
		Current = NextParent;
	}
	// Exceeded maximum safe nesting depth
	return true;
}

void SUIForgeThemePreviewTab::SetScreenHierarchyLink(const FString& ProjectRootPath, const FString& ChildWBPPath, const FString& ParentWBPPath, const FString& LinkLabel)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects())
	{
		return;
	}
	FString NormProjectRoot = ProjectRootPath;
	while (NormProjectRoot.EndsWith(TEXT("/"))) { NormProjectRoot.LeftChopInline(1); }

	if (!UUIForgeEditorSettings::IsValidProjectFolderPath(NormProjectRoot)
		|| !UUIForgeEditorSettings::IsValidSessionGameObjectPath(ChildWBPPath))
	{
		ShowStudioToast(LOCTEXT("ScreenLinkBadPath", "Invalid project or child screen path."), false);
		return;
	}

	UUIForgeEditorSettings* Settings = GetMutableDefault<UUIForgeEditorSettings>();
	if (!Settings)
	{
		return;
	}

	// Empty ParentWBPPath unlinks the child (promotes back to top-level screen).
	if (ParentWBPPath.IsEmpty())
	{
		const int32 Removed = Settings->ScreenHierarchy.RemoveAll([&](const FUIForgeScreenHierarchyEntry& Entry)
		{
			FString EntryRoot = Entry.ProjectRootPath;
			while (EntryRoot.EndsWith(TEXT("/"))) { EntryRoot.LeftChopInline(1); }
			return EntryRoot.Equals(NormProjectRoot, ESearchCase::IgnoreCase)
				&& Entry.ChildWBPPath.Equals(ChildWBPPath, ESearchCase::IgnoreCase);
		});
		if (Removed > 0)
		{
			Settings->SaveConfig();
			ShowStudioToast(LOCTEXT("ScreenUnlinkedOK", "Screen unlinked and promoted to top-level."), true);
		}
		RebuildThemesPanel();
		return;
	}

	if (!UUIForgeEditorSettings::IsValidSessionGameObjectPath(ParentWBPPath))
	{
		ShowStudioToast(LOCTEXT("ScreenLinkBadParentPath", "Invalid parent screen path."), false);
		return;
	}
	const FString RequiredPrefix = NormProjectRoot + TEXT("/");
	if (!ChildWBPPath.StartsWith(RequiredPrefix, ESearchCase::IgnoreCase)
		|| !ParentWBPPath.StartsWith(RequiredPrefix, ESearchCase::IgnoreCase))
	{
		ShowStudioToast(LOCTEXT("ScreenLinkOutOfProject", "Cannot link screens outside the active project folder."), false);
		return;
	}
	if (WouldCreateScreenCycle(NormProjectRoot, ChildWBPPath, ParentWBPPath))
	{
		ShowStudioToast(LOCTEXT("ScreenLinkCycleWarn", "Cannot link screen: that would create a circular hierarchy."), false);
		return;
	}

	FString CleanLabel = LinkLabel;
	CleanLabel.ReplaceInline(TEXT("\r"), TEXT(""));
	CleanLabel.ReplaceInline(TEXT("\n"), TEXT(""));
	CleanLabel.TrimStartAndEndInline();
	if (CleanLabel.IsEmpty()) { CleanLabel = TEXT("Popup"); }
	CleanLabel = CleanLabel.Left(24);

	// Prune empty or duplicate entries and enforce a safe max count of 512 entries.
	TSet<FString> SeenKeys;
	for (int32 i = Settings->ScreenHierarchy.Num() - 1; i >= 0; --i)
	{
		FUIForgeScreenHierarchyEntry& E = Settings->ScreenHierarchy[i];
		while (E.ProjectRootPath.EndsWith(TEXT("/"))) { E.ProjectRootPath.LeftChopInline(1); }
		if (E.ProjectRootPath.IsEmpty() || E.ChildWBPPath.IsEmpty() || E.ParentWBPPath.IsEmpty())
		{
			Settings->ScreenHierarchy.RemoveAt(i);
			continue;
		}
		const FString Key = E.ProjectRootPath.ToLower() + TEXT("|") + E.ChildWBPPath.ToLower();
		if (SeenKeys.Contains(Key))
		{
			Settings->ScreenHierarchy.RemoveAt(i);
			continue;
		}
		SeenKeys.Add(Key);
	}

	bool bUpdated = false;
	for (FUIForgeScreenHierarchyEntry& Entry : Settings->ScreenHierarchy)
	{
		if (Entry.ProjectRootPath.Equals(NormProjectRoot, ESearchCase::IgnoreCase)
			&& Entry.ChildWBPPath.Equals(ChildWBPPath, ESearchCase::IgnoreCase))
		{
			Entry.ProjectRootPath = NormProjectRoot;
			Entry.ParentWBPPath = ParentWBPPath;
			Entry.LinkLabel = CleanLabel;
			bUpdated = true;
			break;
		}
	}
	if (!bUpdated)
	{
		constexpr int32 MaxHierarchyEntries = 512;
		if (Settings->ScreenHierarchy.Num() >= MaxHierarchyEntries)
		{
			ShowStudioToast(LOCTEXT("ScreenLinkCapReached", "Screen hierarchy limit (512 entries) reached. Unlink unused screens first."), false);
			return;
		}
		FUIForgeScreenHierarchyEntry NewEntry;
		NewEntry.ProjectRootPath = NormProjectRoot;
		NewEntry.ChildWBPPath = ChildWBPPath;
		NewEntry.ParentWBPPath = ParentWBPPath;
		NewEntry.LinkLabel = CleanLabel;
		Settings->ScreenHierarchy.Add(MoveTemp(NewEntry));
	}
	Settings->SaveConfig();
	RebuildThemesPanel();
	ShowStudioToast(FText::Format(
		LOCTEXT("ScreenLinkedOK", "Linked {0} under {1} ({2})."),
		FText::FromString(FSoftObjectPath(ChildWBPPath).GetAssetName()),
		FText::FromString(FSoftObjectPath(ParentWBPPath).GetAssetName()),
		FText::FromString(CleanLabel)), true);
}

void SUIForgeThemePreviewTab::OpenLinkScreenChildModal(const FString& ProjectRootPath, const FString& ParentWBPPath)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	if (!UUIForgeEditorSettings::IsValidProjectFolderPath(ProjectRootPath)
		|| !UUIForgeEditorSettings::IsValidSessionGameObjectPath(ParentWBPPath))
	{
		ShowStudioToast(LOCTEXT("LinkModalBadPath", "Invalid project or parent screen path."), false);
		return;
	}

	if (TSharedPtr<SWindow> ExistingWin = ActiveLinkScreenModalWindow.Pin())
	{
		ExistingWin->RequestDestroyWindow();
		ActiveLinkScreenModalWindow.Reset();
	}

	TArray<FUIForgeProjectInfo> Projects;
	FUIForgePresetCatalog::ListUIProjects(Projects);
	TArray<FString> ProjectScreens;
	for (const FUIForgeProjectInfo& Proj : Projects)
	{
		if (Proj.RootPath.Equals(ProjectRootPath, ESearchCase::IgnoreCase))
		{
			ProjectScreens = Proj.ScreenWBPs;
			break;
		}
	}

	// Shared option arrays so SComboBox OptionsSource pointers remain valid for the entire modal lifetime.
	TSharedRef<TArray<TSharedPtr<FString>>> CandidateLabels = MakeShared<TArray<TSharedPtr<FString>>>();
	TSharedRef<TMap<FString, FString>> LabelToPath = MakeShared<TMap<FString, FString>>();
	for (const FString& WBPObjPath : ProjectScreens)
	{
		if (WBPObjPath.Equals(ParentWBPPath, ESearchCase::IgnoreCase)) { continue; }
		if (WouldCreateScreenCycle(ProjectRootPath, WBPObjPath, ParentWBPPath)) { continue; }
		const FString AssetName = FSoftObjectPath(WBPObjPath).GetAssetName();
		FString DisplayLabel = AssetName;
		int32 Suffix = 2;
		while (LabelToPath->Contains(DisplayLabel))
		{
			DisplayLabel = FString::Printf(TEXT("%s (%d)"), *AssetName, Suffix++);
		}
		LabelToPath->Add(DisplayLabel, WBPObjPath);
		CandidateLabels->Add(MakeShared<FString>(DisplayLabel));
	}

	TSharedRef<TArray<TSharedPtr<FString>>> TagOptions = MakeShared<TArray<TSharedPtr<FString>>>();
	TagOptions->Add(MakeShared<FString>(TEXT("Tooltip")));
	TagOptions->Add(MakeShared<FString>(TEXT("Popup")));
	TagOptions->Add(MakeShared<FString>(TEXT("Modal")));
	TagOptions->Add(MakeShared<FString>(TEXT("Sub-Screen")));

	TSharedRef<TSharedPtr<FString>> SelectedChildLabel = MakeShared<TSharedPtr<FString>>(
		CandidateLabels->Num() > 0 ? (*CandidateLabels)[0] : TSharedPtr<FString>());
	TSharedRef<TSharedPtr<FString>> SelectedTag = MakeShared<TSharedPtr<FString>>((*TagOptions)[1]); // Default "Popup"

	const FString ParentAssetName = FSoftObjectPath(ParentWBPPath).GetAssetName();
	TSharedRef<SWindow> DialogWindow = SNew(SWindow)
		.Title(FText::Format(LOCTEXT("LinkScreenWinTitle", "Nest Child Screen Under {0}"), FText::FromString(ParentAssetName)))
		.SizingRule(ESizingRule::Autosized)
		.SupportsMaximize(false)
		.SupportsMinimize(false)
		.IsTopmostWindow(true);

	ActiveLinkScreenModalWindow = DialogWindow;
	TWeakPtr<SWindow> WeakDialog = DialogWindow;
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	DialogWindow->SetOnWindowClosed(FOnWindowClosed::CreateLambda([WeakSelf](const TSharedRef<SWindow>&)
	{
		if (auto S = WeakSelf.Pin())
		{
			S->ActiveLinkScreenModalWindow.Reset();
		}
	}));
	const bool bHasCandidates = (CandidateLabels->Num() > 0);

	DialogWindow->SetContent(
		SNew(SBorder)
		.BorderImage(FUIForgeStyle::CardBrush())
		.ForegroundColor(FSlateColor(FUIForgeStyle::TextPrimary()))
		.Padding(FMargin(18.0f))
		[
			SNew(SBox).WidthOverride(420.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
				[
					SNew(STextBlock)
					.Text(FText::Format(LOCTEXT("LinkScreenDesc", "Organize popups, tooltips, modals, or sub-screens underneath '{0}' in the PROJECTS tab."), FText::FromString(ParentAssetName)))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					.AutoWrapText(true)
				]
				// Tag Dropdown
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("LinkTagLbl", "Child Type Label"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
				[
					SNew(SBox).MinDesiredHeight(28.0f)
					[
						SNew(SComboBox<TSharedPtr<FString>>)
						.OptionsSource(&TagOptions.Get())
						.InitiallySelectedItem(*SelectedTag)
						.OnGenerateWidget_Lambda([TagOptions](TSharedPtr<FString> Item) -> TSharedRef<SWidget>
						{
							return SNew(SBox).Padding(FMargin(6, 4))
							[
								SNew(STextBlock)
								.Text(FText::FromString(Item.IsValid() ? *Item : TEXT("")))
								.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
								.ColorAndOpacity(FSlateColor(FAppStyle::Get().GetSlateColor("Colors.Foreground")))
							];
						})
						.OnSelectionChanged_Lambda([SelectedTag, TagOptions](TSharedPtr<FString> Item, ESelectInfo::Type)
						{
							if (Item.IsValid()) { *SelectedTag = Item; }
						})
						.Content()
						[
							SNew(STextBlock)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
							.ColorAndOpacity(FSlateColor(FAppStyle::Get().GetSlateColor("Colors.Foreground")))
							.Text_Lambda([SelectedTag]() { return FText::FromString(SelectedTag->IsValid() ? **SelectedTag : TEXT("Popup")); })
						]
					]
				]
				// Option 1: Link Existing Screen
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("LinkExistingHdr", "Option A: Link Existing Project Screen"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentCyan()))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
				[
					bHasCandidates
						? StaticCastSharedRef<SWidget>(
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 6, 0)
							[
								SNew(SBox).MinDesiredHeight(28.0f)
								[
									SNew(SComboBox<TSharedPtr<FString>>)
									.OptionsSource(&CandidateLabels.Get())
									.InitiallySelectedItem(*SelectedChildLabel)
									.OnGenerateWidget_Lambda([CandidateLabels](TSharedPtr<FString> Item) -> TSharedRef<SWidget>
									{
										return SNew(SBox).Padding(FMargin(6, 4))
										[
											SNew(STextBlock)
											.Text(FText::FromString(Item.IsValid() ? *Item : TEXT("")))
											.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
											.ColorAndOpacity(FSlateColor(FAppStyle::Get().GetSlateColor("Colors.Foreground")))
										];
									})
									.OnSelectionChanged_Lambda([SelectedChildLabel, CandidateLabels](TSharedPtr<FString> Item, ESelectInfo::Type)
									{
										if (Item.IsValid()) { *SelectedChildLabel = Item; }
									})
									.Content()
									[
										SNew(STextBlock)
										.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
										.ColorAndOpacity(FSlateColor(FAppStyle::Get().GetSlateColor("Colors.Foreground")))
										.Text_Lambda([SelectedChildLabel]() { return FText::FromString(SelectedChildLabel->IsValid() ? **SelectedChildLabel : TEXT("Select screen...")); })
									]
								]
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								FUIForgeStyle::MakeActionButton(
									LOCTEXT("DoLinkExistingBtn", "Link"),
									FUIForgeStyle::CyanButtonStyle(),
									FUIForgeStyle::TextOnAccent(),
									FOnClicked::CreateLambda([WeakSelf, WeakDialog, ProjectRootPath, ParentWBPPath, SelectedChildLabel, SelectedTag, LabelToPath]()
									{
										if (auto S = WeakSelf.Pin())
										{
											if (SelectedChildLabel->IsValid())
											{
												if (const FString* FoundPath = LabelToPath->Find(**SelectedChildLabel))
												{
													const FString Tag = SelectedTag->IsValid() ? **SelectedTag : TEXT("Popup");
													S->SetScreenHierarchyLink(ProjectRootPath, *FoundPath, ParentWBPPath, Tag);
												}
											}
										}
										if (auto W = WeakDialog.Pin()) { W->RequestDestroyWindow(); }
										return FReply::Handled();
									}),
									true, FMargin(14, 5), 9)
							])
						: StaticCastSharedRef<SWidget>(
							SNew(STextBlock)
							.Text(LOCTEXT("NoLinkCandidates", "No other eligible screens in this project yet. Create a new popup or tooltip below."))
							.Font(FCoreStyle::GetDefaultFontStyle("Italic", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
							.AutoWrapText(true))
				]
				// Option 2: Create New Popup / Tooltip under parent
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 14)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("LinkCreateNewHdr", "Option B: Create a New Child Screen"))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("NewChildPopupBtn", "+ New Popup/Tooltip..."),
							FUIForgeStyle::GreenButtonStyle(),
							FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateLambda([WeakSelf, WeakDialog, ProjectRootPath, ParentWBPPath, SelectedTag]()
							{
								const FString ChosenTag = SelectedTag->IsValid() ? **SelectedTag : TEXT("Popup");
								if (auto W = WeakDialog.Pin()) { W->RequestDestroyWindow(); }
								if (auto S = WeakSelf.Pin())
								{
									const FString SuggestedName = ChosenTag.Equals(TEXT("Tooltip"), ESearchCase::IgnoreCase)
										? TEXT("MyTooltip")
										: (ChosenTag.Equals(TEXT("Modal"), ESearchCase::IgnoreCase) ? TEXT("MyModal") : TEXT("MyPopup"));
									S->OpenNewScreenWizardWithParent(ParentWBPPath, ChosenTag, SuggestedName, TEXT("Modal"), ProjectRootPath);
								}
								return FReply::Handled();
							}),
							true, FMargin(10, 5), 9)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
				[
					FUIForgeStyle::MakeActionButton(
						LOCTEXT("LinkModalClose", "Close"),
						FUIForgeStyle::DefaultButtonStyle(),
						FUIForgeStyle::TextPrimary(),
						FOnClicked::CreateLambda([WeakDialog]()
						{
							if (auto W = WeakDialog.Pin()) { W->RequestDestroyWindow(); }
							return FReply::Handled();
						}),
						true, FMargin(14, 5), 9)
				]
			]
		]);

	FSlateApplication::Get().AddModalWindow(DialogWindow, SharedThis(this));
	if (auto S = WeakSelf.Pin())
	{
		S->ActiveLinkScreenModalWindow.Reset();
	}
}

void SUIForgeThemePreviewTab::OpenProjectScreenAsset(const FString& WBPObjectPath, const FString& ProjectRootPath)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects())
	{
		return;
	}
	if (!UUIForgeEditorSettings::IsValidPreviewObjectPath(WBPObjectPath))
	{
		ShowStudioToast(LOCTEXT("OpenProjScreenBadPath", "Invalid screen asset path."), false);
		return;
	}

	const FString WBPPkgName = FPackageName::ObjectPathToPackageName(WBPObjectPath);
	TArray<FString> Segments;
	WBPPkgName.ParseIntoArray(Segments, TEXT("/"), true);
	for (const FString& Seg : Segments)
	{
		if (FUIForgePresetCatalog::IsWindowsReservedName(Seg))
		{
			ShowStudioToast(LOCTEXT("OpenProjScreenReserved", "Screen path contains a reserved Windows name."), false);
			return;
		}
	}

	UWidgetBlueprint* LoadedWBP = LoadObject<UWidgetBlueprint>(nullptr, *WBPObjectPath);
	if (!IsValid(LoadedWBP))
	{
		ShowStudioToast(FText::Format(LOCTEXT("OpenProjScreenLoadFail", "Failed to load screen: {0}"), FText::FromString(WBPObjectPath)), false);
		return;
	}

	// Derive suffix after "WBP_" to locate DA_UIF_Theme_<Suffix>.
	const FString WBPName = LoadedWBP->GetName();
	const FString Suffix = (WBPName.StartsWith(TEXT("WBP_")) && WBPName.Len() > 4) ? WBPName.Mid(4) : WBPName;
	const FString TargetThemeName = TEXT("DA_UIF_Theme_") + Suffix;

	UUIForgeThemeDataAsset* MatchedTheme = nullptr;
	auto TryFindThemeInList = [&TargetThemeName](const TArray<FString>& ThemePaths) -> FString
	{
		for (const FString& TP : ThemePaths)
		{
			if (FSoftObjectPath(TP).GetAssetName().Equals(TargetThemeName, ESearchCase::IgnoreCase))
			{
				return TP;
			}
		}
		return FString();
	};

	FString NormProjectRoot = ProjectRootPath;
	while (NormProjectRoot.EndsWith(TEXT("/")))
	{
		NormProjectRoot.LeftChopInline(1);
	}
	const bool bSwitchingProject = !NormProjectRoot.IsEmpty()
		&& UUIForgeEditorSettings::IsValidPreviewProjectRoot(NormProjectRoot)
		&& !NormProjectRoot.Equals(ActiveUIProjectPath, ESearchCase::IgnoreCase);

	FString MatchedThemePath;
	if (!NormProjectRoot.IsEmpty() && UUIForgeEditorSettings::IsValidPreviewProjectRoot(NormProjectRoot))
	{
		// Only honor ActiveProjectVariantName when staying inside the same project.
		if (!bSwitchingProject && !ActiveProjectVariantName.IsEmpty())
		{
			TArray<FString> VarThemes;
			FUIForgePresetCatalog::ListProjectThemes(NormProjectRoot, ActiveProjectVariantName, VarThemes);
			MatchedThemePath = TryFindThemeInList(VarThemes);
		}
		if (MatchedThemePath.IsEmpty())
		{
			TArray<FString> DefaultThemes;
			FUIForgePresetCatalog::ListProjectThemes(NormProjectRoot, FString(), DefaultThemes);
			MatchedThemePath = TryFindThemeInList(DefaultThemes);
		}
	}

	// Fallback: look right alongside the WBP asset.
	if (MatchedThemePath.IsEmpty())
	{
		const FString WBPFolder = FPackageName::GetLongPackagePath(WBPPkgName);
		const FString CandidatePkg = WBPFolder + TEXT("/") + TargetThemeName;
		const FString CandidateObj = CandidatePkg + TEXT(".") + TargetThemeName;
		if (UUIForgeEditorSettings::IsValidPreviewObjectPath(CandidateObj) && FPackageName::DoesPackageExist(CandidatePkg))
		{
			MatchedThemePath = CandidateObj;
		}
	}

	if (!MatchedThemePath.IsEmpty() && UUIForgeEditorSettings::IsValidPreviewObjectPath(MatchedThemePath))
	{
		MatchedTheme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *MatchedThemePath);
	}

	ExitCompareDefaultSkinIfActive(false);
	ResetPendingTransactions();
	CloseThemeSheetPreview();
	ClearBeforeToggleBackup();

	if (bSwitchingProject)
	{
		ActiveUIProjectPath = NormProjectRoot;
		ActiveProjectVariantName.Reset();
		if (UUIForgeEditorSettings::IsValidProjectFolderPath(ActiveUIProjectPath))
		{
			if (UUIForgeEditorSettings* Settings = GetMutableDefault<UUIForgeEditorSettings>())
			{
				Settings->ActiveUIProjectPath = ActiveUIProjectPath;
				Settings->SaveConfig();
			}
		}
	}

	CustomWidgetBlueprint = LoadedWBP;
	UClass* GenClass = Cast<UClass>(LoadedWBP->GeneratedClass);
	CustomWidgetClass = SUIForgeStudioPrivate::IsValidUserWidgetClass(GenClass) ? GenClass : nullptr;
	ActiveQuickThemeKey = NAME_None;
	SelectedElementName = NAME_None;
	ActivePreviewState = EUIForgePreviewState::Idle;

	if (IsValid(MatchedTheme))
	{
		PreviewTheme = MatchedTheme;
		SyncObservedThemeBinding(PreviewTheme);
		RefreshCachedThemeHeader(PreviewTheme);
	}

	SyncScreenPickerWithActiveScreen();
	RefreshHasMatchingDefaultTheme();
	RebuildPreviewWidget();
	CaptureSessionSnapshot();
	SelectFirstElementOfType(true, true, true);
	RebuildActiveDrawer();
	if (ActiveDrawer != EUIForgeDrawerTab::Themes)
	{
		RebuildThemesPanel();
	}
	PersistLastSessionPaths();

	if (IsValid(MatchedTheme))
	{
		ShowStudioToast(FText::Format(LOCTEXT("OpenProjScreenPairedOK", "Opened {0} + {1}"),
			FText::FromString(WBPName), FText::FromString(MatchedTheme->GetName())), true);
	}
	else
	{
		ShowStudioToast(FText::Format(LOCTEXT("OpenProjScreenOnlyOK", "Opened {0} (no matching {1} found; keeping current theme)."),
			FText::FromString(WBPName), FText::FromString(TargetThemeName)), true);
	}
}

bool SUIForgeThemePreviewTab::SaveCurrentScreenToProject(const FString& ProjectRootPath, FString& OutNewWBPPath, FString& OutNewThemePath, FString& OutError)
{
	OutNewWBPPath.Reset();
	OutNewThemePath.Reset();
	OutError.Reset();

	if (!SUIForgeStudioPrivate::IsSafeObjects())
	{
		OutError = TEXT("Editor objects are not ready yet.");
		return false;
	}

	FString NormRoot = ProjectRootPath;
	while (NormRoot.EndsWith(TEXT("/")))
	{
		NormRoot.LeftChopInline(1);
	}
	if (!UUIForgeEditorSettings::IsValidProjectFolderPath(NormRoot))
	{
		OutError = TEXT("Target project path must be a valid /Game/UI/<Project> folder with no '..' traversal or reserved names.");
		return false;
	}

	if (!IsValid(CustomWidgetBlueprint))
	{
		OutError = TEXT("No saved /Game/ Widget Blueprint is currently open. Built-in demo screens cannot be copied directly — use '+ New Screen' instead.");
		return false;
	}

	const UPackage* SrcWBPPkg = CustomWidgetBlueprint->GetOutermost();
	const FString SrcWBPPath = CustomWidgetBlueprint->GetPathName();
	if (!SrcWBPPkg || SrcWBPPkg == GetTransientPackage() || SrcWBPPkg->HasAnyFlags(RF_Transient)
		|| !SrcWBPPath.StartsWith(TEXT("/Game/"), ESearchCase::CaseSensitive)
		|| !UUIForgeEditorSettings::IsValidSessionGameObjectPath(SrcWBPPath))
	{
		OutError = TEXT("The active screen is read-only or transient. Use '+ New Screen' to create an editable screen in your project.");
		return false;
	}

	FString ScreensFolder, ThemesFolder;
	if (!FUIForgePresetCatalog::IsSafeUserPackageFolder(NormRoot + TEXT("/Screens"), ScreensFolder)
		|| !FUIForgePresetCatalog::IsSafeUserPackageFolder(NormRoot + TEXT("/Themes"), ThemesFolder))
	{
		OutError = TEXT("Destination Screens or Themes folder path is invalid.");
		return false;
	}

	// Ensure destination folders exist on disk before duplicating.
	FString ScreensDiskDir, ThemesDiskDir;
	if (!FPackageName::TryConvertLongPackageNameToFilename(ScreensFolder, ScreensDiskDir)
		|| !FPackageName::TryConvertLongPackageNameToFilename(ThemesFolder, ThemesDiskDir))
	{
		OutError = TEXT("Failed to convert destination package folders to disk paths.");
		return false;
	}
	if (!IFileManager::Get().MakeDirectory(*ScreensDiskDir, true)
		|| !IFileManager::Get().MakeDirectory(*ThemesDiskDir, true))
	{
		OutError = TEXT("Failed to create destination Screens or Themes directories on disk.");
		return false;
	}

	const FString SrcWBPName = CustomWidgetBlueprint->GetName();
	const FString RawSuffix = (SrcWBPName.StartsWith(TEXT("WBP_")) && SrcWBPName.Len() > 4) ? SrcWBPName.Mid(4) : SrcWBPName;
	const FString CleanSuffix = FUIForgePresetCatalog::SanitizeSafePackageName(RawSuffix, TEXT("Screen"));
	if (FUIForgePresetCatalog::IsWindowsReservedName(CleanSuffix))
	{
		OutError = TEXT("Screen name resolves to a reserved Windows filename.");
		return false;
	}

	// Pick a matched suffix so WBP_<Suffix> and DA_UIF_Theme_<Suffix> always auto-pair cleanly.
	FString MatchedSuffix;
	FString WBPUniquePkg, WBPUniqueName;
	FString ThemeUniquePkg, ThemeUniqueName;
	constexpr int32 MaxUniqueAttempts = 500;
	for (int32 Attempt = 0; Attempt <= MaxUniqueAttempts; ++Attempt)
	{
		const FString CandidateSuffix = (Attempt == 0)
			? CleanSuffix
			: FString::Printf(TEXT("%s_%d"), *CleanSuffix, Attempt);
		const FString CandWBPName = TEXT("WBP_") + CandidateSuffix;
		const FString CandThemeName = TEXT("DA_UIF_Theme_") + CandidateSuffix;
		const FString CandWBPPkg = ScreensFolder + TEXT("/") + CandWBPName;
		const FString CandThemePkg = ThemesFolder + TEXT("/") + CandThemeName;

		if (!FPackageName::DoesPackageExist(CandWBPPkg) && !FindPackage(nullptr, *CandWBPPkg)
			&& !FPackageName::DoesPackageExist(CandThemePkg) && !FindPackage(nullptr, *CandThemePkg))
		{
			MatchedSuffix = CandidateSuffix;
			WBPUniqueName = CandWBPName;
			WBPUniquePkg = CandWBPPkg;
			ThemeUniqueName = CandThemeName;
			ThemeUniquePkg = CandThemePkg;
			break;
		}
	}

	if (MatchedSuffix.IsEmpty()
		|| !FPackageName::IsValidLongPackageName(WBPUniquePkg)
		|| !FPackageName::IsValidLongPackageName(ThemeUniquePkg))
	{
		OutError = TEXT("Could not allocate a unique matched WBP + Theme name pair in the target project.");
		return false;
	}

	IAssetTools& AssetTools = FAssetToolsModule::GetModule().Get();

	// Create or duplicate companion theme FIRST (reject /Engine/ source themes).
	TStrongObjectPtr<UUIForgeThemeDataAsset> NewTheme;
	bool bCreatedFreshTheme = false;
	bool bCanDuplicatePreviewTheme = false;
	if (IsValid(PreviewTheme))
	{
		const UPackage* SrcThemePkg = PreviewTheme->GetOutermost();
		const FString SrcThemePath = PreviewTheme->GetPathName();
		if (SrcThemePkg && SrcThemePkg != GetTransientPackage() && !SrcThemePkg->HasAnyFlags(RF_Transient)
			&& (SrcThemePath.StartsWith(TEXT("/Game/"), ESearchCase::CaseSensitive)
				|| SrcThemePath.StartsWith(TEXT("/UIForgeStudio/"), ESearchCase::CaseSensitive)))
		{
			bCanDuplicatePreviewTheme = true;
		}
	}

	if (bCanDuplicatePreviewTheme)
	{
		NewTheme.Reset(Cast<UUIForgeThemeDataAsset>(AssetTools.DuplicateAsset(ThemeUniqueName, ThemesFolder, PreviewTheme)));
		if (!IsValid(NewTheme.Get()))
		{
			OutError = FString::Printf(TEXT("Failed to duplicate theme '%s' into '%s'."), *PreviewTheme->GetName(), *ThemesFolder);
			return false;
		}
	}
	else
	{
		UDataAssetFactory* ThemeFactory = NewObject<UDataAssetFactory>();
		if (!IsValid(ThemeFactory))
		{
			OutError = TEXT("Failed to allocate DataAsset factory for companion theme.");
			return false;
		}
		ThemeFactory->DataAssetClass = UUIForgeThemeDataAsset::StaticClass();
		NewTheme.Reset(Cast<UUIForgeThemeDataAsset>(AssetTools.CreateAsset(ThemeUniqueName, ThemesFolder, UUIForgeThemeDataAsset::StaticClass(), ThemeFactory)));
		if (!IsValid(NewTheme.Get()))
		{
			OutError = FString::Printf(TEXT("Failed to create companion theme '%s' in '%s'."), *ThemeUniqueName, *ThemesFolder);
			return false;
		}
		bCreatedFreshTheme = true;
	}

	TStrongObjectPtr<UWidgetBlueprint> NewWBP(Cast<UWidgetBlueprint>(AssetTools.DuplicateAsset(WBPUniqueName, ScreensFolder, CustomWidgetBlueprint)));
	if (!IsValid(NewWBP.Get()))
	{
		// Roll back the companion theme so zero orphan assets remain.
		if (IsValid(NewTheme.Get()))
		{
			UUIForgeThemeDataAsset* ThemeToDelete = NewTheme.Get();
			NewTheme.Reset();
			ObjectTools::DeleteSingleObject(ThemeToDelete, false);
		}
		OutError = FString::Printf(TEXT("Failed to duplicate '%s' into '%s'. Rolled back companion theme."), *SrcWBPName, *ScreensFolder);
		return false;
	}

	SUIForgeStudioPrivate::SyncMissingWidgetGuids(NewWBP.Get());
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(NewWBP.Get());
	FKismetEditorUtilities::CompileBlueprint(NewWBP.Get());

	if (!SUIForgeStudioPrivate::IsSafeObjects() || !IsValid(NewWBP.Get()) || !IsValid(NewTheme.Get()))
	{
		OutError = TEXT("Editor became unstable or copied assets became invalid during Blueprint compile.");
		return false;
	}

	if (bCreatedFreshTheme)
	{
		int32 TextCount = 0;
		SyncWidgetsIntoTheme(NewWBP->WidgetTree, NewTheme.Get(), TextCount);
	}

	NewTheme->MarkPackageDirty();
	NewWBP->MarkPackageDirty();

	bool bSavedOK = true;
	TArray<UPackage*> ToSave;
	if (UPackage* P1 = NewWBP->GetOutermost()) { ToSave.AddUnique(P1); }
	if (UPackage* P2 = NewTheme->GetOutermost()) { ToSave.AddUnique(P2); }
	if (ToSave.Num() > 0)
	{
		bSavedOK = UEditorLoadingAndSavingUtils::SavePackages(ToSave, true);
	}

	if (!SUIForgeStudioPrivate::IsSafeObjects() || !IsValid(NewWBP.Get()) || !IsValid(NewTheme.Get()))
	{
		OutError = TEXT("Copied assets became invalid after SavePackages.");
		return false;
	}

	// Switch workspace cleanly to the target project and newly duplicated copy.
	ResetPendingTransactions();
	CloseThemeSheetPreview();
	ClearBeforeToggleBackup();

	ActiveUIProjectPath = NormRoot;
	ActiveProjectVariantName.Reset();
	if (UUIForgeEditorSettings* Settings = GetMutableDefault<UUIForgeEditorSettings>())
	{
		Settings->ActiveUIProjectPath = ActiveUIProjectPath;
		Settings->SaveConfig();
	}

	CustomWidgetBlueprint = NewWBP.Get();
	UClass* GenClass = Cast<UClass>(NewWBP->GeneratedClass);
	CustomWidgetClass = SUIForgeStudioPrivate::IsValidUserWidgetClass(GenClass) ? GenClass : nullptr;
	PreviewTheme = NewTheme.Get();
	ActiveQuickThemeKey = NAME_None;
	SelectedElementName = NAME_None;
	ActivePreviewState = EUIForgePreviewState::Idle;

	SyncObservedThemeBinding(PreviewTheme);
	RefreshCachedThemeHeader(PreviewTheme);
	SyncScreenPickerWithActiveScreen();
	PersistLastSessionPaths();
	RebuildPreviewWidget();
	CaptureSessionSnapshot();
	SelectFirstElementOfType(true, true, true);
	RebuildActiveDrawer();
	if (ActiveDrawer != EUIForgeDrawerTab::Themes)
	{
		RebuildThemesPanel();
	}

	OutNewWBPPath = NewWBP->GetPathName();
	OutNewThemePath = NewTheme->GetPathName();
	if (!bSavedOK)
	{
		OutError = FString::Printf(TEXT("Created %s + %s in memory, but disk save was cancelled or failed."), *WBPUniqueName, *ThemeUniqueName);
	}
	return true;
}

void SUIForgeThemePreviewTab::OpenSaveScreenToProjectModal(const FString& PreselectedProjectRoot)
{
	if (!SUIForgeStudioPrivate::IsSafeObjects() || !FSlateApplication::IsInitialized())
	{
		return;
	}

	// Guard: built-in / transient preview screens cannot be duplicated directly.
	bool bHasSavedGameWBP = false;
	if (IsValid(CustomWidgetBlueprint))
	{
		const UPackage* WBPPkg = CustomWidgetBlueprint->GetOutermost();
		const FString WBPPath = CustomWidgetBlueprint->GetPathName();
		bHasSavedGameWBP = WBPPkg && WBPPkg != GetTransientPackage() && !WBPPkg->HasAnyFlags(RF_Transient)
			&& WBPPath.StartsWith(TEXT("/Game/"), ESearchCase::CaseSensitive)
			&& UUIForgeEditorSettings::IsValidSessionGameObjectPath(WBPPath);
	}

	if (!bHasSavedGameWBP)
	{
		TSharedRef<bool> bLaunchNewScreen = MakeShared<bool>(false);
		TSharedRef<SWindow> WarnWin = SNew(SWindow)
			.Title(LOCTEXT("SaveToProjWarnTitle", "Save Current Screen to Project"))
			.SizingRule(ESizingRule::Autosized)
			.SupportsMaximize(false)
			.SupportsMinimize(false)
			.IsTopmostWindow(true);
		TWeakPtr<SWindow> WeakWarnWin = WarnWin;

		WarnWin->SetContent(
			SNew(SBorder)
			.BorderImage(FUIForgeStyle::CardBrush())
			.ForegroundColor(FSlateColor(FUIForgeStyle::TextPrimary()))
			.Padding(FMargin(20.0f))
			[
				SNew(SBox).WidthOverride(420.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("SaveToProjNoWBPTitle", "Open a saved /Game/ screen first"))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentAmber()))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("SaveToProjNoWBPBody", "The active screen is a built-in demo or transient preview asset. Use '+ New Screen' to create an editable WBP_* + DA_UIF_Theme_* inside your project, or pick a saved /Game/ WBP_* first."))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
						.AutoWrapText(true)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("SaveToProjWarnClose", "Close"),
								FUIForgeStyle::DefaultButtonStyle(),
								FUIForgeStyle::TextPrimary(),
								FOnClicked::CreateLambda([WeakWarnWin]()
								{
									if (auto W = WeakWarnWin.Pin()) { W->RequestDestroyWindow(); }
									return FReply::Handled();
								}),
								true, FMargin(12, 5), 10)
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							FUIForgeStyle::MakeActionButton(
								LOCTEXT("SaveToProjWarnNewScreen", "+ New Screen"),
								FUIForgeStyle::GreenButtonStyle(),
								FUIForgeStyle::TextOnAccent(),
								FOnClicked::CreateLambda([bLaunchNewScreen, WeakWarnWin]()
								{
									*bLaunchNewScreen = true;
									if (auto W = WeakWarnWin.Pin()) { W->RequestDestroyWindow(); }
									return FReply::Handled();
								}),
								true, FMargin(14, 5), 10)
						]
					]
				]
			]);

		FSlateApplication::Get().AddModalWindow(WarnWin, SharedThis(this));
		if (*bLaunchNewScreen && SUIForgeStudioPrivate::IsSafeObjects())
		{
			HandleNewScreenClicked();
		}
		return;
	}

	TArray<FUIForgeProjectInfo> Projects;
	FUIForgePresetCatalog::ListUIProjects(Projects);

	const FString CreateNewOptionLabel = TEXT("(+) Create New Project…");
	TSharedRef<TArray<TSharedPtr<FString>>> ProjectOptions = MakeShared<TArray<TSharedPtr<FString>>>();
	TSharedRef<TMap<FString, FString>> OptionToRootMap = MakeShared<TMap<FString, FString>>();
	TSharedPtr<FString> InitialSelection;

	const FString PreferredRoot = !PreselectedProjectRoot.IsEmpty() ? PreselectedProjectRoot : ActiveUIProjectPath;
	for (const FUIForgeProjectInfo& Proj : Projects)
	{
		TSharedPtr<FString> Opt = MakeShared<FString>(Proj.Name);
		ProjectOptions->Add(Opt);
		OptionToRootMap->Add(Proj.Name, Proj.RootPath);
		if (!PreferredRoot.IsEmpty() && Proj.RootPath.Equals(PreferredRoot, ESearchCase::IgnoreCase))
		{
			InitialSelection = Opt;
		}
	}

	TSharedPtr<FString> CreateNewOpt = MakeShared<FString>(CreateNewOptionLabel);
	ProjectOptions->Add(CreateNewOpt);
	if (!InitialSelection.IsValid())
	{
		InitialSelection = (Projects.Num() > 0) ? (*ProjectOptions)[0] : CreateNewOpt;
	}

	TSharedRef<TSharedPtr<FString>> SelectedOption = MakeShared<TSharedPtr<FString>>(InitialSelection);
	TSharedRef<FString> NewProjNameVal = MakeShared<FString>(TEXT("MyGame"));
	TSharedRef<bool> bConfirmed = MakeShared<bool>(false);

	const FString ActiveWBPName = CustomWidgetBlueprint->GetName();
	const FString ActiveThemeLabel = IsValid(PreviewTheme) ? PreviewTheme->GetName() : TEXT("(new companion theme will be created)");

	TSharedRef<SWindow> Dialog = SNew(SWindow)
		.Title(LOCTEXT("SaveToProjTitle", "Save Current Screen to Project…"))
		.SizingRule(ESizingRule::Autosized)
		.SupportsMaximize(false)
		.SupportsMinimize(false)
		.IsTopmostWindow(true);

	TWeakPtr<SWindow> WeakDialog = Dialog;
	TSharedPtr<SEditableTextBox> NewProjNameBox;

	auto IsValidCreateNewName = [SelectedOption, NewProjNameVal, CreateNewOptionLabel]() -> bool
	{
		if (!SelectedOption->IsValid() || **SelectedOption != CreateNewOptionLabel)
		{
			return true;
		}
		const FString CleanProj = FUIForgePresetCatalog::SanitizeSafePackageName(*NewProjNameVal, TEXT(""));
		return !CleanProj.IsEmpty() && !FUIForgePresetCatalog::IsWindowsReservedName(CleanProj);
	};

	Dialog->SetContent(
		SNew(SBorder)
		.BorderImage(FUIForgeStyle::CardBrush())
		.ForegroundColor(FSlateColor(FUIForgeStyle::TextPrimary()))
		.Padding(FMargin(20.0f))
		[
			SNew(SBox).WidthOverride(460.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("SaveToProjDesc", "Safely duplicates the open WBP_* + DA_UIF_Theme_* into <Project>/Screens & /Themes and opens the copy. Original asset is left untouched."))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextMuted()))
					.AutoWrapText(true)
				]
				// Source summary pill box
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
				[
					FUIForgeStyle::MakeCard(
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 2)
						[
							SNew(STextBlock)
							.Text(FText::FromString(FString::Printf(TEXT("Screen: %s"), *ActiveWBPName)))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(FText::FromString(FString::Printf(TEXT("Theme:  %s"), *ActiveThemeLabel)))
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
							.ColorAndOpacity(FSlateColor(FUIForgeStyle::AccentCyan()))
						],
						FMargin(10.0f, 7.0f))
				]
				// Destination project dropdown
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("SaveToProjDestLbl", "Destination Project"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
					.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
				[
					SNew(SBox).MinDesiredHeight(30.0f)
					[
						SNew(SComboBox<TSharedPtr<FString>>)
						.OptionsSource(&ProjectOptions.Get())
						.InitiallySelectedItem(*SelectedOption)
						.OnGenerateWidget_Lambda([ProjectOptions](TSharedPtr<FString> Item) -> TSharedRef<SWidget>
						{
							return SNew(SBox).Padding(FMargin(6, 4))
							[
								SNew(STextBlock)
								.Text(FText::FromString(Item.IsValid() ? *Item : TEXT("")))
								.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
								.ColorAndOpacity(FSlateColor(FAppStyle::Get().GetSlateColor("Colors.Foreground")))
							];
						})
						.OnSelectionChanged_Lambda([SelectedOption](TSharedPtr<FString> Item, ESelectInfo::Type)
						{
							if (Item.IsValid()) { *SelectedOption = Item; }
						})
						.Content()
						[
							SNew(STextBlock)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
							.ColorAndOpacity(FSlateColor(FAppStyle::Get().GetSlateColor("Colors.Foreground")))
							.Text_Lambda([SelectedOption]()
							{
								return FText::FromString(SelectedOption->IsValid() ? **SelectedOption : TEXT(""));
							})
						]
					]
				]
				// New Project name input (only shown when "(+) Create New Project…" is selected)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
				[
					SNew(SVerticalBox)
					.Visibility_Lambda([SelectedOption, CreateNewOptionLabel]()
					{
						return (SelectedOption->IsValid() && **SelectedOption == CreateNewOptionLabel)
							? EVisibility::Visible
							: EVisibility::Collapsed;
					})
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("SaveToProjNewNameLbl", "New Project Name (/Game/UI/<Name>)"))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
						.ColorAndOpacity(FSlateColor(FUIForgeStyle::TextPrimary()))
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SBox).MinDesiredHeight(30.0f)
						[
							SAssignNew(NewProjNameBox, SEditableTextBox)
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
							.Text(FText::FromString(*NewProjNameVal))
							.OnTextChanged_Lambda([NewProjNameVal](const FText& NewText)
							{
								*NewProjNameVal = NewText.ToString();
							})
						]
					]
				]
				// Destination preview path / validation hint
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
				[
					SNew(STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
					.ColorAndOpacity_Lambda([IsValidCreateNewName]()
					{
						return IsValidCreateNewName()
							? FSlateColor(FUIForgeStyle::TextMuted())
							: FSlateColor(FUIForgeStyle::StatusDanger());
					})
					.AutoWrapText(true)
					.Text_Lambda([SelectedOption, OptionToRootMap, NewProjNameVal, CreateNewOptionLabel]()
					{
						if (SelectedOption->IsValid() && **SelectedOption == CreateNewOptionLabel)
						{
							const FString CleanProj = FUIForgePresetCatalog::SanitizeSafePackageName(*NewProjNameVal, TEXT(""));
							if (CleanProj.IsEmpty() || FUIForgePresetCatalog::IsWindowsReservedName(CleanProj))
							{
								return LOCTEXT("SaveToProjInvalidNameHint", "Enter a valid project name (letters, numbers, underscores).");
							}
							return FText::FromString(FString::Printf(TEXT("Target: /Game/UI/%s/Screens & /Themes"), *CleanProj));
						}
						if (SelectedOption->IsValid())
						{
							if (const FString* Root = OptionToRootMap->Find(**SelectedOption))
							{
								return FText::FromString(FString::Printf(TEXT("Target: %s/Screens & /Themes"), **Root));
							}
						}
						return FText::GetEmpty();
					})
				]
				// Action buttons
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("SaveToProjCancel", "Cancel"),
							FUIForgeStyle::DefaultButtonStyle(),
							FUIForgeStyle::TextPrimary(),
							FOnClicked::CreateLambda([WeakDialog]()
							{
								if (auto W = WeakDialog.Pin()) { W->RequestDestroyWindow(); }
								return FReply::Handled();
							}),
							true, FMargin(14, 6), 10)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("SaveToProjConfirm", "Save Copy to Project"),
							FUIForgeStyle::GreenButtonStyle(),
							FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateLambda([bConfirmed, WeakDialog, NewProjNameVal, WeakNB = TWeakPtr<SEditableTextBox>(NewProjNameBox)]()
							{
								if (auto NB = WeakNB.Pin()) { *NewProjNameVal = NB->GetText().ToString(); }
								*bConfirmed = true;
								if (auto W = WeakDialog.Pin()) { W->RequestDestroyWindow(); }
								return FReply::Handled();
							}),
							TAttribute<bool>::CreateLambda([IsValidCreateNewName]()
							{
								return IsValidCreateNewName();
							}),
							FMargin(16, 6), 10)
					]
				]
			]
		]);

	FSlateApplication::Get().AddModalWindow(Dialog, SharedThis(this));
	if (!*bConfirmed || !SUIForgeStudioPrivate::IsSafeObjects())
	{
		return;
	}

	FString TargetRoot;
	if (SelectedOption->IsValid() && **SelectedOption == CreateNewOptionLabel)
	{
		FString CreateErr;
		if (!FUIForgePresetCatalog::CreateUIProject(*NewProjNameVal, TargetRoot, CreateErr))
		{
			ShowStudioToast(FText::FromString(CreateErr), false);
			return;
		}
	}
	else if (SelectedOption->IsValid())
	{
		if (const FString* FoundRoot = OptionToRootMap->Find(**SelectedOption))
		{
			TargetRoot = *FoundRoot;
		}
	}

	if (TargetRoot.IsEmpty())
	{
		ShowStudioToast(LOCTEXT("SaveToProjNoDest", "Please choose a valid destination UI project."), false);
		return;
	}

	FString NewWBPPath, NewThemePath, Err;
	if (SaveCurrentScreenToProject(TargetRoot, NewWBPPath, NewThemePath, Err))
	{
		if (Err.IsEmpty())
		{
			const FString NewWBPName = FSoftObjectPath(NewWBPPath).GetAssetName();
			const FString NewThemeName = FSoftObjectPath(NewThemePath).GetAssetName();
			ShowStudioToast(FText::Format(LOCTEXT("SaveToProjSuccess", "Saved copy {0} + {1} into {2}"),
				FText::FromString(NewWBPName), FText::FromString(NewThemeName), FText::FromString(TargetRoot)), true);
		}
		else
		{
			ShowStudioToast(FText::FromString(Err), false);
		}
	}
	else
	{
		ShowStudioToast(FText::FromString(Err), false);
	}
}

// ============================================================================
// UI Forge Studio v2.9.0 — Dark/Light, Zoom/Pan & Overlay Aura FX Helpers
// ============================================================================

void SUIForgeThemePreviewTab::RebuildWorkspaceRoot()
{
	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FUIForgeStyle::SolidWhiteBrush())
		.BorderBackgroundColor(FSlateColor(FUIForgeStyle::BgDark()))
		.ForegroundColor(FSlateColor(FUIForgeStyle::TextPrimary()))
		.Padding(FMargin(0.0f))
		[
			SNew(SVerticalBox)

			// Compact Top Action Bar
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				BuildTopBar()
			]

			// Permanent 3-Pane Splitter
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			[
				SNew(SSplitter)
				.Orientation(Orient_Horizontal)

				// LEFT DRAWER (PROJECTS | ELEMENTS | ASSETS | PRESETS | AI)
				+ SSplitter::Slot()
				.Value(0.22f)
				.MinSize(260.0f)
				[
					BuildLeftDrawerPane()
				]

				// CENTER PANE: Always-Live Clipped Canvas + Zoom/Pan + Overlay + Quick Screen Strip
				+ SSplitter::Slot()
				.Value(0.48f)
				.MinSize(480.0f)
				[
					BuildCenterCanvasPane()
				]

				// RIGHT INSPECTOR: Spacious Readable Element Inspector + Collapsed Raw Details
				+ SSplitter::Slot()
				.Value(0.30f)
				.MinSize(380.0f)
				[
					BuildRightInspectorPane()
				]
			]
		]
	];

	if (CanvasOverlay.IsValid())
	{
		CanvasOverlay->SetSnapStep(ActivePixelStep);
		CanvasOverlay->SetGuides(CachedVerticalGuides, CachedHorizontalGuides);
		CanvasOverlay->SetCanvasDimensions(ActiveCanvasDims);
	}
}

void SUIForgeThemePreviewTab::ToggleLightDarkTheme()
{
	ResetPendingTransactions();
	StopStudioMusicPreview();
	if (FSlateApplication::IsInitialized())
	{
		if (TSharedPtr<SWindow> MotionWin = ActiveMotionModalWindow.Pin())
		{
			MotionWin->RequestDestroyWindow();
		}
		if (TSharedPtr<SWindow> OverlayWin = ActiveOverlayModalWindow.Pin())
		{
			OverlayWin->RequestDestroyWindow();
		}
		if (TSharedPtr<SWindow> SavePresetWin = ActiveSavePresetModalWindow.Pin())
		{
			SavePresetWin->RequestDestroyWindow();
		}
	}
	ActiveMotionModalWindow.Reset();
	ActiveOverlayModalWindow.Reset();
	ActiveSavePresetModalWindow.Reset();
	bLightTheme = !bLightTheme;
	FUIForgeStyle::SetLightTheme(bLightTheme);
	if (SUIForgeStudioPrivate::IsSafeObjects())
	{
		if (UUIForgeEditorSettings* Settings = GetMutableDefault<UUIForgeEditorSettings>())
		{
			Settings->bLightTheme = bLightTheme;
			Settings->SaveConfig();
		}
	}

	// Hold previous theme board brushes/MIDs alive until after chrome & overlay hosts are rebuilt.
	TArray<TSharedPtr<FSlateBrush>> OldBoardBrushes = MoveTemp(ThemeBoardBrushes);
	TArray<TObjectPtr<UMaterialInstanceDynamic>> OldBoardMIDs = MoveTemp(ThemeBoardMIDs);
	ThemeBoardBrushes.Reset();
	ThemeBoardMIDs.Reset();

	// Detach live preview widget safely before rebuilding chrome containers so zero double-parenting or flicker occurs.
	TSharedPtr<SWidget> SavedPreviewSlate;
	if (PreviewHost.IsValid())
	{
		if (FChildren* Kids = PreviewHost->GetChildren(); Kids && Kids->Num() > 0)
		{
			SavedPreviewSlate = Kids->GetChildAt(0);
		}
		PreviewHost->SetContent(SNullWidget::NullWidget);
	}
	RebuildWorkspaceRoot();
	RebuildActiveDrawer();
	if (PreviewHost.IsValid())
	{
		if (SavedPreviewSlate.IsValid() && SavedPreviewSlate != SNullWidget::NullWidget)
		{
			PreviewHost->SetContent(SavedPreviewSlate.ToSharedRef());
		}
		else if (IsValid(PreviewWidget))
		{
			PreviewHost->SetContent(PreviewWidget->TakeWidget());
		}
	}
	if (bShowingThemeSheetOverlay && IsValid(PreviewSheetTheme) && ThemeSheetOverlayHost.IsValid())
	{
		ThemeSheetOverlayHost->SetContent(BuildThemeSheetPreviewWidget(PreviewSheetTheme));
	}
	OldBoardBrushes.Reset();
	OldBoardMIDs.Reset();
	RebuildSelectedElementInspector();
	RefreshCanvasOverlayRects();
	Invalidate(EInvalidateWidgetReason::PaintAndVolatility);
}

void SUIForgeThemePreviewTab::SetCanvasZoom(float NewZoom, bool bPersist)
{
	const float SafeZoom = FMath::IsFinite(NewZoom) ? FMath::Clamp(NewZoom, 0.25f, 2.0f) : 1.0f;
	CanvasZoom = SafeZoom;
	RequestOverlayRectRefresh(2);
	if (bPersist && SUIForgeStudioPrivate::IsSafeObjects())
	{
		if (UUIForgeEditorSettings* Settings = GetMutableDefault<UUIForgeEditorSettings>())
		{
			Settings->CanvasZoom = CanvasZoom;
			Settings->SaveConfig();
		}
	}
}

void SUIForgeThemePreviewTab::ResetCanvasZoomAndPan()
{
	CanvasPanOffset = FVector2D::ZeroVector;
	RequestOverlayRectRefresh(2);
	SetCanvasZoom(1.0f, true);
}

void SUIForgeThemePreviewTab::PanCanvasBy(const FVector2D& DeltaScreenPx)
{
	if (!FMath::IsFinite(DeltaScreenPx.X) || !FMath::IsFinite(DeltaScreenPx.Y)) { return; }
	CanvasPanOffset.X = FMath::Clamp(CanvasPanOffset.X + DeltaScreenPx.X, -2400.0, 2400.0);
	CanvasPanOffset.Y = FMath::Clamp(CanvasPanOffset.Y + DeltaScreenPx.Y, -2400.0, 2400.0);
	RequestOverlayRectRefresh(2);
}

FReply SUIForgeThemePreviewTab::HandleAddOverlayFXPreset(FName PresetId)
{
	if (!CanEditPreviewTheme()) { return FReply::Handled(); }
	if (SelectedElementName.IsNone())
	{
		ShowStudioToast(LOCTEXT("NoElemForOverlayFX", "Select a widget first before adding an overlay effect."), false);
		return FReply::Handled();
	}
	if (const FUIForgeElementStyle* Existing = GetSelectedStyle())
	{
		if (Existing->FXLayers.Num() >= 16)
		{
			ShowStudioToast(LOCTEXT("MaxFXLayersOv", "Maximum 16 FX layers per element."), false);
			return FReply::Handled();
		}
	}

	FScopedTransaction Tx(LOCTEXT("AddOverlayFXTx", "UI Forge: Add Overlay & Aura FX"));
	PreviewTheme->Modify();
	if (FUIForgeElementStyle* S = EnsureSelectedStyleMutable())
	{
		if (FUIForgePresetCatalog::ApplyOverlayFXPresetToStyle(*S, PresetId))
		{
			NotifyThemeEdited(false);
			RebuildSelectedElementInspector();
			ShowStudioToast(FText::Format(LOCTEXT("OverlayAddedMsg", "Added overlay FX {0} to {1}"), FText::FromName(PresetId), FText::FromName(SelectedElementName)), true);
		}
		else
		{
			Tx.Cancel();
			ShowStudioToast(FText::Format(LOCTEXT("OverlayAddFail", "Overlay preset not found: {0}"), FText::FromName(PresetId)), false);
		}
	}
	else
	{
		Tx.Cancel();
	}
	return FReply::Handled();
}

void SUIForgeThemePreviewTab::OpenOverlayColorPicker(int32 LayerIndex)
{
	if (!FSlateApplication::IsInitialized() || !CanEditPreviewTheme() || SelectedElementName.IsNone())
	{
		return;
	}
	const FUIForgeElementStyle* InitStyle = GetSelectedStyle();
	if (!InitStyle || !InitStyle->FXLayers.IsValidIndex(LayerIndex) || !InitStyle->FXLayers[LayerIndex].bIsOverlayEffect)
	{
		return;
	}

	PendingColorTx.Reset();
	if (TSharedPtr<SWindow> OldWin = ActiveColorPickerWindow.Pin())
	{
		OldWin->RequestDestroyWindow();
		ActiveColorPickerWindow.Reset();
	}

	const FName PinnedElem = SelectedElementName;
	const FName PinnedLayerName = InitStyle->FXLayers[LayerIndex].LayerName;
	TWeakPtr<SUIForgeThemePreviewTab> WeakSelf = SharedThis(this);
	auto CanEditAttr = TAttribute<bool>::CreateLambda([WeakSelf, PinnedElem, PinnedLayerName]()
	{
		const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
		if (!Self.IsValid() || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem) { return false; }
		return SUIForgeStudioPrivate::FindOverlayLayerIndexByName(Self->GetSelectedStyle(), PinnedLayerName) != INDEX_NONE;
	});
	auto GetColor = [WeakSelf, PinnedElem, PinnedLayerName]() -> FLinearColor
	{
		const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
		const FUIForgeElementStyle* S = (Self.IsValid() && IsValid(Self->PreviewTheme)) ? Self->PreviewTheme->FindElementStyle(PinnedElem) : nullptr;
		const int32 Idx = SUIForgeStudioPrivate::FindOverlayLayerIndexByName(S, PinnedLayerName);
		return (S && S->FXLayers.IsValidIndex(Idx)) ? S->FXLayers[Idx].OverlayColor : FLinearColor::White;
	};
	auto BeginTx = [WeakSelf, PinnedElem, PinnedLayerName]()
	{
		const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
		if (!Self.IsValid() || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem) { return; }
		if (SUIForgeStudioPrivate::FindOverlayLayerIndexByName(Self->GetSelectedStyle(), PinnedLayerName) == INDEX_NONE) { return; }
		Self->PendingColorTx = MakeUnique<FScopedTransaction>(LOCTEXT("PickOverlayColorTx", "UI Forge: Pick Overlay FX Color"));
		Self->PreviewTheme->Modify();
	};
	auto SetLiveColor = [WeakSelf, PinnedElem, PinnedLayerName](const FLinearColor& NewColor)
	{
		const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
		if (!Self.IsValid() || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem) { return; }
		if (FUIForgeElementStyle* S = Self->GetSelectedStyleMutable())
		{
			const int32 Idx = SUIForgeStudioPrivate::FindOverlayLayerIndexByName(S, PinnedLayerName);
			if (S->FXLayers.IsValidIndex(Idx))
			{
				S->FXLayers[Idx].OverlayColor = FLinearColor(
					FMath::IsFinite(NewColor.R) ? FMath::Clamp(NewColor.R, 0.0f, 4.0f) : 1.0f,
					FMath::IsFinite(NewColor.G) ? FMath::Clamp(NewColor.G, 0.0f, 4.0f) : 1.0f,
					FMath::IsFinite(NewColor.B) ? FMath::Clamp(NewColor.B, 0.0f, 4.0f) : 1.0f,
					FMath::IsFinite(NewColor.A) ? FMath::Clamp(NewColor.A, 0.0f, 1.0f) : 1.0f);
				Self->ApplyLivePreviewEdit();
			}
		}
	};
	auto EndTx = [WeakSelf]()
	{
		const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
		if (!Self.IsValid()) { return; }
		Self->PendingColorTx.Reset();
		if (Self->CanEditPreviewTheme()) { Self->NotifyThemeEdited(false); }
	};
	auto CommitSpin = [WeakSelf, PinnedElem, PinnedLayerName](const FLinearColor& NewColor)
	{
		const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin();
		if (!Self.IsValid() || !Self->CanEditPreviewTheme() || Self->SelectedElementName != PinnedElem) { return; }
		FScopedTransaction Tx(LOCTEXT("PickOverlayColorTx", "UI Forge: Pick Overlay FX Color"));
		if (FUIForgeElementStyle* S = Self->GetSelectedStyleMutable())
		{
			const int32 Idx = SUIForgeStudioPrivate::FindOverlayLayerIndexByName(S, PinnedLayerName);
			if (S->FXLayers.IsValidIndex(Idx))
			{
				Self->PreviewTheme->Modify();
				S->FXLayers[Idx].OverlayColor = FLinearColor(
					FMath::IsFinite(NewColor.R) ? FMath::Clamp(NewColor.R, 0.0f, 4.0f) : 1.0f,
					FMath::IsFinite(NewColor.G) ? FMath::Clamp(NewColor.G, 0.0f, 4.0f) : 1.0f,
					FMath::IsFinite(NewColor.B) ? FMath::Clamp(NewColor.B, 0.0f, 4.0f) : 1.0f,
					FMath::IsFinite(NewColor.A) ? FMath::Clamp(NewColor.A, 0.0f, 1.0f) : 1.0f);
				Self->NotifyThemeEdited(false);
				return;
			}
		}
		Tx.Cancel();
	};

	TSharedRef<SWindow> PickerWindow = SNew(SWindow)
		.Title(LOCTEXT("OverlayPickerWinTitle", "Overlay FX Color Picker"))
		.ClientSize(FVector2D(300.0f, 340.0f))
		.SupportsMaximize(false)
		.SupportsMinimize(false)
		.SizingRule(ESizingRule::FixedSize)
		[
			SNew(SBorder)
			.BorderImage(FUIForgeStyle::SolidWhiteBrush())
			.BorderBackgroundColor(FSlateColor(FUIForgeStyle::BgDark()))
			.Padding(FMargin(12.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().FillHeight(1.0f).HAlign(HAlign_Center).Padding(0, 0, 0, 10)
				[
					SNew(SBox).WidthOverride(196.0f).HeightOverride(196.0f)
					[
						SNew(SColorWheel)
						.IsEnabled(CanEditAttr)
						.SelectedColor_Lambda([GetColor]() { return GetColor().LinearRGBToHSV(); })
						.OnMouseCaptureBegin_Lambda([BeginTx]() { BeginTx(); })
						.OnValueChanged_Lambda([GetColor, SetLiveColor](FLinearColor NewHSV)
						{
							FLinearColor NewRGB = NewHSV.HSVToLinearRGB();
							NewRGB.A = GetColor().A;
							SetLiveColor(NewRGB);
						})
						.OnMouseCaptureEnd_Lambda([EndTx]() { EndTx(); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
					[
						SNew(SSpinBox<float>).IsEnabled(CanEditAttr).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).MinValue(0.0f).MaxValue(1.0f).Delta(0.01f)
						.Value_Lambda([GetColor]() { return GetColor().R; })
						.OnValueChanged_Lambda([GetColor, SetLiveColor](float V) { FLinearColor C = GetColor(); C.R = V; SetLiveColor(C); })
						.OnValueCommitted_Lambda([GetColor, CommitSpin](float V, ETextCommit::Type T) { if (T != ETextCommit::OnCleared && FMath::IsFinite(V)) { FLinearColor C = GetColor(); C.R = V; CommitSpin(C); } })
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
					[
						SNew(SSpinBox<float>).IsEnabled(CanEditAttr).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).MinValue(0.0f).MaxValue(1.0f).Delta(0.01f)
						.Value_Lambda([GetColor]() { return GetColor().G; })
						.OnValueChanged_Lambda([GetColor, SetLiveColor](float V) { FLinearColor C = GetColor(); C.G = V; SetLiveColor(C); })
						.OnValueCommitted_Lambda([GetColor, CommitSpin](float V, ETextCommit::Type T) { if (T != ETextCommit::OnCleared && FMath::IsFinite(V)) { FLinearColor C = GetColor(); C.G = V; CommitSpin(C); } })
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 4, 0)
					[
						SNew(SSpinBox<float>).IsEnabled(CanEditAttr).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).MinValue(0.0f).MaxValue(1.0f).Delta(0.01f)
						.Value_Lambda([GetColor]() { return GetColor().B; })
						.OnValueChanged_Lambda([GetColor, SetLiveColor](float V) { FLinearColor C = GetColor(); C.B = V; SetLiveColor(C); })
						.OnValueCommitted_Lambda([GetColor, CommitSpin](float V, ETextCommit::Type T) { if (T != ETextCommit::OnCleared && FMath::IsFinite(V)) { FLinearColor C = GetColor(); C.B = V; CommitSpin(C); } })
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SNew(SSpinBox<float>).IsEnabled(CanEditAttr).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9)).MinValue(0.0f).MaxValue(1.0f).Delta(0.01f)
						.Value_Lambda([GetColor]() { return GetColor().A; })
						.OnValueChanged_Lambda([GetColor, SetLiveColor](float V) { FLinearColor C = GetColor(); C.A = V; SetLiveColor(C); })
						.OnValueCommitted_Lambda([GetColor, CommitSpin](float V, ETextCommit::Type T) { if (T != ETextCommit::OnCleared && FMath::IsFinite(V)) { FLinearColor C = GetColor(); C.A = V; CommitSpin(C); } })
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SColorBlock).Size(FVector2D(120.0f, 22.0f)).ShowBackgroundForAlpha(true).Color_Lambda([GetColor]() { return GetColor(); })
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0)
					[
						FUIForgeStyle::MakeActionButton(
							LOCTEXT("OverlayPickerDoneBtn", "Done"),
							FUIForgeStyle::CyanButtonStyle(),
							FUIForgeStyle::TextOnAccent(),
							FOnClicked::CreateLambda([WeakSelf]()
							{
								if (auto Self = WeakSelf.Pin())
								{
									Self->PendingColorTx.Reset();
									if (TSharedPtr<SWindow> Win = Self->ActiveColorPickerWindow.Pin())
									{
										Win->RequestDestroyWindow();
									}
									Self->ActiveColorPickerWindow.Reset();
								}
								return FReply::Handled();
							}),
							true, FMargin(12.0f, 4.0f), 9)
					]
				]
			]
		];

	PickerWindow->SetOnWindowClosed(FOnWindowClosed::CreateLambda([WeakSelf](const TSharedRef<SWindow>&)
	{
		if (const TSharedPtr<SUIForgeThemePreviewTab> Self = WeakSelf.Pin())
		{
			Self->PendingColorTx.Reset();
			Self->ActiveColorPickerWindow.Reset();
		}
	}));

	ActiveColorPickerWindow = PickerWindow;
	TSharedPtr<SWindow> ParentWin = FSlateApplication::Get().FindWidgetWindow(SharedThis(this));
	if (ParentWin.IsValid())
	{
		FSlateApplication::Get().AddWindowAsNativeChild(PickerWindow, ParentWin.ToSharedRef());
	}
	else
	{
		FSlateApplication::Get().AddWindow(PickerWindow);
	}
}

#undef LOCTEXT_NAMESPACE
