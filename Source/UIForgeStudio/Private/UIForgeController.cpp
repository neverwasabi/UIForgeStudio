// Open-source under the MIT License. See LICENSE.

#include "UIForgeController.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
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
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UIForgeStudioModule.h"
#include "UIForgeThemeDataAsset.h"
#include "UObject/Package.h"
#include "Widgets/SOverlay.h"

namespace UIForgeControllerPrivate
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
	UWidget* DirectParent = ChildWidget->GetParent();
	USizeBox* ParentSB = Cast<USizeBox>(DirectParent);
	UOverlay* ParentOverlay = Cast<UOverlay>(DirectParent);
	if (!IsValid(ParentSB) && IsValid(ParentOverlay))
	{
		ParentSB = Cast<USizeBox>(ParentOverlay->GetParent());
	}

	OutSizeBox = ParentSB;
	if (IsValid(ParentSB))
	{
		return ParentSB;
	}
	if (IsValid(ParentOverlay) && Cast<UCanvasPanelSlot>(ParentOverlay->Slot))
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

		// Auto-discover leaf visual controls only; skip structural/sizing wrappers cleanly.
		const bool bIsLeafVisual = ChildWidget->IsA<UButton>()
			|| ChildWidget->IsA<UBorder>()
			|| ChildWidget->IsA<UImage>()
			|| ChildWidget->IsA<UProgressBar>()
			|| ChildWidget->IsA<UTextBlock>();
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
		if (NameStr.StartsWith(TEXT("Size_")) || NameStr.StartsWith(TEXT("LabelSize_")) || NameStr.StartsWith(TEXT("UIF_FXOverlay_")))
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
}

