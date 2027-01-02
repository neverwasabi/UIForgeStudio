// Open-source under the MIT License. See LICENSE.

#include "UIForgeController.h"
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
#include "Components/OverlaySlot.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/SpinBox.h"
#include "Components/TextBlock.h"
#include "Components/TextWidgetTypes.h"
#include "Components/VerticalBox.h"
#include "Components/Widget.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Runtime/Launch/Resources/Version.h"
#include "Sound/SoundBase.h"
#include "UIForgeStudioModule.h"
#include "UIForgeThemeDataAsset.h"
#include "UObject/Package.h"
#include "Widgets/SOverlay.h"

namespace UIForgeControllerPrivate
{
	static FUIForgeEditorPreviewSoundDelegate GEditorPreviewSoundHandler;

	inline USoundBase* ResolveElementSound(USoundBase* PerElement, USoundBase* ThemeDefault)
	{
		return IsValid(PerElement) ? PerElement : ThemeDefault;
	}

	inline float SanitizeMarginPx(float V)
	{
		return (FMath::IsFinite(V) && V > 0.0f) ? V : 0.0f;
	}

	inline float ComputeNineSlicePixelScale(
		const FUIForgeElementStyle& Style,
		const FVector2D& TargetSz)
	{
		constexpr float MaxDefaultFraction = 0.60f;
		constexpr float MaxOverlapFraction = 0.92f;
		const float SafeBorderScale = FMath::IsFinite(Style.NineSliceBorderScale)
			? FMath::Clamp(Style.NineSliceBorderScale, 0.05f, 2.0f)
			: 1.0f;
		const float SumX = SanitizeMarginPx(Style.SliceMarginPx.Left) + SanitizeMarginPx(Style.SliceMarginPx.Right);
		const float SumY = SanitizeMarginPx(Style.SliceMarginPx.Top) + SanitizeMarginPx(Style.SliceMarginPx.Bottom);

		float FitScale = 1.0f;
		if (SumX > KINDA_SMALL_NUMBER && TargetSz.X > KINDA_SMALL_NUMBER && SumX > TargetSz.X * MaxDefaultFraction)
		{
			FitScale = FMath::Min(FitScale, static_cast<float>((TargetSz.X * MaxDefaultFraction) / SumX));
		}
		if (SumY > KINDA_SMALL_NUMBER && TargetSz.Y > KINDA_SMALL_NUMBER && SumY > TargetSz.Y * MaxDefaultFraction)
		{
			FitScale = FMath::Min(FitScale, static_cast<float>((TargetSz.Y * MaxDefaultFraction) / SumY));
		}
		float Scaled = FMath::Clamp(FitScale, 0.001f, 1.0f) * SafeBorderScale;

		// Unconditionally enforce <= 92% border coverage so opposite corner caps never overlap on tiny widgets.
		if (SumX > KINDA_SMALL_NUMBER && TargetSz.X > KINDA_SMALL_NUMBER && SumX * Scaled > TargetSz.X * MaxOverlapFraction)
		{
			Scaled = FMath::Min(Scaled, static_cast<float>((TargetSz.X * MaxOverlapFraction) / SumX));
		}
		if (SumY > KINDA_SMALL_NUMBER && TargetSz.Y > KINDA_SMALL_NUMBER && SumY * Scaled > TargetSz.Y * MaxOverlapFraction)
		{
			Scaled = FMath::Min(Scaled, static_cast<float>((TargetSz.Y * MaxOverlapFraction) / SumY));
		}
		return FMath::Clamp(Scaled, 0.001f, 2.0f);
	}

	inline void ComputeSliderTravelBounds(
		const FUIForgeElementStyle& Style,
		float SlotWidth,
		float TrackHeight,
		float ThumbWidth,
		float& OutStart,
		float& OutEnd)
	{
		const float SafeW = FMath::Max(8.0f, FMath::IsFinite(SlotWidth) ? SlotWidth : 240.0f);
		const float SafeThumbW = FMath::Max(0.0f, FMath::IsFinite(ThumbWidth) ? ThumbWidth : 24.0f);
		float AutoCap = FMath::Clamp(TrackHeight * 0.65f, 4.0f, 18.0f);
		if (Style.bUse9Slice && Style.bUsePixelSliceMargin && IsValid(Style.IdleSprite))
		{
			const float Scaled = ComputeNineSlicePixelScale(Style, FVector2D(SafeW, TrackHeight));
			AutoCap = FMath::Clamp(SanitizeMarginPx(Style.SliceMarginPx.Left) * Scaled * 0.55f, 4.0f, SafeW * 0.25f);
		}
		const float AutoStop = FMath::Max(SafeThumbW * 0.5f, AutoCap);
		OutStart = (Style.SliderTravelStart >= 0.0f && FMath::IsFinite(Style.SliderTravelStart))
			? FMath::Clamp(Style.SliderTravelStart, 0.0f, SafeW * 0.45f)
			: FMath::Clamp(AutoStop, 0.0f, SafeW * 0.45f);
		OutEnd = (Style.SliderTravelEnd >= 0.0f && FMath::IsFinite(Style.SliderTravelEnd))
			? FMath::Clamp(Style.SliderTravelEnd, 0.0f, SafeW * 0.45f)
			: OutStart;
		const float MaxTotal = FMath::Max(0.0f, SafeW - 4.0f);
		if (OutStart + OutEnd > MaxTotal)
		{
			const float Scale = MaxTotal / FMath::Max(1.0f, OutStart + OutEnd);
			OutStart *= Scale;
			OutEnd *= Scale;
		}
	}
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

	FLinearColor SanitizeLinearColor(const FLinearColor& InColor)
	{
		return FLinearColor(
			FMath::IsFinite(InColor.R) ? FMath::Clamp(InColor.R, 0.0f, 10.0f) : 1.0f,
			FMath::IsFinite(InColor.G) ? FMath::Clamp(InColor.G, 0.0f, 10.0f) : 1.0f,
			FMath::IsFinite(InColor.B) ? FMath::Clamp(InColor.B, 0.0f, 10.0f) : 1.0f,
			FMath::IsFinite(InColor.A) ? FMath::Clamp(InColor.A, 0.0f, 1.0f) : 1.0f);
	}

	FLinearColor ApplyColorAdjustments(const FLinearColor& BaseColor, float HueShiftDeg, float Saturation, float Brightness)
	{
		const FLinearColor SafeBase(
			FMath::IsFinite(BaseColor.R) ? BaseColor.R : 1.0f,
			FMath::IsFinite(BaseColor.G) ? BaseColor.G : 1.0f,
			FMath::IsFinite(BaseColor.B) ? BaseColor.B : 1.0f,
			FMath::IsFinite(BaseColor.A) ? FMath::Clamp(BaseColor.A, 0.0f, 1.0f) : 1.0f);

		const float SafeHue = FMath::IsFinite(HueShiftDeg) ? FMath::Clamp(HueShiftDeg, -180.0f, 180.0f) : 0.0f;
		const float SafeSat = FMath::IsFinite(Saturation) ? FMath::Clamp(Saturation, 0.0f, 2.0f) : 1.0f;
		const float SafeBright = FMath::IsFinite(Brightness) ? FMath::Clamp(Brightness, 0.2f, 2.0f) : 1.0f;

		if (FMath::IsNearlyZero(SafeHue, 0.01f)
			&& FMath::IsNearlyEqual(SafeSat, 1.0f, 0.001f)
			&& FMath::IsNearlyEqual(SafeBright, 1.0f, 0.001f))
		{
			return SafeBase;
		}

		FLinearColor HSV = SafeBase.LinearRGBToHSV();
		float NewHue = FMath::Fmod((FMath::IsFinite(HSV.R) ? HSV.R : 0.0f) + SafeHue, 360.0f);
		if (NewHue < 0.0f)
		{
			NewHue += 360.0f;
		}
		HSV.R = NewHue;
		HSV.G = FMath::IsFinite(HSV.G) ? HSV.G : 0.0f;
		HSV.B = FMath::IsFinite(HSV.B) ? HSV.B : 1.0f;

		// When rotating hue on a neutral/white base tint, seed saturation so the hue slider yields a clean colorized wash.
		if (!FMath::IsNearlyZero(SafeHue, 0.01f) && HSV.G < 0.01f && SafeSat > 0.01f)
		{
			HSV.G = 0.55f;
		}
		HSV.G = FMath::Clamp(HSV.G * SafeSat, 0.0f, 1.0f);
		HSV.B = FMath::Clamp(HSV.B * SafeBright, 0.0f, 4.0f);

		const FLinearColor Converted = HSV.HSVToLinearRGB();
		return FLinearColor(
			FMath::IsFinite(Converted.R) ? Converted.R : 1.0f,
			FMath::IsFinite(Converted.G) ? Converted.G : 1.0f,
			FMath::IsFinite(Converted.B) ? Converted.B : 1.0f,
			SafeBase.A);
	}

	FVector2D SanitizeScale2D(const FVector2D& InScale)
	{
		return FVector2D(
			FMath::IsFinite(InScale.X) ? FMath::Clamp(InScale.X, 0.1f, 4.0f) : 1.0f,
			FMath::IsFinite(InScale.Y) ? FMath::Clamp(InScale.Y, 0.1f, 4.0f) : 1.0f);
	}

	float SanitizeSheenPhase(float Phase)
	{
		if (!FMath::IsFinite(Phase))
		{
			return 0.0f;
		}
		float Wrapped = FMath::Fmod(Phase, 1.0f);
		if (Wrapped < 0.0f)
		{
			Wrapped += 1.0f;
		}
		return FMath::Clamp(Wrapped, 0.0f, 1.0f);
	}

	bool IsPureMotionFXLayerType(EUIForgeFXLayerType Type)
	{
		switch (Type)
		{
		case EUIForgeFXLayerType::PulseScale:
		case EUIForgeFXLayerType::ShakeJitter:
		case EUIForgeFXLayerType::Heartbeat:
		case EUIForgeFXLayerType::BouncePop:
		case EUIForgeFXLayerType::FloatBob:
		case EUIForgeFXLayerType::SwayTilt:
		case EUIForgeFXLayerType::WiggleAttn:
		case EUIForgeFXLayerType::ImpactPunch:
		case EUIForgeFXLayerType::OpacityPulse:
		case EUIForgeFXLayerType::DriftOrbit:
		case EUIForgeFXLayerType::CustomMotion:
			return true;
		default:
			return false;
		}
	}

	bool HasScaleModifyingMotionFXLayer(const FUIForgeElementStyle& Style)
	{
		const int32 MaxLayers = FMath::Min(Style.FXLayers.Num(), 16);
		for (int32 Idx = 0; Idx < MaxLayers; ++Idx)
		{
			const FUIForgeFXLayer& Layer = Style.FXLayers[Idx];
			if (!Layer.bEnabled)
			{
				continue;
			}
			switch (Layer.LayerType)
			{
			case EUIForgeFXLayerType::PulseScale:
			case EUIForgeFXLayerType::Heartbeat:
			case EUIForgeFXLayerType::BouncePop:
			case EUIForgeFXLayerType::ImpactPunch:
			case EUIForgeFXLayerType::CustomMotion:
				return true;
			default:
				break;
			}
		}
		return false;
	}

	bool HasTranslateMotionFXLayer(const FUIForgeElementStyle& Style)
	{
		const int32 MaxLayers = FMath::Min(Style.FXLayers.Num(), 16);
		for (int32 Idx = 0; Idx < MaxLayers; ++Idx)
		{
			const FUIForgeFXLayer& Layer = Style.FXLayers[Idx];
			if (!Layer.bEnabled)
			{
				continue;
			}
			switch (Layer.LayerType)
			{
			case EUIForgeFXLayerType::BouncePop:
			case EUIForgeFXLayerType::FloatBob:
			case EUIForgeFXLayerType::WiggleAttn:
			case EUIForgeFXLayerType::ImpactPunch:
			case EUIForgeFXLayerType::DriftOrbit:
			case EUIForgeFXLayerType::ShakeJitter:
			case EUIForgeFXLayerType::CustomMotion:
				return true;
			default:
				break;
			}
		}
		return false;
	}

	struct FResolvedSpriteStateSet
	{
		UTexture2D* NormalTex = nullptr;
		UTexture2D* HoveredTex = nullptr;
		UTexture2D* PressedTex = nullptr;
		UTexture2D* DisabledTex = nullptr;
	};

	FResolvedSpriteStateSet ResolveSpriteStateSet(const FUIForgeElementStyle& Style, bool bIsActiveState)
	{
		FResolvedSpriteStateSet Out;
		if (bIsActiveState)
		{
			Out.NormalTex   = IsValid(Style.ActiveSprite) ? Style.ActiveSprite.Get() : Style.IdleSprite.Get();
			Out.HoveredTex  = IsValid(Style.ActiveHoveredSprite) ? Style.ActiveHoveredSprite.Get() : nullptr;
			Out.PressedTex  = IsValid(Style.ActivePressedSprite) ? Style.ActivePressedSprite.Get() : nullptr;
			Out.DisabledTex = IsValid(Style.ActiveDisabledSprite) ? Style.ActiveDisabledSprite.Get() : nullptr;
		}
		else
		{
			Out.NormalTex   = Style.IdleSprite.Get();
			Out.HoveredTex  = Style.HoveredSprite.Get();
			Out.PressedTex  = Style.PressedSprite.Get();
			Out.DisabledTex = Style.DisabledSprite.Get();
		}
		return Out;
	}

	FVector2D SanitizeOverlayPadding(const FVector2D& RawPadding)
	{
		return FVector2D(
			FMath::IsFinite(RawPadding.X) ? FMath::Clamp(RawPadding.X, -256.0f, 512.0f) : 24.0f,
			FMath::IsFinite(RawPadding.Y) ? FMath::Clamp(RawPadding.Y, -256.0f, 512.0f) : 24.0f);
	}

	inline const FEditableTextBoxStyle& GetEditableTextBoxStyleCompat(const UEditableTextBox* TextBox)
	{
#if (ENGINE_MAJOR_VERSION > 5) || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 9)
		return TextBox->GetWidgetStyle();
#else
		PRAGMA_DISABLE_DEPRECATION_WARNINGS
		return TextBox->WidgetStyle;
		PRAGMA_ENABLE_DEPRECATION_WARNINGS
#endif
	}

	inline void SetEditableTextBoxStyleCompat(UEditableTextBox* TextBox, const FEditableTextBoxStyle& InStyle)
	{
#if (ENGINE_MAJOR_VERSION > 5) || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 9)
		TextBox->SetWidgetStyle(InStyle);
#else
		PRAGMA_DISABLE_DEPRECATION_WARNINGS
		TextBox->WidgetStyle = InStyle;
		PRAGMA_ENABLE_DEPRECATION_WARNINGS
		TextBox->SynchronizeProperties();
#endif
	}

	inline FVector2D GetTrueTextureSize(const UTexture2D* Tex)
	{
		if (!IsValid(Tex))
		{
			return FVector2D(1.0f, 1.0f);
		}
		// During UE async texture compilation, GetSizeX/Y can return a 32x32 placeholder mip.
		// Prefer GetImportedSize() whenever valid so 9-slice pixel insets never clamp to 0.49.
		const FIntPoint Imp = Tex->GetImportedSize();
		if (Imp.X > 0 && Imp.Y > 0)
		{
			return FVector2D(static_cast<float>(Imp.X), static_cast<float>(Imp.Y));
		}
		return FVector2D(
			FMath::Max(1.0f, static_cast<float>(Tex->GetSizeX())),
			FMath::Max(1.0f, static_cast<float>(Tex->GetSizeY())));
	}

	inline FLinearColor ScaleRgbKeepAlpha(const FLinearColor& Base, float Mult)
	{
		return FLinearColor(
			FMath::Clamp(Base.R * Mult, 0.0f, 10.0f),
			FMath::Clamp(Base.G * Mult, 0.0f, 10.0f),
			FMath::Clamp(Base.B * Mult, 0.0f, 10.0f),
			FMath::Clamp(Base.A, 0.0f, 1.0f));
	}

	inline FVector2D ComputeNineSliceImageSize(
		const FVector2D& TrueSz,
		const FVector2D& TargetSz,
		const FUIForgeElementStyle& Style)
	{
		if (TargetSz.X <= KINDA_SMALL_NUMBER || TargetSz.Y <= KINDA_SMALL_NUMBER)
		{
			return TrueSz;
		}
		if (Style.bUsePixelSliceMargin)
		{
			return TrueSz * ComputeNineSlicePixelScale(Style, TargetSz);
		}
		// Normalized UV 9-slice: uniformly scale ImageSize so Slate Box corner caps never stretch on compact widgets.
		const float SafeBorderScale = FMath::IsFinite(Style.NineSliceBorderScale) ? FMath::Clamp(Style.NineSliceBorderScale, 0.05f, 2.0f) : 1.0f;
		const float UniformScale = FMath::Clamp(FMath::Min(TargetSz.X / FMath::Max(1.0f, TrueSz.X), TargetSz.Y / FMath::Max(1.0f, TrueSz.Y)), 0.05f, 1.0f);
		return TrueSz * FMath::Clamp(UniformScale * SafeBorderScale, 0.05f, 2.0f);
	}

	FSlateBrush BuildInputSpriteBrush(
		UTexture2D* SpriteTex,
		const FUIForgeElementStyle& Style,
		const FMargin& EffectiveMargin,
		bool bAllowNineSlice,
		const FVector2D& DesiredSize,
		const FLinearColor& TintColor)
	{
		FSlateBrush Brush;
		if (!IsValid(SpriteTex))
		{
			return Brush;
		}
		Brush.SetResourceObject(SpriteTex);
		const FVector2D TrueSz = GetTrueTextureSize(SpriteTex);
		const float TexW = TrueSz.X;
		const float TexH = TrueSz.Y;
		if (bAllowNineSlice && Style.bUse9Slice && Style.bUsePixelSliceMargin)
		{
			UUIForgeController::ApplyNineSlicePixels(
				Brush,
				SpriteTex,
				Style.SliceMarginPx.Left,
				Style.SliceMarginPx.Top,
				Style.SliceMarginPx.Right,
				Style.SliceMarginPx.Bottom);
		}
		else if (bAllowNineSlice && Style.bUse9Slice)
		{
			Brush.DrawAs = ESlateBrushDrawType::Box;
			Brush.Margin = EffectiveMargin;
		}
		else
		{
			Brush.DrawAs = ESlateBrushDrawType::Image;
			Brush.Margin = FMargin(0.0f);
		}
		if (bAllowNineSlice && Style.bUse9Slice && DesiredSize.X > KINDA_SMALL_NUMBER && DesiredSize.Y > KINDA_SMALL_NUMBER)
		{
			Brush.SetImageSize(ComputeNineSliceImageSize(TrueSz, DesiredSize, Style));
		}
		else
		{
			Brush.SetImageSize(FVector2D(
				DesiredSize.X > KINDA_SMALL_NUMBER ? DesiredSize.X : TexW,
				DesiredSize.Y > KINDA_SMALL_NUMBER ? DesiredSize.Y : TexH));
		}
		Brush.TintColor = FSlateColor(TintColor);
		return Brush;
	}

	bool IsInteractiveWidget(const UWidget* Widget)
	{
		if (!IsValid(Widget))
		{
			return false;
		}
		return Widget->IsA<UButton>()
			|| Widget->IsA<USlider>()
			|| Widget->IsA<UCheckBox>()
			|| Widget->IsA<UEditableTextBox>()
			|| Widget->IsA<UEditableText>()
			|| Widget->IsA<UMultiLineEditableTextBox>()
			|| Widget->IsA<UMultiLineEditableText>()
			|| Widget->IsA<UComboBoxString>()
			|| Widget->IsA<USpinBox>();
	}

	void SyncOverlayChildOrder(UOverlay* HostOverlay, UWidget* OverlayImg, UWidget* TargetChild, int32 SafeZOffset)
	{
		if (!IsValid(HostOverlay) || !IsValid(OverlayImg))
		{
			return;
		}

		const int32 CurIdx = HostOverlay->GetChildIndex(OverlayImg);
		if (CurIdx == INDEX_NONE)
		{
			return;
		}

		const int32 TargetIdx = (IsValid(TargetChild) && TargetChild != OverlayImg)
			? HostOverlay->GetChildIndex(TargetChild)
			: INDEX_NONE;

		int32 DesiredIdx = CurIdx;
		if (SafeZOffset < 0)
		{
			if (TargetIdx != INDEX_NONE)
			{
				DesiredIdx = (CurIdx > TargetIdx) ? TargetIdx : CurIdx;
			}
			else
			{
				DesiredIdx = 0;
			}
		}
		else if (TargetIdx != INDEX_NONE && CurIdx < TargetIdx)
		{
			DesiredIdx = TargetIdx;
		}

		if (DesiredIdx != CurIdx)
		{
			HostOverlay->ShiftChild(DesiredIdx, OverlayImg);
		}

		// Sync live SOverlay child ordering with UOverlay::Slots so behind-widget auras render behind immediately.
		TSharedPtr<SWidget> CachedHost = HostOverlay->GetCachedWidget();
		if (!CachedHost.IsValid() || CachedHost->GetType() != FName(TEXT("SOverlay")))
		{
			return;
		}

		SOverlay* SlateOverlay = static_cast<SOverlay*>(CachedHost.Get());
		TPanelChildren<SOverlay::FOverlaySlot>* SlateChildren =
			static_cast<TPanelChildren<SOverlay::FOverlaySlot>*>(SlateOverlay->GetChildren());
		if (!SlateChildren)
		{
			return;
		}

		const TArray<UPanelSlot*>& UMGSlots = HostOverlay->GetSlots();
		const int32 NumSlate = SlateChildren->Num();
		if (NumSlate <= 1 || UMGSlots.Num() != NumSlate)
		{
			return;
		}

		TArray<TSharedPtr<SWidget>, TInlineAllocator<8>> DesiredWidgets;
		DesiredWidgets.Reserve(NumSlate);
		bool bOrderMatches = true;
		for (int32 Idx = 0; Idx < NumSlate; ++Idx)
		{
			const UPanelSlot* SlotObj = UMGSlots[Idx];
			TSharedPtr<SWidget> ChildSlate = (IsValid(SlotObj) && IsValid(SlotObj->Content))
				? SlotObj->Content->GetCachedWidget()
				: nullptr;
			if (!ChildSlate.IsValid())
			{
				return;
			}
			DesiredWidgets.Add(ChildSlate);
			if (&(*SlateChildren)[Idx].GetWidget().Get() != ChildSlate.Get())
			{
				bOrderMatches = false;
			}
		}

		if (bOrderMatches)
		{
			return;
		}

		int32 MaxZ = 0;
		for (int32 Idx = 0; Idx < NumSlate; ++Idx)
		{
			MaxZ = FMath::Max(MaxZ, (*SlateChildren)[Idx].GetZOrder());
		}
		if (MaxZ > INT32_MAX - NumSlate - 4)
		{
			return;
		}
		const int32 TempBase = MaxZ + NumSlate + 1;

		auto FindSlateSlotForWidget = [SlateChildren, NumSlate](const SWidget* Target) -> SOverlay::FOverlaySlot*
		{
			for (int32 Idx = 0; Idx < NumSlate; ++Idx)
			{
				SOverlay::FOverlaySlot& Candidate = (*SlateChildren)[Idx];
				if (&Candidate.GetWidget().Get() == Target)
				{
					return &Candidate;
				}
			}
			return nullptr;
		};

		// Two-pass non-negative ZOrder assignment avoids INDEX_NONE (which moves to end) and stays bounded at 0..N-1.
		for (int32 Idx = 0; Idx < NumSlate; ++Idx)
		{
			if (SOverlay::FOverlaySlot* SlateSlot = FindSlateSlotForWidget(DesiredWidgets[Idx].Get()))
			{
				SlateSlot->SetZOrder(TempBase + Idx);
			}
		}
		for (int32 Idx = 0; Idx < NumSlate; ++Idx)
		{
			if (SOverlay::FOverlaySlot* SlateSlot = FindSlateSlotForWidget(DesiredWidgets[Idx].Get()))
			{
				SlateSlot->SetZOrder(Idx);
			}
		}
	}

	void ApplyAdaptiveOverlayLayoutAndParams(
		UImage* OverlayImg,
		UMaterialInstanceDynamic* FXMID,
		const FUIForgeRegisteredWidget& Entry,
		const FUIForgeElementStyle& Style,
		const FUIForgeFXLayer& Layer,
		const UWidget* TransformWidget,
		const UWidget* VisualWidget,
		const FLinearColor& SafeOverlayColor,
		float SafeOpacity,
		float EffectiveSpeed,
		float SafeIntensity,
		UUIForgeController::FUIForgeOverlayRenderCache* Cache = nullptr)
	{
		const FVector2D SafePad = SanitizeOverlayPadding(Layer.OverlayPadding);
		const float SafeOverlayScale = FMath::IsFinite(Layer.OverlayScale) ? FMath::Clamp(Layer.OverlayScale, 0.05f, 16.0f) : 1.0f;
		const float SafeOverlayFeather = FMath::IsFinite(Layer.OverlayFeather) ? FMath::Clamp(Layer.OverlayFeather, 0.0f, 1.0f) : 0.35f;
		const float SafeCornerRadius = FMath::IsFinite(Layer.OverlayCornerRadius) ? FMath::Clamp(Layer.OverlayCornerRadius, 0.0f, 0.5f) : 0.0f;

		FVector2D ComputedOverlaySize(
			FMath::Clamp(Entry.BaseSize.X + SafePad.X * 2.0f, 4.0f, 16384.0f),
			FMath::Clamp(Entry.BaseSize.Y + SafePad.Y * 2.0f, 4.0f, 16384.0f));
		if (IsValid(TransformWidget))
		{
			const UCanvasPanelSlot* BaseCanvasSlot = Cast<UCanvasPanelSlot>(TransformWidget->Slot);
			if (IsValid(OverlayImg) && IsValid(BaseCanvasSlot))
			{
				if (UCanvasPanelSlot* FXSlot = Cast<UCanvasPanelSlot>(OverlayImg->Slot))
				{
					const FAnchors TargetAnchors = BaseCanvasSlot->GetAnchors();
					const FVector2D TargetAlign = BaseCanvasSlot->GetAlignment();
					if (FXSlot->GetAnchors() != TargetAnchors)
					{
						FXSlot->SetAnchors(TargetAnchors);
					}
					if (!FXSlot->GetAlignment().Equals(TargetAlign, 0.001f))
					{
						FXSlot->SetAlignment(TargetAlign);
					}

					const bool bSlotStretched = !FMath::IsNearlyEqual(TargetAnchors.Minimum.X, TargetAnchors.Maximum.X)
						|| !FMath::IsNearlyEqual(TargetAnchors.Minimum.Y, TargetAnchors.Maximum.Y);
					if (bSlotStretched || (Style.bOverrideAnchor && Style.AnchorPreset == EUIForgeAnchorPreset::StretchFill))
					{
						const FVector2D GeomSize = TransformWidget->GetCachedGeometry().GetLocalSize();
						const bool bHasGeomX = FMath::IsFinite(GeomSize.X) && GeomSize.X >= 4.0f;
						const bool bHasGeomY = FMath::IsFinite(GeomSize.Y) && GeomSize.Y >= 4.0f;
						const FVector2D EffStretchPad(
							bHasGeomX ? FMath::Max(SafePad.X, -(GeomSize.X - 4.0f) * 0.5f) : FMath::Max(SafePad.X, 0.0f),
							bHasGeomY ? FMath::Max(SafePad.Y, -(GeomSize.Y - 4.0f) * 0.5f) : FMath::Max(SafePad.Y, 0.0f));
						if (bHasGeomX && bHasGeomY)
						{
							ComputedOverlaySize = FVector2D(
								FMath::Clamp(GeomSize.X + EffStretchPad.X * 2.0f, 4.0f, 16384.0f),
								FMath::Clamp(GeomSize.Y + EffStretchPad.Y * 2.0f, 4.0f, 16384.0f));
						}

						// In StretchFill mode, Offsets are (Left, Top, Right, Bottom) insets; negative SafePad produces positive inward inset.
						FMargin TargetOffsets = BaseCanvasSlot->GetOffsets();
						TargetOffsets.Left   = FMath::IsFinite(TargetOffsets.Left - EffStretchPad.X) ? FMath::Clamp(TargetOffsets.Left - EffStretchPad.X, -16384.0f, 16384.0f) : 0.0f;
						TargetOffsets.Top    = FMath::IsFinite(TargetOffsets.Top - EffStretchPad.Y) ? FMath::Clamp(TargetOffsets.Top - EffStretchPad.Y, -16384.0f, 16384.0f) : 0.0f;
						TargetOffsets.Right  = FMath::IsFinite(TargetOffsets.Right - EffStretchPad.X) ? FMath::Clamp(TargetOffsets.Right - EffStretchPad.X, -16384.0f, 16384.0f) : 0.0f;
						TargetOffsets.Bottom = FMath::IsFinite(TargetOffsets.Bottom - EffStretchPad.Y) ? FMath::Clamp(TargetOffsets.Bottom - EffStretchPad.Y, -16384.0f, 16384.0f) : 0.0f;
						if (FXSlot->GetOffsets() != TargetOffsets)
						{
							FXSlot->SetOffsets(TargetOffsets);
						}
					}
					else
					{
						const FVector2D BasePos = BaseCanvasSlot->GetPosition();
						FVector2D BaseSz = BaseCanvasSlot->GetSize();
						if (BaseCanvasSlot->GetAutoSize() || !FMath::IsFinite(BaseSz.X) || !FMath::IsFinite(BaseSz.Y) || BaseSz.X < 2.0f || BaseSz.Y < 2.0f)
						{
							const FVector2D GeomSize = TransformWidget->GetCachedGeometry().GetLocalSize();
							if (FMath::IsFinite(GeomSize.X) && FMath::IsFinite(GeomSize.Y) && GeomSize.X >= 2.0f && GeomSize.Y >= 2.0f)
							{
								BaseSz = GeomSize;
							}
						}
						const float SafeBaseW = (FMath::IsFinite(BaseSz.X) && BaseSz.X >= 0.0f) ? BaseSz.X : 4.0f;
						const float SafeBaseH = (FMath::IsFinite(BaseSz.Y) && BaseSz.Y >= 0.0f) ? BaseSz.Y : 4.0f;
						const float EffPadX = FMath::Max(SafePad.X, -(SafeBaseW - 4.0f) * 0.5f);
						const float EffPadY = FMath::Max(SafePad.Y, -(SafeBaseH - 4.0f) * 0.5f);
						const FVector2D TargetSize(
							FMath::Clamp(SafeBaseW + EffPadX * 2.0f, 4.0f, 16384.0f),
							FMath::Clamp(SafeBaseH + EffPadY * 2.0f, 4.0f, 16384.0f));
						const float RawPosX = BasePos.X - EffPadX * (1.0f - 2.0f * TargetAlign.X);
						const float RawPosY = BasePos.Y - EffPadY * (1.0f - 2.0f * TargetAlign.Y);
						const FVector2D TargetPos(
							FMath::IsFinite(RawPosX) ? FMath::Clamp(RawPosX, -16384.0f, 16384.0f) : 0.0f,
							FMath::IsFinite(RawPosY) ? FMath::Clamp(RawPosY, -16384.0f, 16384.0f) : 0.0f);
						if (!FXSlot->GetPosition().Equals(TargetPos, 0.25f))
						{
							FXSlot->SetPosition(TargetPos);
						}
						if (!FXSlot->GetSize().Equals(TargetSize, 0.25f))
						{
							FXSlot->SetSize(TargetSize);
						}
						ComputedOverlaySize = TargetSize;
					}

					const int32 TargetZ = BaseCanvasSlot->GetZOrder() + FMath::Clamp(Layer.ZOffset, -10, 50);
					if (FXSlot->GetZOrder() != TargetZ)
					{
						FXSlot->SetZOrder(TargetZ);
					}
				}
			}
			else if (IsValid(OverlayImg))
			{
				const FVector2D GeomSize = IsValid(VisualWidget)
					? VisualWidget->GetCachedGeometry().GetLocalSize()
					: TransformWidget->GetCachedGeometry().GetLocalSize();
				const bool bHasGeomX = FMath::IsFinite(GeomSize.X) && GeomSize.X >= 4.0f;
				const bool bHasGeomY = FMath::IsFinite(GeomSize.Y) && GeomSize.Y >= 4.0f;
				const FVector2D EffOverlayPad(
					bHasGeomX ? FMath::Max(SafePad.X, -(GeomSize.X - 4.0f) * 0.5f) : FMath::Max(SafePad.X, 0.0f),
					bHasGeomY ? FMath::Max(SafePad.Y, -(GeomSize.Y - 4.0f) * 0.5f) : FMath::Max(SafePad.Y, 0.0f));
				if (bHasGeomX && bHasGeomY)
				{
					ComputedOverlaySize = FVector2D(
						FMath::Clamp(GeomSize.X + EffOverlayPad.X * 2.0f, 4.0f, 16384.0f),
						FMath::Clamp(GeomSize.Y + EffOverlayPad.Y * 2.0f, 4.0f, 16384.0f));
				}

				if (UOverlaySlot* OverlaySlot = Cast<UOverlaySlot>(OverlayImg->Slot))
				{
					// Negative SafePad yields positive inward inset margin on UOverlaySlot, clamped so live size >= 4px.
					const FMargin TargetPad(-EffOverlayPad.X, -EffOverlayPad.Y, -EffOverlayPad.X, -EffOverlayPad.Y);
					if (OverlaySlot->GetHorizontalAlignment() != HAlign_Fill)
					{
						OverlaySlot->SetHorizontalAlignment(HAlign_Fill);
					}
					if (OverlaySlot->GetVerticalAlignment() != VAlign_Fill)
					{
						OverlaySlot->SetVerticalAlignment(VAlign_Fill);
					}
					if (OverlaySlot->GetPadding() != TargetPad)
					{
						OverlaySlot->SetPadding(TargetPad);
					}
				}
			}
		}

		const float SafeW = FMath::IsFinite(ComputedOverlaySize.X) ? FMath::Clamp(ComputedOverlaySize.X, 4.0f, 16384.0f) : 4.0f;
		const float SafeH = FMath::IsFinite(ComputedOverlaySize.Y) ? FMath::Clamp(ComputedOverlaySize.Y, 4.0f, 16384.0f) : 4.0f;
		const float RawAspect = SafeW / SafeH;
		const float AspectRatio = FMath::IsFinite(RawAspect) ? FMath::Clamp(RawAspect, 0.05f, 20.0f) : 1.0f;
		const float ClampedSpeed = FMath::IsFinite(EffectiveSpeed) ? FMath::Clamp(EffectiveSpeed, 0.0f, 80.0f) : 0.0f;
		const float ClampedIntensity = FMath::IsFinite(SafeIntensity) ? FMath::Clamp(SafeIntensity, 0.0f, 5.0f) : 1.0f;
		const float ClampedOpacity = FMath::IsFinite(SafeOpacity) ? FMath::Clamp(SafeOpacity, 0.0f, 1.0f) : 0.65f;

		if (IsValid(FXMID))
		{
			const bool bForce = (!Cache || !Cache->bHasOverlayParams);
			if (bForce || !Cache->LastOverlayColor.Equals(SafeOverlayColor, KINDA_SMALL_NUMBER))
			{
				FXMID->SetVectorParameterValue(TEXT("Color"), SafeOverlayColor);
				FXMID->SetVectorParameterValue(TEXT("TintColor"), SafeOverlayColor);
				if (Cache) { Cache->LastOverlayColor = SafeOverlayColor; }
			}
			if (bForce || !FMath::IsNearlyEqual(Cache->LastOverlaySpeed, ClampedSpeed, KINDA_SMALL_NUMBER))
			{
				FXMID->SetScalarParameterValue(TEXT("Speed"), ClampedSpeed);
				if (Cache) { Cache->LastOverlaySpeed = ClampedSpeed; }
			}
			if (bForce || !FMath::IsNearlyEqual(Cache->LastOverlayIntensity, ClampedIntensity, KINDA_SMALL_NUMBER))
			{
				FXMID->SetScalarParameterValue(TEXT("Intensity"), ClampedIntensity);
				if (Cache) { Cache->LastOverlayIntensity = ClampedIntensity; }
			}
			if (bForce || !FMath::IsNearlyEqual(Cache->LastOverlayOpacity, ClampedOpacity, KINDA_SMALL_NUMBER))
			{
				FXMID->SetScalarParameterValue(TEXT("Opacity"), ClampedOpacity);
				if (Cache) { Cache->LastOverlayOpacity = ClampedOpacity; }
			}
			if (bForce || !FMath::IsNearlyEqual(Cache->LastOverlayScale, SafeOverlayScale, KINDA_SMALL_NUMBER))
			{
				FXMID->SetScalarParameterValue(TEXT("Scale"), SafeOverlayScale);
				if (Cache) { Cache->LastOverlayScale = SafeOverlayScale; }
			}
			if (bForce || !FMath::IsNearlyEqual(Cache->LastOverlayFeather, SafeOverlayFeather, KINDA_SMALL_NUMBER))
			{
				FXMID->SetScalarParameterValue(TEXT("Feather"), SafeOverlayFeather);
				if (Cache) { Cache->LastOverlayFeather = SafeOverlayFeather; }
			}
			if (bForce || !FMath::IsNearlyEqual(Cache->LastOverlayCornerRadius, SafeCornerRadius, KINDA_SMALL_NUMBER))
			{
				FXMID->SetScalarParameterValue(TEXT("CornerRadius"), SafeCornerRadius);
				if (Cache) { Cache->LastOverlayCornerRadius = SafeCornerRadius; }
			}
			if (bForce || !FMath::IsNearlyEqual(Cache->LastOverlayAspectRatio, AspectRatio, KINDA_SMALL_NUMBER))
			{
				FXMID->SetScalarParameterValue(TEXT("AspectRatio"), AspectRatio);
				if (Cache) { Cache->LastOverlayAspectRatio = AspectRatio; }
			}
			if (Cache)
			{
				Cache->bHasOverlayParams = true;
			}
		}
	}

