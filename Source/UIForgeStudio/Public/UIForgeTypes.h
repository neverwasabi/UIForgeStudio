// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Text/TextLayout.h"
#include "Layout/Clipping.h"
#include "Layout/Margin.h"
#include "Math/Color.h"
#include "Math/Vector2D.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateTypes.h"
#include "UObject/NameTypes.h"
#include "UObject/ObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Widgets/Layout/Anchors.h"
#include "UIForgeTypes.generated.h"

class UFont;
class UMaterialInterface;
class USizeBox;
class USoundBase;
class UTexture2D;
class UWidget;

/**
 * Colorblind simulation mode for non-destructive accessibility preview.
 */
UENUM(BlueprintType)
enum class EUIForgeColorblindMode : uint8
{
	Normal       UMETA(DisplayName = "Normal"),
	Deuteranopia UMETA(DisplayName = "Deuteranopia"),
	Protanopia   UMETA(DisplayName = "Protanopia"),
	Tritanopia   UMETA(DisplayName = "Tritanopia")
};

/**
 * Unified procedural UI material FX parameter block (drives MD_UI shader MIDs cleanly when bUseProceduralFX is enabled).
 */
USTRUCT(BlueprintType)
struct UIFORGESTUDIO_API FUIFProceduralFXParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural FX",
		meta = (ClampMin = "0.0", ClampMax = "0.25", Delta = "0.005",
			ToolTip = "Wave / heat shimmer UV distortion amplitude pushed to WaveAmplitude and HeatShimmerAmp."))
	float WaveAmplitude = 0.025f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural FX",
		meta = (ClampMin = "0.0", ClampMax = "8.0", Delta = "0.05",
			ToolTip = "Liquid flow animation speed pushed to LiquidSpeed and AnimSpeed."))
	float LiquidSpeed = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural FX",
		meta = (ClampMin = "0.0", ClampMax = "5.0", Delta = "0.05",
			ToolTip = "Emissive rim/aura intensity pushed to GlowIntensity."))
	float GlowIntensity = 1.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural FX",
		meta = (ClampMin = "0.0", ClampMax = "2.0", Delta = "0.05",
			ToolTip = "Surface foam / froth density pushed to FrothDensity."))
	float FrothDensity = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural FX",
		meta = (ClampMin = "0.0", ClampMax = "12.0", Delta = "0.1",
			ToolTip = "Procedural border thickness pushed to BorderThickness."))
	float BorderThickness = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural FX",
		meta = (ClampMin = "0.0", ClampMax = "64.0", Delta = "0.5",
			ToolTip = "Corner bevel radius pushed to BevelRadius."))
	float BevelRadius = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural FX",
		meta = (ToolTip = "Shader tint vector pushed to TintColor."))
	FLinearColor TintColor = FLinearColor::White;
};

/**
 * Genre classification used by UI Forge Studio Starter Packs and Theme Board filters.
 */
UENUM(BlueprintType)
enum class EUIForgeGenrePack : uint8
{
	General        UMETA(DisplayName = "General"),
	ActionRPG      UMETA(DisplayName = "Action RPG"),
	ArcadeBrawler  UMETA(DisplayName = "Arcade Brawler"),
	CozyInventory  UMETA(DisplayName = "Cozy Inventory"),
	SciFiHUD       UMETA(DisplayName = "Sci-Fi HUD")
};

/**
 * Type of stackable visual/motion FX layer applied on top of or driving a styled widget element.
 */
UENUM(BlueprintType)
enum class EUIForgeFXLayerType : uint8
{
	MaterialOverlay UMETA(DisplayName = "Material Overlay"),
	SpriteGlow      UMETA(DisplayName = "Sprite Glow"),
	SheenSweep      UMETA(DisplayName = "Sheen Sweep"),
	WaveDistort     UMETA(DisplayName = "Wave Distort"),
	PulseScale      UMETA(DisplayName = "Pulse Scale"),
	ShakeJitter     UMETA(DisplayName = "Shake Jitter"),
	BorderOrbit     UMETA(DisplayName = "Border Orbit"),
	Heartbeat       UMETA(DisplayName = "Heartbeat Pulse"),
	BouncePop       UMETA(DisplayName = "Pop Bounce"),
	FloatBob        UMETA(DisplayName = "Float Bob"),
	SwayTilt        UMETA(DisplayName = "Pendulum Sway"),
	WiggleAttn      UMETA(DisplayName = "Attention Wiggle"),
	ImpactPunch     UMETA(DisplayName = "Impact Punch"),
	OpacityPulse    UMETA(DisplayName = "Opacity Pulse"),
	DriftOrbit      UMETA(DisplayName = "Figure-8 Drift"),
	CustomMotion    UMETA(DisplayName = "Custom Motion Recipe")
};

/**
 * Wave function evaluated per term inside a data-driven custom motion recipe.
 */