void UUIForgeController::RefreshElement(FName ElementName)
{
	FUIForgeRegisteredWidget* Entry = RegisteredElements.Find(ElementName);
	if (!Entry || !Entry->TransformWidget.IsValid())
	{
		RemoveElementMIDs(ElementName);
		RemoveElementFXLayers(ElementName);
		return;
	}

	CaptureBaseState(*Entry);

	if (!IsValid(ActiveTheme))
	{
		RemoveElementMIDs(ElementName);
		RemoveElementFXLayers(ElementName);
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

	EmptyAllFXLayers();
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

	const float SafeDelta = FMath::IsFinite(DeltaTime) ? DeltaTime : 0.0f;
	const float ClampedDelta = FMath::Clamp(SafeDelta, 0.0f, 0.05f);
	const bool bJuiceEnabled = ActiveTheme->bEnableHoverPressJuice;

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
					PlayElementSound(Style->HoveredSound);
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
						PlayElementSound(bEffectivelyLocked ? Style->LockedClickSound : Style->PressedSound);
					}
				}
				else if (!bPressed)
				{
					Entry.bSuppressCurrentPress = false;
				}
				Entry.bWasButtonHovered = bHovered;
				Entry.bWasButtonPressed = bPressed;
			}
			else
			{
				Entry.bSuppressCurrentPress = false;
				Entry.bWasButtonHovered = false;
				Entry.bWasButtonPressed = false;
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
		if (!DesiredScale.Equals(Entry.LastAppliedScale, KINDA_SMALL_NUMBER))
		{
			TransformWidget->SetRenderScale(DesiredScale);
			Entry.LastAppliedScale = DesiredScale;
		}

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
		if (!DesiredTrans.Equals(Entry.LastAppliedTranslation, KINDA_SMALL_NUMBER))
		{
			TransformWidget->SetRenderTranslation(DesiredTrans);
			Entry.LastAppliedTranslation = DesiredTrans;
		}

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
	else if (const UTextBlock* TextBlock = Cast<UTextBlock>(VisualWidget))
	{
		Entry.BaseText = TextBlock->GetText();
		Entry.BaseTextColor = TextBlock->GetColorAndOpacity();
		Entry.BaseFontInfo = TextBlock->GetFont();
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
	else if (UTextBlock* TextBlock = Cast<UTextBlock>(VisualWidget))
	{
		if (Entry.bHasBaseTextState)
		{
			TextBlock->SetText(Entry.BaseText);
			TextBlock->SetColorAndOpacity(Entry.BaseTextColor);
			TextBlock->SetFont(Entry.BaseFontInfo);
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

	// Visibility (restore interactive widgets to Visible so hidden buttons/controls become clickable again).
	const bool bTransformInteractive = UIForgeControllerPrivate::IsInteractiveWidget(TransformWidget);
	const bool bVisualInteractive = UIForgeControllerPrivate::IsInteractiveWidget(VisualWidget);
	const bool bBaseWasHidden = (Entry.BaseVisibility == ESlateVisibility::Collapsed || Entry.BaseVisibility == ESlateVisibility::Hidden);
	const ESlateVisibility DefaultRestoreVis = bTransformInteractive
		? ESlateVisibility::Visible
		: ESlateVisibility::SelfHitTestInvisible;
	const ESlateVisibility VisibleMode = bBaseWasHidden ? DefaultRestoreVis : Entry.BaseVisibility;
	TransformWidget->SetVisibility(Style.bVisible ? VisibleMode : ESlateVisibility::Collapsed);
	if (Style.bVisible && bVisualInteractive && IsValid(VisualWidget) && VisualWidget != TransformWidget)
	{
		const ESlateVisibility VisualCurVis = VisualWidget->GetVisibility();
		if (VisualCurVis == ESlateVisibility::Collapsed || VisualCurVis == ESlateVisibility::Hidden
			|| (bBaseWasHidden && VisualCurVis == ESlateVisibility::SelfHitTestInvisible))
		{
			VisualWidget->SetVisibility(ESlateVisibility::Visible);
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
					FinalOffsets.Left = 0.0f;
					FinalOffsets.Right = SafeSizeOverride.X;
				}
				if (SafeSizeOverride.Y > KINDA_SMALL_NUMBER && !FMath::IsNearlyEqual(TargetAnchors.Minimum.Y, TargetAnchors.Maximum.Y))
				{
					const float MidY = 0.5f * (TargetAnchors.Minimum.Y + TargetAnchors.Maximum.Y);
					TargetAnchors.Minimum.Y = MidY;
					TargetAnchors.Maximum.Y = MidY;
					TargetAlign.Y = 0.5f;
					FinalOffsets.Top = 0.0f;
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
		auto MakeSpriteBrush = [&Style, &EffectiveMargin](UTexture2D* SpriteTex) -> FSlateBrush
		{
			FSlateBrush Brush;
			Brush.SetResourceObject(SpriteTex);
			Brush.SetImageSize(FVector2D(static_cast<float>(SpriteTex->GetSizeX()), static_cast<float>(SpriteTex->GetSizeY())));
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
		Image->SetBrush(Entry.BaseImageBrush);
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
			const bool bCanvasNonStretched = (IsValid(BaseCanvasSlot) && !Entry.bIsStretchedCanvas);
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
	const float TexW = IsValid(Texture) ? FMath::Max(1.0f, static_cast<float>(Texture->GetSizeX())) : 1.0f;
	const float TexH = IsValid(Texture) ? FMath::Max(1.0f, static_cast<float>(Texture->GetSizeY())) : 1.0f;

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

void UUIForgeController::PlayElementSound(USoundBase* Sound) const
{
	if (!IsValid(Sound) || IsEngineExitRequested() || IsGarbageCollecting() || IsRunningCommandlet())
	{
		return;
	}

	UWorld* World = GetTickableGameObjectWorld();
	if (!IsValid(World) || World->bIsTearingDown)
	{
		return;
	}

	// Guard editor preview worlds so live designer clicks never trigger missing audio device crashes.
	if (GIsEditor && !World->IsGameWorld())
	{
		return;
	}

	UGameplayStatics::PlaySound2D(World, Sound);
}