	void ApplyButtonStateBrushes(
		UButton* Button,
		const FSlateBrush& DisplayedNormalBrush,
		const FSlateBrush& FallbackBaseBrush,
		const FSlateBrush* HoveredBrushOverride,
		const FSlateBrush* PressedBrushOverride,
		const FSlateBrush* DisabledBrushOverride,
		const FLinearColor& TintColor,
		bool bKeepBaseDisabledDimming,
		const FMargin& BasePressedPadding,
		bool bForceDisabled = false)
	{
		if (!IsValid(Button))
		{
			return;
		}

		const bool bMaterialDriven = (Cast<UMaterialInterface>(FallbackBaseBrush.GetResourceObject()) != nullptr);
		FButtonStyle BtnStyle = Button->GetStyle();

		FSlateBrush DisabledBrush;
		if (DisabledBrushOverride != nullptr)
		{
			DisabledBrush = *DisabledBrushOverride;
		}
		else
		{
			DisabledBrush = FallbackBaseBrush;
			if (bKeepBaseDisabledDimming)
			{
				DisabledBrush.TintColor = FSlateColor(FLinearColor(0.45f, 0.45f, 0.45f, 0.7f));
			}
		}

		if (bForceDisabled)
		{
			BtnStyle.SetNormal(DisabledBrush);
			BtnStyle.SetHovered(DisabledBrush);
			BtnStyle.SetPressed(DisabledBrush);
			BtnStyle.SetDisabled(DisabledBrush);
			Button->SetStyle(BtnStyle);
			Button->SetBackgroundColor(TintColor);
			return;
		}

		BtnStyle.SetNormal(DisplayedNormalBrush);

		if (HoveredBrushOverride != nullptr)
		{
			FSlateBrush HoveredBrush = *HoveredBrushOverride;
			if (HoveredBrush.TintColor.IsColorSpecified())
			{
				const FLinearColor HC = HoveredBrush.TintColor.GetSpecifiedColor();
				HoveredBrush.TintColor = FSlateColor(FLinearColor(
					FMath::IsFinite(HC.R) ? FMath::Clamp(HC.R, 0.0f, 1.12f) : 1.0f,
					FMath::IsFinite(HC.G) ? FMath::Clamp(HC.G, 0.0f, 1.12f) : 1.0f,
					FMath::IsFinite(HC.B) ? FMath::Clamp(HC.B, 0.0f, 1.12f) : 1.0f,
					FMath::IsFinite(HC.A) ? FMath::Clamp(HC.A, 0.0f, 1.0f) : 1.0f));
			}
			BtnStyle.SetHovered(HoveredBrush);
		}
		else
		{
			FSlateBrush HoveredBrush = FallbackBaseBrush;
			if (!bMaterialDriven)
			{
				HoveredBrush.TintColor = FSlateColor(FLinearColor(1.12f, 1.12f, 1.12f, 1.0f));
			}
			BtnStyle.SetHovered(HoveredBrush);
		}

		if (PressedBrushOverride != nullptr)
		{
			BtnStyle.SetPressed(*PressedBrushOverride);
			BtnStyle.PressedPadding = BtnStyle.NormalPadding;
		}
		else
		{
			FSlateBrush PressedBrush = FallbackBaseBrush;
			if (!bMaterialDriven)
			{
				PressedBrush.TintColor = FSlateColor(FLinearColor(0.76f, 0.76f, 0.76f, 1.0f));
			}
			BtnStyle.SetPressed(PressedBrush);
			BtnStyle.PressedPadding = BasePressedPadding;
		}

		BtnStyle.SetDisabled(DisabledBrush);

		Button->SetStyle(BtnStyle);
		Button->SetBackgroundColor(TintColor);
	}

	void DiscardFXOverlayImage(UImage* OverlayImg, UWidgetTree* Tree)
	{
		if (!IsValid(OverlayImg) || OverlayImg->HasAnyFlags(RF_BeginDestroyed))
		{
			return;
		}
		if (!IsEngineExitRequested() && !IsGarbageCollecting() && UObjectInitialized())
		{
			OverlayImg->RemoveFromParent();
			if (IsValid(Tree) && !Tree->HasAnyFlags(RF_BeginDestroyed))
			{
				Tree->RemoveWidget(OverlayImg);
			}
			OverlayImg->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional | REN_DoNotDirty);
			OverlayImg->MarkAsGarbage();
		}
	}

	FMargin SanitizeMargin9Slice(const FMargin& InMargin)
	{
		return FMargin(
			FMath::IsFinite(InMargin.Left) ? FMath::Clamp(InMargin.Left, 0.0f, 0.49f) : 0.0f,
			FMath::IsFinite(InMargin.Top) ? FMath::Clamp(InMargin.Top, 0.0f, 0.49f) : 0.0f,
			FMath::IsFinite(InMargin.Right) ? FMath::Clamp(InMargin.Right, 0.0f, 0.49f) : 0.0f,
			FMath::IsFinite(InMargin.Bottom) ? FMath::Clamp(InMargin.Bottom, 0.0f, 0.49f) : 0.0f);
	}

	void ApplyAutoShrinkFont(FSlateFontInfo& FontInfo, const FText& TextToFit, const UWidget* VisualWidget, const FVector2D& KnownSize, bool bAutoWrap)
	{
		const FString Str = TextToFit.ToString();
		if (Str.IsEmpty())
		{
			return;
		}
		float AvailW = KnownSize.X;
		float AvailH = KnownSize.Y;
		if ((AvailW <= 12.0f || AvailH <= 12.0f) && IsValid(VisualWidget))
		{
			if (const TSharedPtr<SWidget> Cached = VisualWidget->GetCachedWidget())
			{
				const FVector2D LocalSize = Cached->GetCachedGeometry().GetLocalSize();
				if (AvailW <= 12.0f && FMath::IsFinite(LocalSize.X))
				{
					AvailW = LocalSize.X;
				}
				if (AvailH <= 12.0f && FMath::IsFinite(LocalSize.Y))
				{
					AvailH = LocalSize.Y;
				}
			}
		}
		if (AvailW <= 12.0f || !FMath::IsFinite(AvailW))
		{
			return;
		}

		// Estimate worst-case horizontal width gently and step font size down cleanly to >= 8pt.
		const float MinFontPt = 8.0f;
		float CandidatePt = FMath::IsFinite(FontInfo.Size) ? FMath::Clamp(FontInfo.Size, MinFontPt, 140.0f) : 14.0f;
		const float CharCount = static_cast<float>(Str.Len());
		const float UsableW = FMath::Max(AvailW - 4.0f, 8.0f);
		const float UsableH = (AvailH > 12.0f && FMath::IsFinite(AvailH)) ? AvailH : 0.0f;

		while (CandidatePt > MinFontPt)
		{
			const float EstCharW = FMath::Max(CandidatePt * 0.56f, 3.0f);
			const float CharsPerLine = FMath::Max(FMath::FloorToFloat(UsableW / EstCharW), 1.0f);
			const float NeededLines = bAutoWrap ? FMath::CeilToFloat(CharCount / CharsPerLine) : 1.0f;
			const bool bWidthFits = bAutoWrap ? true : ((CharCount * EstCharW) <= UsableW);
			const bool bHeightFits = (!bAutoWrap || UsableH <= 0.0f) ? true : ((NeededLines * CandidatePt * 1.28f) <= UsableH);
			if (bWidthFits && bHeightFits)
			{
				break;
			}
			CandidatePt = FMath::Max(MinFontPt, CandidatePt - 1.0f);
		}
		FontInfo.Size = CandidatePt;
	}

	void RestoreProgressBarTrackAndPercent(UProgressBar* ProgressBar, const FUIForgeRegisteredWidget& Entry)
	{
		if (!IsValid(ProgressBar))
		{
			return;
		}

		FProgressBarStyle BarStyle = ProgressBar->GetWidgetStyle();
		BarStyle.SetBackgroundImage(Entry.BaseProgressBarStyle.BackgroundImage);
		BarStyle.SetMarqueeImage(Entry.BaseProgressBarStyle.MarqueeImage);
		ProgressBar->SetWidgetStyle(BarStyle);
		const float SafePercent = FMath::IsFinite(Entry.CurrentFillPercent) ? FMath::Clamp(Entry.CurrentFillPercent, 0.0f, 1.0f) : 1.0f;
		ProgressBar->SetPercent(SafePercent);
	}
}

void UUIForgeController::InitializeAndBindWidget(UUserWidget* TargetWidget, UUIForgeThemeDataAsset* InTheme, bool bAutoDiscoverNamedWidgets)
{
	Unbind();

	if (!IsValid(TargetWidget))
	{
		return;
	}

	BoundWidget = TargetWidget;
	ActiveTheme = InTheme;
	bRootNeedsHiddenReset = true;

	if (IsValid(ActiveTheme))
	{
		ThemeChangedHandle = ActiveTheme->OnThemeChanged.AddUObject(this, &UUIForgeController::HandleThemeChanged);
	}

	if (bAutoDiscoverNamedWidgets)
	{
		DiscoverNamedWidgets();
	}

	RefreshAllElements();

	if (UWorld* World = GetTickableGameObjectWorld(); IsValid(World) && World->IsGameWorld() && !World->bIsTearingDown)
	{
		PlayScreenOpenSound();
		StartScreenMusic();
	}
}

UWidget* UUIForgeController::ResolveTransformTarget(UWidget* ChildWidget, USizeBox*& OutSizeBox)
{
	OutSizeBox = nullptr;
	if (!IsValid(ChildWidget))
	{
		return nullptr;
	}

	// 1. Preserve Canvas_<Name> wrapper convention when present in owning WidgetTree.
	if (UWidgetTree* OwningTree = ChildWidget->GetTypedOuter<UWidgetTree>())
	{
		const FName NamedCanvasKey(*(TEXT("Canvas_") + ChildWidget->GetName()));
		if (UWidget* NamedCanvas = OwningTree->FindWidget(NamedCanvasKey))
		{
			OutSizeBox = Cast<USizeBox>(NamedCanvas->GetParent());
			return NamedCanvas;
		}
	}

	// 2. Otherwise walk enclosing USizeBox or Canvas-slotted UOverlay wrapper.
	// Only promote the PRIMARY non-text visual child so sibling UTextBlock labels
	// (e.g. Label_<Name> / BottomLabel_<Name>) never share or fight over the parent's SizeBox/Overlay.
	UWidget* DirectParent = ChildWidget->GetParent();
	USizeBox* ParentSB = Cast<USizeBox>(DirectParent);
	UOverlay* ParentOverlay = Cast<UOverlay>(DirectParent);
	const bool bIsTextChild = ChildWidget->IsA<UTextBlock>();
	const bool bIsPrimaryOverlayChild = IsValid(ParentOverlay)
		&& !bIsTextChild
		&& (ParentOverlay->GetChildrenCount() == 1
			|| ParentOverlay->GetChildIndex(ChildWidget) == 0
			|| ParentOverlay->GetName().Equals(TEXT("Overlay_") + ChildWidget->GetName(), ESearchCase::IgnoreCase));

	if (IsValid(ParentOverlay) && !bIsPrimaryOverlayChild)
	{
		return ChildWidget;
	}
	if (!IsValid(ParentSB) && bIsPrimaryOverlayChild)
	{
		ParentSB = Cast<USizeBox>(ParentOverlay->GetParent());
	}

	OutSizeBox = ParentSB;
	if (IsValid(ParentSB))
	{
		return ParentSB;
	}
	if (bIsPrimaryOverlayChild && Cast<UCanvasPanelSlot>(ParentOverlay->Slot))
	{
		return ParentOverlay;
	}
	return ChildWidget;
}

void UUIForgeController::DiscoverNamedWidgets()
{
	UUserWidget* Widget = BoundWidget.Get();
	if (!IsValid(Widget) || !IsValid(Widget->WidgetTree))
	{
		return;
	}

	Widget->WidgetTree->ForEachWidget([this](UWidget* ChildWidget)
	{
		if (!IsValid(ChildWidget))
		{
			return;
		}

		// Auto-discover leaf visual & interactive controls only; skip structural/sizing wrappers cleanly.
		const bool bIsLeafVisual = ChildWidget->IsA<UButton>()
			|| ChildWidget->IsA<UBorder>()
			|| ChildWidget->IsA<UImage>()
			|| ChildWidget->IsA<UProgressBar>()
			|| ChildWidget->IsA<UTextBlock>()
			|| ChildWidget->IsA<UCheckBox>()
			|| ChildWidget->IsA<USlider>()
			|| ChildWidget->IsA<UEditableTextBox>();
		if (!bIsLeafVisual)
		{
			return;
		}

		const FName ElemName = ChildWidget->GetFName();
		if (ElemName.IsNone())
		{
			return;
		}

		const FString NameStr = ElemName.ToString();
		if (NameStr.StartsWith(TEXT("Size_")) || NameStr.StartsWith(TEXT("LabelSize_")) || NameStr.StartsWith(TEXT("UIF_FXOverlay_")) || NameStr.StartsWith(TEXT("UIF_SliderFill_")))
		{
			return;
		}

		USizeBox* ParentSB = nullptr;
		UWidget* TransformTarget = ResolveTransformTarget(ChildWidget, ParentSB);
		if (IsValid(TransformTarget))
		{
			RegisterWidgetElement(ElemName, TransformTarget, ChildWidget, ParentSB);
		}
	});
}

void UUIForgeController::RegisterWidgetElement(FName ElementName, UWidget* TransformWidget, UWidget* VisualWidget, USizeBox* SizeBoxWidget)
{
	if (ElementName.IsNone() || !IsValid(TransformWidget))
	{
		return;
	}

	FUIForgeRegisteredWidget& Entry = RegisteredElements.FindOrAdd(ElementName);
	Entry.ElementName = ElementName;
	Entry.TransformWidget = TransformWidget;
	Entry.VisualWidget = IsValid(VisualWidget) ? VisualWidget : TransformWidget;
	Entry.SizeBoxWidget = IsValid(SizeBoxWidget) ? SizeBoxWidget : Cast<USizeBox>(TransformWidget->GetParent());

	CaptureBaseState(Entry);
}

void UUIForgeController::SwapTheme(UUIForgeThemeDataAsset* NewTheme)
{
	if (ActiveTheme == NewTheme)
	{
		EmptyAllMIDs();
		EmptyAllFXLayers();
		EmptyAllSliderFillImages();
		RefreshAllElements();
		return;
	}

	if (IsValid(ActiveTheme) && ThemeChangedHandle.IsValid())
	{
		ActiveTheme->OnThemeChanged.Remove(ThemeChangedHandle);
	}
	ThemeChangedHandle.Reset();

	EmptyAllMIDs();
	EmptyAllFXLayers();
	EmptyAllSliderFillImages();

	// Prune stale weak widget references so long-lived controllers never accumulate dead entries across theme swaps.
	for (auto It = RegisteredElements.CreateIterator(); It; ++It)
	{
		if (!It.Value().TransformWidget.IsValid())
		{
			It.RemoveCurrent();
		}
	}

	ActiveTheme = NewTheme;

	if (IsValid(ActiveTheme))
	{
		ThemeChangedHandle = ActiveTheme->OnThemeChanged.AddUObject(this, &UUIForgeController::HandleThemeChanged);
		DiscoverNamedWidgets();
	}

	RefreshAllElements();

	if (UWorld* World = GetTickableGameObjectWorld(); IsValid(World) && World->IsGameWorld() && !World->bIsTearingDown)
	{
		USoundBase* DesiredMusic = IsValid(ActiveTheme) ? ActiveTheme->ScreenMusic.Get() : nullptr;
		if (DesiredMusic != ActiveScreenMusicAsset)
		{
			StartScreenMusic();
		}
	}
}

bool UUIForgeController::SwapThemeByName(const TMap<FName, UUIForgeThemeDataAsset*>& VariantThemes)
{
	if (VariantThemes.Num() == 0 || !IsValid(ActiveTheme))
	{
		return false;
	}

	const FName ActiveKey = ActiveTheme->GetFName();
	if (UUIForgeThemeDataAsset* const* FoundTheme = VariantThemes.Find(ActiveKey))
	{
		if (IsValid(*FoundTheme))
		{
			SwapTheme(*FoundTheme);
			return true;
		}
	}

	return false;
}

void UUIForgeController::RefreshAllElements()
{
	for (TPair<FName, FUIForgeRegisteredWidget>& Pair : RegisteredElements)
	{
		RefreshElement(Pair.Key);
	}

	// Second pass for USlider live fill + linked % readout so LinkedValueTextElement always wins even if refreshed earlier.
	if (IsValid(ActiveTheme))
	{
		for (TPair<FName, FUIForgeRegisteredWidget>& Pair : RegisteredElements)
		{
			if (Pair.Value.VisualWidget.IsValid() && Pair.Value.VisualWidget->IsA<USlider>())
			{
				if (const FUIForgeElementStyle* Style = ActiveTheme->FindElementStyle(Pair.Key))
				{
					SyncSliderLiveState(Pair.Value, *Style, true);
				}
			}
		}
	}
}

void UUIForgeController::RefreshElement(FName ElementName)
{
	FUIForgeRegisteredWidget* Entry = RegisteredElements.Find(ElementName);
	if (!Entry || !Entry->TransformWidget.IsValid())
	{
		RemoveElementMIDs(ElementName);
		RemoveElementFXLayers(ElementName);
		RemoveSliderFillImage(ElementName);
		return;
	}

	CaptureBaseState(*Entry);

	if (!IsValid(ActiveTheme))
	{
		RemoveElementMIDs(ElementName);
		RemoveElementFXLayers(ElementName);
		RemoveSliderFillImage(ElementName);
		RestoreBaseState(*Entry);
		return;
	}

	if (const FUIForgeElementStyle* Style = ActiveTheme->FindElementStyle(ElementName))
	{
		ApplyStyleToElement(*Entry, *Style);
	}
	else
	{
		RemoveElementMIDs(ElementName);
		RemoveElementFXLayers(ElementName);
		RemoveSliderFillImage(ElementName);
		RestoreBaseState(*Entry);
	}
}

void UUIForgeController::SetElementActiveState(FName ElementName, bool bActive)
{
	FUIForgeRegisteredWidget* Entry = RegisteredElements.Find(ElementName);
	if (!Entry || Entry->bIsActiveState == bActive)
	{
		return;
	}

	Entry->bIsActiveState = bActive;
	RefreshElement(ElementName);
}

bool UUIForgeController::IsElementActiveState(FName ElementName) const
{
	if (const FUIForgeRegisteredWidget* Entry = RegisteredElements.Find(ElementName))
	{
		return Entry->bIsActiveState;
	}
	return false;
}

void UUIForgeController::SetElementLockedState(FName ElementName, bool bLocked)
{
	FUIForgeRegisteredWidget* Entry = RegisteredElements.Find(ElementName);
	if (!Entry)
	{
		return;
	}

	Entry->bHasLockedStateOverride = true;
	Entry->bIsLockedState = bLocked;
	if (!Entry->bHasManualStateOverride)
	{
		Entry->CurrentLockBlend = bLocked ? 1.0f : 0.0f;
	}
	RefreshElement(ElementName);
}

void UUIForgeController::ClearElementLockedStateOverride(FName ElementName)
{
	FUIForgeRegisteredWidget* Entry = RegisteredElements.Find(ElementName);
	if (!Entry)
	{
		return;
	}

	Entry->bHasLockedStateOverride = false;
	if (!Entry->bHasManualStateOverride)
	{
		const FUIForgeElementStyle* Style = IsValid(ActiveTheme) ? ActiveTheme->FindElementStyle(ElementName) : nullptr;
		const bool bThemeLocked = Style ? Style->bLocked : false;
		Entry->bIsLockedState = bThemeLocked;
		Entry->CurrentLockBlend = bThemeLocked ? 1.0f : 0.0f;
	}
	RefreshElement(ElementName);
}

void UUIForgeController::SetElementManualStates(FName ElementName, float HoverAlpha, float PressAlpha, float LockAlpha, float SheenProgress)
{
	FUIForgeRegisteredWidget* Entry = RegisteredElements.Find(ElementName);
	if (!Entry)
	{
		return;
	}

	const float SafeHover = FMath::IsFinite(HoverAlpha) ? FMath::Clamp(HoverAlpha, 0.0f, 1.0f) : 0.0f;
	const float SafePress = FMath::IsFinite(PressAlpha) ? FMath::Clamp(PressAlpha, 0.0f, 1.0f) : 0.0f;
	const float SafeLock = FMath::IsFinite(LockAlpha) ? FMath::Clamp(LockAlpha, 0.0f, 1.0f) : 0.0f;
	const float SafeSheen = (FMath::IsFinite(SheenProgress) && SheenProgress >= 0.0f) ? FMath::Clamp(SheenProgress, 0.0f, 1.0f) : -1.0f;

	Entry->bHasManualStateOverride = true;
	Entry->ManualHoverAlpha = SafeHover;
	Entry->ManualPressAlpha = SafePress;
	Entry->ManualLockAlpha = SafeLock;
	Entry->ManualSheenProgress = SafeSheen;

	Entry->CurrentHoverBlend = SafeHover;
	Entry->CurrentPressBlend = SafePress;
	Entry->CurrentLockBlend = SafeLock;
	if (SafeSheen >= 0.0f)
	{
		Entry->CurrentSheenPhase = SafeSheen;
	}

	RefreshElement(ElementName);
}

void UUIForgeController::ClearElementManualStates(FName ElementName)
{
	FUIForgeRegisteredWidget* Entry = RegisteredElements.Find(ElementName);
	if (!Entry)
	{
		return;
	}

	Entry->bHasManualStateOverride = false;
	Entry->ManualHoverAlpha = 0.0f;
	Entry->ManualPressAlpha = 0.0f;
	Entry->ManualLockAlpha = 0.0f;
	Entry->ManualSheenProgress = -1.0f;
	Entry->CurrentHoverBlend = 0.0f;
	Entry->CurrentPressBlend = 0.0f;
	if (Entry->bHasLockedStateOverride)
	{
		Entry->CurrentLockBlend = Entry->bIsLockedState ? 1.0f : 0.0f;
	}
	RefreshElement(ElementName);
}

void UUIForgeController::ClearAllElementManualStates()
{
	TArray<FName> ChangedElements;
	for (TPair<FName, FUIForgeRegisteredWidget>& Pair : RegisteredElements)
	{
		FUIForgeRegisteredWidget& Entry = Pair.Value;
		const bool bHadManual = Entry.bHasManualStateOverride
			|| Entry.ManualHoverAlpha != 0.0f
			|| Entry.ManualPressAlpha != 0.0f
			|| Entry.ManualLockAlpha != 0.0f
			|| Entry.ManualSheenProgress != -1.0f;
		const bool bHadLockOverride = Entry.bHasLockedStateOverride;
		if (!bHadManual && !bHadLockOverride)
		{
			continue;
		}

		Entry.bHasManualStateOverride = false;
		Entry.ManualHoverAlpha = 0.0f;
		Entry.ManualPressAlpha = 0.0f;
		Entry.ManualLockAlpha = 0.0f;
		Entry.ManualSheenProgress = -1.0f;
		if (bHadManual)
		{
			Entry.CurrentHoverBlend = 0.0f;
			Entry.CurrentPressBlend = 0.0f;
		}

		Entry.bHasLockedStateOverride = false;
		const FUIForgeElementStyle* Style = IsValid(ActiveTheme) ? ActiveTheme->FindElementStyle(Pair.Key) : nullptr;
		const bool bThemeLocked = Style ? Style->bLocked : false;
		Entry.bIsLockedState = bThemeLocked;
		Entry.CurrentLockBlend = bThemeLocked ? 1.0f : 0.0f;

		ChangedElements.Add(Pair.Key);
	}

	for (const FName& ElementName : ChangedElements)
	{
		RefreshElement(ElementName);
	}
}

void UUIForgeController::SetBarProgress(FName ElementName, float Percent, float DamageFlash)
{
	const float SafePercent = FMath::IsFinite(Percent) ? Percent : 0.0f;
	const float SafeFlash = FMath::IsFinite(DamageFlash) ? DamageFlash : 0.0f;
	const float ClampedPercent = FMath::Clamp(SafePercent, 0.0f, 1.0f);
	const float ClampedFlash = FMath::Clamp(SafeFlash, 0.0f, 10.0f);

	TObjectPtr<UMaterialInstanceDynamic>* FoundMID = ActiveMIDs.Find(ElementName);
	const bool bMaterialDriven = (FoundMID != nullptr && IsValid(*FoundMID) && IsValid((*FoundMID)->GetMaterial()));

	FUIForgeRegisteredWidget* Entry = RegisteredElements.Find(ElementName);
	if (Entry)
	{
		Entry->CurrentFillPercent = ClampedPercent;
		if (ClampedFlash > 0.0f)
		{
			Entry->CurrentDamageFlash = FMath::Max(Entry->CurrentDamageFlash, ClampedFlash);
		}

		if (UProgressBar* ProgressBar = Cast<UProgressBar>(Entry->VisualWidget.Get()))
		{
			ProgressBar->SetPercent(bMaterialDriven ? 1.0f : ClampedPercent);
		}
	}

	if (bMaterialDriven)
	{
		(*FoundMID)->SetScalarParameterValue(TEXT("FillPercent"), ClampedPercent);
		if (Entry)
		{
			(*FoundMID)->SetScalarParameterValue(TEXT("DamageFlash"), Entry->CurrentDamageFlash);
		}
	}

	auto SyncOptionalStateMID = [ClampedPercent, Entry](TMap<FName, TObjectPtr<UMaterialInstanceDynamic>>& Map, FName Name)
	{
		if (TObjectPtr<UMaterialInstanceDynamic>* StateMID = Map.Find(Name))
		{
			if (IsValid(*StateMID))
			{
				(*StateMID)->SetScalarParameterValue(TEXT("FillPercent"), ClampedPercent);
				if (Entry)
				{
					(*StateMID)->SetScalarParameterValue(TEXT("DamageFlash"), Entry->CurrentDamageFlash);
				}
			}
		}
	};
	SyncOptionalStateMID(HoveredMIDs, ElementName);
	SyncOptionalStateMID(PressedMIDs, ElementName);
}

void UUIForgeController::SetElementMaterialScalar(FName ElementName, FName ParamName, float Value)
{
	if (ParamName.IsNone() || !FMath::IsFinite(Value))
	{
		return;
	}

	auto ApplyScalar = [ElementName, ParamName, Value](TMap<FName, TObjectPtr<UMaterialInstanceDynamic>>& Map)
	{
		if (TObjectPtr<UMaterialInstanceDynamic>* FoundMID = Map.Find(ElementName))
		{
			if (IsValid(*FoundMID))
			{
				(*FoundMID)->SetScalarParameterValue(ParamName, Value);
			}
		}
	};
	ApplyScalar(ActiveMIDs);
	ApplyScalar(HoveredMIDs);
	ApplyScalar(PressedMIDs);
}

void UUIForgeController::SetElementMaterialColor(FName ElementName, FName ParamName, FLinearColor Value)
{
	if (ParamName.IsNone())
	{
		return;
	}

	const FLinearColor SafeColor = UIForgeControllerPrivate::SanitizeLinearColor(Value);
	auto ApplyColor = [ElementName, ParamName, SafeColor](TMap<FName, TObjectPtr<UMaterialInstanceDynamic>>& Map)
	{
		if (TObjectPtr<UMaterialInstanceDynamic>* FoundMID = Map.Find(ElementName))
		{
			if (IsValid(*FoundMID))
			{
				(*FoundMID)->SetVectorParameterValue(ParamName, SafeColor);
			}
		}
	};
	ApplyColor(ActiveMIDs);
	ApplyColor(HoveredMIDs);
	ApplyColor(PressedMIDs);
}

void UUIForgeController::Unbind()
{
	const bool bObjectsSafe = !IsEngineExitRequested() && !IsGarbageCollecting() && UObjectInitialized();

	if (ThemeChangedHandle.IsValid())
	{
		if (bObjectsSafe && IsValid(ActiveTheme))
		{
			ActiveTheme->OnThemeChanged.Remove(ThemeChangedHandle);
		}
		ThemeChangedHandle.Reset();
	}

	if (bObjectsSafe)
	{
		for (TPair<FName, FUIForgeRegisteredWidget>& Pair : RegisteredElements)
		{
			if (Pair.Value.TransformWidget.IsValid())
			{
				RestoreBaseState(Pair.Value);
			}
		}
	}

	SharedParentClipRefCounts.Empty();
	RegisteredElements.Empty();
	EmptyAllMIDs();
	EmptyAllFXLayers();
	EmptyAllSliderFillImages();
	StopScreenMusic(false);
	ActiveTheme = nullptr;
	BoundWidget.Reset();
	bRootNeedsHiddenReset = false;
}

void UUIForgeController::BeginDestroy()
{
	if (ThemeChangedHandle.IsValid())
	{
		if (!IsEngineExitRequested() && !IsGarbageCollecting() && UObjectInitialized() && IsValid(ActiveTheme))
		{
			ActiveTheme->OnThemeChanged.Remove(ThemeChangedHandle);
		}
		ThemeChangedHandle.Reset();
	}

	StopScreenMusic(true);
	EmptyAllFXLayers();
	EmptyAllSliderFillImages();
	SharedParentClipRefCounts.Empty();

	Super::BeginDestroy();
}

ETickableTickType UUIForgeController::GetTickableTickType() const
{
	if (HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) || IsTemplate())
	{
		return ETickableTickType::Never;
	}

	return ETickableTickType::Conditional;
}

bool UUIForgeController::IsTickable() const
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return false;
	}

	if (IsTemplate() || !IsValid(this) || !BoundWidget.IsValid())
	{
		return false;
	}

	if (GetTickableGameObjectWorld() == nullptr)
	{
		return false;
	}

	const bool bAttachedOrBuilt = BoundWidget->IsInViewport()
		|| BoundWidget->GetParent() != nullptr
		|| BoundWidget->GetCachedWidget().IsValid();
	if (!bAttachedOrBuilt)
	{
		return false;
	}

	const ESlateVisibility RootVis = BoundWidget->GetVisibility();
	if (RootVis == ESlateVisibility::Collapsed || RootVis == ESlateVisibility::Hidden)
	{
		return bRootNeedsHiddenReset;
	}

	return true;
}

UWorld* UUIForgeController::GetTickableGameObjectWorld() const
{
	return BoundWidget.IsValid() ? BoundWidget->GetWorld() : nullptr;
}

TStatId UUIForgeController::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUIForgeController, STATGROUP_Tickables);
}