UENUM(BlueprintType)
enum class EUIForgeMotionWave : uint8
{
	Sin        UMETA(DisplayName = "Sin"),
	Cos        UMETA(DisplayName = "Cos"),
	AbsSin     UMETA(DisplayName = "Abs Sin"),
	PulseDecay UMETA(DisplayName = "Pulse Decay"),
	NoiseStep  UMETA(DisplayName = "Noise Step")
};

/**
 * Widget transform/opacity channel targeted by a custom motion recipe term.
 */
UENUM(BlueprintType)
enum class EUIForgeMotionChannel : uint8
{
	TranslateX UMETA(DisplayName = "Translate X (px)"),
	TranslateY UMETA(DisplayName = "Translate Y (px)"),
	ScaleX     UMETA(DisplayName = "Scale X"),
	ScaleY     UMETA(DisplayName = "Scale Y"),
	RotateDeg  UMETA(DisplayName = "Rotate (deg)"),
	Opacity    UMETA(DisplayName = "Opacity")
};

/**
 * Single mathematical oscillation term inside a data-driven FUIForgeCustomMotionRecipe.
 */
USTRUCT(BlueprintType)
struct UIFORGESTUDIO_API FUIForgeCustomMotionTerm
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion Recipe")
	EUIForgeMotionChannel Channel = EUIForgeMotionChannel::TranslateY;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion Recipe")
	EUIForgeMotionWave Wave = EUIForgeMotionWave::Sin;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion Recipe",
		meta = (ClampMin = "0.0", ClampMax = "20.0"))
	float Freq = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion Recipe",
		meta = (ClampMin = "-200.0", ClampMax = "200.0"))
	float Amp = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion Recipe",
		meta = (ClampMin = "-100.0", ClampMax = "100.0"))
	float Phase = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion Recipe",
		meta = (ClampMin = "0.0", ClampMax = "20.0"))
	float Decay = 0.0f;
};

/**
 * Portable, JSON-authorable motion recipe baked directly onto FUIForgeFXLayer for packaged runtime playback.
 */
USTRUCT(BlueprintType)
struct UIFORGESTUDIO_API FUIForgeCustomMotionRecipe
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion Recipe")
	FName PresetId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion Recipe")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion Recipe")
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion Recipe")
	FString Prompt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion Recipe",
		meta = (ClampMin = "0.1", ClampMax = "30.0"))
	float CycleSec = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Motion Recipe")
	TArray<FUIForgeCustomMotionTerm> Terms;
};

/**
 * Blend mode hint for stackable FX animation overlay layers.
 */
UENUM(BlueprintType)
enum class EUIForgeFXBlendMode : uint8
{
	Additive    UMETA(DisplayName = "Additive"),
	Translucent UMETA(DisplayName = "Translucent")
};

/**
 * Single stackable FX animation layer attached to an element style.
 */
USTRUCT(BlueprintType)
struct UIFORGESTUDIO_API FUIForgeFXLayer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Layer",
		meta = (ToolTip = "Unique display name identifying this FX layer (also used by AI Bridge add/remove endpoints)."))
	FName LayerName = TEXT("FXLayer");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Layer",
		meta = (ToolTip = "Toggles this layer on or off without deleting its configuration."))
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Layer",
		meta = (ToolTip = "Determines whether this layer renders an overlay image/material or drives transform/shader animation."))
	EUIForgeFXLayerType LayerType = EUIForgeFXLayerType::MaterialOverlay;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Layer",
		meta = (ToolTip = "Optional MD_UI material rendered as a stacked overlay image for MaterialOverlay/SheenSweep/WaveDistort/BorderOrbit layers."))
	TObjectPtr<UMaterialInterface> Material = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Layer",
		meta = (ToolTip = "Optional Texture2D sprite rendered as a glow/sheen overlay image."))
	TObjectPtr<UTexture2D> Sprite = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Layer",
		meta = (ToolTip = "Blending intent passed to overlay material BlendMode/IsAdditive parameters and Slate tint scaling."))
	EUIForgeFXBlendMode BlendMode = EUIForgeFXBlendMode::Additive;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Layer",
		meta = (ClampMin = "0.0", ClampMax = "1.0", Delta = "0.02",
			ToolTip = "Overall opacity/contribution strength for this FX layer (0..1)."))
	float Opacity = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Layer",
		meta = (ClampMin = "0.0", ClampMax = "8.0", Delta = "0.05",
			ToolTip = "Animation speed multiplier for sheen, wave, pulse, shake, or orbit motion (0..8)."))
	float Speed = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Layer",
		meta = (ClampMin = "0.0", ClampMax = "5.0", Delta = "0.05",
			ToolTip = "Effect intensity pushed to GlowIntensity/WaveAmplitude or motion amplitude (0..5)."))
	float Intensity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Layer",
		meta = (ToolTip = "Color tint applied to this FX overlay material or sprite."))
	FLinearColor TintColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Layer",
		meta = (ClampMin = "-10", ClampMax = "50",
			ToolTip = "Z-order offset relative to the base element when spawned inside a CanvasPanel."))
	int32 ZOffset = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UIForge|FX",
		meta = (ToolTip = "Baked data-driven motion recipe evaluated when LayerType is CustomMotion."))
	FUIForgeCustomMotionRecipe CustomMotionRecipe;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UIForge|FX",
		meta = (ToolTip = "Distinguishes adaptive Overlay & Aura shaders from pure Motion FX layers."))
	bool bIsOverlayEffect = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UIForge|FX",
		meta = (ClampMin = "-256.0", ClampMax = "512.0", Delta = "1.0",
			ToolTip = "Extra padding in pixels around each side of the widget (-256..512; negative shrinks inward to hug transparent borders, positive expands outward)."))
	FVector2D OverlayPadding = FVector2D(24.0f, 24.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UIForge|FX",
		meta = (ClampMin = "0.05", ClampMax = "16.0", Delta = "0.05",
			ToolTip = "Scale parameter pushed to adaptive overlay/aura shaders."))
	float OverlayScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UIForge|FX",
		meta = (ClampMin = "0.0", ClampMax = "1.0", Delta = "0.02",
			ToolTip = "Edge feather/softness parameter pushed to adaptive overlay/aura shaders."))
	float OverlayFeather = 0.35f;

	/** Aspect-corrected rounded-rectangle cutout radius (0.0 = sharp rectangle, 0.5 = pill/circle cutout). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Forge|Overlay", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float OverlayCornerRadius = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UIForge|FX",
		meta = (ToolTip = "Color tint pushed to Color and TintColor parameters on adaptive overlay/aura shaders."))
	FLinearColor OverlayColor = FLinearColor(1.0f, 0.82f, 0.35f, 1.0f);
};

/**
 * Standard UMG Canvas Slot anchor presets for live positioning overrides.
 */