void UUIForgeController::ResetElementJuiceAndMID(FName ElementName, FUIForgeRegisteredWidget& Entry)
{
	Entry.CurrentJuiceScale = 1.0f;
	Entry.CurrentHoverBlend = 0.0f;
	Entry.CurrentPressBlend = 0.0f;
	Entry.CurrentDamageFlash = 0.0f;
	Entry.IdlePulsePhase = 0.0f;
	Entry.FXAnimTime = 0.0;
	Entry.bSuppressCurrentPress = false;
	Entry.bWasButtonHovered = false;
	Entry.bWasButtonPressed = false;
	Entry.bHadKeyboardFocus = false;
	Entry.bHasActiveMotionTranslation = false;

	if (const TArray<FName>* LayerKeys = ElementFXLayerKeys.Find(ElementName))
	{
		for (const FName& LayerKey : *LayerKeys)
		{
			if (TObjectPtr<UImage>* FoundImg = ActiveFXLayerImages.Find(LayerKey))
			{
				if (IsValid(*FoundImg))
				{
					(*FoundImg)->SetVisibility(ESlateVisibility::Collapsed);
				}
			}
			if (FUIForgeOverlayRenderCache* Cache = OverlayRenderCaches.Find(LayerKey))
			{
				Cache->LastVisibility = ESlateVisibility::Collapsed;
			}
		}
	}

	if (TObjectPtr<UImage>* FoundFill = ActiveSliderFillImages.Find(ElementName))
	{
		if (IsValid(*FoundFill))
		{
			(*FoundFill)->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (TObjectPtr<UImage>* FoundTrack = ActiveSliderTrackImages.Find(ElementName))
	{
		if (IsValid(*FoundTrack))
		{
			(*FoundTrack)->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (TObjectPtr<UImage>* FoundThumb = ActiveSliderThumbImages.Find(ElementName))
	{
		if (IsValid(*FoundThumb))
		{
			(*FoundThumb)->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	Entry.bHasSliderLiveCache = false;

	if (UWidget* TransformWidget = Entry.TransformWidget.Get())
	{
		const FUIForgeElementStyle* Style = IsValid(ActiveTheme) ? ActiveTheme->FindElementStyle(ElementName) : nullptr;
		const FVector2D BaseScale = UIForgeControllerPrivate::SanitizeScale2D(Style ? Style->Scale2D : Entry.BaseRenderScale);
		if (!BaseScale.Equals(Entry.LastAppliedScale, KINDA_SMALL_NUMBER))
		{
			TransformWidget->SetRenderScale(BaseScale);
			Entry.LastAppliedScale = BaseScale;
		}

		const FVector2D SafeStyleOffset = Style
			? FVector2D(
				FMath::IsFinite(Style->PositionOffset.X) ? FMath::Clamp(Style->PositionOffset.X, -4000.0f, 4000.0f) : 0.0f,
				FMath::IsFinite(Style->PositionOffset.Y) ? FMath::Clamp(Style->PositionOffset.Y, -4000.0f, 4000.0f) : 0.0f)
			: FVector2D::ZeroVector;
		const bool bOffsetViaCanvasSlot = (Cast<UCanvasPanelSlot>(TransformWidget->Slot) != nullptr)
			&& (!Entry.bIsStretchedCanvas || (Style && Style->bOverrideAnchor));
		const FVector2D ResetTrans = bOffsetViaCanvasSlot ? Entry.BaseRenderTranslation : (Entry.BaseRenderTranslation + SafeStyleOffset);
		if (!ResetTrans.Equals(Entry.LastAppliedTranslation, KINDA_SMALL_NUMBER))
		{
			TransformWidget->SetRenderTranslation(ResetTrans);
			Entry.LastAppliedTranslation = ResetTrans;
		}

		const float SafeAngle = (Style && FMath::IsFinite(Style->RotationAngle))
			? FMath::Clamp(Style->RotationAngle, -360.0f, 360.0f)
			: (FMath::IsFinite(Entry.BaseRenderAngle) ? FMath::Clamp(Entry.BaseRenderAngle, -360.0f, 360.0f) : 0.0f);
		if (!FMath::IsNearlyEqual(TransformWidget->GetRenderTransformAngle(), SafeAngle, KINDA_SMALL_NUMBER))
		{
			TransformWidget->SetRenderTransformAngle(SafeAngle);
		}
		const float SafeBaseOpacity = FMath::IsFinite(Entry.BaseRenderOpacity) ? FMath::Clamp(Entry.BaseRenderOpacity, 0.0f, 1.0f) : 1.0f;
		if (!FMath::IsNearlyEqual(TransformWidget->GetRenderOpacity(), SafeBaseOpacity, KINDA_SMALL_NUMBER))
		{
			TransformWidget->SetRenderOpacity(SafeBaseOpacity);
		}
	}

	if (TObjectPtr<UMaterialInstanceDynamic>* FoundMID = ActiveMIDs.Find(ElementName))
	{
		if (IsValid(*FoundMID))
		{
			(*FoundMID)->SetScalarParameterValue(TEXT("Hover"), 0.0f);
			(*FoundMID)->SetScalarParameterValue(TEXT("HoverAlpha"), 0.0f);
			(*FoundMID)->SetScalarParameterValue(TEXT("Pressed"), 0.0f);
			(*FoundMID)->SetScalarParameterValue(TEXT("PressAlpha"), 0.0f);
			(*FoundMID)->SetScalarParameterValue(TEXT("Locked"), Entry.CurrentLockBlend);
			(*FoundMID)->SetScalarParameterValue(TEXT("LockAlpha"), Entry.CurrentLockBlend);
			(*FoundMID)->SetScalarParameterValue(TEXT("DamageFlash"), 0.0f);
			if (Entry.bLastHadFocusRing)
			{
				(*FoundMID)->SetScalarParameterValue(TEXT("FocusRing"), 0.0f);
				(*FoundMID)->SetScalarParameterValue(TEXT("FocusAlpha"), 0.0f);
			}
		}
	}
	if (TObjectPtr<UMaterialInstanceDynamic>* FoundHoverMID = HoveredMIDs.Find(ElementName))
	{
		if (IsValid(*FoundHoverMID))
		{
			(*FoundHoverMID)->SetScalarParameterValue(TEXT("DamageFlash"), 0.0f);
			if (Entry.bLastHadFocusRing)
			{
				(*FoundHoverMID)->SetScalarParameterValue(TEXT("FocusRing"), 0.0f);
				(*FoundHoverMID)->SetScalarParameterValue(TEXT("FocusAlpha"), 0.0f);
			}
		}
	}
	if (TObjectPtr<UMaterialInstanceDynamic>* FoundPressMID = PressedMIDs.Find(ElementName))
	{
		if (IsValid(*FoundPressMID))
		{
			(*FoundPressMID)->SetScalarParameterValue(TEXT("DamageFlash"), 0.0f);
			if (Entry.bLastHadFocusRing)
			{
				(*FoundPressMID)->SetScalarParameterValue(TEXT("FocusRing"), 0.0f);
				(*FoundPressMID)->SetScalarParameterValue(TEXT("FocusAlpha"), 0.0f);
			}
		}
	}
}

void UUIForgeController::Tick(float DeltaTime)
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return;
	}

	if (IsTemplate() || !IsValid(this) || !BoundWidget.IsValid() || !IsValid(ActiveTheme))
	{
		return;
	}

	const ESlateVisibility RootVis = BoundWidget->GetVisibility();
	if (RootVis == ESlateVisibility::Collapsed || RootVis == ESlateVisibility::Hidden)
	{
		if (bRootNeedsHiddenReset)
		{
			for (TPair<FName, FUIForgeRegisteredWidget>& Pair : RegisteredElements)
			{
				ResetElementJuiceAndMID(Pair.Key, Pair.Value);
				Pair.Value.bNeedsElementHiddenReset = false;
			}
			bRootNeedsHiddenReset = false;
		}
		return;
	}

	bRootNeedsHiddenReset = true;

	// Keep looping background screen music alive even if bLooping wasn't ticked on the SoundWave asset.
	if (IsValid(ActiveScreenMusicComponent) && IsValid(ActiveTheme) && ActiveTheme->bEnableUIAudio && ActiveTheme->bLoopScreenMusic
		&& !ActiveScreenMusicComponent->IsPlaying())
	{
		if (UWorld* MusicWorld = GetTickableGameObjectWorld(); IsValid(MusicWorld) && MusicWorld->IsGameWorld() && !MusicWorld->bIsTearingDown)
		{
			ActiveScreenMusicComponent->Play();
		}
	}

	const float SafeDelta = FMath::IsFinite(DeltaTime) ? DeltaTime : 0.0f;
	const float ClampedDelta = FMath::Clamp(SafeDelta, 0.0f, 0.05f);
	const bool bJuiceEnabled = ActiveTheme->bEnableHoverPressJuice;

	struct FPass1Transform
	{
		FVector2D BaseScale = FVector2D(1.0f, 1.0f);
		FVector2D DesiredScale = FVector2D(1.0f, 1.0f);
		FVector2D BaseTrans = FVector2D::ZeroVector;
		FVector2D DesiredTrans = FVector2D::ZeroVector;
		bool bHasMotionTranslate = false;
		TArray<FName> DecalFXLayerKeys;
		TArray<FVector2D> DecalFXLocalTrans;
	};
	TMap<FName, FPass1Transform> Pass1Transforms;
	Pass1Transforms.Reserve(RegisteredElements.Num());

	for (TPair<FName, FUIForgeRegisteredWidget>& Pair : RegisteredElements)
	{
		FUIForgeRegisteredWidget& Entry = Pair.Value;
		UWidget* TransformWidget = Entry.TransformWidget.Get();
		if (!IsValid(TransformWidget))
		{
			continue;
		}

		const ESlateVisibility ElemVis = TransformWidget->GetVisibility();
		if (ElemVis == ESlateVisibility::Collapsed || ElemVis == ESlateVisibility::Hidden)
		{
			if (Entry.bNeedsElementHiddenReset)
			{
				ResetElementJuiceAndMID(Pair.Key, Entry);
				Entry.bNeedsElementHiddenReset = false;
			}
			continue;
		}

		Entry.bNeedsElementHiddenReset = true;

		const FUIForgeElementStyle* Style = ActiveTheme->FindElementStyle(Pair.Key);
		if (!Style)
		{
			continue;
		}

		// Live dynamic USlider active fill bar + linked % readout (diff-checked on normalized value; zero idle spam).
		if (Entry.VisualWidget.IsValid() && Entry.VisualWidget->IsA<USlider>())
		{
			SyncSliderLiveState(Entry, *Style, false);
		}

		const bool bEffectivelyLocked = Entry.bHasManualStateOverride
			? (FMath::IsFinite(Entry.ManualLockAlpha) && Entry.ManualLockAlpha >= 0.5f)
			: Entry.bIsLockedState;
		const bool bAnimEnabled = ActiveTheme->bEnableMaterialAnimations && Style->bEnableMaterialAnimation;
		const float ThemeSpeed = FMath::IsFinite(ActiveTheme->GlobalAnimSpeed) ? FMath::Clamp(ActiveTheme->GlobalAnimSpeed, 0.0f, 10.0f) : 1.0f;
		const float ElemSpeed = FMath::IsFinite(Style->AnimSpeedMultiplier) ? FMath::Clamp(Style->AnimSpeedMultiplier, 0.0f, 4.0f) : 1.0f;
		const float MotionBaseSpeed = ThemeSpeed * ElemSpeed;
		const float EffectiveSpeed = bAnimEnabled ? MotionBaseSpeed : 0.0f;
		const float SafeInterpSpeed = FMath::IsFinite(ActiveTheme->JuiceInterpSpeed) ? FMath::Clamp(ActiveTheme->JuiceInterpSpeed, 0.1f, 60.0f) : 16.0f;
		const float SafeDefaultHoverScale = FMath::IsFinite(ActiveTheme->DefaultHoverScale) ? FMath::Clamp(ActiveTheme->DefaultHoverScale, 0.5f, 2.0f) : 1.055f;
		const float SafeDefaultPressScale = FMath::IsFinite(ActiveTheme->DefaultPressScale) ? FMath::Clamp(ActiveTheme->DefaultPressScale, 0.5f, 2.0f) : 0.93f;
		const bool bIsButtonVisual = (Cast<UButton>(Entry.VisualWidget.Get()) != nullptr);
		const bool bButtonHasExplicitSprites = bIsButtonVisual && (
			IsValid(Style->HoveredSprite) || IsValid(Style->PressedSprite) ||
			IsValid(Style->ActiveHoveredSprite) || IsValid(Style->ActivePressedSprite));
		const float RawTargetHoverScale = Style->bOverrideJuice
			? (FMath::IsFinite(Style->HoverScale) ? FMath::Clamp(Style->HoverScale, 0.5f, 2.0f) : SafeDefaultHoverScale)
			: (bButtonHasExplicitSprites ? 1.0f : SafeDefaultHoverScale);
		const float RawTargetPressScale = Style->bOverrideJuice
			? (FMath::IsFinite(Style->PressScale) ? FMath::Clamp(Style->PressScale, 0.5f, 2.0f) : SafeDefaultPressScale)
			: (bButtonHasExplicitSprites ? 1.0f : SafeDefaultPressScale);
		const float TargetHoverScale = bEffectivelyLocked ? 1.0f : RawTargetHoverScale;
		const float TargetPressScale = bEffectivelyLocked ? 1.0f : RawTargetPressScale;

		if (Entry.bHasManualStateOverride)
		{
			Entry.bHadKeyboardFocus = false;
			Entry.CurrentHoverBlend = FMath::IsFinite(Entry.ManualHoverAlpha) ? FMath::Clamp(Entry.ManualHoverAlpha, 0.0f, 1.0f) : 0.0f;
			Entry.CurrentPressBlend = FMath::IsFinite(Entry.ManualPressAlpha) ? FMath::Clamp(Entry.ManualPressAlpha, 0.0f, 1.0f) : 0.0f;
			Entry.CurrentLockBlend = FMath::IsFinite(Entry.ManualLockAlpha) ? FMath::Clamp(Entry.ManualLockAlpha, 0.0f, 1.0f) : 0.0f;
			if (FMath::IsFinite(Entry.ManualSheenProgress) && Entry.ManualSheenProgress >= 0.0f)
			{
				Entry.CurrentSheenPhase = FMath::Clamp(Entry.ManualSheenProgress, 0.0f, 1.0f);
			}
			else if (EffectiveSpeed > KINDA_SMALL_NUMBER)
			{
				Entry.CurrentSheenPhase = UIForgeControllerPrivate::SanitizeSheenPhase(Entry.CurrentSheenPhase + ClampedDelta * 0.42f * EffectiveSpeed);
			}

			if (bJuiceEnabled)
			{
				const float TargetScale = bEffectivelyLocked
					? 1.0f
					: FMath::Lerp(
						FMath::Lerp(1.0f, TargetHoverScale, Entry.CurrentHoverBlend),
						TargetPressScale,
						Entry.CurrentPressBlend);
				Entry.CurrentJuiceScale = FMath::FInterpTo(Entry.CurrentJuiceScale, TargetScale, ClampedDelta, SafeInterpSpeed);
			}
			else
			{
				Entry.CurrentJuiceScale = 1.0f;
			}
		}
		else
		{
			bool bHovered = false;
			bool bPressed = false;
			if (const UButton* Button = Cast<UButton>(Entry.VisualWidget.Get()))
			{
				bHovered = Button->IsHovered();
				bPressed = Button->IsPressed();

				// Audio hooks & mobile double-tap guard (triggered only on clean edge transitions).
				if (bHovered && !Entry.bWasButtonHovered && !bEffectivelyLocked)
				{
					PlayElementSound(UIForgeControllerPrivate::ResolveElementSound(Style->HoveredSound, ActiveTheme->DefaultHoverSound));
				}
				if (bPressed && !Entry.bWasButtonPressed)
				{
					const double NowSec = FPlatformTime::Seconds();
					const float SafeCooldown = FMath::IsFinite(Style->DoubleTapCooldownSec)
						? FMath::Clamp(Style->DoubleTapCooldownSec, 0.05f, 2.0f)
						: 0.35f;
					const bool bBlockedByGuard = Style->bEnableDoubleTapGuard && (NowSec - Entry.LastPressTimeSec) < static_cast<double>(SafeCooldown);
					Entry.bSuppressCurrentPress = bBlockedByGuard;
					if (!bBlockedByGuard)
					{
						Entry.LastPressTimeSec = NowSec;
						PlayElementSound(bEffectivelyLocked
							? UIForgeControllerPrivate::ResolveElementSound(Style->LockedClickSound, ActiveTheme->DefaultLockedSound)
							: UIForgeControllerPrivate::ResolveElementSound(Style->PressedSound, ActiveTheme->DefaultClickSound));
					}
				}
				else if (!bPressed)
				{
					Entry.bSuppressCurrentPress = false;
				}
				Entry.bWasButtonHovered = bHovered;
				Entry.bWasButtonPressed = bPressed;
			}
			else if (const UCheckBox* CheckBox = Cast<UCheckBox>(Entry.VisualWidget.Get()))
			{
				Entry.bSuppressCurrentPress = false;
				Entry.bWasButtonHovered = false;
				Entry.bWasButtonPressed = false;
				const bool bCbHov = CheckBox->IsHovered();
				if (bCbHov && !Entry.bWasControlHovered && !bEffectivelyLocked)
				{
					PlayElementSound(UIForgeControllerPrivate::ResolveElementSound(Style->HoveredSound, ActiveTheme->DefaultHoverSound));
				}
				Entry.bWasControlHovered = bCbHov;

				const bool bChecked = CheckBox->IsChecked();
				if (!Entry.bHasCheckBoxAudioInit)
				{
					Entry.bWasCheckBoxChecked = bChecked;
					Entry.bHasCheckBoxAudioInit = true;
				}
				else if (bChecked != Entry.bWasCheckBoxChecked)
				{
					Entry.bWasCheckBoxChecked = bChecked;
					PlayElementSound(bEffectivelyLocked
						? UIForgeControllerPrivate::ResolveElementSound(Style->LockedClickSound, ActiveTheme->DefaultLockedSound)
						: UIForgeControllerPrivate::ResolveElementSound(Style->PressedSound, ActiveTheme->DefaultToggleSound));
				}
			}
			else if (const USlider* SliderCtrl = Cast<USlider>(Entry.VisualWidget.Get()))
			{
				Entry.bSuppressCurrentPress = false;
				Entry.bWasButtonHovered = false;
				Entry.bWasButtonPressed = false;
				const bool bSldHov = SliderCtrl->IsHovered();
				if (bSldHov && !Entry.bWasControlHovered && !bEffectivelyLocked)
				{
					PlayElementSound(UIForgeControllerPrivate::ResolveElementSound(Style->HoveredSound, ActiveTheme->DefaultHoverSound));
				}
				Entry.bWasControlHovered = bSldHov;

				const float CurNorm = FMath::Clamp(SliderCtrl->GetNormalizedValue(), 0.0f, 1.0f);
				if (Entry.LastSliderAudioNorm < 0.0f)
				{
					Entry.LastSliderAudioNorm = CurNorm;
				}
				else if (FMath::Abs(CurNorm - Entry.LastSliderAudioNorm) >= 0.045f)
				{
					const double NowSec = FPlatformTime::Seconds();
					if (NowSec - Entry.LastSliderAudioTimeSec >= 0.045)
					{
						Entry.LastSliderAudioNorm = CurNorm;
						Entry.LastSliderAudioTimeSec = NowSec;
						if (!bEffectivelyLocked)
						{
							PlayElementSound(UIForgeControllerPrivate::ResolveElementSound(Style->PressedSound, ActiveTheme->DefaultSliderTickSound));
						}
					}
				}
			}
			else if (const UEditableTextBox* TextCtrl = Cast<UEditableTextBox>(Entry.VisualWidget.Get()))
			{
				Entry.bSuppressCurrentPress = false;
				Entry.bWasButtonHovered = false;
				Entry.bWasButtonPressed = false;
				const bool bTxtHov = TextCtrl->IsHovered();
				if (bTxtHov && !Entry.bWasControlHovered && !bEffectivelyLocked)
				{
					PlayElementSound(UIForgeControllerPrivate::ResolveElementSound(Style->HoveredSound, ActiveTheme->DefaultHoverSound));
				}
				Entry.bWasControlHovered = bTxtHov;

				const bool bHasFoc = TextCtrl->HasKeyboardFocus();
				if (bHasFoc && !Entry.bWasTextBoxFocused && !bEffectivelyLocked)
				{
					PlayElementSound(UIForgeControllerPrivate::ResolveElementSound(Style->PressedSound, ActiveTheme->DefaultClickSound));
				}
				Entry.bWasTextBoxFocused = bHasFoc;
			}
			else
			{
				Entry.bSuppressCurrentPress = false;
				Entry.bWasButtonHovered = false;
				Entry.bWasButtonPressed = false;
				Entry.bWasControlHovered = false;
				Entry.bWasTextBoxFocused = false;
			}

			// Optional focus ring highlight (decoupled from HoverTarget and TargetScale).
			if (!bEffectivelyLocked && Style->bEnableFocusRing)
			{
				const UWidget* VisualW = Entry.VisualWidget.Get();
				const bool bHasKeyFocus = TransformWidget->HasKeyboardFocus() || (IsValid(VisualW) && VisualW->HasKeyboardFocus());
				Entry.bHadKeyboardFocus = bHasKeyFocus || bHovered || Entry.bIsActiveState;
			}
			else
			{
				Entry.bHadKeyboardFocus = false;
			}

			const bool bEffectivePressed = bPressed && !Entry.bSuppressCurrentPress;
			const float PressTarget = (!bEffectivelyLocked && bEffectivePressed) ? 1.0f : 0.0f;
			const float HoverTarget = (!bEffectivelyLocked && bHovered && !bEffectivePressed) ? 1.0f : 0.0f;

			if (bJuiceEnabled)
			{
				const float RawPulseAmp = Style->bOverrideJuice ? Style->IdlePulseAmplitude : 0.0f;
				const float RawPulseSpeed = Style->bOverrideJuice ? Style->IdlePulseSpeed : 0.0f;
				const float PulseAmp = FMath::IsFinite(RawPulseAmp) ? FMath::Clamp(RawPulseAmp, 0.0f, 0.5f) : 0.0f;
				const float PulseSpeed = FMath::IsFinite(RawPulseSpeed) ? FMath::Clamp(RawPulseSpeed, 0.0f, 20.0f) : 0.0f;
				const bool bHasScaleMotionFX = UIForgeControllerPrivate::HasScaleModifyingMotionFXLayer(*Style);

				float TargetScale = 1.0f;
				if (!bEffectivelyLocked)
				{
					if (bEffectivePressed)
					{
						TargetScale = TargetPressScale;
					}
					else if (bHovered)
					{
						TargetScale = TargetHoverScale;
					}
					else if (PulseAmp > KINDA_SMALL_NUMBER && PulseSpeed > KINDA_SMALL_NUMBER && !bHasScaleMotionFX)
					{
						Entry.IdlePulsePhase += ClampedDelta * PulseSpeed;
						TargetScale += FMath::Sin(Entry.IdlePulsePhase) * PulseAmp;
					}
				}

				Entry.CurrentJuiceScale = FMath::FInterpTo(Entry.CurrentJuiceScale, TargetScale, ClampedDelta, SafeInterpSpeed);
				Entry.CurrentHoverBlend = FMath::FInterpTo(Entry.CurrentHoverBlend, HoverTarget, ClampedDelta, SafeInterpSpeed);
				Entry.CurrentPressBlend = FMath::FInterpTo(Entry.CurrentPressBlend, PressTarget, ClampedDelta, SafeInterpSpeed);
			}
			else
			{
				Entry.CurrentJuiceScale = 1.0f;
				// Decoupled from juice: snap Hover/Press state immediately so quick clicks always show Pressed feedback.
				Entry.CurrentHoverBlend = HoverTarget;
				Entry.CurrentPressBlend = PressTarget;
			}

			Entry.CurrentLockBlend = FMath::FInterpTo(Entry.CurrentLockBlend, Entry.bIsLockedState ? 1.0f : 0.0f, ClampedDelta, SafeInterpSpeed);
			if (EffectiveSpeed > KINDA_SMALL_NUMBER)
			{
				Entry.CurrentSheenPhase = UIForgeControllerPrivate::SanitizeSheenPhase(Entry.CurrentSheenPhase + ClampedDelta * 0.42f * EffectiveSpeed);
			}
		}

		Entry.CurrentSheenPhase = UIForgeControllerPrivate::SanitizeSheenPhase(Entry.CurrentSheenPhase);

		// Drive stackable FX Animation Layers (Pass 1: pure-motion layers decoupled from material anim & juice toggles).
		FVector2D FXMotionScale(1.0f, 1.0f);
		FVector2D FXMotionOffset = FVector2D::ZeroVector;
		float FXMotionAngle = 0.0f;
		float FXMotionOpacity = 1.0f;
		bool bHasMotionScale = false;
		bool bHasMotionTranslate = false;
		bool bHasMotionAngle = false;
		bool bHasMotionOpacity = false;
		bool bHasCustomMotion = false;

		if (Style->FXLayers.Num() > 0)
		{
			if (MotionBaseSpeed > KINDA_SMALL_NUMBER && (!bEffectivelyLocked || bAnimEnabled))
			{
				Entry.FXAnimTime += static_cast<double>(ClampedDelta) * static_cast<double>(MotionBaseSpeed);
			}

			const int32 MaxTickLayers = FMath::Min(Style->FXLayers.Num(), 16);
			for (int32 LayerIdx = 0; LayerIdx < MaxTickLayers; ++LayerIdx)
			{
				const FUIForgeFXLayer& Layer = Style->FXLayers[LayerIdx];
				if (!Layer.bEnabled || !UIForgeControllerPrivate::IsPureMotionFXLayerType(Layer.LayerType))
				{
					continue;
				}

				const float SafeOpacity = FMath::IsFinite(Layer.Opacity) ? FMath::Clamp(Layer.Opacity, 0.0f, 1.0f) : 0.65f;
				const float SafeSpeed = FMath::IsFinite(Layer.Speed) ? FMath::Clamp(Layer.Speed, 0.0f, 8.0f) : 1.0f;
				const float SafeIntensity = FMath::IsFinite(Layer.Intensity) ? FMath::Clamp(Layer.Intensity, 0.0f, 5.0f) : 1.0f;
				const double LayerTDouble = (FMath::IsFinite(Entry.FXAnimTime) && Entry.FXAnimTime >= 0.0)
					? (Entry.FXAnimTime * static_cast<double>(SafeSpeed))
					: 0.0;
				const float MotionAmp = SafeIntensity * SafeOpacity;

				if (!bEffectivelyLocked && MotionBaseSpeed > KINDA_SMALL_NUMBER && FMath::IsFinite(MotionAmp))
				{
					switch (Layer.LayerType)
					{
					case EUIForgeFXLayerType::PulseScale:
					{
						// Smooth breathing uniform scale (+/-0.03 * Intensity * Opacity)
						const float PhaseRad = static_cast<float>(FMath::Fmod(LayerTDouble * 2.8, UE_DOUBLE_TWO_PI));
						const float PulseDelta = FMath::Sin(PhaseRad) * 0.03f * MotionAmp;
						if (FMath::IsFinite(PulseDelta))
						{
							const float Factor = FMath::Clamp(1.0f + PulseDelta, 0.5f, 1.8f);
							FXMotionScale.X *= Factor;
							FXMotionScale.Y *= Factor;
							bHasMotionScale = true;
						}
						break;
					}
					case EUIForgeFXLayerType::Heartbeat:
					{
						// Periodic double-beat (lub-dub at 0.0..0.35s, calm rest 0.35..1.6s)
						const float Cycle = static_cast<float>(FMath::Fmod(LayerTDouble, 1.6));
						float Beat = 0.0f;
						if (Cycle < 0.14f)
						{
							Beat = FMath::Sin((Cycle / 0.14f) * PI);
						}
						else if (Cycle >= 0.19f && Cycle < 0.35f)
						{
							Beat = 0.72f * FMath::Sin(((Cycle - 0.19f) / 0.16f) * PI);
						}
						const float HeartDelta = Beat * 0.085f * MotionAmp;
						if (FMath::IsFinite(HeartDelta))
						{
							const float Factor = FMath::Clamp(1.0f + HeartDelta, 0.5f, 1.8f);
							FXMotionScale.X *= Factor;
							FXMotionScale.Y *= Factor;
							bHasMotionScale = true;
						}
						break;
					}
					case EUIForgeFXLayerType::BouncePop:
					{
						// Snappy squash-and-stretch + slight -Y hop
						const float PhaseRad = static_cast<float>(FMath::Fmod(LayerTDouble * 3.8, UE_DOUBLE_TWO_PI));
						const float Wave = FMath::Sin(PhaseRad);
						const float Stretch = Wave * 0.045f * MotionAmp;
						const float HopY = -FMath::Abs(Wave) * 4.5f * MotionAmp;
						if (FMath::IsFinite(Stretch))
						{
							FXMotionScale.X *= FMath::Clamp(1.0f - Stretch * 0.85f, 0.5f, 1.8f);
							FXMotionScale.Y *= FMath::Clamp(1.0f + Stretch, 0.5f, 1.8f);
							bHasMotionScale = true;
						}
						if (FMath::IsFinite(HopY))
						{
							FXMotionOffset.Y += HopY;
							bHasMotionTranslate = true;
						}
						break;
					}
					case EUIForgeFXLayerType::FloatBob:
					{
						// Smooth vertical sine (+/-6.0 * Intensity * Opacity px)
						const float PhaseRad = static_cast<float>(FMath::Fmod(LayerTDouble * 2.1, UE_DOUBLE_TWO_PI));
						const float BobY = FMath::Sin(PhaseRad) * 6.0f * MotionAmp;
						if (FMath::IsFinite(BobY))
						{
							FXMotionOffset.Y += BobY;
							bHasMotionTranslate = true;
						}
						break;
					}
					case EUIForgeFXLayerType::SwayTilt:
					{
						// Gentle rocking rotation (+/-3.5 * Intensity * Opacity deg)
						const float PhaseRad = static_cast<float>(FMath::Fmod(LayerTDouble * 1.9, UE_DOUBLE_TWO_PI));
						const float SwayDeg = FMath::Sin(PhaseRad) * 3.5f * MotionAmp;
						if (FMath::IsFinite(SwayDeg))
						{
							FXMotionAngle += SwayDeg;
							bHasMotionAngle = true;
						}
						break;
					}
					case EUIForgeFXLayerType::WiggleAttn:
					{
						// Periodic damped attention wiggle for first 0.65s of a 2.8s cycle (+/-4.5 deg, +/-1.5px)
						const float Cycle = static_cast<float>(FMath::Fmod(LayerTDouble, 2.8));
						if (Cycle < 0.65f)
						{
							const float Decay = FMath::Exp(-Cycle * 4.2f) * (1.0f - (Cycle / 0.65f));
							const float Osc = FMath::Sin(Cycle * 28.0f) * Decay;
							const float WiggleDeg = Osc * 4.5f * MotionAmp;
							const float WiggleX = Osc * 1.5f * MotionAmp;
							if (FMath::IsFinite(WiggleDeg))
							{
								FXMotionAngle += WiggleDeg;
								bHasMotionAngle = true;
							}
							if (FMath::IsFinite(WiggleX))
							{
								FXMotionOffset.X += WiggleX;
								bHasMotionTranslate = true;
							}
						}
						break;
					}
					case EUIForgeFXLayerType::ImpactPunch:
					{
						// Quick recoil kick (Cycle 1.8s: fast pop & exponential settle on Scale + Y)
						const float Cycle = static_cast<float>(FMath::Fmod(LayerTDouble, 1.8));
						if (Cycle < 0.55f)
						{
							const float Attack = FMath::Clamp(Cycle / 0.04f, 0.0f, 1.0f);
							const float Settle = FMath::Exp(-Cycle * 8.5f) * (1.0f - (Cycle / 0.55f));
							const float Kick = Attack * Settle;
							const float ScaleBoost = Kick * 0.14f * MotionAmp;
							const float KickY = -Kick * 5.0f * MotionAmp;
							if (FMath::IsFinite(ScaleBoost))
							{
								const float Factor = FMath::Clamp(1.0f + ScaleBoost, 0.5f, 1.8f);
								FXMotionScale.X *= Factor;
								FXMotionScale.Y *= Factor;
								bHasMotionScale = true;
							}
							if (FMath::IsFinite(KickY))
							{
								FXMotionOffset.Y += KickY;
								bHasMotionTranslate = true;
							}
						}
						break;
					}
					case EUIForgeFXLayerType::OpacityPulse:
					{
						// Smooth breathing alpha: Lerp(1.0, 1.0 - 0.28 * Clamp(Opacity, 0, 1), 0.5 + 0.5*Sin)
						const float MinAlpha = FMath::Clamp(1.0f - 0.28f * SafeOpacity, 0.15f, 1.0f);
						const float PhaseRad = static_cast<float>(FMath::Fmod(LayerTDouble * 2.4, UE_DOUBLE_TWO_PI));
						const float AlphaWave = 0.5f + 0.5f * FMath::Sin(PhaseRad);
						const float LayerOpacity = FMath::Lerp(1.0f, MinAlpha, AlphaWave);
						if (FMath::IsFinite(LayerOpacity))
						{
							FXMotionOpacity *= FMath::Clamp(LayerOpacity, 0.15f, 1.0f);
							bHasMotionOpacity = true;
						}
						break;
					}
					case EUIForgeFXLayerType::DriftOrbit:
					{
						// Subtle Lissajous figure-8 micro-drift (X = 2.5*Sin(T), Y = 1.8*Sin(2*T))
						const float PhaseX = static_cast<float>(FMath::Fmod(LayerTDouble * 1.4, UE_DOUBLE_TWO_PI));
						const float PhaseY = static_cast<float>(FMath::Fmod(LayerTDouble * 2.8, UE_DOUBLE_TWO_PI));
						const float DriftX = FMath::Sin(PhaseX) * 2.5f * MotionAmp;
						const float DriftY = FMath::Sin(PhaseY) * 1.8f * MotionAmp;
						if (FMath::IsFinite(DriftX) && FMath::IsFinite(DriftY))
						{
							FXMotionOffset.X += DriftX;
							FXMotionOffset.Y += DriftY;
							bHasMotionTranslate = true;
						}
						break;
					}
					case EUIForgeFXLayerType::ShakeJitter:
					{
						// Crisp combat micro-shake
						const float Amp = 3.5f * MotionAmp;
						const float PhaseX = static_cast<float>(FMath::Fmod(LayerTDouble * 31.0, UE_DOUBLE_TWO_PI));
						const float PhaseY = static_cast<float>(FMath::Fmod(LayerTDouble * 23.0, UE_DOUBLE_TWO_PI));
						const float ShakeX = FMath::Sin(PhaseX) * Amp;
						const float ShakeY = FMath::Cos(PhaseY) * Amp * 0.7f;
						if (FMath::IsFinite(ShakeX) && FMath::IsFinite(ShakeY))
						{
							FXMotionOffset.X += ShakeX;
							FXMotionOffset.Y += ShakeY;
							bHasMotionTranslate = true;
						}
						break;
					}
					case EUIForgeFXLayerType::CustomMotion:
					{
						const FUIForgeCustomMotionRecipe& Recipe = Layer.CustomMotionRecipe;
						const float CycleSec = FMath::IsFinite(Recipe.CycleSec) ? FMath::Clamp(Recipe.CycleSec, 0.1f, 30.0f) : 2.0f;
						const float CycleT = static_cast<float>(FMath::Fmod(LayerTDouble, static_cast<double>(CycleSec)));
						const int32 TermCount = FMath::Min(Recipe.Terms.Num(), 32);
						for (int32 TermIdx = 0; TermIdx < TermCount; ++TermIdx)
						{
							const FUIForgeCustomMotionTerm& Term = Recipe.Terms[TermIdx];
							const float Freq = FMath::IsFinite(Term.Freq) ? FMath::Clamp(Term.Freq, 0.0f, 20.0f) : 0.0f;
							const float Phase = FMath::IsFinite(Term.Phase) ? FMath::Clamp(Term.Phase, -100.0f, 100.0f) : 0.0f;
							const float Decay = FMath::IsFinite(Term.Decay) ? FMath::Clamp(Term.Decay, 0.0f, 20.0f) : 0.0f;

							float SafeAmp = FMath::IsFinite(Term.Amp) ? Term.Amp : 0.0f;
							switch (Term.Channel)
							{
							case EUIForgeMotionChannel::TranslateX:
							case EUIForgeMotionChannel::TranslateY:
								SafeAmp = FMath::Clamp(SafeAmp, -200.0f, 200.0f);
								break;
							case EUIForgeMotionChannel::ScaleX:
							case EUIForgeMotionChannel::ScaleY:
								SafeAmp = FMath::Clamp(SafeAmp, -1.0f, 1.0f);
								break;
							case EUIForgeMotionChannel::RotateDeg:
								SafeAmp = FMath::Clamp(SafeAmp, -180.0f, 180.0f);
								break;
							case EUIForgeMotionChannel::Opacity:
								SafeAmp = FMath::Clamp(SafeAmp, -1.0f, 1.0f);
								break;
							default:
								SafeAmp = 0.0f;
								break;
							}

							const float OmegaT = (CycleT * Freq) * UE_TWO_PI + Phase;
							float Sample = 0.0f;
							switch (Term.Wave)
							{
							case EUIForgeMotionWave::Sin:
								Sample = FMath::Sin(OmegaT);
								break;
							case EUIForgeMotionWave::Cos:
								Sample = FMath::Cos(OmegaT);
								break;
							case EUIForgeMotionWave::AbsSin:
								Sample = FMath::Abs(FMath::Sin(OmegaT));
								break;
							case EUIForgeMotionWave::PulseDecay:
								Sample = FMath::Sin(OmegaT) * FMath::Exp(-Decay * CycleT);
								break;
							case EUIForgeMotionWave::NoiseStep:
							{
								// Convert radian Phase to cycles so NoiseStep matches Sin/Cos/AbsSin/PulseDecay phase units.
								const float PhaseCycles = Phase / UE_TWO_PI;
								const float StepIdx = FMath::FloorToFloat(CycleT * FMath::Max(Freq, 0.1f) + PhaseCycles);
								Sample = FMath::Frac(FMath::Sin(StepIdx * 12.9898f + 78.233f) * 43758.5453f) * 2.0f - 1.0f;
								break;
							}
							default:
								Sample = 0.0f;
								break;
							}

							if (Term.Wave != EUIForgeMotionWave::PulseDecay && Decay > KINDA_SMALL_NUMBER)
							{
								Sample *= FMath::Exp(-Decay * CycleT);
							}

							const float DeltaVal = Sample * SafeAmp * MotionAmp;
							if (!FMath::IsFinite(DeltaVal))
							{
								continue;
							}

							bHasCustomMotion = true;
							switch (Term.Channel)
							{
							case EUIForgeMotionChannel::TranslateX:
								FXMotionOffset.X += DeltaVal;
								bHasMotionTranslate = true;
								break;
							case EUIForgeMotionChannel::TranslateY:
								FXMotionOffset.Y += DeltaVal;
								bHasMotionTranslate = true;
								break;
							case EUIForgeMotionChannel::ScaleX:
								FXMotionScale.X *= FMath::Clamp(1.0f + DeltaVal, 0.5f, 1.8f);
								bHasMotionScale = true;
								break;
							case EUIForgeMotionChannel::ScaleY:
								FXMotionScale.Y *= FMath::Clamp(1.0f + DeltaVal, 0.5f, 1.8f);
								bHasMotionScale = true;
								break;
							case EUIForgeMotionChannel::RotateDeg:
								FXMotionAngle += DeltaVal;
								bHasMotionAngle = true;
								break;
							case EUIForgeMotionChannel::Opacity:
								FXMotionOpacity *= FMath::Clamp(1.0f + DeltaVal, 0.15f, 1.0f);
								bHasMotionOpacity = true;
								break;
							default:
								break;
							}
						}
						break;
					}
					default:
						break;
					}
				}
			}
		}

		// Compose scale cleanly: apply clamped motion scale ([0.5, 1.8]) and clamp final DesiredScale to [0.25, 4.0] per axis.
		const FVector2D SafeBaseScale = UIForgeControllerPrivate::SanitizeScale2D(Style->Scale2D);
		const FVector2D ClampedMotionScale = bHasMotionScale
			? FVector2D(
				FMath::IsFinite(FXMotionScale.X) ? FMath::Clamp(FXMotionScale.X, 0.5f, 1.8f) : 1.0f,
				FMath::IsFinite(FXMotionScale.Y) ? FMath::Clamp(FXMotionScale.Y, 0.5f, 1.8f) : 1.0f)
			: FVector2D(1.0f, 1.0f);
		const float SafeJuiceScale = FMath::IsFinite(Entry.CurrentJuiceScale) ? Entry.CurrentJuiceScale : 1.0f;
		const float RawScaleX = SafeBaseScale.X * SafeJuiceScale * ClampedMotionScale.X;
		const float RawScaleY = SafeBaseScale.Y * SafeJuiceScale * ClampedMotionScale.Y;
		const FVector2D DesiredScale(
			FMath::IsFinite(RawScaleX) ? FMath::Clamp(RawScaleX, 0.25f, 4.0f) : SafeBaseScale.X,
			FMath::IsFinite(RawScaleY) ? FMath::Clamp(RawScaleY, 0.25f, 4.0f) : SafeBaseScale.Y);

		// Always keep translation synced cleanly: apply clamped offset (±40px / ±200px for custom) when motion is active, or reset cleanly to base.
		const FVector2D SafeStyleOffset(
			FMath::IsFinite(Style->PositionOffset.X) ? FMath::Clamp(Style->PositionOffset.X, -4000.0f, 4000.0f) : 0.0f,
			FMath::IsFinite(Style->PositionOffset.Y) ? FMath::Clamp(Style->PositionOffset.Y, -4000.0f, 4000.0f) : 0.0f);
		const bool bOffsetViaCanvasSlot = (Cast<UCanvasPanelSlot>(TransformWidget->Slot) != nullptr)
			&& (!Entry.bIsStretchedCanvas || Style->bOverrideAnchor);
		const FVector2D BaseTrans = bOffsetViaCanvasSlot ? Entry.BaseRenderTranslation : (Entry.BaseRenderTranslation + SafeStyleOffset);
		const float OffsetClampLimit = bHasCustomMotion ? 200.0f : 40.0f;
		const FVector2D ClampedMotionOffset = bHasMotionTranslate
			? FVector2D(
				FMath::IsFinite(FXMotionOffset.X) ? FMath::Clamp(FXMotionOffset.X, -OffsetClampLimit, OffsetClampLimit) : 0.0f,
				FMath::IsFinite(FXMotionOffset.Y) ? FMath::Clamp(FXMotionOffset.Y, -OffsetClampLimit, OffsetClampLimit) : 0.0f)
			: FVector2D::ZeroVector;
		const FVector2D DesiredTrans = bHasMotionTranslate ? (BaseTrans + ClampedMotionOffset) : BaseTrans;
		Entry.bHasActiveMotionTranslation = bHasMotionTranslate;

		// Defer SetRenderScale / SetRenderTranslation to Pass 1.5 so Button Decal followers stay 100% deterministic.
		FPass1Transform& P1T = Pass1Transforms.Add(Pair.Key);
		P1T.BaseScale = SafeBaseScale;
		P1T.DesiredScale = DesiredScale;
		P1T.BaseTrans = BaseTrans;
		P1T.DesiredTrans = DesiredTrans;
		P1T.bHasMotionTranslate = bHasMotionTranslate;

		// Always keep rotation angle synced cleanly: apply clamped delta when motion is active, or reset to SafeBaseAngle.
		const float SafeBaseAngle = FMath::IsFinite(Style->RotationAngle) ? FMath::Clamp(Style->RotationAngle, -360.0f, 360.0f) : 0.0f;
		const float AngleClampLimit = bHasCustomMotion ? 180.0f : 25.0f;
		const float ClampedMotionAngle = (bHasMotionAngle && FMath::IsFinite(FXMotionAngle))
			? FMath::Clamp(FXMotionAngle, -AngleClampLimit, AngleClampLimit)
			: 0.0f;
		const float DesiredAngle = bHasMotionAngle ? (SafeBaseAngle + ClampedMotionAngle) : SafeBaseAngle;
		if (!FMath::IsNearlyEqual(TransformWidget->GetRenderTransformAngle(), DesiredAngle, KINDA_SMALL_NUMBER))
		{
			TransformWidget->SetRenderTransformAngle(DesiredAngle);
		}

		// Always keep opacity synced cleanly: multiply BaseRenderOpacity by clamped motion opacity ([0.15, 1.0]).
		const float SafeBaseOpacity = FMath::IsFinite(Entry.BaseRenderOpacity) ? FMath::Clamp(Entry.BaseRenderOpacity, 0.0f, 1.0f) : 1.0f;
		const float MotionOpacity = (bHasMotionOpacity && FMath::IsFinite(FXMotionOpacity))
			? FMath::Clamp(FXMotionOpacity, 0.15f, 1.0f)
			: 1.0f;
		const float DesiredOpacity = FMath::Clamp(SafeBaseOpacity * MotionOpacity, 0.0f, 1.0f);
		if (!FMath::IsNearlyEqual(TransformWidget->GetRenderOpacity(), DesiredOpacity, KINDA_SMALL_NUMBER))
		{
			TransformWidget->SetRenderOpacity(DesiredOpacity);
		}

		// Pass 2: sync FX overlay images and MIDs with final TransformWidget transform/opacity (cached to avoid redundant calls).
		if (Style->FXLayers.Num() > 0 && (ActiveFXLayerImages.Num() > 0 || ActiveFXLayerMIDs.Num() > 0))
		{
			const int32 MaxTickLayers = FMath::Min(Style->FXLayers.Num(), 16);
			for (int32 LayerIdx = 0; LayerIdx < MaxTickLayers; ++LayerIdx)
			{
				const FUIForgeFXLayer& Layer = Style->FXLayers[LayerIdx];
				if (!Layer.bEnabled)
				{
					continue;
				}

				const FName LayerKey(*FString::Printf(TEXT("%s__%d__%s"), *Pair.Key.ToString(), LayerIdx, *Layer.LayerName.ToString()));
				TObjectPtr<UImage>* FoundImg = ActiveFXLayerImages.Find(LayerKey);
				TObjectPtr<UMaterialInstanceDynamic>* FoundFXMID = ActiveFXLayerMIDs.Find(LayerKey);
				UImage* FoundOverlayImgPtr = (FoundImg != nullptr && IsValid(*FoundImg)) ? FoundImg->Get() : nullptr;
				UMaterialInstanceDynamic* FXMIDPtr = (FoundFXMID != nullptr && IsValid(*FoundFXMID)) ? FoundFXMID->Get() : nullptr;
				if (!IsValid(FoundOverlayImgPtr) && !IsValid(FXMIDPtr))
				{
					continue;
				}

				FUIForgeOverlayRenderCache& Cache = OverlayRenderCaches.FindOrAdd(LayerKey);
				const float SafeOpacity = FMath::IsFinite(Layer.Opacity) ? FMath::Clamp(Layer.Opacity, 0.0f, 1.0f) : 0.65f;
				const float SafeSpeed = FMath::IsFinite(Layer.Speed) ? FMath::Clamp(Layer.Speed, 0.0f, 8.0f) : 1.0f;
				const float SafeIntensity = FMath::IsFinite(Layer.Intensity) ? FMath::Clamp(Layer.Intensity, 0.0f, 5.0f) : 1.0f;
				const double LayerTDouble = (FMath::IsFinite(Entry.FXAnimTime) && Entry.FXAnimTime >= 0.0)
					? (Entry.FXAnimTime * static_cast<double>(SafeSpeed))
					: 0.0;
				const double ShaderLayerTDouble = bAnimEnabled ? LayerTDouble : 0.0;

				if (IsValid(FoundOverlayImgPtr))
				{
					const bool bIsDescendant = Entry.DescendantFXLayers.Contains(LayerKey);
					const bool bHasFXMID = IsValid(FXMIDPtr);
					FVector2D LocalTrans = FVector2D::ZeroVector;
					float LocalAngle = 0.0f;
					float OpacityMod = 1.0f;
					const ESlateVisibility TargetVis = Layer.bIsOverlayEffect
						? ESlateVisibility::HitTestInvisible
						: ESlateVisibility::SelfHitTestInvisible;

					if (!Layer.bIsOverlayEffect)
					{
						if (Layer.LayerType == EUIForgeFXLayerType::SpriteGlow)
						{
							const float PhaseRad = static_cast<float>(FMath::Fmod(ShaderLayerTDouble * 2.6, UE_DOUBLE_TWO_PI));
							OpacityMod = 0.72f + 0.28f * FMath::Sin(PhaseRad);
						}
						else if (Layer.LayerType == EUIForgeFXLayerType::SheenSweep)
						{
							const float Phase = UIForgeControllerPrivate::SanitizeSheenPhase(static_cast<float>(FMath::Fmod(ShaderLayerTDouble * 0.45, 1.0)));
							const float SweepPulse = FMath::Sin(Phase * PI);
							OpacityMod = 0.45f + 0.55f * SweepPulse;
							LocalTrans = FVector2D((Phase - 0.5f) * 18.0f * SafeIntensity, 0.0f);
						}
						else if (Layer.LayerType == EUIForgeFXLayerType::BorderOrbit)
						{
							const float PhaseAngle = static_cast<float>(FMath::Fmod(ShaderLayerTDouble * 1.6, UE_DOUBLE_TWO_PI));
							const float PhaseAlpha = static_cast<float>(FMath::Fmod(ShaderLayerTDouble * 3.0, UE_DOUBLE_TWO_PI));
							LocalAngle = FMath::Sin(PhaseAngle) * 6.0f * FMath::Clamp(SafeIntensity, 0.1f, 2.0f);
							OpacityMod = 0.78f + 0.22f * FMath::Cos(PhaseAlpha);
						}
					}

					const FVector2D TargetPivot(0.5f, 0.5f);
					const FVector2D TargetScale = bIsDescendant ? FVector2D(1.0f, 1.0f) : DesiredScale;
					const FVector2D TargetTrans = bIsDescendant ? LocalTrans : (DesiredTrans + LocalTrans);
					const float TargetAngle = bIsDescendant ? LocalAngle : (DesiredAngle + LocalAngle);

					// Keep SafeOpacity strictly on the MID Opacity scalar param when a shader MID is active; avoid Opacity^2.
					const float BaseLayerOpacity = (Layer.bIsOverlayEffect || bHasFXMID) ? 1.0f : SafeOpacity;
					const float ParentOpacityFactor = bIsDescendant ? 1.0f : DesiredOpacity;
					const float TargetImgOpacity = FMath::Clamp(BaseLayerOpacity * OpacityMod * ParentOpacityFactor, 0.0f, 1.0f);

					const bool bForceImg = !Cache.bHasImageState;
					if (bForceImg || Cache.LastVisibility != TargetVis)
					{
						FoundOverlayImgPtr->SetVisibility(TargetVis);
						Cache.LastVisibility = TargetVis;
					}
					if (bForceImg || !Cache.LastPivot.Equals(TargetPivot, KINDA_SMALL_NUMBER))
					{
						FoundOverlayImgPtr->SetRenderTransformPivot(TargetPivot);
						Cache.LastPivot = TargetPivot;
					}
					const bool bDeferScaleTransToPass15 = (!bIsDescendant && !Style->FollowButtonElement.IsNone());
					if (bDeferScaleTransToPass15)
					{
						if (FPass1Transform* CurP1T = Pass1Transforms.Find(Pair.Key))
						{
							CurP1T->DecalFXLayerKeys.Add(LayerKey);
							CurP1T->DecalFXLocalTrans.Add(LocalTrans);
						}
					}
					else
					{
						if (bForceImg || !Cache.LastScale.Equals(TargetScale, KINDA_SMALL_NUMBER))
						{
							FoundOverlayImgPtr->SetRenderScale(TargetScale);
							Cache.LastScale = TargetScale;
						}
						if (bForceImg || !Cache.LastTranslation.Equals(TargetTrans, KINDA_SMALL_NUMBER))
						{
							FoundOverlayImgPtr->SetRenderTranslation(TargetTrans);
							Cache.LastTranslation = TargetTrans;
						}
					}
					if (bForceImg || !FMath::IsNearlyEqual(Cache.LastAngle, TargetAngle, KINDA_SMALL_NUMBER))
					{
						FoundOverlayImgPtr->SetRenderTransformAngle(TargetAngle);
						Cache.LastAngle = TargetAngle;
					}
					if (bForceImg || !FMath::IsNearlyEqual(Cache.LastOpacity, TargetImgOpacity, KINDA_SMALL_NUMBER))
					{
						FoundOverlayImgPtr->SetRenderOpacity(TargetImgOpacity);
						Cache.LastOpacity = TargetImgOpacity;
					}
					Cache.bHasImageState = true;
				}

				if (IsValid(FXMIDPtr))
				{
					const float EnableAnimVal = bAnimEnabled ? 1.0f : 0.0f;
					const float LayerEffectiveSpeed = bAnimEnabled ? (MotionBaseSpeed * SafeSpeed) : 0.0f;
					const float LayerPhase = UIForgeControllerPrivate::SanitizeSheenPhase(static_cast<float>(FMath::Fmod(ShaderLayerTDouble * 0.45, 1.0)));
					const bool bForceMID = !Cache.bHasMIDParams;
					if (bForceMID || !FMath::IsNearlyEqual(Cache.LastEnableAnim, EnableAnimVal, KINDA_SMALL_NUMBER))
					{
						FXMIDPtr->SetScalarParameterValue(TEXT("bEnableAnim"), EnableAnimVal);
						Cache.LastEnableAnim = EnableAnimVal;
					}
					if (bForceMID || !FMath::IsNearlyEqual(Cache.LastAnimSpeed, LayerEffectiveSpeed, KINDA_SMALL_NUMBER))
					{
						FXMIDPtr->SetScalarParameterValue(TEXT("AnimSpeed"), LayerEffectiveSpeed);
						Cache.LastAnimSpeed = LayerEffectiveSpeed;
					}
					if (bForceMID || !FMath::IsNearlyEqual(Cache.LastSheen, LayerPhase, KINDA_SMALL_NUMBER))
					{
						FXMIDPtr->SetScalarParameterValue(TEXT("SheenProgress"), LayerPhase);
						Cache.LastSheen = LayerPhase;
					}
					if (bForceMID || !FMath::IsNearlyEqual(Cache.LastHover, Entry.CurrentHoverBlend, KINDA_SMALL_NUMBER))
					{
						FXMIDPtr->SetScalarParameterValue(TEXT("Hover"), Entry.CurrentHoverBlend);
						FXMIDPtr->SetScalarParameterValue(TEXT("HoverAlpha"), Entry.CurrentHoverBlend);
						Cache.LastHover = Entry.CurrentHoverBlend;
					}
					if (bForceMID || !FMath::IsNearlyEqual(Cache.LastPress, Entry.CurrentPressBlend, KINDA_SMALL_NUMBER))
					{
						FXMIDPtr->SetScalarParameterValue(TEXT("Pressed"), Entry.CurrentPressBlend);
						FXMIDPtr->SetScalarParameterValue(TEXT("PressAlpha"), Entry.CurrentPressBlend);
						Cache.LastPress = Entry.CurrentPressBlend;
					}
					if (bForceMID || !FMath::IsNearlyEqual(Cache.LastIntensity, SafeIntensity, KINDA_SMALL_NUMBER))
					{
						FXMIDPtr->SetScalarParameterValue(TEXT("GlowIntensity"), SafeIntensity);
						Cache.LastIntensity = SafeIntensity;
					}
					if (Layer.bIsOverlayEffect)
					{
						const FLinearColor SafeOverlayColor = SimulateColorblind(UIForgeControllerPrivate::SanitizeLinearColor(Layer.OverlayColor), ColorblindMode);
						UIForgeControllerPrivate::ApplyAdaptiveOverlayLayoutAndParams(
							FoundOverlayImgPtr,
							FXMIDPtr,
							Entry,
							*Style,
							Layer,
							TransformWidget,
							Entry.VisualWidget.Get(),
							SafeOverlayColor,
							SafeOpacity,
							LayerEffectiveSpeed,
							SafeIntensity,
							&Cache);
					}
					else if (Layer.LayerType == EUIForgeFXLayerType::WaveDistort)
					{
						const float WaveAmp = FMath::Clamp(0.02f * SafeIntensity, 0.0f, 0.25f);
						if (bForceMID || !FMath::IsNearlyEqual(Cache.LastWaveAmp, WaveAmp, KINDA_SMALL_NUMBER))
						{
							FXMIDPtr->SetScalarParameterValue(TEXT("WaveAmplitude"), WaveAmp);
							FXMIDPtr->SetScalarParameterValue(TEXT("HeatShimmerAmp"), WaveAmp);
							Cache.LastWaveAmp = WaveAmp;
						}
					}
					Cache.bHasMIDParams = true;
				}
			}
		}

		const bool bUpdateDamageFlash = Entry.CurrentDamageFlash > KINDA_SMALL_NUMBER;
		if (bUpdateDamageFlash)
		{
			Entry.CurrentDamageFlash = FMath::FInterpTo(Entry.CurrentDamageFlash, 0.0f, ClampedDelta, 6.0f);
			if (Entry.CurrentDamageFlash < 0.005f)
			{
				Entry.CurrentDamageFlash = 0.0f;
			}
		}

		const bool bFocusRingDisabledEdge = Entry.bLastHadFocusRing && !Style->bEnableFocusRing;
		const FLinearColor SimFocusRingColor = Style->bEnableFocusRing
			? SimulateColorblind(UIForgeControllerPrivate::SanitizeLinearColor(Style->FocusRingColor), ColorblindMode)
			: FLinearColor::White;
		const float FocusAlphaValue = (Style->bEnableFocusRing && Entry.bHadKeyboardFocus) ? 1.0f : 0.0f;

		if (TObjectPtr<UMaterialInstanceDynamic>* FoundMID = ActiveMIDs.Find(Pair.Key))
		{
			if (IsValid(*FoundMID))
			{
				(*FoundMID)->SetScalarParameterValue(TEXT("Hover"), Entry.CurrentHoverBlend);
				(*FoundMID)->SetScalarParameterValue(TEXT("HoverAlpha"), Entry.CurrentHoverBlend);
				(*FoundMID)->SetScalarParameterValue(TEXT("Pressed"), Entry.CurrentPressBlend);
				(*FoundMID)->SetScalarParameterValue(TEXT("PressAlpha"), Entry.CurrentPressBlend);
				(*FoundMID)->SetScalarParameterValue(TEXT("Locked"), Entry.CurrentLockBlend);
				(*FoundMID)->SetScalarParameterValue(TEXT("LockAlpha"), Entry.CurrentLockBlend);
				(*FoundMID)->SetScalarParameterValue(TEXT("SheenProgress"), Entry.CurrentSheenPhase);
				(*FoundMID)->SetScalarParameterValue(TEXT("DamageFlash"), Entry.CurrentDamageFlash);
				if (Style->bEnableFocusRing)
				{
					(*FoundMID)->SetScalarParameterValue(TEXT("FocusRing"), FocusAlphaValue);
					(*FoundMID)->SetScalarParameterValue(TEXT("FocusAlpha"), FocusAlphaValue);
					(*FoundMID)->SetVectorParameterValue(TEXT("FocusRingColor"), SimFocusRingColor);
				}
				else if (bFocusRingDisabledEdge)
				{
					(*FoundMID)->SetScalarParameterValue(TEXT("FocusRing"), 0.0f);
					(*FoundMID)->SetScalarParameterValue(TEXT("FocusAlpha"), 0.0f);
				}
			}
		}

		auto SyncStateMIDParams = [&Entry, bUpdateDamageFlash, Style, bFocusRingDisabledEdge, FocusAlphaValue, &SimFocusRingColor](TMap<FName, TObjectPtr<UMaterialInstanceDynamic>>& Map, FName Name)
		{
			if (TObjectPtr<UMaterialInstanceDynamic>* StateMID = Map.Find(Name))
			{
				if (IsValid(*StateMID))
				{
					(*StateMID)->SetScalarParameterValue(TEXT("Locked"), Entry.CurrentLockBlend);
					(*StateMID)->SetScalarParameterValue(TEXT("LockAlpha"), Entry.CurrentLockBlend);
					(*StateMID)->SetScalarParameterValue(TEXT("SheenProgress"), Entry.CurrentSheenPhase);
					if (Entry.bHasManualStateOverride)
					{
						(*StateMID)->SetScalarParameterValue(TEXT("Hover"), Entry.CurrentHoverBlend);
						(*StateMID)->SetScalarParameterValue(TEXT("HoverAlpha"), Entry.CurrentHoverBlend);
						(*StateMID)->SetScalarParameterValue(TEXT("Pressed"), Entry.CurrentPressBlend);
						(*StateMID)->SetScalarParameterValue(TEXT("PressAlpha"), Entry.CurrentPressBlend);
					}
					if (bUpdateDamageFlash)
					{
						(*StateMID)->SetScalarParameterValue(TEXT("DamageFlash"), Entry.CurrentDamageFlash);
					}
					if (Style->bEnableFocusRing)
					{
						(*StateMID)->SetScalarParameterValue(TEXT("FocusRing"), FocusAlphaValue);
						(*StateMID)->SetScalarParameterValue(TEXT("FocusAlpha"), FocusAlphaValue);
						(*StateMID)->SetVectorParameterValue(TEXT("FocusRingColor"), SimFocusRingColor);
					}
					else if (bFocusRingDisabledEdge)
					{
						(*StateMID)->SetScalarParameterValue(TEXT("FocusRing"), 0.0f);
						(*StateMID)->SetScalarParameterValue(TEXT("FocusAlpha"), 0.0f);
					}
				}
			}
		};
		SyncStateMIDParams(HoveredMIDs, Pair.Key);
		SyncStateMIDParams(PressedMIDs, Pair.Key);
		Entry.bLastHadFocusRing = Style->bEnableFocusRing;
	}

	// Pass 1.5: Apply final transforms deterministically (with Button Decal host scale + motion lockstep).
	for (const TPair<FName, FPass1Transform>& TItem : Pass1Transforms)
	{
		FUIForgeRegisteredWidget* EntryPtr = RegisteredElements.Find(TItem.Key);
		const FUIForgeElementStyle* Style = ActiveTheme->FindElementStyle(TItem.Key);
		if (!EntryPtr || !Style)
		{
			continue;
		}
		UWidget* TransformWidget = EntryPtr->TransformWidget.Get();
		UWidget* VisualWidget = EntryPtr->VisualWidget.Get();
		if (!IsValid(TransformWidget))
		{
			continue;
		}

		const FPass1Transform& T = TItem.Value;
		FVector2D FinalScale = T.DesiredScale;
		FVector2D FinalTrans = T.DesiredTrans;

		const bool bIsNonInteractive = !UIForgeControllerPrivate::IsInteractiveWidget(TransformWidget)
			&& !UIForgeControllerPrivate::IsInteractiveWidget(VisualWidget);
		if (bIsNonInteractive && !Style->FollowButtonElement.IsNone() && Style->FollowButtonElement != TItem.Key)
		{
			const FUIForgeRegisteredWidget* HostEntry = RegisteredElements.Find(Style->FollowButtonElement);
			const FPass1Transform* HostT = Pass1Transforms.Find(Style->FollowButtonElement);
			const FUIForgeElementStyle* HostStyle = ActiveTheme->FindElementStyle(Style->FollowButtonElement);
			// Guard: host must be a visible UButton/UCheckBox with no FollowButtonElement of its own (zero cycles/chains).
			if (HostEntry && HostT
				&& (!HostStyle || HostStyle->FollowButtonElement.IsNone())
				&& IsValid(HostEntry->TransformWidget.Get())
				&& IsValid(HostEntry->VisualWidget.Get())
				&& (HostEntry->VisualWidget->IsA<UButton>() || HostEntry->VisualWidget->IsA<UCheckBox>()))
			{
				const FVector2D HostDynScale(
					(HostT->BaseScale.X > KINDA_SMALL_NUMBER && FMath::IsFinite(HostT->DesiredScale.X / HostT->BaseScale.X))
						? FMath::Clamp(HostT->DesiredScale.X / HostT->BaseScale.X, 0.5f, 2.0f)
						: 1.0f,
					(HostT->BaseScale.Y > KINDA_SMALL_NUMBER && FMath::IsFinite(HostT->DesiredScale.Y / HostT->BaseScale.Y))
						? FMath::Clamp(HostT->DesiredScale.Y / HostT->BaseScale.Y, 0.5f, 2.0f)
						: 1.0f);
				const FVector2D HostMotionDelta = HostT->bHasMotionTranslate
					? (HostT->DesiredTrans - HostT->BaseTrans)
					: FVector2D::ZeroVector;

				FVector2D RadialShift = FVector2D::ZeroVector;
				if (const UCanvasPanelSlot* DecalCS = Cast<UCanvasPanelSlot>(TransformWidget->Slot))
				{
					if (const UCanvasPanelSlot* HostCS = Cast<UCanvasPanelSlot>(HostEntry->TransformWidget->Slot))
					{
						if (DecalCS->Parent == HostCS->Parent && IsValid(DecalCS->Parent))
						{
							const FVector2D DecalCenter = DecalCS->GetPosition() + (FVector2D(0.5f, 0.5f) - DecalCS->GetAlignment()) * DecalCS->GetSize();
							const FVector2D HostCenter = HostCS->GetPosition() + (FVector2D(0.5f, 0.5f) - HostCS->GetAlignment()) * HostCS->GetSize();
							const FVector2D Rel = DecalCenter - HostCenter;
							RadialShift = FVector2D(Rel.X * (HostDynScale.X - 1.0f), Rel.Y * (HostDynScale.Y - 1.0f));
						}
					}
				}

				const FVector2D SafeTotalDelta = (FMath::IsFinite(HostMotionDelta.X) && FMath::IsFinite(HostMotionDelta.Y)
					&& FMath::IsFinite(RadialShift.X) && FMath::IsFinite(RadialShift.Y))
					? (HostMotionDelta + RadialShift)
					: FVector2D::ZeroVector;

				FinalScale = FVector2D(
					FMath::Clamp(T.DesiredScale.X * HostDynScale.X, 0.1f, 4.0f),
					FMath::Clamp(T.DesiredScale.Y * HostDynScale.Y, 0.1f, 4.0f));
				FinalTrans = T.DesiredTrans + SafeTotalDelta;
			}
		}

		if (!FinalScale.Equals(EntryPtr->LastAppliedScale, KINDA_SMALL_NUMBER))
		{
			TransformWidget->SetRenderScale(FinalScale);
			EntryPtr->LastAppliedScale = FinalScale;
		}
		if (!FinalTrans.Equals(EntryPtr->LastAppliedTranslation, KINDA_SMALL_NUMBER))
		{
			TransformWidget->SetRenderTranslation(FinalTrans);
			EntryPtr->LastAppliedTranslation = FinalTrans;
		}

		// Write final transform once per non-descendant FX overlay on a decal element (zero double writes/frame).
		if (T.DecalFXLayerKeys.Num() > 0 && ActiveFXLayerImages.Num() > 0)
		{
			for (int32 FxIdx = 0; FxIdx < T.DecalFXLayerKeys.Num(); ++FxIdx)
			{
				const FName& LayerKey = T.DecalFXLayerKeys[FxIdx];
				const FVector2D LocalTrans = T.DecalFXLocalTrans[FxIdx];
				if (TObjectPtr<UImage>* FoundImg = ActiveFXLayerImages.Find(LayerKey))
				{
					if (IsValid(*FoundImg))
					{
						FUIForgeOverlayRenderCache& Cache = OverlayRenderCaches.FindOrAdd(LayerKey);
						const FVector2D SyncedTrans = FinalTrans + LocalTrans;
						if (!Cache.bHasImageState || !FinalScale.Equals(Cache.LastScale, KINDA_SMALL_NUMBER))
						{
							(*FoundImg)->SetRenderScale(FinalScale);
							Cache.LastScale = FinalScale;
						}
						if (!Cache.bHasImageState || !SyncedTrans.Equals(Cache.LastTranslation, KINDA_SMALL_NUMBER))
						{
							(*FoundImg)->SetRenderTranslation(SyncedTrans);
							Cache.LastTranslation = SyncedTrans;
						}
						Cache.bHasImageState = true;
					}
				}
			}
		}
	}
}

void UUIForgeController::CaptureBaseState(FUIForgeRegisteredWidget& Entry)
{
	if (Entry.bHasCapturedBase)
	{
		return;
	}

	UWidget* TransformWidget = Entry.TransformWidget.Get();
	UWidget* VisualWidget = Entry.VisualWidget.Get();
	if (!IsValid(TransformWidget))
	{
		return;
	}

	Entry.bHasCapturedBase = true;
	Entry.BaseVisibility = TransformWidget->GetVisibility();
	Entry.BaseVisualVisibility = IsValid(VisualWidget) ? VisualWidget->GetVisibility() : Entry.BaseVisibility;
	Entry.BaseRenderTranslation = TransformWidget->GetRenderTransform().Translation;
	Entry.BaseRenderScale = TransformWidget->GetRenderTransform().Scale;
	Entry.BaseRenderAngle = TransformWidget->GetRenderTransformAngle();
	const float RawBaseOpacity = TransformWidget->GetRenderOpacity();
	Entry.BaseRenderOpacity = FMath::IsFinite(RawBaseOpacity) ? FMath::Clamp(RawBaseOpacity, 0.0f, 1.0f) : 1.0f;
	Entry.LastAppliedScale = Entry.BaseRenderScale;
	Entry.LastAppliedTranslation = Entry.BaseRenderTranslation;

	if (const UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(TransformWidget->Slot))
	{
		const FAnchors Anchors = CanvasSlot->GetAnchors();
		Entry.BaseAnchors = Anchors;
		Entry.BaseAlignment = CanvasSlot->GetAlignment();
		Entry.BaseZOrder = CanvasSlot->GetZOrder();
		Entry.bIsStretchedCanvas = !FMath::IsNearlyEqual(Anchors.Minimum.X, Anchors.Maximum.X)
			|| !FMath::IsNearlyEqual(Anchors.Minimum.Y, Anchors.Maximum.Y);
		Entry.BaseCanvasPos = CanvasSlot->GetPosition();
		Entry.BaseSize = CanvasSlot->GetSize();
		Entry.BaseCanvasOffsets = CanvasSlot->GetOffsets();
		Entry.bBaseAutoSize = CanvasSlot->GetAutoSize();
	}

	if (const USizeBox* SB = Entry.SizeBoxWidget.Get())
	{
		Entry.bBaseWidthOverride = SB->IsWidthOverride();
		Entry.BaseWidthOverride = Entry.bBaseWidthOverride ? SB->GetWidthOverride() : 0.0f;
		Entry.bBaseHeightOverride = SB->IsHeightOverride();
		Entry.BaseHeightOverride = Entry.bBaseHeightOverride ? SB->GetHeightOverride() : 0.0f;
	}

	if (const UBorder* Border = Cast<UBorder>(VisualWidget))
	{
		Entry.BaseBorderBrush = Border->Background;
		Entry.BaseTint = Border->GetBrushColor();
	}
	else if (const UImage* Image = Cast<UImage>(VisualWidget))
	{
		Entry.BaseImageBrush = Image->GetBrush();
		Entry.BaseTint = Image->GetColorAndOpacity();
	}
	else if (const UButton* Button = Cast<UButton>(VisualWidget))
	{
		Entry.BaseButtonStyle = Button->GetStyle();
		Entry.BasePressedPadding = Entry.BaseButtonStyle.PressedPadding;
		Entry.BaseTint = Button->GetBackgroundColor();
	}
	else if (const UProgressBar* ProgressBar = Cast<UProgressBar>(VisualWidget))
	{
		Entry.BaseProgressBarStyle = ProgressBar->GetWidgetStyle();
		Entry.BaseTint = ProgressBar->GetFillColorAndOpacity();
		Entry.CurrentFillPercent = ProgressBar->GetPercent();
	}
	else if (const UCheckBox* CheckBox = Cast<UCheckBox>(VisualWidget))
	{
		Entry.BaseCheckBoxStyle = CheckBox->GetWidgetStyle();
		Entry.bHasBaseCheckBoxState = true;
	}
	else if (const USlider* Slider = Cast<USlider>(VisualWidget))
	{
		Entry.BaseSliderStyle = Slider->GetWidgetStyle();
		Entry.BaseSliderBarColor = Slider->GetSliderBarColor();
		Entry.BaseSliderHandleColor = Slider->GetSliderHandleColor();
		Entry.bHasBaseSliderState = true;
	}
	else if (const UEditableTextBox* TextBox = Cast<UEditableTextBox>(VisualWidget))
	{
		Entry.BaseEditableTextBoxStyle = UIForgeControllerPrivate::GetEditableTextBoxStyleCompat(TextBox);
		Entry.BaseEditableText = TextBox->GetText();
		Entry.BaseJustification = TextBox->GetJustification();
		Entry.bHasBaseEditableTextState = true;
		Entry.bEditableTextWasOverridden = false;
	}
	else if (const UTextBlock* TextBlock = Cast<UTextBlock>(VisualWidget))
	{
		Entry.BaseText = TextBlock->GetText();
		Entry.BaseTextColor = TextBlock->GetColorAndOpacity();
		Entry.BaseFontInfo = TextBlock->GetFont();
		Entry.BaseShadowOffset = TextBlock->GetShadowOffset();
		Entry.BaseShadowColor = TextBlock->GetShadowColorAndOpacity();
		if (const FByteProperty* JustProp = FindFProperty<FByteProperty>(UTextLayoutWidget::StaticClass(), TEXT("Justification")))
		{
			Entry.BaseJustification = static_cast<ETextJustify::Type>(JustProp->GetPropertyValue_InContainer(TextBlock));
		}
		else
		{
			Entry.BaseJustification = ETextJustify::Left;
		}
		if (const FBoolProperty* WrapProp = FindFProperty<FBoolProperty>(UTextLayoutWidget::StaticClass(), TEXT("AutoWrapText")))
		{
			Entry.bBaseAutoWrapText = WrapProp->GetPropertyValue_InContainer(TextBlock);
		}
		else
		{
			Entry.bBaseAutoWrapText = false;
		}
		Entry.bHasBaseTextState = true;
	}
}

void UUIForgeController::RestoreBaseState(FUIForgeRegisteredWidget& Entry)
{
	if (!Entry.bHasCapturedBase)
	{
		return;
	}

	UWidget* TransformWidget = Entry.TransformWidget.Get();
	UWidget* VisualWidget = Entry.VisualWidget.Get();
	if (!IsValid(TransformWidget))
	{
		return;
	}

	TransformWidget->SetVisibility(Entry.BaseVisibility);
	if (IsValid(VisualWidget) && VisualWidget != TransformWidget)
	{
		VisualWidget->SetVisibility(Entry.BaseVisualVisibility);
	}
	TransformWidget->SetRenderTranslation(Entry.BaseRenderTranslation);
	TransformWidget->SetRenderScale(Entry.BaseRenderScale);
	TransformWidget->SetRenderTransformAngle(Entry.BaseRenderAngle);
	const float SafeBaseOpacity = FMath::IsFinite(Entry.BaseRenderOpacity) ? FMath::Clamp(Entry.BaseRenderOpacity, 0.0f, 1.0f) : 1.0f;
	TransformWidget->SetRenderOpacity(SafeBaseOpacity);
	Entry.LastAppliedScale = Entry.BaseRenderScale;
	Entry.CurrentJuiceScale = 1.0f;
	Entry.CurrentHoverBlend = 0.0f;
	Entry.CurrentPressBlend = 0.0f;
	Entry.CurrentLockBlend = 0.0f;
	Entry.CurrentSheenPhase = 0.0f;
	Entry.CurrentDamageFlash = 0.0f;
	Entry.IdlePulsePhase = 0.0f;
	Entry.FXAnimTime = 0.0;
	Entry.bSuppressCurrentPress = false;
	Entry.bWasButtonHovered = false;
	Entry.bWasButtonPressed = false;
	Entry.LastAppliedTranslation = Entry.BaseRenderTranslation;
	Entry.bIsLockedState = false;
	Entry.bHasLockedStateOverride = false;
	Entry.bHasManualStateOverride = false;
	Entry.ManualHoverAlpha = 0.0f;
	Entry.ManualPressAlpha = 0.0f;
	Entry.ManualLockAlpha = 0.0f;
	Entry.ManualSheenProgress = -1.0f;
	Entry.bNeedsElementHiddenReset = false;
	Entry.bHadKeyboardFocus = false;
	Entry.bLastHadFocusRing = false;
	Entry.bLastHadProceduralFX = false;
	Entry.bLastHadColorTint = false;
	Entry.bLastHadShaderFX = false;
	Entry.bHasActiveMotionTranslation = false;
	Entry.DescendantFXLayers.Empty();
	Entry.TintedFXLayers.Empty();

	RestoreElementClipping(Entry);
	RemoveElementFXLayers(Entry.ElementName);

	if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(TransformWidget->Slot))
	{
		CanvasSlot->SetAnchors(Entry.BaseAnchors);
		CanvasSlot->SetAlignment(Entry.BaseAlignment);
		CanvasSlot->SetZOrder(Entry.BaseZOrder);
		if (!Entry.bIsStretchedCanvas)
		{
			CanvasSlot->SetAutoSize(Entry.bBaseAutoSize);
			CanvasSlot->SetPosition(Entry.BaseCanvasPos);
			CanvasSlot->SetSize(Entry.BaseSize);
		}
		else
		{
			CanvasSlot->SetOffsets(Entry.BaseCanvasOffsets);
		}
	}

	if (USizeBox* SB = Entry.SizeBoxWidget.Get())
	{
		if (Entry.bBaseWidthOverride)
		{
			SB->SetWidthOverride(Entry.BaseWidthOverride);
		}
		else
		{
			SB->ClearWidthOverride();
		}

		if (Entry.bBaseHeightOverride)
		{
			SB->SetHeightOverride(Entry.BaseHeightOverride);
		}
		else
		{
			SB->ClearHeightOverride();
		}
	}

	if (UBorder* Border = Cast<UBorder>(VisualWidget))
	{
		Border->SetBrush(Entry.BaseBorderBrush);
		Border->SetBrushColor(Entry.BaseTint);
	}
	else if (UImage* Image = Cast<UImage>(VisualWidget))
	{
		Image->SetBrush(Entry.BaseImageBrush);
		Image->SetColorAndOpacity(Entry.BaseTint);
	}
	else if (UButton* Button = Cast<UButton>(VisualWidget))
	{
		Button->SetStyle(Entry.BaseButtonStyle);
		Button->SetBackgroundColor(Entry.BaseTint);
	}
	else if (UProgressBar* ProgressBar = Cast<UProgressBar>(VisualWidget))
	{
		ProgressBar->SetWidgetStyle(Entry.BaseProgressBarStyle);
		ProgressBar->SetFillColorAndOpacity(Entry.BaseTint);
		UIForgeControllerPrivate::RestoreProgressBarTrackAndPercent(ProgressBar, Entry);
	}
	else if (UCheckBox* CheckBox = Cast<UCheckBox>(VisualWidget))
	{
		if (Entry.bHasBaseCheckBoxState)
		{
			CheckBox->SetWidgetStyle(Entry.BaseCheckBoxStyle);
		}
	}
	else if (USlider* Slider = Cast<USlider>(VisualWidget))
	{
		RemoveSliderFillImage(Entry.ElementName);
		Entry.LastSliderNormalizedValue = -1.0f;
		Entry.bHasSliderLiveCache = false;
		if (Entry.bHasBaseSliderState)
		{
			Slider->SetWidgetStyle(Entry.BaseSliderStyle);
			Slider->SetSliderBarColor(Entry.BaseSliderBarColor);
			Slider->SetSliderHandleColor(Entry.BaseSliderHandleColor);
		}
	}
	else if (UEditableTextBox* TextBox = Cast<UEditableTextBox>(VisualWidget))
	{
		if (Entry.bHasBaseEditableTextState)
		{
			UIForgeControllerPrivate::SetEditableTextBoxStyleCompat(TextBox, Entry.BaseEditableTextBoxStyle);
			TextBox->SetText(Entry.BaseEditableText);
			TextBox->SetJustification(Entry.BaseJustification);
			Entry.bEditableTextWasOverridden = false;
		}
	}
	else if (UTextBlock* TextBlock = Cast<UTextBlock>(VisualWidget))
	{
		if (Entry.bHasBaseTextState)
		{
			TextBlock->SetText(Entry.BaseText);
			TextBlock->SetColorAndOpacity(Entry.BaseTextColor);
			TextBlock->SetFont(Entry.BaseFontInfo);
			TextBlock->SetShadowOffset(Entry.BaseShadowOffset);
			TextBlock->SetShadowColorAndOpacity(Entry.BaseShadowColor);
			TextBlock->SetJustification(Entry.BaseJustification);
			TextBlock->SetAutoWrapText(Entry.bBaseAutoWrapText);
		}
	}
}

void UUIForgeController::ApplyStyleToElement(FUIForgeRegisteredWidget& Entry, const FUIForgeElementStyle& Style)
{
	UWidget* TransformWidget = Entry.TransformWidget.Get();
	UWidget* VisualWidget = Entry.VisualWidget.Get();
	if (!IsValid(TransformWidget))
	{
		return;
	}

	// Position, Anchor, Size & ZOrder
	const FVector2D SafeOffset(
		FMath::IsFinite(Style.PositionOffset.X) ? FMath::Clamp(Style.PositionOffset.X, -4000.0f, 4000.0f) : 0.0f,
		FMath::IsFinite(Style.PositionOffset.Y) ? FMath::Clamp(Style.PositionOffset.Y, -4000.0f, 4000.0f) : 0.0f);

	// Ref-counted overhang & offset text parent unclipping (restores cleanly when toggled off or reset to 0,0).
	SyncElementClipping(Entry, Style, SafeOffset);

	// Honor Style.bLocked as initial locked state if not manually overridden or explicitly set via SetElementLockedState
	if (!Entry.bHasManualStateOverride && !Entry.bHasLockedStateOverride)
	{
		Entry.bIsLockedState = Style.bLocked;
		Entry.CurrentLockBlend = Style.bLocked ? 1.0f : 0.0f;
	}

	// Visibility (restore interactive widgets to Visible so hidden buttons/controls become clickable again;
	// force HitTestInvisible on non-interactive visuals when bClickThrough or Button Decal link is active).
	const bool bTransformInteractive = UIForgeControllerPrivate::IsInteractiveWidget(TransformWidget);
	const bool bVisualInteractive = UIForgeControllerPrivate::IsInteractiveWidget(VisualWidget);
	const bool bBaseWasHidden = (Entry.BaseVisibility == ESlateVisibility::Collapsed || Entry.BaseVisibility == ESlateVisibility::Hidden);
	const bool bForceClickThrough = Style.bVisible && !bTransformInteractive && !bVisualInteractive
		&& (Style.bClickThrough || !Style.FollowButtonElement.IsNone());
	const ESlateVisibility DefaultRestoreVis = bTransformInteractive
		? ESlateVisibility::Visible
		: ESlateVisibility::SelfHitTestInvisible;
	const ESlateVisibility VisibleMode = bBaseWasHidden ? DefaultRestoreVis : Entry.BaseVisibility;
	const ESlateVisibility TargetTransformVis = Style.bVisible
		? (bForceClickThrough ? ESlateVisibility::HitTestInvisible : VisibleMode)
		: ESlateVisibility::Collapsed;
	TransformWidget->SetVisibility(TargetTransformVis);
	if (Style.bVisible && IsValid(VisualWidget) && VisualWidget != TransformWidget)
	{
		if (bForceClickThrough)
		{
			VisualWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else if (bVisualInteractive)
		{
			const ESlateVisibility VisualCurVis = VisualWidget->GetVisibility();
			if (VisualCurVis == ESlateVisibility::Collapsed || VisualCurVis == ESlateVisibility::Hidden
				|| (bBaseWasHidden && VisualCurVis == ESlateVisibility::SelfHitTestInvisible))
			{
				VisualWidget->SetVisibility(ESlateVisibility::Visible);
			}
		}
		else if (VisualWidget->GetVisibility() == ESlateVisibility::HitTestInvisible && Entry.BaseVisualVisibility != ESlateVisibility::HitTestInvisible)
		{
			VisualWidget->SetVisibility(Entry.BaseVisualVisibility);
		}
	}

	if (!Style.bVisible)
	{
		ResetElementJuiceAndMID(Entry.ElementName, Entry);
		Entry.bNeedsElementHiddenReset = false;
	}
	else
	{
		Entry.bNeedsElementHiddenReset = true;
	}

	const FVector2D SafeSizeOverride(
		FMath::IsFinite(Style.SizeOverride.X) ? FMath::Clamp(Style.SizeOverride.X, 0.0f, 4096.0f) : 0.0f,
		FMath::IsFinite(Style.SizeOverride.Y) ? FMath::Clamp(Style.SizeOverride.Y, 0.0f, 4096.0f) : 0.0f);

	if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(TransformWidget->Slot))
	{
		const bool bHasSizeOverride = (SafeSizeOverride.X > KINDA_SMALL_NUMBER || SafeSizeOverride.Y > KINDA_SMALL_NUMBER);
		const bool bExplicitCanvasOverride = Style.bOverrideAnchor || bHasSizeOverride;
		if (!Entry.bIsStretchedCanvas || bExplicitCanvasOverride)
		{
			if (Style.bOverrideAnchor)
			{
				FAnchors PresetAnchors;
				FVector2D PresetAlignment;
				UIForgeControllerPrivate::ResolveAnchorPreset(Style.AnchorPreset, PresetAnchors, PresetAlignment);
				CanvasSlot->SetAnchors(PresetAnchors);
				CanvasSlot->SetAlignment(PresetAlignment);

				if (Style.AnchorPreset == EUIForgeAnchorPreset::StretchFill)
				{
					CanvasSlot->SetOffsets(FMargin(SafeOffset.X, SafeOffset.Y, -SafeOffset.X, -SafeOffset.Y));
				}
				else
				{
					CanvasSlot->SetPosition(Entry.BaseCanvasPos + SafeOffset);
					const FVector2D EffectiveSize(
						SafeSizeOverride.X > KINDA_SMALL_NUMBER ? SafeSizeOverride.X : Entry.BaseSize.X,
						SafeSizeOverride.Y > KINDA_SMALL_NUMBER ? SafeSizeOverride.Y : Entry.BaseSize.Y);
					CanvasSlot->SetAutoSize(bHasSizeOverride ? false : Entry.bBaseAutoSize);
					CanvasSlot->SetSize(EffectiveSize);
				}
			}
			else if (Entry.bIsStretchedCanvas)
			{
				// Explicit SizeOverride on a stretched canvas slot: collapse only overridden axis anchor to midpoint
				// so the un-overridden axis keeps its original stretch margins intact.
				FAnchors TargetAnchors = Entry.BaseAnchors;
				FVector2D TargetAlign = Entry.BaseAlignment;
				FMargin FinalOffsets = Entry.BaseCanvasOffsets;
				if (SafeSizeOverride.X > KINDA_SMALL_NUMBER && !FMath::IsNearlyEqual(TargetAnchors.Minimum.X, TargetAnchors.Maximum.X))
				{
					const float MidX = 0.5f * (TargetAnchors.Minimum.X + TargetAnchors.Maximum.X);
					TargetAnchors.Minimum.X = MidX;
					TargetAnchors.Maximum.X = MidX;
					TargetAlign.X = 0.5f;
					FinalOffsets.Left = 0.5f * (Entry.BaseCanvasOffsets.Left - Entry.BaseCanvasOffsets.Right);
					FinalOffsets.Right = SafeSizeOverride.X;
				}
				else if (SafeSizeOverride.X > KINDA_SMALL_NUMBER)
				{
					FinalOffsets.Right = SafeSizeOverride.X;
				}
				if (SafeSizeOverride.Y > KINDA_SMALL_NUMBER && !FMath::IsNearlyEqual(TargetAnchors.Minimum.Y, TargetAnchors.Maximum.Y))
				{
					const float MidY = 0.5f * (TargetAnchors.Minimum.Y + TargetAnchors.Maximum.Y);
					TargetAnchors.Minimum.Y = MidY;
					TargetAnchors.Maximum.Y = MidY;
					TargetAlign.Y = 0.5f;
					FinalOffsets.Top = 0.5f * (Entry.BaseCanvasOffsets.Top - Entry.BaseCanvasOffsets.Bottom);
					FinalOffsets.Bottom = SafeSizeOverride.Y;
				}
				else if (SafeSizeOverride.Y > KINDA_SMALL_NUMBER)
				{
					FinalOffsets.Bottom = SafeSizeOverride.Y;
				}
				CanvasSlot->SetAnchors(TargetAnchors);
				CanvasSlot->SetAlignment(TargetAlign);
				CanvasSlot->SetAutoSize(false);
				CanvasSlot->SetOffsets(FinalOffsets);
			}
			else
			{
				CanvasSlot->SetAnchors(Entry.BaseAnchors);
				CanvasSlot->SetAlignment(Entry.BaseAlignment);
				CanvasSlot->SetPosition(Entry.BaseCanvasPos + SafeOffset);
				const FVector2D EffectiveSize(
					SafeSizeOverride.X > KINDA_SMALL_NUMBER ? SafeSizeOverride.X : Entry.BaseSize.X,
					SafeSizeOverride.Y > KINDA_SMALL_NUMBER ? SafeSizeOverride.Y : Entry.BaseSize.Y);
				CanvasSlot->SetAutoSize(bHasSizeOverride ? false : Entry.bBaseAutoSize);
				CanvasSlot->SetSize(EffectiveSize);
			}

			const bool bEffectivelyLockedForApply = Entry.bHasManualStateOverride
				? (FMath::IsFinite(Entry.ManualLockAlpha) && Entry.ManualLockAlpha >= 0.5f)
				: Entry.bIsLockedState;
			const bool bKeepMotionTrans = Entry.bHasActiveMotionTranslation
				&& !bEffectivelyLockedForApply
				&& UIForgeControllerPrivate::HasTranslateMotionFXLayer(Style);
			const FVector2D TargetBaseTrans = (Entry.bIsStretchedCanvas && !Style.bOverrideAnchor)
				? (Entry.BaseRenderTranslation + SafeOffset)
				: Entry.BaseRenderTranslation;
			if (!bKeepMotionTrans)
			{
				TransformWidget->SetRenderTranslation(TargetBaseTrans);
				Entry.LastAppliedTranslation = TargetBaseTrans;
				Entry.bHasActiveMotionTranslation = false;
			}
		}
		else
		{
			const FVector2D BaseTrans = Entry.BaseRenderTranslation + SafeOffset;
			TransformWidget->SetRenderTranslation(BaseTrans);
			Entry.LastAppliedTranslation = BaseTrans;
		}

		CanvasSlot->SetZOrder(Style.bOverrideZOrder ? FMath::Clamp(Style.ZOrder, -100, 1000) : Entry.BaseZOrder);
	}
	else
	{
		const FVector2D BaseTrans = Entry.BaseRenderTranslation + SafeOffset;
		TransformWidget->SetRenderTranslation(BaseTrans);
		Entry.LastAppliedTranslation = BaseTrans;
	}

	if (USizeBox* SB = Entry.SizeBoxWidget.Get())
	{
		if (SafeSizeOverride.X > KINDA_SMALL_NUMBER)
		{
			SB->SetWidthOverride(SafeSizeOverride.X);
		}
		else if (Entry.bBaseWidthOverride)
		{
			SB->SetWidthOverride(Entry.BaseWidthOverride);
		}
		else
		{
			SB->ClearWidthOverride();
		}

		if (SafeSizeOverride.Y > KINDA_SMALL_NUMBER)
		{
			SB->SetHeightOverride(SafeSizeOverride.Y);
		}
		else if (Entry.bBaseHeightOverride)
		{
			SB->SetHeightOverride(Entry.BaseHeightOverride);
		}
		else
		{
			SB->ClearHeightOverride();
		}
	}

	// Keep text inside resized UBorder panels wrapped cleanly so shrinking a panel never spills/breaks labels.
	if (SafeSizeOverride.X > KINDA_SMALL_NUMBER && IsValid(VisualWidget) && VisualWidget->IsA<UBorder>())
	{
		auto EnableWrapIfNotForcedOff = [this](UTextBlock* ChildText)
		{
			if (!IsValid(ChildText)) { return; }
			if (IsValid(ActiveTheme))
			{
				if (const FUIForgeElementStyle* ChildStyle = ActiveTheme->FindElementStyle(ChildText->GetFName()))
				{
					if (ChildStyle->bOverrideAutoWrapText && !ChildStyle->bAutoWrapText)
					{
						return;
					}
				}
			}
			ChildText->SetAutoWrapText(true);
		};

		if (UBorder* Border = Cast<UBorder>(VisualWidget))
		{
			EnableWrapIfNotForcedOff(Cast<UTextBlock>(Border->GetContent()));
		}
		if (UOverlay* SiblingOverlay = Cast<UOverlay>(VisualWidget->GetParent()))
		{
			const int32 NumKids = SiblingOverlay->GetChildrenCount();
			for (int32 i = 0; i < NumKids; ++i)
			{
				EnableWrapIfNotForcedOff(Cast<UTextBlock>(SiblingOverlay->GetChildAt(i)));
			}
		}
	}

	// Scale, Pivot & Rotation
	TransformWidget->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	const FVector2D SafeScale = UIForgeControllerPrivate::SanitizeScale2D(Style.Scale2D);
	const FVector2D AppliedScale = SafeScale * Entry.CurrentJuiceScale;
	TransformWidget->SetRenderScale(AppliedScale);
	Entry.LastAppliedScale = AppliedScale;

	const float SafeAngle = FMath::IsFinite(Style.RotationAngle) ? FMath::Clamp(Style.RotationAngle, -360.0f, 360.0f) : 0.0f;
	TransformWidget->SetRenderTransformAngle(SafeAngle);

	// UTextBlock styling overrides (early return so text widgets never enter brush/MID logic)
	if (UTextBlock* TextBlock = Cast<UTextBlock>(VisualWidget))
	{
		if (!Entry.bHasBaseTextState)
		{
			Entry.BaseText = TextBlock->GetText();
			Entry.BaseTextColor = TextBlock->GetColorAndOpacity();
			Entry.BaseFontInfo = TextBlock->GetFont();
			Entry.BaseShadowOffset = TextBlock->GetShadowOffset();
			Entry.BaseShadowColor = TextBlock->GetShadowColorAndOpacity();
			if (const FByteProperty* JustProp = FindFProperty<FByteProperty>(UTextLayoutWidget::StaticClass(), TEXT("Justification")))
			{
				Entry.BaseJustification = static_cast<ETextJustify::Type>(JustProp->GetPropertyValue_InContainer(TextBlock));
			}
			else
			{
				Entry.BaseJustification = ETextJustify::Left;
			}
			if (const FBoolProperty* WrapProp = FindFProperty<FBoolProperty>(UTextLayoutWidget::StaticClass(), TEXT("AutoWrapText")))
			{
				Entry.bBaseAutoWrapText = WrapProp->GetPropertyValue_InContainer(TextBlock);
			}
			else
			{
				Entry.bBaseAutoWrapText = false;
			}
			Entry.bHasBaseTextState = true;
		}

		const FText RawDisplayText = Style.bOverrideText ? Style.TextOverride : Entry.BaseText;
		const FText EffectiveDisplayText = bPseudoLocEnabled ? BuildPseudoLocalizedText(RawDisplayText) : RawDisplayText;
		TextBlock->SetText(EffectiveDisplayText);

		if (Style.bOverrideTextColor)
		{
			const FLinearColor SimTextColor = SimulateColorblind(UIForgeControllerPrivate::SanitizeLinearColor(Style.TextColor), ColorblindMode);
			TextBlock->SetColorAndOpacity(FSlateColor(SimTextColor));
		}
		else if (ColorblindMode != EUIForgeColorblindMode::Normal && Entry.BaseTextColor.IsColorSpecified())
		{
			TextBlock->SetColorAndOpacity(FSlateColor(SimulateColorblind(Entry.BaseTextColor.GetSpecifiedColor(), ColorblindMode)));
		}
		else
		{
			TextBlock->SetColorAndOpacity(Entry.BaseTextColor);
		}

		const bool bEffectiveAutoWrap = Style.bOverrideAutoWrapText
			? Style.bAutoWrapText
			: (Style.bAutoWrapText || Entry.bBaseAutoWrapText);
		TextBlock->SetAutoWrapText(bEffectiveAutoWrap);

		FSlateFontInfo EffectiveFont = Entry.BaseFontInfo;
		if (!EffectiveFont.FontObject)
		{
			EffectiveFont = TextBlock->GetFont();
		}
		if (IsValid(Style.FontObject))
		{
			EffectiveFont.FontObject = Style.FontObject.Get();
			if (!Style.TypefaceName.IsNone())
			{
				EffectiveFont.TypefaceFontName = Style.TypefaceName;
			}
			else if (Style.FontObject.Get() != Entry.BaseFontInfo.FontObject)
			{
				// Avoid broken face fallback when switching from multi-face Roboto Bold to a single-face TTF font.
				EffectiveFont.TypefaceFontName = NAME_None;
			}
		}
		else if (!Style.TypefaceName.IsNone())
		{
			EffectiveFont.TypefaceFontName = Style.TypefaceName;
		}
		if (IsValid(Style.FontMaterial))
		{
			if (UUIForgeThemeDataAsset::IsValidUIMaterial(Style.FontMaterial.Get()))
			{
				EffectiveFont.FontMaterial = Style.FontMaterial.Get();
			}
			else
			{
				UE_LOG(LogUIForgeStudio, Warning, TEXT("FontMaterial '%s' on element '%s' ignored: must use MD_UI domain."), *Style.FontMaterial->GetName(), *Entry.ElementName.ToString());
			}
		}
		if (Style.bOverrideFontSize)
		{
			EffectiveFont.Size = static_cast<float>(FMath::Clamp(Style.FontSize, 6, 140));
		}
		if (Style.bOverrideTextOutline)
		{
			EffectiveFont.OutlineSettings.OutlineSize = FMath::Clamp(Style.OutlineSize, 0, 12);
			EffectiveFont.OutlineSettings.OutlineColor = SimulateColorblind(UIForgeControllerPrivate::SanitizeLinearColor(Style.OutlineColor), ColorblindMode);
		}
		else if (ColorblindMode != EUIForgeColorblindMode::Normal)
		{
			EffectiveFont.OutlineSettings.OutlineColor = SimulateColorblind(EffectiveFont.OutlineSettings.OutlineColor, ColorblindMode);
		}
		if (Style.bAutoShrinkText)
		{
			const FVector2D KnownTextBounds(
				SafeSizeOverride.X > KINDA_SMALL_NUMBER ? SafeSizeOverride.X : Entry.BaseSize.X,
				SafeSizeOverride.Y > KINDA_SMALL_NUMBER ? SafeSizeOverride.Y : Entry.BaseSize.Y);
			UIForgeControllerPrivate::ApplyAutoShrinkFont(EffectiveFont, EffectiveDisplayText, TextBlock, KnownTextBounds, bEffectiveAutoWrap);
		}
		TextBlock->SetFont(EffectiveFont);

		if (Style.bOverrideTextShadow)
		{
			const FVector2D SafeShadowOffset(
				FMath::IsFinite(Style.ShadowOffset.X) ? FMath::Clamp(Style.ShadowOffset.X, -32.0f, 32.0f) : 0.0f,
				FMath::IsFinite(Style.ShadowOffset.Y) ? FMath::Clamp(Style.ShadowOffset.Y, -32.0f, 32.0f) : 0.0f);
			TextBlock->SetShadowOffset(SafeShadowOffset);
			TextBlock->SetShadowColorAndOpacity(SimulateColorblind(UIForgeControllerPrivate::SanitizeLinearColor(Style.ShadowColor), ColorblindMode));
		}
		else
		{
			TextBlock->SetShadowOffset(Entry.BaseShadowOffset);
			if (ColorblindMode != EUIForgeColorblindMode::Normal)
			{
				TextBlock->SetShadowColorAndOpacity(SimulateColorblind(Entry.BaseShadowColor, ColorblindMode));
			}
			else
			{
				TextBlock->SetShadowColorAndOpacity(Entry.BaseShadowColor);
			}
		}

		if (Style.bOverrideJustification)
		{
			TextBlock->SetJustification(Style.TextJustification);
		}
		else
		{
			TextBlock->SetJustification(Entry.BaseJustification);
		}

		SyncFXLayersForElement(Entry, Style);
		return;
	}

	// Native interactive controls: UCheckBox, USlider, UEditableTextBox (reuse existing FUIForgeElementStyle fields)
	if (UCheckBox* CheckBox = Cast<UCheckBox>(VisualWidget))
	{
		RemoveElementMIDs(Entry.ElementName);
		Entry.bLastHadProceduralFX = false;
		Entry.bLastHadColorTint = false;
		Entry.bLastHadShaderFX = false;

		if (!Entry.bHasBaseCheckBoxState)
		{
			Entry.BaseCheckBoxStyle = CheckBox->GetWidgetStyle();
			Entry.bHasBaseCheckBoxState = true;
		}

		const FLinearColor AdjustedTint = UIForgeControllerPrivate::ApplyColorAdjustments(
			UIForgeControllerPrivate::SanitizeLinearColor(Style.TintColor),
			Style.HueShift, Style.Saturation, Style.Brightness);
		const FLinearColor SafeTint = SimulateColorblind(AdjustedTint, ColorblindMode);
		const FMargin RawMargin = (Style.bUseGlobalSliceMargin && IsValid(ActiveTheme)) ? ActiveTheme->Default9SliceMargin : Style.SliceMargin;
		const FMargin EffMargin = UIForgeControllerPrivate::SanitizeMargin9Slice(RawMargin);

		FCheckBoxStyle NewStyle = Entry.BaseCheckBoxStyle;
		FVector2D BoxSize(36.0f, 36.0f);
		if (SafeSizeOverride.X > KINDA_SMALL_NUMBER || SafeSizeOverride.Y > KINDA_SMALL_NUMBER)
		{
			BoxSize.X = SafeSizeOverride.X > KINDA_SMALL_NUMBER ? SafeSizeOverride.X : SafeSizeOverride.Y;
			BoxSize.Y = SafeSizeOverride.Y > KINDA_SMALL_NUMBER ? SafeSizeOverride.Y : SafeSizeOverride.X;
		}
		else if (Entry.BaseSize.X > KINDA_SMALL_NUMBER && Entry.BaseSize.Y > KINDA_SMALL_NUMBER)
		{
			const float BaseMin = FMath::Clamp(FMath::Min(Entry.BaseSize.X, Entry.BaseSize.Y), 16.0f, 128.0f);
			BoxSize = FVector2D(BaseMin, BaseMin);
		}

		auto ComputeAspectSize = [&BoxSize](UTexture2D* Tex) -> FVector2D
		{
			if (!IsValid(Tex)) { return BoxSize; }
			const FVector2D TS = UIForgeControllerPrivate::GetTrueTextureSize(Tex);
			if (FMath::IsNearlyEqual(TS.X, TS.Y, 2.0f)) { return BoxSize; }
			const float Aspect = TS.X / FMath::Max(1.0f, TS.Y);
			return (Aspect >= 1.0f) ? FVector2D(BoxSize.X, FMath::Max(1.0f, BoxSize.X / Aspect)) : FVector2D(FMath::Max(1.0f, BoxSize.Y * Aspect), BoxSize.Y);
		};

		if (IsValid(Style.IdleSprite))
		{
			const FVector2D Sz = ComputeAspectSize(Style.IdleSprite.Get());
			NewStyle.SetUncheckedImage(UIForgeControllerPrivate::BuildInputSpriteBrush(Style.IdleSprite.Get(), Style, EffMargin, false, Sz, SafeTint));
			UTexture2D* UnchHov = IsValid(Style.HoveredSprite) ? Style.HoveredSprite.Get() : Style.IdleSprite.Get();
			UTexture2D* UnchPrs = IsValid(Style.PressedSprite) ? Style.PressedSprite.Get() : Style.IdleSprite.Get();
			NewStyle.SetUncheckedHoveredImage(UIForgeControllerPrivate::BuildInputSpriteBrush(
				UnchHov, Style, EffMargin, false, ComputeAspectSize(UnchHov),
				IsValid(Style.HoveredSprite) ? SafeTint : UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 1.12f)));
			NewStyle.SetUncheckedPressedImage(UIForgeControllerPrivate::BuildInputSpriteBrush(
				UnchPrs, Style, EffMargin, false, ComputeAspectSize(UnchPrs),
				IsValid(Style.PressedSprite) ? SafeTint : UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 0.78f)));
		}
		else
		{
			NewStyle.UncheckedImage.TintColor = FSlateColor(SafeTint);
			NewStyle.UncheckedHoveredImage.TintColor = FSlateColor(UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 1.12f));
			NewStyle.UncheckedPressedImage.TintColor = FSlateColor(UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 0.78f));
		}

		if (IsValid(Style.ActiveSprite))
		{
			const FVector2D Sz = ComputeAspectSize(Style.ActiveSprite.Get());
			NewStyle.SetCheckedImage(UIForgeControllerPrivate::BuildInputSpriteBrush(Style.ActiveSprite.Get(), Style, EffMargin, false, Sz, SafeTint));
			UTexture2D* ChkHov = IsValid(Style.ActiveHoveredSprite) ? Style.ActiveHoveredSprite.Get() : Style.ActiveSprite.Get();
			UTexture2D* ChkPrs = IsValid(Style.ActivePressedSprite) ? Style.ActivePressedSprite.Get() : Style.ActiveSprite.Get();
			NewStyle.SetCheckedHoveredImage(UIForgeControllerPrivate::BuildInputSpriteBrush(
				ChkHov, Style, EffMargin, false, ComputeAspectSize(ChkHov),
				IsValid(Style.ActiveHoveredSprite) ? SafeTint : UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 1.12f)));
			NewStyle.SetCheckedPressedImage(UIForgeControllerPrivate::BuildInputSpriteBrush(
				ChkPrs, Style, EffMargin, false, ComputeAspectSize(ChkPrs),
				IsValid(Style.ActivePressedSprite) ? SafeTint : UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 0.78f)));
		}
		else
		{
			NewStyle.CheckedImage.TintColor = FSlateColor(SafeTint);
			NewStyle.CheckedHoveredImage.TintColor = FSlateColor(UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 1.12f));
			NewStyle.CheckedPressedImage.TintColor = FSlateColor(UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 0.78f));
		}

		if (IsValid(Style.DisabledSprite))
		{
			const FVector2D Sz = ComputeAspectSize(Style.DisabledSprite.Get());
			NewStyle.SetUndeterminedImage(UIForgeControllerPrivate::BuildInputSpriteBrush(Style.DisabledSprite.Get(), Style, EffMargin, false, Sz, SafeTint));
			NewStyle.SetUndeterminedHoveredImage(UIForgeControllerPrivate::BuildInputSpriteBrush(Style.DisabledSprite.Get(), Style, EffMargin, false, Sz, UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 1.10f)));
			NewStyle.SetUndeterminedPressedImage(UIForgeControllerPrivate::BuildInputSpriteBrush(Style.DisabledSprite.Get(), Style, EffMargin, false, Sz, UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 0.78f)));
		}

		CheckBox->SetWidgetStyle(NewStyle);
		SyncFXLayersForElement(Entry, Style);
		return;
	}

	if (USlider* Slider = Cast<USlider>(VisualWidget))
	{
		RemoveElementMIDs(Entry.ElementName);
		Entry.bLastHadProceduralFX = false;
		Entry.bLastHadColorTint = false;
		Entry.bLastHadShaderFX = false;

		if (!Entry.bHasBaseSliderState)
		{
			Entry.BaseSliderStyle = Slider->GetWidgetStyle();
			Entry.BaseSliderBarColor = Slider->GetSliderBarColor();
			Entry.BaseSliderHandleColor = Slider->GetSliderHandleColor();
			Entry.bHasBaseSliderState = true;
		}

		const FLinearColor AdjustedTint = UIForgeControllerPrivate::ApplyColorAdjustments(
			UIForgeControllerPrivate::SanitizeLinearColor(Style.TintColor),
			Style.HueShift, Style.Saturation, Style.Brightness);
		const FLinearColor SafeTint = SimulateColorblind(AdjustedTint, ColorblindMode);
		const FMargin RawMargin = (Style.bUseGlobalSliceMargin && IsValid(ActiveTheme)) ? ActiveTheme->Default9SliceMargin : Style.SliceMargin;
		const FMargin EffMargin = UIForgeControllerPrivate::SanitizeMargin9Slice(RawMargin);

		FSliderStyle NewStyle = Entry.BaseSliderStyle;
		const float TrackHeight = (SafeSizeOverride.Y > KINDA_SMALL_NUMBER)
			? FMath::Clamp(SafeSizeOverride.Y, 6.0f, 96.0f)
			: ((Entry.BaseSize.Y > KINDA_SMALL_NUMBER) ? FMath::Clamp(Entry.BaseSize.Y * 0.55f, 10.0f, 48.0f) : FMath::Max(10.0f, NewStyle.BarThickness));
		const float TrackWidth = (SafeSizeOverride.X > KINDA_SMALL_NUMBER)
			? SafeSizeOverride.X
			: ((Entry.BaseSize.X > KINDA_SMALL_NUMBER) ? Entry.BaseSize.X : 240.0f);
		const float SafeThumbScale = FMath::IsFinite(Style.SliderThumbScale) ? FMath::Clamp(Style.SliderThumbScale, 0.25f, 3.0f) : 1.0f;

		FSlateBrush NormalTrackBrush = Entry.BaseSliderStyle.NormalBarImage;
		FSlateBrush HoveredTrackBrush = Entry.BaseSliderStyle.HoveredBarImage;
		FSlateBrush DisabledTrackBrush = Entry.BaseSliderStyle.DisabledBarImage;
		if (IsValid(Style.IdleSprite))
		{
			const FVector2D TrackSz(TrackWidth, TrackHeight);
			NormalTrackBrush = UIForgeControllerPrivate::BuildInputSpriteBrush(Style.IdleSprite.Get(), Style, EffMargin, true, TrackSz, FLinearColor::White);
			UTexture2D* HovTrack = IsValid(Style.HoveredSprite) ? Style.HoveredSprite.Get() : Style.IdleSprite.Get();
			UTexture2D* DisTrack = IsValid(Style.DisabledSprite) ? Style.DisabledSprite.Get() : Style.IdleSprite.Get();
			HoveredTrackBrush = UIForgeControllerPrivate::BuildInputSpriteBrush(
				HovTrack, Style, EffMargin, true, TrackSz,
				IsValid(Style.HoveredSprite) ? FLinearColor::White : FLinearColor(1.10f, 1.10f, 1.10f, 1.0f));
			DisabledTrackBrush = UIForgeControllerPrivate::BuildInputSpriteBrush(
				DisTrack, Style, EffMargin, true, TrackSz,
				IsValid(Style.DisabledSprite) ? FLinearColor::White : FLinearColor(0.55f, 0.55f, 0.55f, 0.75f));
		}
		Entry.CachedSliderTrackNormalBrush = NormalTrackBrush;
		Entry.CachedSliderTrackHoveredBrush = HoveredTrackBrush;
		Entry.CachedSliderTrackDisabledBrush = DisabledTrackBrush;
		NewStyle.SetBarThickness(TrackHeight);

		FSlateBrush NormalThumbBrush = Entry.BaseSliderStyle.NormalThumbImage;
		FSlateBrush HoveredThumbBrush = Entry.BaseSliderStyle.HoveredThumbImage;
		FSlateBrush DisabledThumbBrush = Entry.BaseSliderStyle.DisabledThumbImage;
		if (IsValid(Style.ActiveSprite))
		{
			const float BaseThumbDim = FMath::Clamp(TrackHeight * 2.15f * SafeThumbScale, 14.0f, 160.0f);
			auto ComputeThumbSize = [BaseThumbDim](UTexture2D* Tex) -> FVector2D
			{
				if (!IsValid(Tex)) { return FVector2D(BaseThumbDim, BaseThumbDim); }
				const FVector2D TS = UIForgeControllerPrivate::GetTrueTextureSize(Tex);
				const float Aspect = TS.X / FMath::Max(1.0f, TS.Y);
				return (Aspect >= 1.0f)
					? FVector2D(BaseThumbDim * FMath::Clamp(Aspect, 1.0f, 1.6f), BaseThumbDim)
					: FVector2D(BaseThumbDim, BaseThumbDim * FMath::Clamp(1.0f / Aspect, 1.0f, 1.6f));
			};
			const FVector2D ThumbSz = ComputeThumbSize(Style.ActiveSprite.Get());
			NormalThumbBrush = UIForgeControllerPrivate::BuildInputSpriteBrush(Style.ActiveSprite.Get(), Style, EffMargin, false, ThumbSz, FLinearColor::White);
			UTexture2D* HovThumb = IsValid(Style.ActiveHoveredSprite) ? Style.ActiveHoveredSprite.Get() : Style.ActiveSprite.Get();
			UTexture2D* DisThumb = IsValid(Style.ActiveDisabledSprite) ? Style.ActiveDisabledSprite.Get() : Style.ActiveSprite.Get();
			HoveredThumbBrush = UIForgeControllerPrivate::BuildInputSpriteBrush(
				HovThumb, Style, EffMargin, false, ComputeThumbSize(HovThumb),
				IsValid(Style.ActiveHoveredSprite) ? FLinearColor::White : FLinearColor(1.14f, 1.14f, 1.14f, 1.0f));
			DisabledThumbBrush = UIForgeControllerPrivate::BuildInputSpriteBrush(
				DisThumb, Style, EffMargin, false, ComputeThumbSize(DisThumb),
				IsValid(Style.ActiveDisabledSprite) ? FLinearColor::White : FLinearColor(0.55f, 0.55f, 0.55f, 0.75f));
		}
		else if (!FMath::IsNearlyEqual(SafeThumbScale, 1.0f))
		{
			auto ScaleThumb = [SafeThumbScale](FSlateBrush& Brush)
			{
				if (Brush.ImageSize.X > KINDA_SMALL_NUMBER && Brush.ImageSize.Y > KINDA_SMALL_NUMBER)
				{
					Brush.SetImageSize(FVector2D(
						FMath::Clamp(Brush.ImageSize.X * SafeThumbScale, 8.0f, 160.0f),
						FMath::Clamp(Brush.ImageSize.Y * SafeThumbScale, 8.0f, 160.0f)));
				}
			};
			ScaleThumb(NormalThumbBrush);
			ScaleThumb(HoveredThumbBrush);
			ScaleThumb(DisabledThumbBrush);
		}
		Entry.CachedSliderThumbNormalBrush = NormalThumbBrush;
		Entry.CachedSliderThumbHoveredBrush = HoveredThumbBrush;
		Entry.CachedSliderThumbDisabledBrush = DisabledThumbBrush;

		const bool bUseSplitUnderlay = (Style.bEnableSliderActiveFill || Style.SliderTravelStart >= 0.0f || Style.SliderTravelEnd >= 0.0f)
			&& Slider->GetOrientation() != Orient_Vertical
			&& IsValid(TransformWidget)
			&& Cast<UCanvasPanel>(TransformWidget->GetParent()) != nullptr
			&& Cast<UCanvasPanelSlot>(TransformWidget->Slot) != nullptr;
		if (bUseSplitUnderlay)
		{
			// Full 3-layer stack: Track -> Fill -> Runner Thumb, while USlider keeps 1:1 mouse hit-testing over [TravelStart, SlotW - TravelEnd].
			float TravelStart = 0.0f;
			float TravelEnd = 0.0f;
			UIForgeControllerPrivate::ComputeSliderTravelBounds(Style, TrackWidth, TrackHeight, NormalThumbBrush.ImageSize.X, TravelStart, TravelEnd);
			Slider->SetIndentHandle(false);

			FSlateBrush NoDrawBar;
			NoDrawBar.DrawAs = ESlateBrushDrawType::NoDrawType;
			NewStyle.SetNormalBarImage(NoDrawBar);
			NewStyle.SetHoveredBarImage(NoDrawBar);
			NewStyle.SetDisabledBarImage(NoDrawBar);

			FSlateBrush NoDrawThumb;
			NoDrawThumb.DrawAs = ESlateBrushDrawType::NoDrawType;
			NoDrawThumb.ImageSize = FVector2D(TravelStart + TravelEnd, FMath::Max(12.0f, NormalThumbBrush.ImageSize.Y));
			NewStyle.SetNormalThumbImage(NoDrawThumb);
			NewStyle.SetHoveredThumbImage(NoDrawThumb);
			NewStyle.SetDisabledThumbImage(NoDrawThumb);
		}
		else
		{
			NewStyle.SetNormalBarImage(NormalTrackBrush);
			NewStyle.SetHoveredBarImage(HoveredTrackBrush);
			NewStyle.SetDisabledBarImage(DisabledTrackBrush);
			NewStyle.SetNormalThumbImage(NormalThumbBrush);
			NewStyle.SetHoveredThumbImage(HoveredThumbBrush);
			NewStyle.SetDisabledThumbImage(DisabledThumbBrush);
		}

		Slider->SetWidgetStyle(NewStyle);
		Slider->SetSliderBarColor(SafeTint);
		Slider->SetSliderHandleColor(SafeTint);
		SyncSliderLiveState(Entry, Style, true);
		SyncFXLayersForElement(Entry, Style);
		return;
	}

	if (UEditableTextBox* TextBox = Cast<UEditableTextBox>(VisualWidget))
	{
		RemoveElementMIDs(Entry.ElementName);
		Entry.bLastHadProceduralFX = false;
		Entry.bLastHadColorTint = false;
		Entry.bLastHadShaderFX = false;

		if (!Entry.bHasBaseEditableTextState)
		{
			Entry.BaseEditableTextBoxStyle = UIForgeControllerPrivate::GetEditableTextBoxStyleCompat(TextBox);
			Entry.BaseEditableText = TextBox->GetText();
			Entry.BaseJustification = TextBox->GetJustification();
			Entry.bHasBaseEditableTextState = true;
			Entry.bEditableTextWasOverridden = false;
		}

		const FLinearColor AdjustedTint = UIForgeControllerPrivate::ApplyColorAdjustments(
			UIForgeControllerPrivate::SanitizeLinearColor(Style.TintColor),
			Style.HueShift, Style.Saturation, Style.Brightness);
		const FLinearColor SafeTint = SimulateColorblind(AdjustedTint, ColorblindMode);
		const FMargin RawMargin = (Style.bUseGlobalSliceMargin && IsValid(ActiveTheme)) ? ActiveTheme->Default9SliceMargin : Style.SliceMargin;
		const FMargin EffMargin = UIForgeControllerPrivate::SanitizeMargin9Slice(RawMargin);

		FEditableTextBoxStyle NewStyle = Entry.BaseEditableTextBoxStyle;
		const bool bHasReliableBaseSize = !Entry.bIsStretchedCanvas && !Entry.bBaseAutoSize && Entry.BaseSize.X > KINDA_SMALL_NUMBER && Entry.BaseSize.Y > KINDA_SMALL_NUMBER;
		const FVector2D FieldSz(
			SafeSizeOverride.X > KINDA_SMALL_NUMBER ? SafeSizeOverride.X : (bHasReliableBaseSize ? Entry.BaseSize.X : 0.0f),
			SafeSizeOverride.Y > KINDA_SMALL_NUMBER ? SafeSizeOverride.Y : (bHasReliableBaseSize ? Entry.BaseSize.Y : 0.0f));

		const FVector2D CachedInputSz = TextBox->GetCachedGeometry().GetLocalSize();
		const float PadRefW = (FieldSz.X > KINDA_SMALL_NUMBER)
			? FieldSz.X
			: ((FMath::IsFinite(CachedInputSz.X) && CachedInputSz.X > 4.0f) ? CachedInputSz.X : 240.0f);
		const float PadRefH = (FieldSz.Y > KINDA_SMALL_NUMBER)
			? FieldSz.Y
			: ((FMath::IsFinite(CachedInputSz.Y) && CachedInputSz.Y > 4.0f) ? CachedInputSz.Y : 48.0f);

		float AutoPadH = FMath::Clamp(FMath::Min(PadRefH * 0.56f, PadRefW * 0.14f), 8.0f, 64.0f);
		float AutoPadV = FMath::Clamp(PadRefH * 0.14f, 3.0f, 16.0f);
		if (IsValid(Style.IdleSprite) && Style.bUse9Slice && Style.bUsePixelSliceMargin)
		{
			const float Scaled = UIForgeControllerPrivate::ComputeNineSlicePixelScale(Style, FVector2D(PadRefW, PadRefH));
			const float RenderedCapX = FMath::Max(UIForgeControllerPrivate::SanitizeMarginPx(Style.SliceMarginPx.Left), UIForgeControllerPrivate::SanitizeMarginPx(Style.SliceMarginPx.Right)) * Scaled;
			const float RenderedCapY = FMath::Max(UIForgeControllerPrivate::SanitizeMarginPx(Style.SliceMarginPx.Top), UIForgeControllerPrivate::SanitizeMarginPx(Style.SliceMarginPx.Bottom)) * Scaled;
			AutoPadH = FMath::Clamp(RenderedCapX + PadRefH * 0.22f, 12.0f, PadRefW * 0.35f);
			AutoPadV = FMath::Clamp(RenderedCapY * 0.45f, 3.0f, PadRefH * 0.28f);
		}
		const float FinalPadH = (Style.InputTextPadding.X >= 0.0f && FMath::IsFinite(Style.InputTextPadding.X))
			? FMath::Clamp(Style.InputTextPadding.X, 0.0f, FMath::Max(0.0f, PadRefW * 0.45f))
			: AutoPadH;
		const float FinalPadV = (Style.InputTextPadding.Y >= 0.0f && FMath::IsFinite(Style.InputTextPadding.Y))
			? FMath::Clamp(Style.InputTextPadding.Y, 0.0f, FMath::Max(0.0f, PadRefH * 0.42f))
			: AutoPadV;

		if (IsValid(Style.IdleSprite))
		{
			NewStyle.SetPadding(FMargin(FinalPadH, FinalPadV, FinalPadH, FinalPadV));
			NewStyle.SetBackgroundImageNormal(UIForgeControllerPrivate::BuildInputSpriteBrush(Style.IdleSprite.Get(), Style, EffMargin, true, FieldSz, SafeTint));
			UTexture2D* HovTex = IsValid(Style.HoveredSprite) ? Style.HoveredSprite.Get() : Style.IdleSprite.Get();
			UTexture2D* FocTex = IsValid(Style.ActiveSprite) ? Style.ActiveSprite.Get() : Style.IdleSprite.Get();
			UTexture2D* DisTex = IsValid(Style.DisabledSprite) ? Style.DisabledSprite.Get() : Style.IdleSprite.Get();
			NewStyle.SetBackgroundImageHovered(UIForgeControllerPrivate::BuildInputSpriteBrush(
				HovTex, Style, EffMargin, true, FieldSz,
				IsValid(Style.HoveredSprite) ? SafeTint : UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 1.08f)));
			NewStyle.SetBackgroundImageFocused(UIForgeControllerPrivate::BuildInputSpriteBrush(
				FocTex, Style, EffMargin, true, FieldSz,
				IsValid(Style.ActiveSprite) ? SafeTint : UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 1.15f)));
			NewStyle.SetBackgroundImageReadOnly(UIForgeControllerPrivate::BuildInputSpriteBrush(
				DisTex, Style, EffMargin, true, FieldSz,
				IsValid(Style.DisabledSprite) ? SafeTint : UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 0.65f)));
		}
		else
		{
			if ((Style.InputTextPadding.X >= 0.0f && FMath::IsFinite(Style.InputTextPadding.X))
				|| (Style.InputTextPadding.Y >= 0.0f && FMath::IsFinite(Style.InputTextPadding.Y)))
			{
				NewStyle.SetPadding(FMargin(FinalPadH, FinalPadV, FinalPadH, FinalPadV));
			}
			NewStyle.BackgroundImageNormal.TintColor = FSlateColor(SafeTint);
			NewStyle.BackgroundImageHovered.TintColor = FSlateColor(UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 1.08f));
			NewStyle.BackgroundImageFocused.TintColor = FSlateColor(UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 1.15f));
			NewStyle.BackgroundImageReadOnly.TintColor = FSlateColor(UIForgeControllerPrivate::ScaleRgbKeepAlpha(SafeTint, 0.65f));
		}

		// Typography overrides on the editable text field
		FSlateFontInfo EffectiveFont = NewStyle.TextStyle.Font;
		if (IsValid(Style.FontObject))
		{
			EffectiveFont.FontObject = Style.FontObject.Get();
			if (!Style.TypefaceName.IsNone())
			{
				EffectiveFont.TypefaceFontName = Style.TypefaceName;
			}
			else if (Style.FontObject.Get() != Entry.BaseEditableTextBoxStyle.TextStyle.Font.FontObject)
			{
				EffectiveFont.TypefaceFontName = NAME_None;
			}
		}
		else if (!Style.TypefaceName.IsNone())
		{
			EffectiveFont.TypefaceFontName = Style.TypefaceName;
		}
		if (IsValid(Style.FontMaterial) && UUIForgeThemeDataAsset::IsValidUIMaterial(Style.FontMaterial.Get()))
		{
			EffectiveFont.FontMaterial = Style.FontMaterial.Get();
		}
		if (Style.bOverrideFontSize)
		{
			EffectiveFont.Size = static_cast<float>(FMath::Clamp(Style.FontSize, 6, 140));
		}
		else if (FieldSz.Y > KINDA_SMALL_NUMBER)
		{
			const float InnerWellH = FMath::Max(14.0f, PadRefH - (2.0f * FinalPadV));
			EffectiveFont.Size = static_cast<float>(FMath::Clamp(FMath::RoundToInt(InnerWellH * 0.46f), 11, 48));
		}
		if (Style.bOverrideTextOutline)
		{
			EffectiveFont.OutlineSettings.OutlineSize = FMath::Clamp(Style.OutlineSize, 0, 12);
			EffectiveFont.OutlineSettings.OutlineColor = SimulateColorblind(UIForgeControllerPrivate::SanitizeLinearColor(Style.OutlineColor), ColorblindMode);
		}
		else if (ColorblindMode != EUIForgeColorblindMode::Normal)
		{
			EffectiveFont.OutlineSettings.OutlineColor = SimulateColorblind(EffectiveFont.OutlineSettings.OutlineColor, ColorblindMode);
		}
		NewStyle.TextStyle.SetFont(EffectiveFont);
		if (Style.bOverrideTextColor)
		{
			const FLinearColor SimCol = SimulateColorblind(UIForgeControllerPrivate::SanitizeLinearColor(Style.TextColor), ColorblindMode);
			NewStyle.TextStyle.SetColorAndOpacity(FSlateColor(SimCol));
			NewStyle.SetForegroundColor(FSlateColor(SimCol));
		}
		else if (ColorblindMode != EUIForgeColorblindMode::Normal && NewStyle.TextStyle.ColorAndOpacity.IsColorSpecified())
		{
			const FLinearColor SimCol = SimulateColorblind(NewStyle.TextStyle.ColorAndOpacity.GetSpecifiedColor(), ColorblindMode);
			NewStyle.TextStyle.SetColorAndOpacity(FSlateColor(SimCol));
			NewStyle.SetForegroundColor(FSlateColor(SimCol));
		}

		if (Style.bOverrideText)
		{
			TextBox->SetText(bPseudoLocEnabled ? BuildPseudoLocalizedText(Style.TextOverride) : Style.TextOverride);
			Entry.bEditableTextWasOverridden = true;
		}
		else if (Entry.bEditableTextWasOverridden || bPseudoLocEnabled)
		{
			TextBox->SetText(bPseudoLocEnabled ? BuildPseudoLocalizedText(Entry.BaseEditableText) : Entry.BaseEditableText);
			if (!bPseudoLocEnabled)
			{
				Entry.bEditableTextWasOverridden = false;
			}
		}

		if (Style.bOverrideJustification)
		{
			TextBox->SetJustification(Style.TextJustification);
		}
		else
		{
			TextBox->SetJustification(Entry.BaseJustification);
		}

		UIForgeControllerPrivate::SetEditableTextBoxStyleCompat(TextBox, NewStyle);
		SyncFXLayersForElement(Entry, Style);
		return;
	}

	// Visual resolution (Material vs Sprite) — full 5x2 Active/Inactive sprite state set.
	const UIForgeControllerPrivate::FResolvedSpriteStateSet ResolvedSprites =
		UIForgeControllerPrivate::ResolveSpriteStateSet(Style, Entry.bIsActiveState);
	UTexture2D* ChosenSprite = ResolvedSprites.NormalTex;
	UMaterialInterface* ChosenMaterial = (Entry.bIsActiveState && IsValid(Style.ActiveMaterial)) ? Style.ActiveMaterial.Get() : Style.IdleMaterial.Get();

	if (!IsValid(ChosenMaterial) && !IsValid(ChosenSprite))
	{
		ChosenMaterial = ResolveFallbackMaterial(VisualWidget);
	}

	if (IsValid(ChosenMaterial) && !UUIForgeThemeDataAsset::IsValidUIMaterial(ChosenMaterial))
	{
		UE_LOG(LogUIForgeStudio, Warning, TEXT("Element '%s' references material '%s' which is not in the MD_UI domain; ignoring material."),
			*Entry.ElementName.ToString(), *ChosenMaterial->GetName());
		ChosenMaterial = nullptr;
	}

	// Auto-route buttons with explicit state sprites (and no explicit ChosenMaterial or custom Hovered/Pressed materials)
	// directly to sprite mode so DefaultButtonMaterial / fallback material cannot hijack sprite switching.
	const bool bIsButton = VisualWidget->IsA<UButton>();
	const bool bButtonDefinesStateSprites = bIsButton && (
		IsValid(Style.HoveredSprite) || IsValid(Style.PressedSprite) || IsValid(Style.DisabledSprite) ||
		IsValid(Style.ActiveHoveredSprite) || IsValid(Style.ActivePressedSprite) || IsValid(Style.ActiveDisabledSprite));
	const bool bButtonDefinesCustomStateMaterials =
		IsValid(Style.HoveredMaterial) || IsValid(Style.PressedMaterial);
	const bool bAutoRouteButtonToSprites = bButtonDefinesStateSprites && !IsValid(ChosenMaterial) && !bButtonDefinesCustomStateMaterials && IsValid(ChosenSprite);

	const bool bUseSprite = bAutoRouteButtonToSprites
		? true
		: (IsValid(ActiveTheme) && ActiveTheme->bPreferSpritesOverMaterials
			? IsValid(ChosenSprite)
			: (!IsValid(ChosenMaterial) && IsValid(ChosenSprite)));

	const FLinearColor AdjustedTintColor = UIForgeControllerPrivate::ApplyColorAdjustments(
		UIForgeControllerPrivate::SanitizeLinearColor(Style.TintColor),
		Style.HueShift,
		Style.Saturation,
		Style.Brightness);
	const FLinearColor SafeTintColor = SimulateColorblind(AdjustedTintColor, ColorblindMode);

	if (!bUseSprite && IsValid(ChosenMaterial))
	{
		const bool bHasColorAdjustment =
			!FMath::IsNearlyZero(Style.HueShift, 0.01f)
			|| !FMath::IsNearlyEqual(Style.Saturation, 1.0f, 0.001f)
			|| !FMath::IsNearlyEqual(Style.Brightness, 1.0f, 0.001f);
		const bool bHasCustomColorTint = bHasColorAdjustment
			|| !UIForgeControllerPrivate::SanitizeLinearColor(Style.TintColor).Equals(FLinearColor::White, 0.001f);
		const bool bHasShaderFX = Style.bOverrideShaderFX;

		// When ProceduralFX, ShaderFX, or Tint/HSV reverts back to defaults, recreate MIDs so no stale shader parameters linger on the instance.
		if ((Entry.bLastHadProceduralFX && !Style.bUseProceduralFX)
			|| (Entry.bLastHadShaderFX && !bHasShaderFX)
			|| (Entry.bLastHadColorTint && !bHasCustomColorTint && !Style.bUseProceduralFX))
		{
			RemoveElementMIDs(Entry.ElementName);
		}
		Entry.bLastHadProceduralFX = Style.bUseProceduralFX;
		Entry.bLastHadShaderFX = bHasShaderFX;
		Entry.bLastHadColorTint = bHasCustomColorTint;

		UMaterialInstanceDynamic* MID = GetOrCreateMIDInMap(ActiveMIDs, Entry.ElementName, ChosenMaterial);
		if (IsValid(MID))
		{
			const float EffectiveHover = Entry.bHasManualStateOverride ? Entry.ManualHoverAlpha : Entry.CurrentHoverBlend;
			const float EffectivePress = Entry.bHasManualStateOverride ? Entry.ManualPressAlpha : Entry.CurrentPressBlend;
			const float EffectiveLock = Entry.bHasManualStateOverride ? Entry.ManualLockAlpha : Entry.CurrentLockBlend;
			const float EffectiveSheen = (Entry.bHasManualStateOverride && Entry.ManualSheenProgress >= 0.0f)
				? Entry.ManualSheenProgress
				: Entry.CurrentSheenPhase;

			ConfigureMIDParameters(MID, Entry, Style, SafeTintColor, ChosenSprite, EffectiveHover, EffectivePress, EffectiveLock, EffectiveSheen);

			// Material-backed brushes must use Image draw mode to avoid piecewise UV distortion on procedural MD_UI shaders.
			FSlateBrush MaterialBrush;
			MaterialBrush.SetResourceObject(MID);
			MaterialBrush.DrawAs = ESlateBrushDrawType::Image;
			MaterialBrush.Margin = FMargin(0.0f);
			MaterialBrush.TintColor = FSlateColor(FLinearColor::White);

			auto BuildOptionalStateMaterialBrush = [this, &Entry, &Style, &SafeTintColor, ChosenSprite, EffectiveLock, EffectiveSheen](
				UMaterialInterface* StateMat,
				TMap<FName, TObjectPtr<UMaterialInstanceDynamic>>& StateMIDMap,
				float HoverVal,
				float PressedVal,
				const TCHAR* StateLabel,
				FSlateBrush& OutBrush) -> bool
			{
				if (!IsValid(StateMat))
				{
					StateMIDMap.Remove(Entry.ElementName);
					return false;
				}
				if (!UUIForgeThemeDataAsset::IsValidUIMaterial(StateMat))
				{
					UE_LOG(LogUIForgeStudio, Warning, TEXT("Element '%s' references %s '%s' which is not in the MD_UI domain; ignoring material."),
						*Entry.ElementName.ToString(), StateLabel, *StateMat->GetName());
					StateMIDMap.Remove(Entry.ElementName);
					return false;
				}
				UMaterialInstanceDynamic* StateMID = GetOrCreateMIDInMap(StateMIDMap, Entry.ElementName, StateMat);
				if (!IsValid(StateMID))
				{
					return false;
				}
				const float StateHover = Entry.bHasManualStateOverride ? Entry.ManualHoverAlpha : HoverVal;
				const float StatePress = Entry.bHasManualStateOverride ? Entry.ManualPressAlpha : PressedVal;
				ConfigureMIDParameters(StateMID, Entry, Style, SafeTintColor, ChosenSprite, StateHover, StatePress, EffectiveLock, EffectiveSheen);
				OutBrush.SetResourceObject(StateMID);
				OutBrush.DrawAs = ESlateBrushDrawType::Image;
				OutBrush.Margin = FMargin(0.0f);
				OutBrush.TintColor = FSlateColor(FLinearColor::White);
				return true;
			};

			FSlateBrush HoveredMaterialBrush;
			const bool bHasHoveredMatBrush = BuildOptionalStateMaterialBrush(
				Style.HoveredMaterial.Get(), HoveredMIDs, 1.0f, 0.0f, TEXT("HoveredMaterial"), HoveredMaterialBrush);

			FSlateBrush PressedMaterialBrush;
			const bool bHasPressedMatBrush = BuildOptionalStateMaterialBrush(
				Style.PressedMaterial.Get(), PressedMIDs, 0.0f, 1.0f, TEXT("PressedMaterial"), PressedMaterialBrush);

			// Pass White to the UMG widget brush/background tint so VertexColor does not double-tint MID TintColor.
			// Disable base vertex dimming so material-driven locked/disabled states aren't double-dimmed.
			ApplyBrushToVisualWidget(
				VisualWidget,
				MaterialBrush,
				FLinearColor::White,
				false,
				bHasHoveredMatBrush ? &HoveredMaterialBrush : nullptr,
				bHasPressedMatBrush ? &PressedMaterialBrush : nullptr,
				&Entry.BasePressedPadding);
		}
		SyncFXLayersForElement(Entry, Style);
		return;
	}

	RemoveElementMIDs(Entry.ElementName);
	Entry.bLastHadProceduralFX = false;
	Entry.bLastHadColorTint = false;
	Entry.bLastHadShaderFX = false;

	if (IsValid(ChosenSprite))
	{
		const FMargin RawMargin = (Style.bUseGlobalSliceMargin && IsValid(ActiveTheme)) ? ActiveTheme->Default9SliceMargin : Style.SliceMargin;
		const FMargin EffectiveMargin = UIForgeControllerPrivate::SanitizeMargin9Slice(RawMargin);
		auto MakeSpriteBrush = [&Style, &EffectiveMargin, &SafeSizeOverride, &Entry](UTexture2D* SpriteTex) -> FSlateBrush
		{
			FSlateBrush Brush;
			Brush.SetResourceObject(SpriteTex);
			const FVector2D TrueSz = UIForgeControllerPrivate::GetTrueTextureSize(SpriteTex);
			const float TexW = TrueSz.X;
			const float TexH = TrueSz.Y;
			Brush.SetImageSize(TrueSz);
			if (Style.bUse9Slice && Style.bUsePixelSliceMargin)
			{
				UUIForgeController::ApplyNineSlicePixels(
					Brush,
					SpriteTex,
					Style.SliceMarginPx.Left,
					Style.SliceMarginPx.Top,
					Style.SliceMarginPx.Right,
					Style.SliceMarginPx.Bottom);
			}
			else
			{
				Brush.DrawAs = Style.bUse9Slice ? ESlateBrushDrawType::Box : ESlateBrushDrawType::Image;
				Brush.Margin = Style.bUse9Slice ? EffectiveMargin : FMargin(0.0f);
			}
			const bool bHasReliableBaseSize = !Entry.bIsStretchedCanvas && !Entry.bBaseAutoSize && Entry.BaseSize.X > KINDA_SMALL_NUMBER && Entry.BaseSize.Y > KINDA_SMALL_NUMBER;
			const FVector2D TargetSz(
				SafeSizeOverride.X > KINDA_SMALL_NUMBER ? SafeSizeOverride.X : (bHasReliableBaseSize ? Entry.BaseSize.X : 0.0f),
				SafeSizeOverride.Y > KINDA_SMALL_NUMBER ? SafeSizeOverride.Y : (bHasReliableBaseSize ? Entry.BaseSize.Y : 0.0f));
			if (Style.bUse9Slice && TargetSz.X > KINDA_SMALL_NUMBER && TargetSz.Y > KINDA_SMALL_NUMBER)
			{
				Brush.SetImageSize(UIForgeControllerPrivate::ComputeNineSliceImageSize(TrueSz, TargetSz, Style));
			}
			else if (SafeSizeOverride.X > KINDA_SMALL_NUMBER || SafeSizeOverride.Y > KINDA_SMALL_NUMBER)
			{
				// Keep 1:1 pixel parity across containers when SizeOverride is specified on non-9-slice sprites.
				Brush.SetImageSize(FVector2D(
					SafeSizeOverride.X > KINDA_SMALL_NUMBER ? SafeSizeOverride.X : TexW,
					SafeSizeOverride.Y > KINDA_SMALL_NUMBER ? SafeSizeOverride.Y : TexH));
			}
			Brush.TintColor = FSlateColor(FLinearColor::White);
			return Brush;
		};

		const FSlateBrush BaseNormalBrush = MakeSpriteBrush(ChosenSprite);
		FSlateBrush HoveredBrush;
		const bool bHasHoveredSprite = IsValid(ResolvedSprites.HoveredTex);
		if (bHasHoveredSprite)
		{
			HoveredBrush = MakeSpriteBrush(ResolvedSprites.HoveredTex);
		}

		FSlateBrush PressedBrush;
		const bool bHasPressedSprite = IsValid(ResolvedSprites.PressedTex);
		if (bHasPressedSprite)
		{
			PressedBrush = MakeSpriteBrush(ResolvedSprites.PressedTex);
		}

		FSlateBrush DisabledBrush;
		const bool bHasDisabledSprite = IsValid(ResolvedSprites.DisabledTex);
		if (bHasDisabledSprite)
		{
			DisabledBrush = MakeSpriteBrush(ResolvedSprites.DisabledTex);
		}

		const bool bManualHover = Entry.bHasManualStateOverride && FMath::IsFinite(Entry.ManualHoverAlpha) && Entry.ManualHoverAlpha >= 0.5f;
		const bool bManualPress = Entry.bHasManualStateOverride && FMath::IsFinite(Entry.ManualPressAlpha) && Entry.ManualPressAlpha >= 0.5f;
		const bool bManualDisabled = Entry.bHasManualStateOverride && FMath::IsFinite(Entry.ManualLockAlpha) && Entry.ManualLockAlpha >= 0.5f;
		const bool bEffectiveDisabled = bManualDisabled || (!Entry.bHasManualStateOverride && Entry.bIsLockedState);

		FSlateBrush DisplayedNormalBrush = BaseNormalBrush;
		if (bEffectiveDisabled)
		{
			if (bHasDisabledSprite)
			{
				DisplayedNormalBrush = DisabledBrush;
			}
			else
			{
				DisplayedNormalBrush.TintColor = FSlateColor(FLinearColor(0.45f, 0.45f, 0.45f, 0.7f));
			}
		}
		else if (bManualPress)
		{
			if (bHasPressedSprite)
			{
				DisplayedNormalBrush = PressedBrush;
			}
			else
			{
				DisplayedNormalBrush.TintColor = FSlateColor(FLinearColor(0.76f, 0.76f, 0.76f, 1.0f));
			}
		}
		else if (bManualHover)
		{
			if (bHasHoveredSprite)
			{
				DisplayedNormalBrush = HoveredBrush;
			}
			else
			{
				DisplayedNormalBrush.TintColor = FSlateColor(FLinearColor(1.12f, 1.12f, 1.12f, 1.0f));
			}
		}

		if (UButton* Button = Cast<UButton>(VisualWidget))
		{
			// Keep SetIsEnabled untouched so locked buttons retain click feedback/tooltips; swap Normal brush to DisabledTex instead.
			UIForgeControllerPrivate::ApplyButtonStateBrushes(
				Button,
				DisplayedNormalBrush,
				BaseNormalBrush,
				bHasHoveredSprite ? &HoveredBrush : nullptr,
				bHasPressedSprite ? &PressedBrush : nullptr,
				bHasDisabledSprite ? &DisabledBrush : nullptr,
				SafeTintColor,
				!bHasDisabledSprite,
				Entry.BasePressedPadding,
				bEffectiveDisabled);
		}
		else
		{
			ApplyBrushToVisualWidget(
				VisualWidget,
				DisplayedNormalBrush,
				SafeTintColor,
				!bHasDisabledSprite,
				bHasHoveredSprite ? &HoveredBrush : nullptr,
				bHasPressedSprite ? &PressedBrush : nullptr,
				&Entry.BasePressedPadding);
		}
		if (UProgressBar* ProgressBar = Cast<UProgressBar>(VisualWidget))
		{
			UIForgeControllerPrivate::RestoreProgressBarTrackAndPercent(ProgressBar, Entry);
		}
		SyncFXLayersForElement(Entry, Style);
		return;
	}

	// Neither material nor sprite: keep base brush geometry, apply tint color.
	if (UBorder* Border = Cast<UBorder>(VisualWidget))
	{
		Border->SetBrush(Entry.BaseBorderBrush);
		Border->SetBrushColor(SafeTintColor);
	}
	else if (UImage* Image = Cast<UImage>(VisualWidget))
	{
		FSlateBrush AdjustedBaseBrush = Entry.BaseImageBrush;
		if (SafeSizeOverride.X > KINDA_SMALL_NUMBER || SafeSizeOverride.Y > KINDA_SMALL_NUMBER)
		{
			const FVector2D CurSz = AdjustedBaseBrush.GetImageSize();
			AdjustedBaseBrush.SetImageSize(FVector2D(
				SafeSizeOverride.X > KINDA_SMALL_NUMBER ? SafeSizeOverride.X : CurSz.X,
				SafeSizeOverride.Y > KINDA_SMALL_NUMBER ? SafeSizeOverride.Y : CurSz.Y));
		}
		Image->SetBrush(AdjustedBaseBrush);
		Image->SetColorAndOpacity(SafeTintColor);
	}
	else if (UButton* Button = Cast<UButton>(VisualWidget))
	{
		Button->SetStyle(Entry.BaseButtonStyle);
		Button->SetBackgroundColor(SafeTintColor);
	}
	else if (UProgressBar* ProgressBar = Cast<UProgressBar>(VisualWidget))
	{
		ProgressBar->SetWidgetStyle(Entry.BaseProgressBarStyle);
		ProgressBar->SetFillColorAndOpacity(SafeTintColor);
		UIForgeControllerPrivate::RestoreProgressBarTrackAndPercent(ProgressBar, Entry);
	}

	SyncFXLayersForElement(Entry, Style);
}