UENUM(BlueprintType)
enum class EUIForgeAnchorPreset : uint8
{
	TopLeft,
	TopCenter,
	TopRight,
	CenterLeft,
	Center,
	CenterRight,
	BottomLeft,
	BottomCenter,
	BottomRight,
	StretchFill
};

/**
 * Per-element visual, layout, positioning, material, wave FX, sprite, and animation juice overrides.
 */
USTRUCT(BlueprintType)
struct UIFORGESTUDIO_API FUIForgeElementStyle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01. Layout, Position & Transform",
		meta = (ToolTip = "Controls whether this widget element is visible. Unchecking collapses the widget cleanly."))
	bool bVisible = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01. Layout, Position & Transform",
		meta = (ToolTip = "When true on non-interactive visuals (Image, Text, Panel, Bar), sets HitTestInvisible so hover and clicks pass straight through to buttons underneath while remaining selectable in Studio EDIT mode."))
	bool bClickThrough = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01. Layout, Position & Transform",
		meta = (ToolTip = "Optional UButton element name on this screen to treat this visual as a painted decal on: automatically forces Click-Through and scales/moves in lockstep with the host button's hover, press, and motion FX."))
	FName FollowButtonElement = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01. Layout, Position & Transform",
		meta = (ToolTip = "Overrides the Canvas Slot anchor and alignment using AnchorPreset."))
	bool bOverrideAnchor = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01. Layout, Position & Transform",
		meta = (EditCondition = "bOverrideAnchor",
			ToolTip = "Target Canvas Slot anchor and alignment preset applied when bOverrideAnchor is enabled."))
	EUIForgeAnchorPreset AnchorPreset = EUIForgeAnchorPreset::TopLeft;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01. Layout, Position & Transform",
		meta = (ClampMin = "-4000.0", ClampMax = "4000.0", Delta = "1.0",
			ToolTip = "Pixel offset applied on top of the widget's original Canvas Slot position or Render Translation."))
	FVector2D PositionOffset = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01. Layout, Position & Transform",
		meta = (ClampMin = "0.0", ClampMax = "4096.0", Delta = "1.0",
			ToolTip = "Optional width/height override in Slate units. Leave at (0, 0) to keep the widget's original layout size."))
	FVector2D SizeOverride = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01. Layout, Position & Transform",
		meta = (ClampMin = "0.1", ClampMax = "4.0", Delta = "0.02",
			ToolTip = "Base 2D render scale for this element. Hover, press, and idle pulse animations compose multiplicatively on top of this scale."))
	FVector2D Scale2D = FVector2D(1.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01. Layout, Position & Transform",
		meta = (ClampMin = "-360.0", ClampMax = "360.0", Delta = "0.5",
			ToolTip = "2D render transform angle in degrees."))
	float RotationAngle = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01. Layout, Position & Transform",
		meta = (ToolTip = "Overrides the Canvas Slot ZOrder draw priority for this element."))
	bool bOverrideZOrder = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01. Layout, Position & Transform",
		meta = (EditCondition = "bOverrideZOrder", ClampMin = "-100", ClampMax = "1000",
			ToolTip = "Canvas Slot Z-order applied when bOverrideZOrder is enabled."))
	int32 ZOrder = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01. Layout, Position & Transform",
		meta = (ToolTip = "When true, disables clipping via EWidgetClipping::Inherit so crests, robots, chains, and padlocks can overhang outside button/panel bounds."))
	bool bAllowOverhang = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (ToolTip = "Primary tint color passed to the UI material's TintColor vector parameter or applied as the Slate brush tint."))
	FLinearColor TintColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (ClampMin = "-180.0", ClampMax = "180.0", Delta = "1.0",
			ToolTip = "Universal HSV hue shift in degrees (-180..+180) applied to TintColor for sprites, materials, and buttons."))
	float HueShift = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (ClampMin = "0.0", ClampMax = "2.0", Delta = "0.02",
			ToolTip = "Universal HSV saturation multiplier (0..2) applied to TintColor for sprites, materials, and buttons."))
	float Saturation = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (ClampMin = "0.2", ClampMax = "2.0", Delta = "0.02",
			ToolTip = "Universal HSV brightness (value) multiplier (0.2..2.0) applied to TintColor for sprites, materials, and buttons."))
	float Brightness = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (ToolTip = "2D texture displayed in the idle/default state when using sprite rendering (or when Prefer Sprites Over Materials is enabled)."))
	TObjectPtr<UTexture2D> IdleSprite = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (ToolTip = "2D texture displayed while hovered (and bound as HoveredSpriteTexture on hybrid MD_UI materials)."))
	TObjectPtr<UTexture2D> HoveredSprite = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (ToolTip = "2D texture displayed while pressed/pushed (and bound as PressedSpriteTexture on hybrid MD_UI materials)."))
	TObjectPtr<UTexture2D> PressedSprite = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (ToolTip = "2D texture displayed in the inactive/default disabled or locked state (and bound as DisabledSpriteTexture on hybrid MD_UI materials)."))
	TObjectPtr<UTexture2D> DisabledSprite = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (ToolTip = "2D texture displayed when SetElementActiveState(Name, true) is active (for selected tabs, toggled states, etc.)."))
	TObjectPtr<UTexture2D> ActiveSprite = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (ToolTip = "2D texture displayed while active/selected and hovered."))
	TObjectPtr<UTexture2D> ActiveHoveredSprite = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (ToolTip = "2D texture displayed while active/selected and pressed/pushed."))
	TObjectPtr<UTexture2D> ActivePressedSprite = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (ToolTip = "2D texture displayed while active/selected and disabled/locked."))
	TObjectPtr<UTexture2D> ActiveDisabledSprite = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (ToolTip = "Draws the sprite as a 9-slice Box brush so borders/corners stay crisp at any size."))
	bool bUse9Slice = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (EditCondition = "bUse9Slice",
			ToolTip = "When enabled, uses the Theme Data Asset's Default9SliceMargin instead of this element's SliceMargin."))
	bool bUseGlobalSliceMargin = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (EditCondition = "bUse9Slice && !bUseGlobalSliceMargin && !bUsePixelSliceMargin",
			ToolTip = "Normalized 0..1 UV-space 9-slice border margins (Left, Top, Right, Bottom)."))
	FMargin SliceMargin = FMargin(0.14f, 0.22f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (EditCondition = "bUse9Slice",
			ToolTip = "When enabled, computes normalized 9-slice margins automatically from pixel insets (SliceMarginPx) divided by texture dimensions."))
	bool bUsePixelSliceMargin = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (EditCondition = "bUse9Slice && bUsePixelSliceMargin",
			ToolTip = "Pixel-space 9-slice border insets (LeftPx, TopPx, RightPx, BottomPx, clamped >= 0). Converted safely to 0..0.49 normalized UV ratios."))
	FMargin SliceMarginPx = FMargin(16.0f, 16.0f, 16.0f, 16.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02. Color & Sprites",
		meta = (EditCondition = "bUse9Slice", ClampMin = "0.05", ClampMax = "2.0", Delta = "0.02",
			ToolTip = "Visual thickness multiplier (0.05..2.0) for 9-slice corner and border caps. Lower values shrink chunky high-res borders cleanly on compact widgets without needing Render Scale hacks."))
	float NineSliceBorderScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Procedural Material & Wave FX",
		meta = (ToolTip = "UI-domain (MD_UI) material or material instance used in the idle/default state."))
	TObjectPtr<UMaterialInterface> IdleMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Procedural Material & Wave FX",
		meta = (ToolTip = "Optional UI-domain (MD_UI) material override used on Hovered state (when unset, IdleMaterial smoothly blends via Hover parameter)."))
	TObjectPtr<UMaterialInterface> HoveredMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Procedural Material & Wave FX",
		meta = (ToolTip = "Optional UI-domain (MD_UI) material override used on Pressed state (when unset, IdleMaterial smoothly blends via Pressed parameter)."))
	TObjectPtr<UMaterialInterface> PressedMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Procedural Material & Wave FX",
		meta = (ToolTip = "UI-domain (MD_UI) material or material instance used when SetElementActiveState(Name, true) is active."))
	TObjectPtr<UMaterialInterface> ActiveMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Procedural Material & Wave FX",
		meta = (ToolTip = "Enables procedural shader animation (sets bEnableAnim = 1 on the element's MID when the theme also allows animations)."))
	bool bEnableMaterialAnimation = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Procedural Material & Wave FX",
		meta = (EditCondition = "bEnableMaterialAnimation", ClampMin = "0.0", ClampMax = "4.0",
			ToolTip = "Per-element multiplier combined with the theme's GlobalAnimSpeed to drive the shader AnimSpeed parameter."))
	float AnimSpeedMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Procedural Material & Wave FX",
		meta = (ToolTip = "Overrides shader WaveAmplitude/HeatShimmerAmp and GlowIntensity per element."))
	bool bOverrideShaderFX = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Procedural Material & Wave FX",
		meta = (EditCondition = "bOverrideShaderFX", ClampMin = "0.0", ClampMax = "0.25",
			ToolTip = "Wave / heat shimmer UV distortion amplitude pushed to both WaveAmplitude and HeatShimmerAmp scalar parameters."))
	float WaveAmplitude = 0.025f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Procedural Material & Wave FX",
		meta = (EditCondition = "bOverrideShaderFX", ClampMin = "0.0", ClampMax = "5.0",
			ToolTip = "Emissive rim/aura intensity pushed to the GlowIntensity scalar parameter."))
	float GlowIntensity = 1.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Procedural Material & Wave FX",
		meta = (ToolTip = "When enabled, pushes the unified ProceduralFX parameter block to the element's MID (takes precedence over legacy WaveAmplitude/GlowIntensity overrides)."))
	bool bUseProceduralFX = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Procedural Material & Wave FX",
		meta = (EditCondition = "bUseProceduralFX",
			ToolTip = "Unified procedural shader FX parameters (wave, speed, glow, froth, border, bevel, tint)."))
	FUIFProceduralFXParams ProceduralFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03. Procedural Material & Wave FX",
		meta = (ToolTip = "Initial locked state (Locked / LockAlpha = 1.0) applied when not manually overridden."))
	bool bLocked = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04. Juice & Audio Overrides",
		meta = (ToolTip = "When enabled, overrides the theme's default hover, press, and idle pulse animation parameters for this element."))
	bool bOverrideJuice = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04. Juice & Audio Overrides",
		meta = (EditCondition = "bOverrideJuice", ClampMin = "0.85", ClampMax = "1.35",
			ToolTip = "Target scale multiplier when a button is hovered."))
	float HoverScale = 1.055f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04. Juice & Audio Overrides",
		meta = (EditCondition = "bOverrideJuice", ClampMin = "0.65", ClampMax = "1.05",
			ToolTip = "Target scale multiplier when a button is pressed."))
	float PressScale = 0.93f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04. Juice & Audio Overrides",
		meta = (EditCondition = "bOverrideJuice", ClampMin = "0.0", ClampMax = "0.25",
			ToolTip = "Optional idle sinusoidal scale pulse amplitude (0 disables idle pulsing)."))
	float IdlePulseAmplitude = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04. Juice & Audio Overrides",
		meta = (EditCondition = "bOverrideJuice", ClampMin = "0.0", ClampMax = "15.0",
			ToolTip = "Speed (radians/sec) of the optional idle scale pulse."))
	float IdlePulseSpeed = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04. Juice & Audio Overrides",
		meta = (ToolTip = "Optional 2D sound played when an interactive button is hovered."))
	TObjectPtr<USoundBase> HoveredSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04. Juice & Audio Overrides",
		meta = (ToolTip = "Optional 2D sound played when an unlocked interactive button is pressed."))
	TObjectPtr<USoundBase> PressedSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04. Juice & Audio Overrides",
		meta = (ToolTip = "Optional 2D sound played when a locked button is clicked."))
	TObjectPtr<USoundBase> LockedClickSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04. Juice & Audio Overrides",
		meta = (ToolTip = "Guards against accidental rapid double-taps on mobile by ignoring duplicate press audio/pulse within DoubleTapCooldownSec."))
	bool bEnableDoubleTapGuard = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04. Juice & Audio Overrides",
		meta = (EditCondition = "bEnableDoubleTapGuard", ClampMin = "0.05", ClampMax = "2.0", Delta = "0.05",
			ToolTip = "Cooldown window in seconds for the double-tap guard (0.05..2.0)."))
	float DoubleTapCooldownSec = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04. Juice & Audio Overrides",
		meta = (ToolTip = "Boosts rim/glow highlight softly when the element has keyboard focus, hover, or active state."))
	bool bEnableFocusRing = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04. Juice & Audio Overrides",
		meta = (EditCondition = "bEnableFocusRing",
			ToolTip = "Highlight color pushed to FocusRingColor shader parameters when bEnableFocusRing is enabled."))
	FLinearColor FocusRingColor = FLinearColor(0.13f, 0.83f, 0.93f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (ToolTip = "When enabled, replaces the TextBlock's displayed text with TextOverride."))
	bool bOverrideText = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (EditCondition = "bOverrideText", MultiLine = true,
			ToolTip = "Replacement text applied to UTextBlock widgets when bOverrideText is enabled."))
	FText TextOverride;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (ToolTip = "When enabled, overrides the TextBlock's foreground color with TextColor."))
	bool bOverrideTextColor = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (EditCondition = "bOverrideTextColor",
			ToolTip = "Foreground tint color applied to UTextBlock widgets when bOverrideTextColor is enabled."))
	FLinearColor TextColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (ToolTip = "When enabled, overrides the TextBlock's font size while preserving its existing font asset."))
	bool bOverrideFontSize = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (EditCondition = "bOverrideFontSize", ClampMin = "6", ClampMax = "140",
			ToolTip = "Font point size applied to UTextBlock widgets when bOverrideFontSize is enabled."))
	int32 FontSize = 18;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (ToolTip = "When enabled, overrides the TextBlock's font outline size and color."))
	bool bOverrideTextOutline = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (EditCondition = "bOverrideTextOutline", ClampMin = "0", ClampMax = "12",
			ToolTip = "Outline thickness in pixels applied when bOverrideTextOutline is enabled."))
	int32 OutlineSize = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (EditCondition = "bOverrideTextOutline",
			ToolTip = "Outline color applied when bOverrideTextOutline is enabled."))
	FLinearColor OutlineColor = FLinearColor(0.01f, 0.015f, 0.03f, 0.96f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (ToolTip = "Optional custom UFont asset applied to UTextBlock widgets (leave empty to keep the widget's existing font)."))
	TObjectPtr<UFont> FontObject = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (ToolTip = "Optional typeface name inside FontObject (leave None for single-face fonts or default)."))
	FName TypefaceName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (ToolTip = "Optional MD_UI material applied as FSlateFontInfo::FontMaterial (e.g., vertical gold gradient)."))
	TObjectPtr<UMaterialInterface> FontMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (ToolTip = "When enabled, overrides the TextBlock's drop shadow offset and color."))
	bool bOverrideTextShadow = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (EditCondition = "bOverrideTextShadow", ClampMin = "-32.0", ClampMax = "32.0",
			ToolTip = "Drop shadow offset in pixels applied when bOverrideTextShadow is enabled."))
	FVector2D ShadowOffset = FVector2D(0.0f, 3.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (EditCondition = "bOverrideTextShadow",
			ToolTip = "Drop shadow color and opacity applied when bOverrideTextShadow is enabled."))
	FLinearColor ShadowColor = FLinearColor(0.02f, 0.03f, 0.06f, 0.92f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (ToolTip = "When enabled, overrides horizontal text justification on UTextBlock widgets."))
	bool bOverrideJustification = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (EditCondition = "bOverrideJustification",
			ToolTip = "Horizontal text alignment applied when bOverrideJustification is enabled."))
	TEnumAsByte<ETextJustify::Type> TextJustification = ETextJustify::Left;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (ToolTip = "When enabled, explicitly overrides the TextBlock's AutoWrapText setting (allowing themes to turn wrapping OFF even when the base widget had it ON)."))
	bool bOverrideAutoWrapText = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (ToolTip = "Enables automatic multi-line text wrapping on UTextBlock widgets."))
	bool bAutoWrapText = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "05. Text Styling (TextBlock)",
		meta = (ToolTip = "Gently steps the TextBlock font size down (minimum 8pt) so long or localized labels fit their known widget bounds."))
	bool bAutoShrinkText = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "06. FX Animation Layers",
		meta = (TitleProperty = "LayerName",
			ToolTip = "Stackable runtime FX layers (material overlays, glow sprites, sheen sweeps, wave distortion, pulse/shake/orbit animations)."))
	TArray<FUIForgeFXLayer> FXLayers;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "06. Interactive Controls (Slider)",
		meta = (ToolTip = "Spawns a click-through (HitTestInvisible) live active fill strip inside a USlider's track groove that dynamically resizes from 0% to 100% as the thumb is dragged."))
	bool bEnableSliderActiveFill = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "06. Interactive Controls (Slider)",
		meta = (EditCondition = "bEnableSliderActiveFill",
			ToolTip = "Color tint applied to the live USlider active fill bar (automatically swaps per Theme/Skin)."))
	FLinearColor SliderFillColor = FLinearColor(1.0f, 0.72f, 0.24f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "06. Interactive Controls (Slider)",
		meta = (ToolTip = "Optional UTextBlock element name (e.g. Txt_VolVal) updated live whenever this USlider's value changes in TEST mode or in game."))
	FName LinkedValueTextElement = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "06. Interactive Controls (Slider)",
		meta = (ToolTip = "Format string used when updating LinkedValueTextElement ({0} = integer percentage 0..100, e.g. '{0}%' or 'POWER {0}%')."))
	FString SliderValueFormat = TEXT("{0}%");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "06. Interactive Controls (Slider)",
		meta = (EditCondition = "bEnableSliderActiveFill", ClampMin = "0.0", ClampMax = "64.0", UIMin = "0.0", UIMax = "32.0",
			ToolTip = "Active fill bar thickness in Slate px. 0 = Auto-scale cleanly from slider track thickness."))
	float SliderFillHeight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "06. Interactive Controls (Slider)",
		meta = (EditCondition = "bEnableSliderActiveFill", ClampMin = "-1.0", ClampMax = "256.0", UIMin = "-1.0", UIMax = "128.0",
			ToolTip = "Left/right horizontal inset of the active fill bar from the track ends in px. -1 = Auto from track 9-slice border."))
	float SliderFillInset = -1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "06. Interactive Controls (Slider)",
		meta = (EditCondition = "bEnableSliderActiveFill", ClampMin = "-64.0", ClampMax = "64.0", UIMin = "-24.0", UIMax = "24.0",
			ToolTip = "Vertical fine-tune offset (px) for seating the active fill bar inside custom slider track art."))
	float SliderFillOffsetY = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "06. Interactive Controls (Slider)",
		meta = (EditCondition = "bEnableSliderActiveFill", ClampMin = "0.0", ClampMax = "32.0", UIMin = "0.0", UIMax = "16.0",
			ToolTip = "Corner rounding radius (px) for the active fill bar."))
	float SliderFillCornerRadius = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "06. Interactive Controls (Slider)",
		meta = (ClampMin = "0.25", ClampMax = "3.0", UIMin = "0.5", UIMax = "2.5",
			ToolTip = "Scale multiplier applied to the USlider runner thumb sprite relative to track height."))
	float SliderThumbScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "06. Interactive Controls (Slider)",
		meta = (ClampMin = "-1.0", ClampMax = "256.0", UIMin = "-1.0", UIMax = "128.0",
			ToolTip = "Left stop inset (px) where the slider runner begins at 0%. -1 = Auto from track cap/thumb."))
	float SliderTravelStart = -1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "06. Interactive Controls (Slider)",
		meta = (ClampMin = "-1.0", ClampMax = "256.0", UIMin = "-1.0", UIMax = "128.0",
			ToolTip = "Right stop inset (px) where the slider runner finishes at 100%. -1 = Mirror SliderTravelStart."))
	float SliderTravelEnd = -1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "06. Interactive Controls (Text Input)",
		meta = (ToolTip = "Inner text padding (X = Left/Right px, Y = Top/Bottom px) for UEditableTextBox. Use -1 on either axis for automatic 9-slice inner-well padding."))
	FVector2D InputTextPadding = FVector2D(-1.0, -1.0);
};