UMaterialInstanceDynamic* UUIForgeController::GetOrCreateElementMID(FName ElementName, UMaterialInterface* SourceMaterial)
{
	return GetOrCreateMIDInMap(ActiveMIDs, ElementName, SourceMaterial);
}

UMaterialInstanceDynamic* UUIForgeController::GetOrCreateMIDInMap(TMap<FName, TObjectPtr<UMaterialInstanceDynamic>>& TargetMap, FName ElementName, UMaterialInterface* SourceMaterial)
{
	if (!IsValid(SourceMaterial))
	{
		TargetMap.Remove(ElementName);
		return nullptr;
	}

	if (TObjectPtr<UMaterialInstanceDynamic>* Existing = TargetMap.Find(ElementName))
	{
		if (IsValid(*Existing) && (*Existing)->Parent == SourceMaterial)
		{
			return Existing->Get();
		}
	}

	UMaterialInstanceDynamic* NewMID = UMaterialInstanceDynamic::Create(SourceMaterial, this);
	if (IsValid(NewMID))
	{
		TargetMap.Add(ElementName, NewMID);
	}
	return NewMID;
}

void UUIForgeController::ConfigureMIDParameters(
	UMaterialInstanceDynamic* MID,
	const FUIForgeRegisteredWidget& Entry,
	const FUIForgeElementStyle& Style,
	const FLinearColor& SafeTintColor,
	UTexture2D* ChosenSprite,
	float HoverVal,
	float PressedVal,
	float LockVal,
	float SheenVal) const
{
	if (!IsValid(MID))
	{
		return;
	}

	const bool bAnimEnabled = (IsValid(ActiveTheme) ? ActiveTheme->bEnableMaterialAnimations : true) && Style.bEnableMaterialAnimation;
	const float ThemeSpeed = (IsValid(ActiveTheme) && FMath::IsFinite(ActiveTheme->GlobalAnimSpeed)) ? FMath::Clamp(ActiveTheme->GlobalAnimSpeed, 0.0f, 10.0f) : 1.0f;
	const float ElemSpeed = FMath::IsFinite(Style.AnimSpeedMultiplier) ? FMath::Clamp(Style.AnimSpeedMultiplier, 0.0f, 4.0f) : 1.0f;
	const float EffectiveSpeed = ThemeSpeed * ElemSpeed;

	const float SafeHover = FMath::IsFinite(HoverVal) ? FMath::Clamp(HoverVal, 0.0f, 1.0f) : 0.0f;
	const float SafePress = FMath::IsFinite(PressedVal) ? FMath::Clamp(PressedVal, 0.0f, 1.0f) : 0.0f;
	const float SafeLock = FMath::IsFinite(LockVal) ? FMath::Clamp(LockVal, 0.0f, 1.0f) : 0.0f;
	const float SafeSheen = UIForgeControllerPrivate::SanitizeSheenPhase(SheenVal);
	const float SafeDamageFlash = FMath::IsFinite(Entry.CurrentDamageFlash) ? FMath::Clamp(Entry.CurrentDamageFlash, 0.0f, 10.0f) : 0.0f;

	MID->SetScalarParameterValue(TEXT("ActiveState"), Entry.bIsActiveState ? 1.0f : 0.0f);
	MID->SetScalarParameterValue(TEXT("bEnableAnim"), bAnimEnabled ? 1.0f : 0.0f);
	MID->SetScalarParameterValue(TEXT("AnimSpeed"), bAnimEnabled ? EffectiveSpeed : 0.0f);
	MID->SetScalarParameterValue(TEXT("Hover"), SafeHover);
	MID->SetScalarParameterValue(TEXT("HoverAlpha"), SafeHover);
	MID->SetScalarParameterValue(TEXT("Pressed"), SafePress);
	MID->SetScalarParameterValue(TEXT("PressAlpha"), SafePress);
	MID->SetScalarParameterValue(TEXT("Locked"), SafeLock);
	MID->SetScalarParameterValue(TEXT("LockAlpha"), SafeLock);
	MID->SetScalarParameterValue(TEXT("SheenProgress"), SafeSheen);
	MID->SetScalarParameterValue(TEXT("FillPercent"), Entry.CurrentFillPercent);
	MID->SetScalarParameterValue(TEXT("DamageFlash"), SafeDamageFlash);
	if (Entry.bHasManualStateOverride && FMath::IsFinite(Entry.ManualSheenProgress) && Entry.ManualSheenProgress >= 0.0f)
	{
		MID->SetScalarParameterValue(TEXT("UseManualTime"), 1.0f);
		MID->SetScalarParameterValue(TEXT("ManualTime"), SafeSheen);
	}
	else
	{
		MID->SetScalarParameterValue(TEXT("UseManualTime"), 0.0f);
		MID->SetScalarParameterValue(TEXT("ManualTime"), 0.0f);
	}

	const UIForgeControllerPrivate::FResolvedSpriteStateSet ResolvedSprites =
		UIForgeControllerPrivate::ResolveSpriteStateSet(Style, Entry.bIsActiveState);
	UTexture2D* BaseSprite = IsValid(ChosenSprite) ? ChosenSprite : ResolvedSprites.NormalTex;

	if (IsValid(BaseSprite))
	{
		MID->SetTextureParameterValue(TEXT("SpriteTexture"), BaseSprite);
		MID->SetScalarParameterValue(TEXT("HasSpriteTexture"), 1.0f);
	}
	else
	{
		MID->SetTextureParameterValue(TEXT("SpriteTexture"), nullptr);
		MID->SetScalarParameterValue(TEXT("HasSpriteTexture"), 0.0f);
	}

	if (IsValid(ResolvedSprites.HoveredTex))
	{
		MID->SetTextureParameterValue(TEXT("HoveredSpriteTexture"), ResolvedSprites.HoveredTex);
		MID->SetScalarParameterValue(TEXT("HasHoveredSprite"), 1.0f);
	}
	else
	{
		MID->SetTextureParameterValue(TEXT("HoveredSpriteTexture"), nullptr);
		MID->SetScalarParameterValue(TEXT("HasHoveredSprite"), 0.0f);
	}

	if (IsValid(ResolvedSprites.PressedTex))
	{
		MID->SetTextureParameterValue(TEXT("PressedSpriteTexture"), ResolvedSprites.PressedTex);
		MID->SetScalarParameterValue(TEXT("HasPressedSprite"), 1.0f);
	}
	else
	{
		MID->SetTextureParameterValue(TEXT("PressedSpriteTexture"), nullptr);
		MID->SetScalarParameterValue(TEXT("HasPressedSprite"), 0.0f);
	}

	if (IsValid(ResolvedSprites.DisabledTex))
	{
		MID->SetTextureParameterValue(TEXT("DisabledSpriteTexture"), ResolvedSprites.DisabledTex);
		MID->SetScalarParameterValue(TEXT("HasDisabledSprite"), 1.0f);
	}
	else
	{
		MID->SetTextureParameterValue(TEXT("DisabledSpriteTexture"), nullptr);
		MID->SetScalarParameterValue(TEXT("HasDisabledSprite"), 0.0f);
	}

	// Preserve the Material Instance's authored TintColor when Style.TintColor is left at default White with no HSV adjustments.
	if (Style.bUseProceduralFX)
	{
		FUIFProceduralFXParams FXToApply = Style.ProceduralFX;
		FXToApply.TintColor = SimulateColorblind(
			UIForgeControllerPrivate::ApplyColorAdjustments(
				UIForgeControllerPrivate::SanitizeLinearColor(FXToApply.TintColor),
				Style.HueShift,
				Style.Saturation,
				Style.Brightness),
			ColorblindMode);
		if (!bAnimEnabled)
		{
			FXToApply.LiquidSpeed = 0.0f;
		}
		ApplyProceduralFX(MID, FXToApply);
	}
	else
	{
		const bool bHasColorAdjustment =
			!FMath::IsNearlyZero(Style.HueShift, 0.01f)
			|| !FMath::IsNearlyEqual(Style.Saturation, 1.0f, 0.001f)
			|| !FMath::IsNearlyEqual(Style.Brightness, 1.0f, 0.001f);
		if (bHasColorAdjustment || !UIForgeControllerPrivate::SanitizeLinearColor(Style.TintColor).Equals(FLinearColor::White, 0.001f))
		{
			MID->SetVectorParameterValue(TEXT("TintColor"), SafeTintColor);
		}

		if (Style.bOverrideShaderFX)
		{
			const float SafeWaveAmp = FMath::IsFinite(Style.WaveAmplitude) ? FMath::Clamp(Style.WaveAmplitude, 0.0f, 0.25f) : 0.025f;
			const float SafeGlow = FMath::IsFinite(Style.GlowIntensity) ? FMath::Clamp(Style.GlowIntensity, 0.0f, 5.0f) : 1.25f;
			MID->SetScalarParameterValue(TEXT("WaveAmplitude"), SafeWaveAmp);
			MID->SetScalarParameterValue(TEXT("HeatShimmerAmp"), SafeWaveAmp);
			MID->SetScalarParameterValue(TEXT("GlowIntensity"), SafeGlow);
		}
	}

	if (Style.bEnableFocusRing)
	{
		MID->SetVectorParameterValue(TEXT("FocusRingColor"), SimulateColorblind(UIForgeControllerPrivate::SanitizeLinearColor(Style.FocusRingColor), ColorblindMode));
	}
	else if (Entry.bLastHadFocusRing)
	{
		MID->SetScalarParameterValue(TEXT("FocusRing"), 0.0f);
		MID->SetScalarParameterValue(TEXT("FocusAlpha"), 0.0f);
	}
}

void UUIForgeController::RemoveElementMIDs(FName ElementName)
{
	ActiveMIDs.Remove(ElementName);
	HoveredMIDs.Remove(ElementName);
	PressedMIDs.Remove(ElementName);
}

void UUIForgeController::EmptyAllMIDs()
{
	ActiveMIDs.Empty();
	HoveredMIDs.Empty();
	PressedMIDs.Empty();
}

void UUIForgeController::AcquireParentUnclip(FUIForgeRegisteredWidget& Entry, UWidget* TargetChild, TArray<TWeakObjectPtr<UWidget>>& DesiredParents)
{
	if (!IsValid(TargetChild))
	{
		return;
	}

	UUserWidget* RootOwner = BoundWidget.Get();
	UWidget* RootWidget = IsValid(RootOwner) ? RootOwner->GetRootWidget() : nullptr;
	UWidget* TreeRootWidget = (IsValid(RootOwner) && IsValid(RootOwner->WidgetTree)) ? RootOwner->WidgetTree->RootWidget.Get() : nullptr;
	UPanelWidget* ParentPanel = TargetChild->GetParent();
	if (!IsValid(ParentPanel) || ParentPanel == RootWidget || ParentPanel == TreeRootWidget)
	{
		return;
	}

	const bool bSupportedParent = ParentPanel->IsA<UOverlay>()
		|| ParentPanel->IsA<UBorder>()
		|| ParentPanel->IsA<UButton>()
		|| ParentPanel->IsA<USizeBox>()
		|| ParentPanel->IsA<UHorizontalBox>()
		|| ParentPanel->IsA<UVerticalBox>()
		|| ParentPanel->IsA<UCanvasPanel>();
	if (!bSupportedParent)
	{
		return;
	}

	TWeakObjectPtr<UWidget> WeakParent(ParentPanel);
	DesiredParents.AddUnique(WeakParent);

	if (!Entry.UnclippedParents.Contains(WeakParent))
	{
		FUIForgeClipRestoreInfo& Info = SharedParentClipRefCounts.FindOrAdd(WeakParent);
		if (Info.RefCount == 0)
		{
			Info.OriginalClipping = ParentPanel->GetClipping();
		}
		Info.RefCount++;
		Entry.UnclippedParents.Add(WeakParent);
	}
	ParentPanel->SetClipping(EWidgetClipping::Inherit);
}