/**
 * Logical screen/panel grouping of UI Forge element styles inside a Theme Data Asset.
 */
USTRUCT(BlueprintType)
struct UIFORGESTUDIO_API FUIForgeElementGroup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme Group",
		meta = (ToolTip = "Display label organizing elements by screen or HUD section (does not restrict runtime lookup)."))
	FName GroupName = TEXT("Default");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme Group",
		meta = (ToolTip = "Map of UMG widget names to their full expandable UI Forge style overrides."))
	TMap<FName, FUIForgeElementStyle> Elements;
};

/**
 * Runtime binding record storing captured base widget state and live animation parameters.
 */
USTRUCT()
struct UIFORGESTUDIO_API FUIForgeRegisteredWidget
{
	GENERATED_BODY()

	UPROPERTY()
	FName ElementName = NAME_None;

	UPROPERTY()
	TWeakObjectPtr<UWidget> TransformWidget;

	UPROPERTY()
	TWeakObjectPtr<UWidget> VisualWidget;

	UPROPERTY()
	TWeakObjectPtr<USizeBox> SizeBoxWidget;

	FAnchors BaseAnchors = FAnchors(0.0f, 0.0f, 0.0f, 0.0f);
	FVector2D BaseAlignment = FVector2D::ZeroVector;
	FVector2D BaseCanvasPos = FVector2D::ZeroVector;
	FVector2D BaseSize = FVector2D::ZeroVector;
	FMargin BaseCanvasOffsets = FMargin(0.0f);
	bool bBaseAutoSize = false;
	FVector2D BaseRenderTranslation = FVector2D::ZeroVector;
	FVector2D BaseRenderScale = FVector2D(1.0f, 1.0f);
	float BaseRenderAngle = 0.0f;
	int32 BaseZOrder = 0;
	ESlateVisibility BaseVisibility = ESlateVisibility::Visible;
	ESlateVisibility BaseVisualVisibility = ESlateVisibility::Visible;

	bool bBaseWidthOverride = false;
	float BaseWidthOverride = 0.0f;
	bool bBaseHeightOverride = false;
	float BaseHeightOverride = 0.0f;

	bool bIsStretchedCanvas = false;
	bool bIsActiveState = false;
	bool bIsLockedState = false;
	bool bHasLockedStateOverride = false;
	bool bHasManualStateOverride = false;
	float ManualHoverAlpha = 0.0f;
	float ManualPressAlpha = 0.0f;
	float ManualLockAlpha = 0.0f;
	float ManualSheenProgress = -1.0f;
	bool bHasCapturedBase = false;
	FLinearColor BaseTint = FLinearColor::White;

	UPROPERTY()
	FSlateBrush BaseBorderBrush;

	UPROPERTY()
	FSlateBrush BaseImageBrush;

	UPROPERTY()
	FButtonStyle BaseButtonStyle;

	FMargin BasePressedPadding = FMargin(0.0f);

	UPROPERTY()
	FProgressBarStyle BaseProgressBarStyle;

	bool bHasBaseCheckBoxState = false;

	UPROPERTY()
	FCheckBoxStyle BaseCheckBoxStyle;

	bool bHasBaseSliderState = false;

	UPROPERTY()
	FSliderStyle BaseSliderStyle;