void UUIForgeController::SyncElementClipping(FUIForgeRegisteredWidget& Entry, const FUIForgeElementStyle& Style, const FVector2D& SafeOffset)
{
	UWidget* TransformWidget = Entry.TransformWidget.Get();
	UWidget* VisualWidget = Entry.VisualWidget.Get();
	const bool bIsText = (Cast<UTextBlock>(VisualWidget) != nullptr);
	const bool bNeedSelfUnclip = Style.bAllowOverhang;
	const bool bNeedParentUnclip = Style.bAllowOverhang || (bIsText && !SafeOffset.IsNearlyZero(0.01f));

	if (bNeedSelfUnclip)
	{
		if (IsValid(TransformWidget))
		{
			if (!Entry.bHasBaseTransformClipping)
			{
				Entry.BaseTransformClipping = TransformWidget->GetClipping();
				Entry.bHasBaseTransformClipping = true;
			}
			TransformWidget->SetClipping(EWidgetClipping::Inherit);
		}
		if (IsValid(VisualWidget))
		{
			if (!Entry.bHasBaseVisualClipping)
			{
				Entry.BaseVisualClipping = VisualWidget->GetClipping();
				Entry.bHasBaseVisualClipping = true;
			}
			VisualWidget->SetClipping(EWidgetClipping::Inherit);
		}
		if (USizeBox* OverhangSB = Entry.SizeBoxWidget.Get())
		{
			if (!Entry.bHasBaseSizeBoxClipping)
			{
				Entry.BaseSizeBoxClipping = OverhangSB->GetClipping();
				Entry.bHasBaseSizeBoxClipping = true;
			}
			OverhangSB->SetClipping(EWidgetClipping::Inherit);
		}
	}
	else
	{
		if (Entry.bHasBaseTransformClipping)
		{
			if (IsValid(TransformWidget)) { TransformWidget->SetClipping(Entry.BaseTransformClipping); }
			Entry.bHasBaseTransformClipping = false;
		}
		if (Entry.bHasBaseVisualClipping)
		{
			if (IsValid(VisualWidget)) { VisualWidget->SetClipping(Entry.BaseVisualClipping); }
			Entry.bHasBaseVisualClipping = false;
		}
		if (Entry.bHasBaseSizeBoxClipping)
		{
			if (USizeBox* SB = Entry.SizeBoxWidget.Get()) { SB->SetClipping(Entry.BaseSizeBoxClipping); }
			Entry.bHasBaseSizeBoxClipping = false;
		}
	}

	TArray<TWeakObjectPtr<UWidget>> DesiredParents;
	if (bNeedParentUnclip)
	{
		if (bIsText)
		{
			AcquireParentUnclip(Entry, VisualWidget, DesiredParents);
		}
		if (IsValid(TransformWidget) && (!bIsText || TransformWidget != VisualWidget))
		{
			AcquireParentUnclip(Entry, TransformWidget, DesiredParents);
		}
	}

	// Release any parent no longer needed by this element and restore clipping if RefCount hits 0.
	for (int32 Idx = Entry.UnclippedParents.Num() - 1; Idx >= 0; --Idx)
	{
		const TWeakObjectPtr<UWidget> HeldParent = Entry.UnclippedParents[Idx];
		if (!DesiredParents.Contains(HeldParent))
		{
			if (FUIForgeClipRestoreInfo* Info = SharedParentClipRefCounts.Find(HeldParent))
			{
				Info->RefCount = FMath::Max(0, Info->RefCount - 1);
				if (Info->RefCount == 0)
				{
					if (UWidget* PW = HeldParent.Get())
					{
						PW->SetClipping(Info->OriginalClipping);
					}
					SharedParentClipRefCounts.Remove(HeldParent);
				}
			}
			Entry.UnclippedParents.RemoveAt(Idx);
		}
	}
}