	FLinearColor BaseSliderBarColor = FLinearColor::White;
	FLinearColor BaseSliderHandleColor = FLinearColor::White;
	float LastSliderNormalizedValue = -1.0f;
	bool bHasSliderLiveCache = false;
	FVector2D LastSliderPos = FVector2D::ZeroVector;
	FVector2D LastSliderSize = FVector2D::ZeroVector;
	FVector2D LastSliderTrans = FVector2D::ZeroVector;
	FVector2D LastSliderScale = FVector2D(1.0f, 1.0f);
	float LastSliderAngle = 0.0f;
	float LastSliderOpacity = 1.0f;
	int32 LastSliderZOrder = MIN_int32;
	int32 LastSliderTrackVisualState = -1;

	UPROPERTY()
	FSlateBrush CachedSliderTrackNormalBrush;

	UPROPERTY()
	FSlateBrush CachedSliderTrackHoveredBrush;

	UPROPERTY()
	FSlateBrush CachedSliderTrackDisabledBrush;

	UPROPERTY()
	FSlateBrush CachedSliderThumbNormalBrush;

	UPROPERTY()
	FSlateBrush CachedSliderThumbHoveredBrush;

	UPROPERTY()
	FSlateBrush CachedSliderThumbDisabledBrush;

	bool bWasCheckBoxChecked = false;
	bool bHasCheckBoxAudioInit = false;
	bool bWasControlHovered = false;
	bool bWasTextBoxFocused = false;
	float LastSliderAudioNorm = -1.0f;
	double LastSliderAudioTimeSec = -10.0;