void UUIForgeController::RestoreElementClipping(FUIForgeRegisteredWidget& Entry)
{
	if (Entry.bHasBaseTransformClipping)
	{
		if (UWidget* TransformWidget = Entry.TransformWidget.Get())
		{
			TransformWidget->SetClipping(Entry.BaseTransformClipping);
		}
		Entry.bHasBaseTransformClipping = false;
	}
	if (Entry.bHasBaseVisualClipping)
	{
		if (UWidget* VisualWidget = Entry.VisualWidget.Get())
		{
			VisualWidget->SetClipping(Entry.BaseVisualClipping);
		}
		Entry.bHasBaseVisualClipping = false;
	}
	if (Entry.bHasBaseSizeBoxClipping)
	{
		if (USizeBox* SB = Entry.SizeBoxWidget.Get())
		{
			SB->SetClipping(Entry.BaseSizeBoxClipping);
		}
		Entry.bHasBaseSizeBoxClipping = false;
	}

	for (const TWeakObjectPtr<UWidget>& HeldParent : Entry.UnclippedParents)
	{
		if (FUIForgeClipRestoreInfo* Info = SharedParentClipRefCounts.Find(HeldParent))
		{
			Info->RefCount = FMath::Max(0, Info->RefCount - 1);
			if (Info->RefCount == 0)
			{
				if (UWidget* PW = HeldParent.Get())
				{
					PW->SetClipping(Info->OriginalClipping);
				}
				SharedParentClipRefCounts.Remove(HeldParent);
			}
		}
	}
	Entry.UnclippedParents.Reset();
}

void UUIForgeController::RemoveElementFXLayers(FName ElementName)
{
	if (TArray<FName>* ExistingKeys = ElementFXLayerKeys.Find(ElementName))
	{
		const bool bObjectsSafe = !IsEngineExitRequested() && !IsGarbageCollecting() && UObjectInitialized();
		UUserWidget* OwnerWidget = bObjectsSafe ? BoundWidget.Get() : nullptr;
		UWidgetTree* Tree = (IsValid(OwnerWidget) && !OwnerWidget->HasAnyFlags(RF_BeginDestroyed)) ? OwnerWidget->WidgetTree.Get() : nullptr;
		for (const FName& LayerKey : *ExistingKeys)
		{
			if (TObjectPtr<UImage>* FoundImg = ActiveFXLayerImages.Find(LayerKey))
			{
				if (bObjectsSafe && IsValid(*FoundImg) && !(*FoundImg)->HasAnyFlags(RF_BeginDestroyed))
				{
					UIForgeControllerPrivate::DiscardFXOverlayImage(*FoundImg, Tree);
				}
			}
			ActiveFXLayerImages.Remove(LayerKey);
			ActiveFXLayerMIDs.Remove(LayerKey);
			OverlayRenderCaches.Remove(LayerKey);
		}
		ElementFXLayerKeys.Remove(ElementName);
	}
	if (FUIForgeRegisteredWidget* Entry = RegisteredElements.Find(ElementName))
	{
		Entry->DescendantFXLayers.Empty();
		Entry->TintedFXLayers.Empty();
	}
}

void UUIForgeController::EmptyAllFXLayers()
{
	if (!IsEngineExitRequested() && !IsGarbageCollecting() && UObjectInitialized())
	{
		UUserWidget* OwnerWidget = BoundWidget.Get();
		UWidgetTree* Tree = (IsValid(OwnerWidget) && !OwnerWidget->HasAnyFlags(RF_BeginDestroyed)) ? OwnerWidget->WidgetTree.Get() : nullptr;
		for (TPair<FName, TObjectPtr<UImage>>& Pair : ActiveFXLayerImages)
		{
			if (IsValid(Pair.Value) && !Pair.Value->HasAnyFlags(RF_BeginDestroyed))
			{
				UIForgeControllerPrivate::DiscardFXOverlayImage(Pair.Value, Tree);
			}
		}
	}
	ActiveFXLayerImages.Empty();
	ActiveFXLayerMIDs.Empty();
	OverlayRenderCaches.Empty();
	ElementFXLayerKeys.Empty();
	for (TPair<FName, FUIForgeRegisteredWidget>& Pair : RegisteredElements)
	{
		Pair.Value.DescendantFXLayers.Empty();
		Pair.Value.TintedFXLayers.Empty();
	}
}

void UUIForgeController::RemoveSliderFillImage(FName ElementName)
{
	UUserWidget* OwnerWidget = BoundWidget.Get();
	const bool bCanDiscard = !IsEngineExitRequested() && !IsGarbageCollecting() && UObjectInitialized();
	UWidgetTree* Tree = (bCanDiscard && IsValid(OwnerWidget) && !OwnerWidget->HasAnyFlags(RF_BeginDestroyed)) ? OwnerWidget->WidgetTree.Get() : nullptr;

	if (TObjectPtr<UImage>* FoundImg = ActiveSliderFillImages.Find(ElementName))
	{
		if (bCanDiscard && IsValid(*FoundImg) && !(*FoundImg)->HasAnyFlags(RF_BeginDestroyed))
		{
			UIForgeControllerPrivate::DiscardFXOverlayImage(*FoundImg, Tree);
		}
		ActiveSliderFillImages.Remove(ElementName);
	}
	if (TObjectPtr<UImage>* FoundTrack = ActiveSliderTrackImages.Find(ElementName))
	{
		if (bCanDiscard && IsValid(*FoundTrack) && !(*FoundTrack)->HasAnyFlags(RF_BeginDestroyed))
		{
			UIForgeControllerPrivate::DiscardFXOverlayImage(*FoundTrack, Tree);
		}
		ActiveSliderTrackImages.Remove(ElementName);
	}
	if (TObjectPtr<UImage>* FoundThumb = ActiveSliderThumbImages.Find(ElementName))
	{
		if (bCanDiscard && IsValid(*FoundThumb) && !(*FoundThumb)->HasAnyFlags(RF_BeginDestroyed))
		{
			UIForgeControllerPrivate::DiscardFXOverlayImage(*FoundThumb, Tree);
		}
		ActiveSliderThumbImages.Remove(ElementName);
	}
	if (FUIForgeRegisteredWidget* Entry = RegisteredElements.Find(ElementName))
	{
		Entry->LastSliderNormalizedValue = -1.0f;
		Entry->LastSliderZOrder = MIN_int32;
		Entry->LastSliderTrackVisualState = -1;
		Entry->bHasSliderLiveCache = false;
	}
}

void UUIForgeController::EmptyAllSliderFillImages()
{
	if (!IsEngineExitRequested() && !IsGarbageCollecting() && UObjectInitialized())
	{
		UUserWidget* OwnerWidget = BoundWidget.Get();
		UWidgetTree* Tree = (IsValid(OwnerWidget) && !OwnerWidget->HasAnyFlags(RF_BeginDestroyed)) ? OwnerWidget->WidgetTree.Get() : nullptr;
		for (TPair<FName, TObjectPtr<UImage>>& Pair : ActiveSliderFillImages)
		{
			if (IsValid(Pair.Value) && !Pair.Value->HasAnyFlags(RF_BeginDestroyed))
			{
				UIForgeControllerPrivate::DiscardFXOverlayImage(Pair.Value, Tree);
			}
		}
		for (TPair<FName, TObjectPtr<UImage>>& Pair : ActiveSliderTrackImages)
		{
			if (IsValid(Pair.Value) && !Pair.Value->HasAnyFlags(RF_BeginDestroyed))
			{
				UIForgeControllerPrivate::DiscardFXOverlayImage(Pair.Value, Tree);
			}
		}
		for (TPair<FName, TObjectPtr<UImage>>& Pair : ActiveSliderThumbImages)
		{
			if (IsValid(Pair.Value) && !Pair.Value->HasAnyFlags(RF_BeginDestroyed))
			{
				UIForgeControllerPrivate::DiscardFXOverlayImage(Pair.Value, Tree);
			}
		}
	}
	ActiveSliderFillImages.Empty();
	ActiveSliderTrackImages.Empty();
	ActiveSliderThumbImages.Empty();
	for (TPair<FName, FUIForgeRegisteredWidget>& Pair : RegisteredElements)
	{
		Pair.Value.LastSliderNormalizedValue = -1.0f;
		Pair.Value.LastSliderZOrder = MIN_int32;
		Pair.Value.LastSliderTrackVisualState = -1;
		Pair.Value.bHasSliderLiveCache = false;
	}
}

void UUIForgeController::SyncSliderLiveState(FUIForgeRegisteredWidget& Entry, const FUIForgeElementStyle& Style, bool bForceUpdate)
{
	if (HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) || IsTemplate() || IsEngineExitRequested() || IsGarbageCollecting())
	{
		return;
	}

	USlider* Slider = Cast<USlider>(Entry.VisualWidget.Get());
	UUserWidget* OwnerWidget = BoundWidget.Get();
	if (!IsValid(Slider) || !IsValid(OwnerWidget) || OwnerWidget->IsTemplate()
		|| OwnerWidget->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject | RF_BeginDestroyed)
		|| !IsValid(OwnerWidget->WidgetTree) || OwnerWidget->WidgetTree->HasAnyFlags(RF_BeginDestroyed))
	{
		return;
	}

	const float RawNorm = Slider->GetNormalizedValue();
	const float Norm = FMath::IsFinite(RawNorm) ? FMath::Clamp(RawNorm, 0.0f, 1.0f) : 0.0f;
	const bool bNormChanged = !Entry.bHasSliderLiveCache || !FMath::IsNearlyEqual(Norm, Entry.LastSliderNormalizedValue, 0.0005f);

	// Update linked readout text whenever forced or value changed (even if active fill is disabled).
	if ((bForceUpdate || bNormChanged) && !Style.LinkedValueTextElement.IsNone())
	{
		if (UTextBlock* ValueTB = Cast<UTextBlock>(OwnerWidget->WidgetTree->FindWidget(Style.LinkedValueTextElement)))
		{
			const int32 Pct = FMath::Clamp(FMath::RoundToInt(Norm * 100.0f), 0, 100);
			const FString Fmt = Style.SliderValueFormat.IsEmpty() ? FString(TEXT("{0}%")) : Style.SliderValueFormat;
			const FString Formatted = Fmt.Replace(TEXT("{0}"), *FString::FromInt(Pct));
			const FText FinalText = FText::FromString(Formatted);
			ValueTB->SetText(bPseudoLocEnabled ? BuildPseudoLocalizedText(FinalText) : FinalText);
		}
	}

	// 2. Full 3-layer stack: Track (100% SlotSize) -> Active Fill -> Runner Thumb (strictly clamped to [TravelStart, SlotW - TravelEnd]).
	const bool bUseSplitStack = (Style.bEnableSliderActiveFill || Style.SliderTravelStart >= 0.0f || Style.SliderTravelEnd >= 0.0f);
	if (!bUseSplitStack || Slider->GetOrientation() == Orient_Vertical)
	{
		Entry.LastSliderNormalizedValue = Norm;
		Entry.bHasSliderLiveCache = true;
		RemoveSliderFillImage(Entry.ElementName);
		return;
	}

	UWidget* TransformWidget = Entry.TransformWidget.Get();
	if (!IsValid(TransformWidget))
	{
		RemoveSliderFillImage(Entry.ElementName);
		return;
	}

	// Collapse all three underlay images cleanly when slider is hidden or collapsed (do not spawn onto hidden sliders).
	if (!Style.bVisible
		|| TransformWidget->GetVisibility() == ESlateVisibility::Collapsed
		|| TransformWidget->GetVisibility() == ESlateVisibility::Hidden)
	{
		if (TObjectPtr<UImage>* ExistingFill = ActiveSliderFillImages.Find(Entry.ElementName))
		{
			if (IsValid(*ExistingFill)) { (*ExistingFill)->SetVisibility(ESlateVisibility::Collapsed); }
		}
		if (TObjectPtr<UImage>* ExistingTrack = ActiveSliderTrackImages.Find(Entry.ElementName))
		{
			if (IsValid(*ExistingTrack)) { (*ExistingTrack)->SetVisibility(ESlateVisibility::Collapsed); }
		}
		if (TObjectPtr<UImage>* ExistingThumb = ActiveSliderThumbImages.Find(Entry.ElementName))
		{
			if (IsValid(*ExistingThumb)) { (*ExistingThumb)->SetVisibility(ESlateVisibility::Collapsed); }
		}
		Entry.LastSliderNormalizedValue = Norm;
		Entry.bHasSliderLiveCache = false;
		return;
	}

	UCanvasPanel* HostCanvas = Cast<UCanvasPanel>(TransformWidget->GetParent());
	UCanvasPanelSlot* SliderSlot = Cast<UCanvasPanelSlot>(TransformWidget->Slot);
	if (!IsValid(HostCanvas) || !IsValid(SliderSlot))
	{
		RemoveSliderFillImage(Entry.ElementName);
		return;
	}

	const FSliderStyle& SldStyle = Slider->GetWidgetStyle();
	const FAnchors RawAnchors = SliderSlot->GetAnchors();
	const bool bIsStretched = !FMath::IsNearlyEqual(RawAnchors.Minimum.X, RawAnchors.Maximum.X)
		|| !FMath::IsNearlyEqual(RawAnchors.Minimum.Y, RawAnchors.Maximum.Y);

	const FVector2D RawCachedSz = Slider->GetCachedGeometry().GetLocalSize();
	const FVector2D SafeCachedSz(
		(FMath::IsFinite(RawCachedSz.X) && RawCachedSz.X > 4.0f) ? RawCachedSz.X : 0.0f,
		(FMath::IsFinite(RawCachedSz.Y) && RawCachedSz.Y > 4.0f) ? RawCachedSz.Y : 0.0f);
	const FVector2D RawSlotSize = SliderSlot->GetSize();
	const FVector2D SafeSlotSize(
		(FMath::IsFinite(RawSlotSize.X) && RawSlotSize.X > 4.0f) ? RawSlotSize.X : 0.0f,
		(FMath::IsFinite(RawSlotSize.Y) && RawSlotSize.Y > 4.0f) ? RawSlotSize.Y : 0.0f);
	const FVector2D SlotSize = (bIsStretched || Entry.bBaseAutoSize || SafeSlotSize.X <= 0.0f || SafeSlotSize.Y <= 0.0f)
		? SafeCachedSz
		: SafeSlotSize;

	// Resolve exact top-left corner of the slider in HostCanvas local space (handles non-zero alignment & stretched anchors).
	FVector2D SliderTopLeft = FVector2D::ZeroVector;
	FAnchors FillAnchors(0.0f, 0.0f, 0.0f, 0.0f);
	if (bIsStretched)
	{
		// Compute un-transformed top-left in HostCanvas local space from anchors/offsets so RenderTransform is applied exactly once.
		const FVector2D CanvasSz = HostCanvas->GetCachedGeometry().GetLocalSize();
		const FMargin Offsets = SliderSlot->GetOffsets();
		const FVector2D RawAlign = SliderSlot->GetAlignment();
		const FVector2D SafeAlign(
			FMath::IsFinite(RawAlign.X) ? RawAlign.X : 0.0f,
			FMath::IsFinite(RawAlign.Y) ? RawAlign.Y : 0.0f);
		const bool bStretchX = !FMath::IsNearlyEqual(RawAnchors.Minimum.X, RawAnchors.Maximum.X);
		const bool bStretchY = !FMath::IsNearlyEqual(RawAnchors.Minimum.Y, RawAnchors.Maximum.Y);
		if (FMath::IsFinite(CanvasSz.X) && FMath::IsFinite(CanvasSz.Y) && CanvasSz.X > 1.0f && CanvasSz.Y > 1.0f)
		{
			const float PosX = bStretchX
				? (RawAnchors.Minimum.X * CanvasSz.X + Offsets.Left)
				: (RawAnchors.Minimum.X * CanvasSz.X + Offsets.Left - SafeAlign.X * SlotSize.X);
			const float PosY = bStretchY
				? (RawAnchors.Minimum.Y * CanvasSz.Y + Offsets.Top)
				: (RawAnchors.Minimum.Y * CanvasSz.Y + Offsets.Top - SafeAlign.Y * SlotSize.Y);
			SliderTopLeft = FVector2D(PosX, PosY);
		}
		else
		{
			SliderTopLeft = FVector2D::ZeroVector;
		}
		FillAnchors = FAnchors(0.0f, 0.0f, 0.0f, 0.0f);
	}
	else
	{
		const FVector2D RawSlotPos = SliderSlot->GetPosition();
		const FVector2D SafeSlotPos(
			FMath::IsFinite(RawSlotPos.X) ? RawSlotPos.X : 0.0f,
			FMath::IsFinite(RawSlotPos.Y) ? RawSlotPos.Y : 0.0f);
		const FVector2D RawAlign = SliderSlot->GetAlignment();
		const FVector2D SafeAlign(
			FMath::IsFinite(RawAlign.X) ? RawAlign.X : 0.0f,
			FMath::IsFinite(RawAlign.Y) ? RawAlign.Y : 0.0f);
		SliderTopLeft = SafeSlotPos - (SafeAlign * SlotSize);
		FillAnchors = RawAnchors;
	}

	const FVector2D RawCurTrans = TransformWidget->GetRenderTransform().Translation;
	const FVector2D CurTrans(
		FMath::IsFinite(RawCurTrans.X) ? RawCurTrans.X : 0.0f,
		FMath::IsFinite(RawCurTrans.Y) ? RawCurTrans.Y : 0.0f);
	const FVector2D RawCurScale = TransformWidget->GetRenderTransform().Scale;
	const FVector2D CurScale(
		FMath::IsFinite(RawCurScale.X) ? RawCurScale.X : 1.0f,
		FMath::IsFinite(RawCurScale.Y) ? RawCurScale.Y : 1.0f);
	const float RawCurAngle = TransformWidget->GetRenderTransformAngle();
	const float CurAngle = FMath::IsFinite(RawCurAngle) ? RawCurAngle : 0.0f;
	const float RawCurOpacity = TransformWidget->GetRenderOpacity();
	const float CurOpacity = FMath::IsFinite(RawCurOpacity) ? FMath::Clamp(RawCurOpacity, 0.0f, 1.0f) : 1.0f;
	const int32 SliderZ = SliderSlot->GetZOrder();
	const int32 TrackVisualState = !Slider->GetIsEnabled() ? 2 : (Slider->IsHovered() ? 1 : 0);

	const bool bStateChanged = bNormChanged
		|| !SliderTopLeft.Equals(Entry.LastSliderPos, 0.1f)
		|| !SlotSize.Equals(Entry.LastSliderSize, 0.1f)
		|| !CurTrans.Equals(Entry.LastSliderTrans, 0.1f)
		|| !CurScale.Equals(Entry.LastSliderScale, 0.001f)
		|| !FMath::IsNearlyEqual(CurAngle, Entry.LastSliderAngle, 0.05f)
		|| !FMath::IsNearlyEqual(CurOpacity, Entry.LastSliderOpacity, 0.005f)
		|| SliderZ != Entry.LastSliderZOrder
		|| TrackVisualState != Entry.LastSliderTrackVisualState;

	if (!bForceUpdate && Entry.bHasSliderLiveCache && !bStateChanged)
	{
		return;
	}

	Entry.LastSliderNormalizedValue = Norm;
	Entry.LastSliderPos = SliderTopLeft;
	Entry.LastSliderSize = SlotSize;
	Entry.LastSliderTrans = CurTrans;
	Entry.LastSliderScale = CurScale;
	Entry.LastSliderAngle = CurAngle;
	Entry.LastSliderOpacity = CurOpacity;
	Entry.bHasSliderLiveCache = true;

	auto AcquireTransientSliderImage = [&](TMap<FName, TObjectPtr<UImage>>& TargetMap, const FString& BaseNameStr, bool& bOutAdded) -> UImage*
	{
		bOutAdded = false;
		UImage* Img = nullptr;
		if (TObjectPtr<UImage>* Existing = TargetMap.Find(Entry.ElementName))
		{
			if (IsValid(*Existing) && !(*Existing)->HasAnyFlags(RF_BeginDestroyed))
			{
				Img = Existing->Get();
			}
		}
		if (!IsValid(Img))
		{
			const FName BaseName(*BaseNameStr);
			if (UImage* ExistingByName = Cast<UImage>(OwnerWidget->WidgetTree->FindWidget(BaseName)))
			{
				if (ExistingByName->HasAnyFlags(RF_Transient) && !ExistingByName->HasAnyFlags(RF_BeginDestroyed))
				{
					Img = ExistingByName;
				}
			}
			if (!IsValid(Img))
			{
				const FName UniqueName = MakeUniqueObjectName(OwnerWidget->WidgetTree.Get(), UImage::StaticClass(), BaseName);
				Img = NewObject<UImage>(OwnerWidget->WidgetTree.Get(), UImage::StaticClass(), UniqueName, RF_Transient);
				if (IsValid(Img))
				{
					Img->SetVisibility(ESlateVisibility::HitTestInvisible);
				}
			}
			if (!IsValid(Img))
			{
				return nullptr;
			}
			if (Img->GetParent() != HostCanvas)
			{
				if (UPanelWidget* OldParent = Img->GetParent())
				{
					OldParent->RemoveChild(Img);
				}
				if (UPanelSlot* NewSlot = HostCanvas->AddChildToCanvas(Img))
				{
					NewSlot->SetFlags(RF_Transient);
				}
				bOutAdded = true;
			}
			TargetMap.Add(Entry.ElementName, Img);
		}
		else if (Img->GetParent() != HostCanvas)
		{
			if (UPanelWidget* OldParent = Img->GetParent())
			{
				OldParent->RemoveChild(Img);
			}
			if (UPanelSlot* NewSlot = HostCanvas->AddChildToCanvas(Img))
			{
				NewSlot->SetFlags(RF_Transient);
			}
			bOutAdded = true;
		}
		return Img;
	};

	bool bTrackAdded = false;
	bool bFillAdded = false;
	bool bThumbAdded = false;
	UImage* TrackImg = AcquireTransientSliderImage(
		ActiveSliderTrackImages,
		FString::Printf(TEXT("UIF_SliderFill_Track_%s"), *Entry.ElementName.ToString()),
		bTrackAdded);
	UImage* FillImg = AcquireTransientSliderImage(
		ActiveSliderFillImages,
		FString::Printf(TEXT("UIF_SliderFill_Bar_%s"), *Entry.ElementName.ToString()),
		bFillAdded);
	UImage* ThumbImg = AcquireTransientSliderImage(
		ActiveSliderThumbImages,
		FString::Printf(TEXT("UIF_SliderFill_Thumb_%s"), *Entry.ElementName.ToString()),
		bThumbAdded);

	if (!IsValid(TrackImg) || !IsValid(FillImg) || !IsValid(ThumbImg))
	{
		return;
	}

	if (SlotSize.X <= 4.0f || SlotSize.Y <= 4.0f || !FMath::IsFinite(SliderTopLeft.X) || !FMath::IsFinite(SliderTopLeft.Y))
	{
		TrackImg->SetVisibility(ESlateVisibility::Collapsed);
		FillImg->SetVisibility(ESlateVisibility::Collapsed);
		ThumbImg->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	// Ensure strict Track -> Fill -> Thumb -> USlider draw order at the exact same SliderZ without removing USlider.
	UCanvasPanelSlot* TrackSlot = Cast<UCanvasPanelSlot>(TrackImg->Slot);
	UCanvasPanelSlot* FillSlot = Cast<UCanvasPanelSlot>(FillImg->Slot);
	UCanvasPanelSlot* ThumbSlot = Cast<UCanvasPanelSlot>(ThumbImg->Slot);
	if (IsValid(TrackSlot) && IsValid(FillSlot) && IsValid(ThumbSlot))
	{
		const bool bNeedsOrderRefresh = bTrackAdded || bFillAdded || bThumbAdded || bForceUpdate || (SliderZ != Entry.LastSliderZOrder);
		if (bNeedsOrderRefresh)
		{
			// Bump all four above SliderZ first (SConstraintCanvas::SetZOrder is a no-op when ZOrder == InZOrder),
			// then lower strictly in Track -> Fill -> Thumb -> Slider order.
			if (SliderZ < MAX_int32)
			{
				const int32 BumpZ = SliderZ + 1;
				SliderSlot->SetZOrder(BumpZ);
				TrackSlot->SetZOrder(BumpZ);
				FillSlot->SetZOrder(BumpZ);
				ThumbSlot->SetZOrder(BumpZ);
			}
			TrackSlot->SetZOrder(SliderZ);
			FillSlot->SetZOrder(SliderZ);
			ThumbSlot->SetZOrder(SliderZ);
			SliderSlot->SetZOrder(SliderZ);
			Entry.LastSliderZOrder = SliderZ;
		}
	}

	// Track spans 100% of SlotSize.X so artwork fills the entire bounding box with zero dead gap.
	const float BarThickness = (FMath::IsFinite(SldStyle.BarThickness) && SldStyle.BarThickness > 0.0f) ? SldStyle.BarThickness : 12.0f;
	const float TrackX = SliderTopLeft.X;
	const float TrackW = FMath::Max(1.0f, SlotSize.X);
	const float TrackH = BarThickness;
	const float TrackY = SliderTopLeft.Y + (0.5f * SlotSize.Y) - (0.5f * TrackH);

	const FSlateBrush& ChosenThumbBrush = (TrackVisualState == 2)
		? Entry.CachedSliderThumbDisabledBrush
		: ((TrackVisualState == 1) ? Entry.CachedSliderThumbHoveredBrush : Entry.CachedSliderThumbNormalBrush);
	const FVector2D ThumbSz(
		(FMath::IsFinite(ChosenThumbBrush.ImageSize.X) && ChosenThumbBrush.ImageSize.X > 1.0f) ? ChosenThumbBrush.ImageSize.X : 28.0f,
		(FMath::IsFinite(ChosenThumbBrush.ImageSize.Y) && ChosenThumbBrush.ImageSize.Y > 1.0f) ? ChosenThumbBrush.ImageSize.Y : 28.0f);

	float TravelStart = 0.0f;
	float TravelEnd = 0.0f;
	UIForgeControllerPrivate::ComputeSliderTravelBounds(Style, SlotSize.X, TrackH, ThumbSz.X, TravelStart, TravelEnd);

	// Keep USlider's invisible thumb ImageSize.X synced to TravelStart + TravelEnd for 1:1 mouse dragging even after resize.
	const float DesiredHitIndent = TravelStart + TravelEnd;
	if (!FMath::IsNearlyEqual(SldStyle.NormalThumbImage.ImageSize.X, DesiredHitIndent, 0.5f))
	{
		FSliderStyle UpdatedSldStyle = SldStyle;
		FSlateBrush NoDrawThumb;
		NoDrawThumb.DrawAs = ESlateBrushDrawType::NoDrawType;
		NoDrawThumb.ImageSize = FVector2D(DesiredHitIndent, FMath::Max(12.0f, ThumbSz.Y));
		UpdatedSldStyle.SetNormalThumbImage(NoDrawThumb);
		UpdatedSldStyle.SetHoveredThumbImage(NoDrawThumb);
		UpdatedSldStyle.SetDisabledThumbImage(NoDrawThumb);
		Slider->SetWidgetStyle(UpdatedSldStyle);
	}

	// Track & Thumb state-aware brushes + colorblind-safe tints
	const FSlateBrush& ChosenTrackBrush = (TrackVisualState == 2)
		? Entry.CachedSliderTrackDisabledBrush
		: ((TrackVisualState == 1) ? Entry.CachedSliderTrackHoveredBrush : Entry.CachedSliderTrackNormalBrush);
	if (bTrackAdded || bThumbAdded || bForceUpdate || TrackVisualState != Entry.LastSliderTrackVisualState)
	{
		TrackImg->SetBrush(ChosenTrackBrush);
		ThumbImg->SetBrush(ChosenThumbBrush);
		Entry.LastSliderTrackVisualState = TrackVisualState;
	}
	TrackImg->SetColorAndOpacity(SimulateColorblind(Slider->GetSliderBarColor(), ColorblindMode));
	ThumbImg->SetColorAndOpacity(SimulateColorblind(Slider->GetSliderHandleColor(), ColorblindMode));

	// Runner Thumb strictly clamped to [TravelStart, SlotSize.X - TravelEnd].
	const float ThumbCenterX = FMath::Lerp(SliderTopLeft.X + TravelStart, SliderTopLeft.X + SlotSize.X - TravelEnd, Norm);
	const float ThumbLeftX = ThumbCenterX - (0.5f * ThumbSz.X);
	const float ThumbTopY = SliderTopLeft.Y + (0.5f * SlotSize.Y) - (0.5f * ThumbSz.Y);

	// Active Fill runs strictly underneath the runner thumb gem with zero gap (defaults to TravelStart/TravelEnd when Inset < 0).
	const float FillStartInset = (Style.SliderFillInset >= 0.0f && FMath::IsFinite(Style.SliderFillInset))
		? FMath::Clamp(Style.SliderFillInset, 0.0f, FMath::Max(0.0f, TrackW * 0.45f))
		: TravelStart;
	const float FillEndInset = (Style.SliderFillInset >= 0.0f && FMath::IsFinite(Style.SliderFillInset))
		? FMath::Clamp(Style.SliderFillInset, 0.0f, FMath::Max(0.0f, TrackW * 0.45f))
		: TravelEnd;
	const float FillStartX = SliderTopLeft.X + FillStartInset;
	// Tuck the fill right edge cleanly behind the runner thumb's bevel (never crossing the central gem face).
	const float FillEndX = FMath::Min(SliderTopLeft.X + SlotSize.X - FillEndInset, ThumbCenterX - (0.28f * ThumbSz.X));
	const float FillW = FMath::Clamp(FillEndX - FillStartX, 0.0f, 4096.0f);
	const float FillH = (Style.SliderFillHeight > KINDA_SMALL_NUMBER && FMath::IsFinite(Style.SliderFillHeight))
		? FMath::Clamp(Style.SliderFillHeight, 1.0f, 64.0f)
		: FMath::Clamp(BarThickness * 0.24f, 3.0f, 8.0f);
	const float SafeOffY = FMath::IsFinite(Style.SliderFillOffsetY) ? FMath::Clamp(Style.SliderFillOffsetY, -64.0f, 64.0f) : 0.0f;
	const float FillY = SliderTopLeft.Y + (0.5f * SlotSize.Y) - (0.5f * FillH) + SafeOffY;
	const float CornerR = FMath::IsFinite(Style.SliderFillCornerRadius)
		? FMath::Clamp(Style.SliderFillCornerRadius, 0.0f, FMath::Min(32.0f, FillH * 0.5f))
		: 2.0f;

	// Use Image draw type (matches Track & Thumb batching) so Fill never jumps ahead of Thumb on the same Canvas ZOrder.
	FSlateBrush FillBrush;
	FillBrush.DrawAs = ESlateBrushDrawType::Image;
	FillBrush.ImageSize = FVector2D(FMath::Max(1.0f, FillW), FMath::Max(1.0f, FillH));
	FillBrush.TintColor = FSlateColor(FLinearColor::White);
	FillImg->SetBrush(FillBrush);
	FillImg->SetColorAndOpacity(SimulateColorblind(UIForgeControllerPrivate::SanitizeLinearColor(Style.SliderFillColor), ColorblindMode));
	(void)CornerR;

	if (IsValid(TrackSlot))
	{
		TrackSlot->SetAnchors(FillAnchors);
		TrackSlot->SetAlignment(FVector2D::ZeroVector);
		TrackSlot->SetAutoSize(false);
		TrackSlot->SetPosition(FVector2D(TrackX, TrackY));
		TrackSlot->SetSize(FVector2D(TrackW, TrackH));
	}
	if (IsValid(FillSlot))
	{
		FillSlot->SetAnchors(FillAnchors);
		FillSlot->SetAlignment(FVector2D::ZeroVector);
		FillSlot->SetAutoSize(false);
		FillSlot->SetPosition(FVector2D(FillStartX, FillY));
		FillSlot->SetSize(FVector2D(FillW, FillH));
	}
	if (IsValid(ThumbSlot))
	{
		ThumbSlot->SetAnchors(FillAnchors);
		ThumbSlot->SetAlignment(FVector2D::ZeroVector);
		ThumbSlot->SetAutoSize(false);
		ThumbSlot->SetPosition(FVector2D(ThumbLeftX, ThumbTopY));
		ThumbSlot->SetSize(ThumbSz);
	}

	// Lockstep transform sync using SliderCenter pivot math so Scale/Rotate/Move keep Track, Fill & Thumb fused as one widget.
	const FVector2D SliderCenter = SliderTopLeft + (0.5f * SlotSize);
	auto SyncChildTransform = [&](UImage* ChildImg, const FVector2D& ChildTopLeft, const FVector2D& ChildSize)
	{
		FVector2D Pivot(0.5f, 0.5f);
		if (ChildSize.X > 1.0f && ChildSize.Y > 1.0f)
		{
			const float PX = (SliderCenter.X - ChildTopLeft.X) / ChildSize.X;
			const float PY = (SliderCenter.Y - ChildTopLeft.Y) / ChildSize.Y;
			if (FMath::IsFinite(PX) && FMath::IsFinite(PY))
			{
				Pivot = FVector2D(FMath::Clamp(PX, -10.0f, 10.0f), FMath::Clamp(PY, -10.0f, 10.0f));
			}
		}
		ChildImg->SetRenderTransformPivot(Pivot);
		ChildImg->SetRenderTranslation(CurTrans);
		ChildImg->SetRenderScale(CurScale);
		ChildImg->SetRenderTransformAngle(CurAngle);
		ChildImg->SetRenderOpacity(CurOpacity);
	};

	SyncChildTransform(TrackImg, FVector2D(TrackX, TrackY), FVector2D(TrackW, TrackH));
	SyncChildTransform(FillImg, FVector2D(FillStartX, FillY), FVector2D(FillW, FillH));
	SyncChildTransform(ThumbImg, FVector2D(ThumbLeftX, ThumbTopY), ThumbSz);

	TrackImg->SetVisibility(ESlateVisibility::HitTestInvisible);
	FillImg->SetVisibility((!Style.bEnableSliderActiveFill || !FMath::IsFinite(FillW) || FillW < 1.0f) ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	ThumbImg->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UUIForgeController::SyncFXLayersForElement(FUIForgeRegisteredWidget& Entry, const FUIForgeElementStyle& Style)
{
	if (HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) || IsTemplate() || IsEngineExitRequested() || IsGarbageCollecting())
	{
		return;
	}

	UWidget* TransformWidget = Entry.TransformWidget.Get();
	UWidget* VisualWidget = Entry.VisualWidget.Get();
	if (!Style.bVisible || Style.FXLayers.Num() == 0 || !IsValid(TransformWidget))
	{
		RemoveElementFXLayers(Entry.ElementName);
		return;
	}

	// Determine overlay host container (prefer CanvasPanel sibling for exact Z/Anchor/Size sync, else Overlay).
	UCanvasPanel* HostCanvas = Cast<UCanvasPanel>(TransformWidget->GetParent());
	UOverlay* HostOverlay = nullptr;
	if (!IsValid(HostCanvas))
	{
		if (UOverlay* DirectOverlay = Cast<UOverlay>(VisualWidget))
		{
			HostOverlay = DirectOverlay;
		}
		else if (UOverlay* TransformOverlay = Cast<UOverlay>(TransformWidget))
		{
			HostOverlay = TransformOverlay;
		}
		else if (IsValid(VisualWidget))
		{
			HostOverlay = Cast<UOverlay>(VisualWidget->GetParent());
		}
		if (!IsValid(HostOverlay))
		{
			HostOverlay = Cast<UOverlay>(TransformWidget->GetParent());
		}
	}

	if (!IsValid(HostCanvas) && !IsValid(HostOverlay))
	{
		RemoveElementFXLayers(Entry.ElementName);
		return;
	}

	UUserWidget* OwnerWidget = BoundWidget.Get();
	if (!IsValid(OwnerWidget) || !IsValid(OwnerWidget->WidgetTree)
		|| OwnerWidget->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject | RF_BeginDestroyed)
		|| OwnerWidget->IsTemplate()
		|| OwnerWidget->WidgetTree->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject | RF_BeginDestroyed))
	{
		return;
	}

	const TArray<FName> PreviousKeys = ElementFXLayerKeys.FindRef(Entry.ElementName);
	TArray<FName> ActiveKeys;
	ActiveKeys.Reserve(Style.FXLayers.Num());

	UWidget* OverlayTargetChild = nullptr;
	if (IsValid(HostOverlay))
	{
		if (IsValid(VisualWidget) && VisualWidget->GetParent() == HostOverlay)
		{
			OverlayTargetChild = VisualWidget;
		}
		else if (TransformWidget->GetParent() == HostOverlay)
		{
			OverlayTargetChild = TransformWidget;
		}
	}

	const UCanvasPanelSlot* BaseCanvasSlot = Cast<UCanvasPanelSlot>(TransformWidget->Slot);
	const bool bAnimEnabled = (IsValid(ActiveTheme) ? ActiveTheme->bEnableMaterialAnimations : true) && Style.bEnableMaterialAnimation;
	const float ThemeSpeed = (IsValid(ActiveTheme) && FMath::IsFinite(ActiveTheme->GlobalAnimSpeed)) ? FMath::Clamp(ActiveTheme->GlobalAnimSpeed, 0.0f, 10.0f) : 1.0f;
	const float ElemSpeed = FMath::IsFinite(Style.AnimSpeedMultiplier) ? FMath::Clamp(Style.AnimSpeedMultiplier, 0.0f, 4.0f) : 1.0f;
	const float SafeAngle = FMath::IsFinite(Style.RotationAngle) ? FMath::Clamp(Style.RotationAngle, -360.0f, 360.0f) : 0.0f;
	const FVector2D SafeScale = UIForgeControllerPrivate::SanitizeScale2D(Style.Scale2D);

	const int32 LayerCount = FMath::Min(Style.FXLayers.Num(), 16);
	for (int32 LayerIdx = 0; LayerIdx < LayerCount; ++LayerIdx)
	{
		const FUIForgeFXLayer& Layer = Style.FXLayers[LayerIdx];
		if (!Layer.bEnabled)
		{
			continue;
		}

		UMaterialInterface* LayerMat = IsValid(Layer.Material) && UUIForgeThemeDataAsset::IsValidUIMaterial(Layer.Material)
			? Layer.Material.Get()
			: nullptr;
		UTexture2D* LayerTex = IsValid(Layer.Sprite) ? Layer.Sprite.Get() : nullptr;

		// All 10 pure-motion FX layer types drive the host widget transform directly -- skip overlay UImage unless a sprite/material was manually assigned.
		if (!Layer.bIsOverlayEffect && UIForgeControllerPrivate::IsPureMotionFXLayerType(Layer.LayerType) && !IsValid(LayerMat) && !IsValid(LayerTex))
		{
			continue;
		}
		if (!IsValid(LayerMat) && !IsValid(LayerTex))
		{
			continue;
		}

		const FName LayerKey(*FString::Printf(TEXT("%s__%d__%s"), *Entry.ElementName.ToString(), LayerIdx, *Layer.LayerName.ToString()));
		ActiveKeys.Add(LayerKey);

		UImage* OverlayImg = nullptr;
		if (TObjectPtr<UImage>* ExistingImg = ActiveFXLayerImages.Find(LayerKey))
		{
			if (IsValid(*ExistingImg) && !(*ExistingImg)->HasAnyFlags(RF_BeginDestroyed))
			{
				OverlayImg = ExistingImg->Get();
			}
		}

		if (!IsValid(OverlayImg))
		{
			const FName BaseImgName(*FString::Printf(TEXT("UIF_FXOverlay_%s_%d_%u"), *Entry.ElementName.ToString(), LayerIdx, GetTypeHash(LayerKey) & 0xFFFF));
			const FName UniqueImgName = MakeUniqueObjectName(OwnerWidget->WidgetTree.Get(), UImage::StaticClass(), BaseImgName);
			// Spawn strictly transient so runtime FX overlays never dirty saved Blueprint templates or undo buffers.
			OverlayImg = NewObject<UImage>(OwnerWidget->WidgetTree.Get(), UImage::StaticClass(), UniqueImgName, RF_Transient);
			if (!IsValid(OverlayImg))
			{
				continue;
			}
			OverlayImg->SetVisibility(Layer.bIsOverlayEffect ? ESlateVisibility::HitTestInvisible : ESlateVisibility::SelfHitTestInvisible);
			if (IsValid(HostCanvas))
			{
				if (UPanelSlot* NewSlot = HostCanvas->AddChildToCanvas(OverlayImg))
				{
					NewSlot->SetFlags(RF_Transient);
				}
			}
			else if (IsValid(HostOverlay))
			{
				if (UOverlaySlot* OverlaySlot = HostOverlay->AddChildToOverlay(OverlayImg))
				{
					OverlaySlot->SetFlags(RF_Transient);
					OverlaySlot->SetHorizontalAlignment(HAlign_Fill);
					OverlaySlot->SetVerticalAlignment(VAlign_Fill);
					if (Layer.bIsOverlayEffect)
					{
						// Start non-negative before geometry is measured; ApplyAdaptiveOverlayLayoutAndParams clamps negative inward padding safely.
						const FVector2D SafePad = UIForgeControllerPrivate::SanitizeOverlayPadding(Layer.OverlayPadding);
						const float InitPadX = FMath::Max(SafePad.X, 0.0f);
						const float InitPadY = FMath::Max(SafePad.Y, 0.0f);
						OverlaySlot->SetPadding(FMargin(-InitPadX, -InitPadY, -InitPadX, -InitPadY));
					}
				}
			}
			ActiveFXLayerImages.Add(LayerKey, OverlayImg);
		}

		// Reset render cache on explicit sync so refreshed styles/MIDs push their full state immediately.
		FUIForgeOverlayRenderCache& Cache = OverlayRenderCaches.FindOrAdd(LayerKey);
		Cache = FUIForgeOverlayRenderCache();

		const float SafeOpacity = FMath::IsFinite(Layer.Opacity) ? FMath::Clamp(Layer.Opacity, 0.0f, 1.0f) : 0.65f;
		const float SafeSpeed = FMath::IsFinite(Layer.Speed) ? FMath::Clamp(Layer.Speed, 0.0f, 8.0f) : 1.0f;
		const float SafeIntensity = FMath::IsFinite(Layer.Intensity) ? FMath::Clamp(Layer.Intensity, 0.0f, 5.0f) : 1.0f;
		const FLinearColor SafeTint = SimulateColorblind(UIForgeControllerPrivate::SanitizeLinearColor(Layer.TintColor), ColorblindMode);
		const int32 SafeZOffset = FMath::Clamp(Layer.ZOffset, -10, 50);

		UMaterialInstanceDynamic* ActiveFXMIDForOverlay = nullptr;
		const float EffectiveLayerSpeed = bAnimEnabled ? (ThemeSpeed * ElemSpeed * SafeSpeed) : 0.0f;

		if (IsValid(LayerMat))
		{
			UMaterialInstanceDynamic* FXMID = GetOrCreateMIDInMap(ActiveFXLayerMIDs, LayerKey, LayerMat);
			if (IsValid(FXMID))
			{
				ActiveFXMIDForOverlay = FXMID;
				FXMID->SetScalarParameterValue(TEXT("bEnableAnim"), bAnimEnabled ? 1.0f : 0.0f);
				FXMID->SetScalarParameterValue(TEXT("AnimSpeed"), EffectiveLayerSpeed);
				FXMID->SetScalarParameterValue(TEXT("Opacity"), SafeOpacity);
				FXMID->SetScalarParameterValue(TEXT("GlowIntensity"), SafeIntensity);
				FXMID->SetScalarParameterValue(TEXT("Intensity"), SafeIntensity);
				FXMID->SetScalarParameterValue(TEXT("IsAdditive"), Layer.BlendMode == EUIForgeFXBlendMode::Additive ? 1.0f : 0.0f);
				FXMID->SetScalarParameterValue(TEXT("BlendMode"), Layer.BlendMode == EUIForgeFXBlendMode::Additive ? 1.0f : 0.0f);
				if (Layer.LayerType == EUIForgeFXLayerType::WaveDistort)
				{
					const float WaveAmp = FMath::Clamp(0.02f * SafeIntensity, 0.0f, 0.25f);
					FXMID->SetScalarParameterValue(TEXT("WaveAmplitude"), WaveAmp);
					FXMID->SetScalarParameterValue(TEXT("HeatShimmerAmp"), WaveAmp);
				}
				if (IsValid(LayerTex))
				{
					FXMID->SetTextureParameterValue(TEXT("SpriteTexture"), LayerTex);
					FXMID->SetScalarParameterValue(TEXT("HasSpriteTexture"), 1.0f);
				}
				if (!Layer.bIsOverlayEffect)
				{
					if (!SafeTint.Equals(FLinearColor::White, 0.001f))
					{
						FXMID->SetVectorParameterValue(TEXT("TintColor"), SafeTint);
						Entry.TintedFXLayers.Add(LayerKey);
					}
					else if (Entry.TintedFXLayers.Contains(LayerKey))
					{
						FXMID->SetVectorParameterValue(TEXT("TintColor"), FLinearColor::White);
						Entry.TintedFXLayers.Remove(LayerKey);
					}
				}

				FSlateBrush Brush;
				Brush.SetResourceObject(FXMID);
				Brush.DrawAs = ESlateBrushDrawType::Image;
				Brush.Margin = FMargin(0.0f);
				Brush.TintColor = FSlateColor(FLinearColor::White);
				OverlayImg->SetBrush(Brush);
				OverlayImg->SetColorAndOpacity(FLinearColor::White);
			}
		}
		else if (IsValid(LayerTex))
		{
			ActiveFXLayerMIDs.Remove(LayerKey);
			Entry.TintedFXLayers.Remove(LayerKey);
			FSlateBrush Brush;
			Brush.SetResourceObject(LayerTex);
			Brush.SetImageSize(FVector2D(static_cast<float>(LayerTex->GetSizeX()), static_cast<float>(LayerTex->GetSizeY())));
			Brush.DrawAs = ESlateBrushDrawType::Image;
			Brush.Margin = FMargin(0.0f);
			Brush.TintColor = FSlateColor(FLinearColor::White);
			OverlayImg->SetBrush(Brush);
			const FLinearColor ScaledTint = (Layer.BlendMode == EUIForgeFXBlendMode::Additive)
				? FLinearColor(SafeTint.R * SafeIntensity, SafeTint.G * SafeIntensity, SafeTint.B * SafeIntensity, SafeTint.A)
				: SafeTint;
			OverlayImg->SetColorAndOpacity(ScaledTint);
		}

		// Record whether OverlayImg is a descendant of TransformWidget (inherits its transform/opacity) vs sibling.
		bool bIsDescendant = false;
		for (UWidget* WalkParent = OverlayImg->GetParent(); IsValid(WalkParent); WalkParent = WalkParent->GetParent())
		{
			if (WalkParent == TransformWidget)
			{
				bIsDescendant = true;
				break;
			}
		}
		if (bIsDescendant)
		{
			Entry.DescendantFXLayers.Add(LayerKey);
		}
		else
		{
			Entry.DescendantFXLayers.Remove(LayerKey);
		}

		const bool bHasFXMID = IsValid(ActiveFXMIDForOverlay);
		const float SafeBaseOpacity = FMath::IsFinite(Entry.BaseRenderOpacity) ? FMath::Clamp(Entry.BaseRenderOpacity, 0.0f, 1.0f) : 1.0f;
		const float BaseLayerOpacity = (Layer.bIsOverlayEffect || bHasFXMID) ? 1.0f : SafeOpacity;

		OverlayImg->SetVisibility(Layer.bIsOverlayEffect ? ESlateVisibility::HitTestInvisible : ESlateVisibility::SelfHitTestInvisible);
		OverlayImg->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		if (bIsDescendant)
		{
			OverlayImg->SetRenderTranslation(FVector2D::ZeroVector);
			OverlayImg->SetRenderScale(FVector2D(1.0f, 1.0f));
			OverlayImg->SetRenderTransformAngle(0.0f);
			OverlayImg->SetRenderOpacity(BaseLayerOpacity);
		}
		else
		{
			const FVector2D SafeStyleOffset(
				FMath::IsFinite(Style.PositionOffset.X) ? FMath::Clamp(Style.PositionOffset.X, -4000.0f, 4000.0f) : 0.0f,
				FMath::IsFinite(Style.PositionOffset.Y) ? FMath::Clamp(Style.PositionOffset.Y, -4000.0f, 4000.0f) : 0.0f);
			const bool bCanvasNonStretched = (IsValid(BaseCanvasSlot) && (!Entry.bIsStretchedCanvas || Style.bOverrideAnchor));
			const FVector2D SyncTrans = bCanvasNonStretched ? Entry.BaseRenderTranslation : (Entry.BaseRenderTranslation + SafeStyleOffset);
			const FVector2D SyncScale(
				FMath::Clamp(SafeScale.X * Entry.CurrentJuiceScale, 0.25f, 4.0f),
				FMath::Clamp(SafeScale.Y * Entry.CurrentJuiceScale, 0.25f, 4.0f));
			OverlayImg->SetRenderTranslation(SyncTrans);
			OverlayImg->SetRenderScale(SyncScale);
			OverlayImg->SetRenderTransformAngle(SafeAngle);
			OverlayImg->SetRenderOpacity(FMath::Clamp(BaseLayerOpacity * SafeBaseOpacity, 0.0f, 1.0f));
		}

		if (IsValid(HostOverlay))
		{
			UIForgeControllerPrivate::SyncOverlayChildOrder(HostOverlay, OverlayImg, OverlayTargetChild, SafeZOffset);
		}

		if (Layer.bIsOverlayEffect)
		{
			const FLinearColor SafeOverlayColor = SimulateColorblind(UIForgeControllerPrivate::SanitizeLinearColor(Layer.OverlayColor), ColorblindMode);
			UIForgeControllerPrivate::ApplyAdaptiveOverlayLayoutAndParams(
				OverlayImg,
				ActiveFXMIDForOverlay,
				Entry,
				Style,
				Layer,
				TransformWidget,
				VisualWidget,
				SafeOverlayColor,
				SafeOpacity,
				EffectiveLayerSpeed,
				SafeIntensity,
				&Cache);
		}
		else if (IsValid(HostCanvas) && IsValid(BaseCanvasSlot))
		{
			if (UCanvasPanelSlot* FXSlot = Cast<UCanvasPanelSlot>(OverlayImg->Slot))
			{
				FXSlot->SetAnchors(BaseCanvasSlot->GetAnchors());
				FXSlot->SetAlignment(BaseCanvasSlot->GetAlignment());
				if (Entry.bIsStretchedCanvas || (Style.bOverrideAnchor && Style.AnchorPreset == EUIForgeAnchorPreset::StretchFill))
				{
					FXSlot->SetOffsets(BaseCanvasSlot->GetOffsets());
				}
				else
				{
					FXSlot->SetPosition(BaseCanvasSlot->GetPosition());
					FXSlot->SetSize(BaseCanvasSlot->GetSize());
				}
				FXSlot->SetZOrder(BaseCanvasSlot->GetZOrder() + SafeZOffset);
			}
		}
		else if (UOverlaySlot* OverlaySlot = Cast<UOverlaySlot>(OverlayImg->Slot))
		{
			OverlaySlot->SetPadding(FMargin(0.0f));
		}
	}

	// Clean up removed or disabled FX layer images.
	UWidgetTree* CleanupTree = OwnerWidget->WidgetTree.Get();
	for (const FName& OldKey : PreviousKeys)
	{
		if (!ActiveKeys.Contains(OldKey))
		{
			if (TObjectPtr<UImage>* FoundImg = ActiveFXLayerImages.Find(OldKey))
			{
				if (IsValid(*FoundImg) && !(*FoundImg)->HasAnyFlags(RF_BeginDestroyed))
				{
					UIForgeControllerPrivate::DiscardFXOverlayImage(*FoundImg, CleanupTree);
				}
			}
			ActiveFXLayerImages.Remove(OldKey);
			ActiveFXLayerMIDs.Remove(OldKey);
			OverlayRenderCaches.Remove(OldKey);
			Entry.DescendantFXLayers.Remove(OldKey);
			Entry.TintedFXLayers.Remove(OldKey);
		}
	}

	if (ActiveKeys.Num() > 0)
	{
		ElementFXLayerKeys.Add(Entry.ElementName, MoveTemp(ActiveKeys));
	}
	else
	{
		ElementFXLayerKeys.Remove(Entry.ElementName);
	}
}