	bool bHasBaseEditableTextState = false;

	UPROPERTY()
	FEditableTextBoxStyle BaseEditableTextBoxStyle;

	UPROPERTY()
	FText BaseEditableText;

	bool bEditableTextWasOverridden = false;

	bool bHasBaseTextState = false;

	UPROPERTY()
	FText BaseText;

	UPROPERTY()
	FSlateColor BaseTextColor = FSlateColor(FLinearColor::White);

	UPROPERTY()
	FSlateFontInfo BaseFontInfo;

	FVector2D BaseShadowOffset = FVector2D::ZeroVector;
	FLinearColor BaseShadowColor = FLinearColor::Transparent;

	UPROPERTY()
	TEnumAsByte<ETextJustify::Type> BaseJustification = ETextJustify::Left;

	bool bBaseAutoWrapText = false;

	double LastPressTimeSec = -1000.0;
	bool bSuppressCurrentPress = false;
	bool bWasButtonHovered = false;
	bool bWasButtonPressed = false;
	bool bHadKeyboardFocus = false;
	bool bLastHadFocusRing = false;
	bool bLastHadProceduralFX = false;
	bool bLastHadColorTint = false;
	bool bLastHadShaderFX = false;
	bool bHasActiveMotionTranslation = false;

	float BaseRenderOpacity = 1.0f;
	float CurrentJuiceScale = 1.0f;
	float CurrentHoverBlend = 0.0f;
	float CurrentPressBlend = 0.0f;
	float CurrentLockBlend = 0.0f;
	float CurrentSheenPhase = 0.0f;
	float CurrentFillPercent = 1.0f;
	float CurrentDamageFlash = 0.0f;
	float IdlePulsePhase = 0.0f;
	double FXAnimTime = 0.0;
	FVector2D LastAppliedScale = FVector2D(1.0f, 1.0f);
	FVector2D LastAppliedTranslation = FVector2D::ZeroVector;
	bool bNeedsElementHiddenReset = false;

	TSet<FName> DescendantFXLayers;
	TSet<FName> TintedFXLayers;

	UPROPERTY()
	TArray<TWeakObjectPtr<UWidget>> UnclippedParents;

	bool bHasBaseTransformClipping = false;
	EWidgetClipping BaseTransformClipping = EWidgetClipping::Inherit;
	bool bHasBaseVisualClipping = false;
	EWidgetClipping BaseVisualClipping = EWidgetClipping::Inherit;
	bool bHasBaseSizeBoxClipping = false;
	EWidgetClipping BaseSizeBoxClipping = EWidgetClipping::Inherit;
};