void UUIForgeController::ApplyBrushToVisualWidget(
	UWidget* VisualWidget,
	const FSlateBrush& Brush,
	const FLinearColor& TintColor,
	bool bKeepBaseDisabledDimming,
	const FSlateBrush* HoveredBrushOverride,
	const FSlateBrush* PressedBrushOverride,
	const FMargin* BasePressedPadding)
{
	if (UBorder* Border = Cast<UBorder>(VisualWidget))
	{
		Border->SetBrush(Brush);
		Border->SetBrushColor(TintColor);
	}
	else if (UImage* Image = Cast<UImage>(VisualWidget))
	{
		Image->SetBrush(Brush);
		Image->SetColorAndOpacity(TintColor);
	}
	else if (UButton* Button = Cast<UButton>(VisualWidget))
	{
		const bool bMaterialDriven = (Cast<UMaterialInterface>(Brush.GetResourceObject()) != nullptr);

		FButtonStyle BtnStyle = Button->GetStyle();
		BtnStyle.SetNormal(Brush);

		if (HoveredBrushOverride != nullptr)
		{
			BtnStyle.SetHovered(*HoveredBrushOverride);
		}
		else
		{
			FSlateBrush HoveredBrush = Brush;
			if (!bMaterialDriven)
			{
				HoveredBrush.TintColor = FSlateColor(FLinearColor(1.12f, 1.12f, 1.12f, 1.0f));
			}
			BtnStyle.SetHovered(HoveredBrush);
		}

		if (PressedBrushOverride != nullptr)
		{
			BtnStyle.SetPressed(*PressedBrushOverride);
		}
		else
		{
			FSlateBrush PressedBrush = Brush;
			if (!bMaterialDriven)
			{
				PressedBrush.TintColor = FSlateColor(FLinearColor(0.76f, 0.76f, 0.76f, 1.0f));
			}
			BtnStyle.SetPressed(PressedBrush);
			if (BasePressedPadding != nullptr)
			{
				BtnStyle.PressedPadding = *BasePressedPadding;
			}
		}

		FSlateBrush DisabledBrush = Brush;
		if (bKeepBaseDisabledDimming && !bMaterialDriven)
		{
			DisabledBrush.TintColor = FSlateColor(FLinearColor(0.45f, 0.45f, 0.45f, 0.7f));
		}
		BtnStyle.SetDisabled(DisabledBrush);

		Button->SetStyle(BtnStyle);
		Button->SetBackgroundColor(TintColor);
	}
	else if (UProgressBar* ProgressBar = Cast<UProgressBar>(VisualWidget))
	{
		FProgressBarStyle BarStyle = ProgressBar->GetWidgetStyle();
		BarStyle.SetFillImage(Brush);
		const bool bMaterialDriven = (Cast<UMaterialInterface>(Brush.GetResourceObject()) != nullptr);
		if (bMaterialDriven)
		{
			FSlateBrush EmptyTrack = BarStyle.BackgroundImage;
			EmptyTrack.DrawAs = ESlateBrushDrawType::NoDrawType;
			BarStyle.SetBackgroundImage(EmptyTrack);
		}
		ProgressBar->SetWidgetStyle(BarStyle);
		ProgressBar->SetFillColorAndOpacity(TintColor);
		if (bMaterialDriven)
		{
			ProgressBar->SetPercent(1.0f);
		}
	}
}

UMaterialInterface* UUIForgeController::ResolveFallbackMaterial(const UWidget* VisualWidget) const
{
	if (!IsValid(ActiveTheme) || !IsValid(VisualWidget))
	{
		return nullptr;
	}

	if (VisualWidget->IsA<UButton>())
	{
		return ActiveTheme->DefaultButtonMaterial;
	}

	if (VisualWidget->IsA<UProgressBar>())
	{
		return ActiveTheme->DefaultProgressBarMaterial;
	}

	if (VisualWidget->IsA<UBorder>() || VisualWidget->IsA<UImage>())
	{
		return ActiveTheme->DefaultCardMaterial;
	}

	return nullptr;
}

void UUIForgeController::HandleThemeChanged(UUIForgeThemeDataAsset* ChangedTheme)
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return;
	}

	if (ChangedTheme == ActiveTheme)
	{
		RefreshAllElements();
	}
}

void UUIForgeController::ApplyNineSlicePixels(FSlateBrush& Brush, UTexture2D* Texture, float LeftPx, float TopPx, float RightPx, float BottomPx)
{
	const FVector2D TrueSz = UIForgeControllerPrivate::GetTrueTextureSize(Texture);
	const float TexW = TrueSz.X;
	const float TexH = TrueSz.Y;

	auto NormalizePx = [](float Px, float Dim) -> float
	{
		const float SafePx = (FMath::IsFinite(Px) && Px >= 0.0f) ? Px : 0.0f;
		return FMath::Clamp(SafePx / FMath::Max(1.0f, Dim), 0.0f, 0.49f);
	};

	Brush.DrawAs = ESlateBrushDrawType::Box;
	Brush.Margin = FMargin(
		NormalizePx(LeftPx, TexW),
		NormalizePx(TopPx, TexH),
		NormalizePx(RightPx, TexW),
		NormalizePx(BottomPx, TexH));
}

FMargin UUIForgeController::ComputeEffectiveNineSliceBorderPx(
	const UTexture2D* SpriteTex,
	const FVector2D& TargetWidgetSize,
	const FUIForgeElementStyle& Style,
	const FMargin& Default9SliceMargin)
{
	if (!IsValid(SpriteTex) || !Style.bUse9Slice)
	{
		return FMargin(0.0f);
	}

	const FVector2D TrueSz = UIForgeControllerPrivate::GetTrueTextureSize(SpriteTex);
	const FVector2D ImgSz = UIForgeControllerPrivate::ComputeNineSliceImageSize(TrueSz, TargetWidgetSize, Style);

	auto ClampUV = [](float V) -> float
	{
		return FMath::IsFinite(V) ? FMath::Clamp(V, 0.0f, 0.49f) : 0.0f;
	};

	float UL = 0.0f, UT = 0.0f, UR = 0.0f, UB = 0.0f;
	if (Style.bUsePixelSliceMargin)
	{
		const float SafeW = FMath::Max(1.0f, static_cast<float>(TrueSz.X));
		const float SafeH = FMath::Max(1.0f, static_cast<float>(TrueSz.Y));
		UL = ClampUV((FMath::IsFinite(Style.SliceMarginPx.Left) && Style.SliceMarginPx.Left >= 0.0f) ? (Style.SliceMarginPx.Left / SafeW) : 0.0f);
		UT = ClampUV((FMath::IsFinite(Style.SliceMarginPx.Top) && Style.SliceMarginPx.Top >= 0.0f) ? (Style.SliceMarginPx.Top / SafeH) : 0.0f);
		UR = ClampUV((FMath::IsFinite(Style.SliceMarginPx.Right) && Style.SliceMarginPx.Right >= 0.0f) ? (Style.SliceMarginPx.Right / SafeW) : 0.0f);
		UB = ClampUV((FMath::IsFinite(Style.SliceMarginPx.Bottom) && Style.SliceMarginPx.Bottom >= 0.0f) ? (Style.SliceMarginPx.Bottom / SafeH) : 0.0f);
	}
	else
	{
		const FMargin& Src = Style.bUseGlobalSliceMargin ? Default9SliceMargin : Style.SliceMargin;
		UL = ClampUV(Src.Left);
		UT = ClampUV(Src.Top);
		UR = ClampUV(Src.Right);
		UB = ClampUV(Src.Bottom);
	}

	return FMargin(
		UL * static_cast<float>(ImgSz.X),
		UT * static_cast<float>(ImgSz.Y),
		UR * static_cast<float>(ImgSz.X),
		UB * static_cast<float>(ImgSz.Y));
}

void UUIForgeController::ApplyProceduralFX(UMaterialInstanceDynamic* MID, const FUIFProceduralFXParams& FX)
{
	if (!IsValid(MID))
	{
		return;
	}

	const float SafeWave = FMath::IsFinite(FX.WaveAmplitude) ? FMath::Clamp(FX.WaveAmplitude, 0.0f, 0.25f) : 0.025f;
	const float SafeSpeed = FMath::IsFinite(FX.LiquidSpeed) ? FMath::Clamp(FX.LiquidSpeed, 0.0f, 8.0f) : 1.0f;
	const float SafeGlow = FMath::IsFinite(FX.GlowIntensity) ? FMath::Clamp(FX.GlowIntensity, 0.0f, 5.0f) : 1.25f;
	const float SafeFroth = FMath::IsFinite(FX.FrothDensity) ? FMath::Clamp(FX.FrothDensity, 0.0f, 2.0f) : 0.5f;
	const float SafeBorder = FMath::IsFinite(FX.BorderThickness) ? FMath::Clamp(FX.BorderThickness, 0.0f, 12.0f) : 1.5f;
	const float SafeBevel = FMath::IsFinite(FX.BevelRadius) ? FMath::Clamp(FX.BevelRadius, 0.0f, 64.0f) : 8.0f;
	const FLinearColor SafeTint = UIForgeControllerPrivate::SanitizeLinearColor(FX.TintColor);

	MID->SetScalarParameterValue(TEXT("WaveAmplitude"), SafeWave);
	MID->SetScalarParameterValue(TEXT("HeatShimmerAmp"), SafeWave);
	MID->SetScalarParameterValue(TEXT("LiquidSpeed"), SafeSpeed);
	MID->SetScalarParameterValue(TEXT("AnimSpeed"), SafeSpeed);
	MID->SetScalarParameterValue(TEXT("GlowIntensity"), SafeGlow);
	MID->SetScalarParameterValue(TEXT("FrothDensity"), SafeFroth);
	MID->SetScalarParameterValue(TEXT("BorderThickness"), SafeBorder);
	MID->SetScalarParameterValue(TEXT("BevelRadius"), SafeBevel);
	MID->SetVectorParameterValue(TEXT("TintColor"), SafeTint);
}

void UUIForgeController::SetPseudoLocEnabled(bool bEnabled)
{
	if (bPseudoLocEnabled == bEnabled)
	{
		return;
	}
	bPseudoLocEnabled = bEnabled;
	RefreshAllElements();
}

bool UUIForgeController::GetElementBaseText(FName ElementName, FText& OutText) const
{
	if (const FUIForgeRegisteredWidget* Entry = RegisteredElements.Find(ElementName))
	{
		if (Entry->bHasBaseTextState)
		{
			OutText = Entry->BaseText;
			return true;
		}
		if (Entry->bHasBaseEditableTextState)
		{
			OutText = Entry->BaseEditableText;
			return true;
		}
	}
	return false;
}

FText UUIForgeController::BuildPseudoLocalizedText(const FText& SourceText)
{
	constexpr int32 MaxInputChars = 1024;
	FString Src = SourceText.ToString();
	if (Src.IsEmpty())
	{
		return FText::GetEmpty();
	}
	if (Src.Len() > MaxInputChars)
	{
		Src.LeftInline(MaxInputChars);
	}

	const int32 SafeLen = Src.Len();
	FString Body;
	Body.Reserve(SafeLen);
	for (const TCHAR Ch : Src)
	{
		switch (Ch)
		{
		case TEXT('A'): Body.AppendChar(0x00C1); break; // Á
		case TEXT('E'): Body.AppendChar(0x00C9); break; // É
		case TEXT('I'): Body.AppendChar(0x00CD); break; // Í
		case TEXT('O'): Body.AppendChar(0x00D3); break; // Ó
		case TEXT('U'): Body.AppendChar(0x00DA); break; // Ú
		case TEXT('a'): Body.AppendChar(0x00E1); break; // á
		case TEXT('e'): Body.AppendChar(0x00E9); break; // é
		case TEXT('i'): Body.AppendChar(0x00ED); break; // í
		case TEXT('o'): Body.AppendChar(0x00F3); break; // ó
		case TEXT('u'): Body.AppendChar(0x00FA); break; // ú
		default: Body.AppendChar(Ch); break;
		}
	}

	// Deterministic ~40% expansion to stress wrapping, overflow, and clipping non-destructively.
	constexpr int32 MaxTargetLen = 1500;
	const int32 TargetLen = FMath::Min(MaxTargetLen, FMath::Max(SafeLen + 4, FMath::CeilToInt(static_cast<float>(SafeLen) * 1.40f)));
	static const TCHAR StressGlyphs[] = { TEXT(' '), 0x00E0, 0x00EB, 0x00EF, 0x00F6, 0x00FC, 0x00E7, TEXT('~') };
	constexpr int32 NumGlyphs = UE_ARRAY_COUNT(StressGlyphs);

	FString Result;
	Result.Reserve(TargetLen + 2);
	Result.AppendChar(TEXT('['));
	Result += Body;
	int32 PadIdx = 0;
	while (Result.Len() + 1 < TargetLen)
	{
		Result.AppendChar(StressGlyphs[PadIdx % NumGlyphs]);
		PadIdx++;
	}
	Result.AppendChar(TEXT(']'));
	return FText::FromString(Result);
}

void UUIForgeController::SetColorblindMode(EUIForgeColorblindMode Mode)
{
	if (ColorblindMode == Mode)
	{
		return;
	}
	ColorblindMode = Mode;
	RefreshAllElements();
}

FLinearColor UUIForgeController::SimulateColorblind(const FLinearColor& InColor, EUIForgeColorblindMode Mode)
{
	const FLinearColor C = UIForgeControllerPrivate::SanitizeLinearColor(InColor);
	if (Mode == EUIForgeColorblindMode::Normal)
	{
		return C;
	}

	// Preserve HDR luminance scale while running IEC 61966-2-1 sRGB transfer on [0, 1].
	const float HdrScale = FMath::Max(1.0f, FMath::Max3(C.R, C.G, C.B));
	const float InvHdr = 1.0f / HdrScale;

	auto LinearToSRGBChannel = [](float Lin) -> float
	{
		const float V = FMath::IsFinite(Lin) ? FMath::Clamp(Lin, 0.0f, 1.0f) : 0.0f;
		return (V <= 0.0031308f) ? (V * 12.92f) : (1.055f * FMath::Pow(V, 1.0f / 2.4f) - 0.055f);
	};
	auto SRGBToLinearChannel = [](float Srgb) -> float
	{
		const float V = FMath::IsFinite(Srgb) ? FMath::Clamp(Srgb, 0.0f, 1.0f) : 0.0f;
		return (V <= 0.04045f) ? (V / 12.92f) : FMath::Pow((V + 0.055f) / 1.055f, 2.4f);
	};

	const float SR = LinearToSRGBChannel(C.R * InvHdr);
	const float SG = LinearToSRGBChannel(C.G * InvHdr);
	const float SB = LinearToSRGBChannel(C.B * InvHdr);

	// Standard Vienot (1999) / Brettel dichromacy simulation matrices defined in sRGB space.
	float OutSR = SR;
	float OutSG = SG;
	float OutSB = SB;
	switch (Mode)
	{
	case EUIForgeColorblindMode::Deuteranopia:
		OutSR = 0.62500f * SR + 0.37500f * SG;
		OutSG = 0.70000f * SR + 0.30000f * SG;
		OutSB = 0.30000f * SG + 0.70000f * SB;
		break;
	case EUIForgeColorblindMode::Protanopia:
		OutSR = 0.56667f * SR + 0.43333f * SG;
		OutSG = 0.55833f * SR + 0.44167f * SG;
		OutSB = 0.24167f * SG + 0.75833f * SB;
		break;
	case EUIForgeColorblindMode::Tritanopia:
		OutSR = 0.95000f * SR + 0.05000f * SG;
		OutSG = 0.43333f * SG + 0.56667f * SB;
		OutSB = 0.47500f * SG + 0.52500f * SB;
		break;
	default:
		break;
	}

	const float OutR = SRGBToLinearChannel(OutSR) * HdrScale;
	const float OutG = SRGBToLinearChannel(OutSG) * HdrScale;
	const float OutB = SRGBToLinearChannel(OutSB) * HdrScale;

	return FLinearColor(
		FMath::IsFinite(OutR) ? FMath::Max(0.0f, OutR) : C.R,
		FMath::IsFinite(OutG) ? FMath::Max(0.0f, OutG) : C.G,
		FMath::IsFinite(OutB) ? FMath::Max(0.0f, OutB) : C.B,
		C.A);
}

void UUIForgeController::SetEditorPreviewSoundHandler(FUIForgeEditorPreviewSoundDelegate InHandler)
{
	UIForgeControllerPrivate::GEditorPreviewSoundHandler = MoveTemp(InHandler);
}

void UUIForgeController::ClearEditorPreviewSoundHandler()
{
	UIForgeControllerPrivate::GEditorPreviewSoundHandler.Unbind();
}

void UUIForgeController::PlayElementSound(USoundBase* Sound, bool bApplyJitter) const
{
	if (!IsValid(Sound) || IsEngineExitRequested() || IsGarbageCollecting() || IsRunningCommandlet())
	{
		return;
	}

	if (IsValid(ActiveTheme) && !ActiveTheme->bEnableUIAudio)
	{
		return;
	}

	const float Vol = IsValid(ActiveTheme) ? FMath::Clamp(ActiveTheme->UIAudioVolume, 0.0f, 2.0f) : 1.0f;
	const float Jitter = (bApplyJitter && IsValid(ActiveTheme)) ? FMath::Clamp(ActiveTheme->UIAudioPitchJitter, 0.0f, 0.25f) : 0.0f;
	const float Pitch = (Jitter > KINDA_SMALL_NUMBER) ? (1.0f + FMath::FRandRange(-Jitter, Jitter)) : 1.0f;

	UWorld* World = GetTickableGameObjectWorld();
	if (IsValid(World) && !World->bIsTearingDown && World->IsGameWorld())
	{
		UGameplayStatics::PlaySound2D(World, Sound, Vol, Pitch);
		return;
	}

	if (GIsEditor && bAllowEditorAudioPreview && UIForgeControllerPrivate::GEditorPreviewSoundHandler.IsBound())
	{
		UIForgeControllerPrivate::GEditorPreviewSoundHandler.Execute(Sound, Vol, Pitch);
	}
}

void UUIForgeController::PlayScreenOpenSound() const
{
	if (IsValid(ActiveTheme) && IsValid(ActiveTheme->ScreenOpenSound))
	{
		PlayElementSound(ActiveTheme->ScreenOpenSound.Get(), false);
	}
}

void UUIForgeController::PlayScreenCloseSound() const
{
	if (IsValid(ActiveTheme) && IsValid(ActiveTheme->ScreenCloseSound))
	{
		PlayElementSound(ActiveTheme->ScreenCloseSound.Get(), false);
	}
}

void UUIForgeController::StartScreenMusic()
{
	StopScreenMusic(false);
	if (IsEngineExitRequested() || IsGarbageCollecting() || IsRunningCommandlet() || !IsValid(ActiveTheme))
	{
		return;
	}
	if (!ActiveTheme->bEnableUIAudio || !IsValid(ActiveTheme->ScreenMusic))
	{
		return;
	}
	UWorld* World = GetTickableGameObjectWorld();
	if (!IsValid(World) || World->bIsTearingDown || !World->IsGameWorld())
	{
		return;
	}

	const float MusicVol = FMath::Clamp(ActiveTheme->ScreenMusicVolume, 0.0f, 2.0f);
	const float FadeSec = FMath::Clamp(ActiveTheme->ScreenMusicFadeSec, 0.0f, 4.0f);
	UAudioComponent* Comp = UGameplayStatics::SpawnSound2D(World, ActiveTheme->ScreenMusic.Get(), MusicVol, 1.0f, 0.0f, nullptr, false, false);
	if (IsValid(Comp))
	{
		Comp->bIsUISound = true;
		Comp->bAutoDestroy = !ActiveTheme->bLoopScreenMusic;
		if (FadeSec > KINDA_SMALL_NUMBER)
		{
			Comp->FadeIn(FadeSec, MusicVol);
		}
		ActiveScreenMusicComponent = Comp;
		ActiveScreenMusicAsset = ActiveTheme->ScreenMusic.Get();
	}
}

void UUIForgeController::StopScreenMusic(bool bImmediate)
{
	if (IsValid(ActiveScreenMusicComponent) && !IsEngineExitRequested() && !IsGarbageCollecting() && UObjectInitialized())
	{
		const float FadeSec = (!bImmediate && IsValid(ActiveTheme)) ? FMath::Clamp(ActiveTheme->ScreenMusicFadeSec, 0.0f, 4.0f) : 0.0f;
		ActiveScreenMusicComponent->bAutoDestroy = true;
		if (FadeSec > KINDA_SMALL_NUMBER && ActiveScreenMusicComponent->IsPlaying())
		{
			ActiveScreenMusicComponent->FadeOut(FadeSec, 0.0f);
		}
		else
		{
			ActiveScreenMusicComponent->Stop();
		}
	}
	ActiveScreenMusicComponent = nullptr;
	ActiveScreenMusicAsset = nullptr;
}
