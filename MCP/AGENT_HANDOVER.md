# UI Forge Studio v2.9.0 — AI Agent Handover Guide

This document describes the MCP tool workflow, safety rules, positioning & wave FX fields, adaptive overlay shaders, and UE 5.5 UI-Domain Material parameter contract for AI agents editing **UI Forge Studio** themes live inside Unreal Engine 5.5.

---

## 1. Prerequisites
1. Unreal Engine 5.5 Editor is open with the **UIForgeStudio** plugin enabled.
2. Under **Edit → Project Settings → Plugins → UI Forge Studio**, `bEnableMCPBridge` is `true` (default port `19880`, loopback `127.0.0.1` only).
3. Your MCP client launches `MCP/uiforge_mcp_server.py` (Python 3.10+, zero required external dependencies).

---

## 2. Shipped v2.9.0 Plugin Assets & Demo Paths

- **8 Self-Contained Demo Themes (`/UIForgeStudio/Demo/`)**:
  - `/UIForgeStudio/Demo/DA_UIF_Theme_QuickStart_Simple` (5-Element Starter Sandbox)
  - `/UIForgeStudio/Demo/DA_UIF_Theme_NeonCyber2026` (`PrimaryTheme`)
  - `/UIForgeStudio/Demo/DA_UIF_Theme_LiquidGlass` (`AlternateTheme`)
  - `/UIForgeStudio/Demo/DA_UIF_Theme_InfernoWave` (`ThemeInfernoWave`)
  - `/UIForgeStudio/Demo/DA_UIF_Theme_RoyalMythic` (`ThemeRoyalMythic`)
  - `/UIForgeStudio/Demo/DA_UIF_Theme_FantasyRPG` (`ThemeFantasyRPG`)
  - `/UIForgeStudio/Demo/DA_UIF_Theme_ArcadeFighter` (`ThemeArcadeFighter`)
  - `/UIForgeStudio/Demo/DA_UIF_Theme_PureSprites9Slice` (`ThemePureSprites9Slice`)
- **4 Ready-to-Use Game UI Templates (`/UIForgeStudio/Templates/`, `UUIForgeTemplateWidget`)**:
  - `/UIForgeStudio/Templates/WBP_UIF_Template_ActionRPG_HUD` + `DA_UIF_Template_ActionRPG_HUD` (14 elements)
  - `/UIForgeStudio/Templates/WBP_UIF_Template_MainMenu` + `DA_UIF_Template_MainMenu` (9 elements)
  - `/UIForgeStudio/Templates/WBP_UIF_Template_InventoryLoadout` + `DA_UIF_Template_InventoryLoadout` (14 elements)
  - `/UIForgeStudio/Templates/WBP_UIF_Template_VictoryLootModal` + `DA_UIF_Template_VictoryLootModal` (11 elements)
- **5-Tab Interactive Showcase & Demo Level**:
  - `/UIForgeStudio/Demo/WBP_UIF_Showcase` (`UUIForgeShowcaseWidget`)
  - `/UIForgeStudio/Demo/L_UIF_Showcase`
- **17 Modular `MD_UI` Master Shaders (`/UIForgeStudio/Materials/`, 4 Comment Boxes Each)**:
  - **2026 Buttons**: `M_UIF_WaveFlameCTA` (wires `MF_UI_PingPong`), `M_UIF_LiquidGlass2026`, `M_UIF_HoloIridescentCTA`, `M_UIF_CyberScanlineCTA`, `M_UIF_TactileBevel3D`, `M_UIF_WaveRippleCTA`
  - **Bars & Radial Rings**: `M_UIF_LiquidWaveBar`, `M_UIF_SegmentedEnergyBar`, `M_UIF_RadialCooldownRing`
  - **Cards, Frames & Crests**: `M_UIF_FrostedCard`, `M_UIF_MythicAuraFrame`, `M_UIF_HexBadge`, `M_UIF_StarNode`
  - **Tab 3 Motion Lab FX**: `M_UIF_TacticalSpinnerFX`, `M_UIF_BorderTraceFX`, `M_UIF_HalftoneWipeFX`, `M_UIF_PlasmaOrbGauge`
  - **11 Procedural `MD_UI` Overlay & Aura Master Shaders (`/UIForgeStudio/Materials/Overlays/`, MIT-clean, pure-math, zero textures)**: `M_UIF_AuraGlow`, `M_UIF_LightRays`, `M_UIF_FallingParticles`, `M_UIF_DiagonalSweep`, `M_UIF_RingPulse`, `M_UIF_RadialSegments`, `M_UIF_BlindWipe`, `M_UIF_WaveWarp`, `M_UIF_HalftoneShimmer`, `M_UIF_HexGridPulse`, `M_UIF_CheckerWipe`. Standardized parameters: `Color` (vector), `Speed`, `Intensity`, `Opacity`, `Scale`, `Feather`, `AspectRatio` (scalars).
  - Plus **15 `MF_UI_*` Material Functions** (`/UIForgeStudio/Materials/Functions/`), **54 `MI_UIF_*` Material Instances**, and **74 Clean RGBA UI Sprites** (`/UIForgeStudio/Textures/`, `42` core + `32` `*_Hover`/`*_Pressed` state plates, `12` Theme Data Assets, `5` Widget Blueprints). Multi-state fields supported on every style: `IdleSprite`, `HoveredSprite`, `PressedSprite`, `ActiveSprite`, `IdleMaterial`, `HoveredMaterial`, `PressedMaterial`, `ActiveMaterial`.

---

## 3. Recommended Agent Workflow

1. **Verify connection**
   - Call `uiforge_ping()` → confirm `"ok": true`, `"version": "2.9.0"`, and `"engine": "5.5"`.
2. **Discover available UI themes & UI-domain shader presets**
   - Call `uiforge_list_themes()` → get `object_path` values.
   - Call `uiforge_list_presets()` → inspect available `MD_UI` materials and their exposed `scalar_params` and `vector_params`.
3. **Scan a Widget Blueprint (optional onboarding)**
   - Call `uiforge_scan_widget(widget_path="/UIForgeStudio/Demo/WBP_UIF_Showcase", theme_path="/UIForgeStudio/Demo/DA_UIF_Theme_NeonCyber2026", group_name="Buttons2026")` to auto-discover `UButton`, `UBorder`, `UImage`, and `UProgressBar` elements and seed default styles.
4. **Inspect current theme state before editing**
   - Call `uiforge_inspect_theme(theme_path=...)` to read existing groups, element styles, and global animation/juice settings.
5. **Apply live edits (with Undo & instant PIE/viewport refresh)**
   - Call `uiforge_set_element_style(...)` to modify layout/positioning (`bOverrideAnchor`, `AnchorPreset`, `PositionOffset`, `SizeOverride`, `Scale2D`, `RotationAngle`, `bOverrideZOrder`, `ZOrder`), colors/sprites, materials/wave FX (`bOverrideShaderFX`, `WaveAmplitude`, `GlowIntensity`), or juice overrides.
   - Call `uiforge_set_global_settings(...)` to tune `GlobalAnimSpeed`, `bEnableHoverPressJuice`, `DefaultHoverScale`, `DefaultPressScale`, `JuiceInterpSpeed`, `Default9SliceMargin`, or fallback materials.
6. **Persist changes**
   - Call `uiforge_save_theme(theme_path=...)` to save the `.uasset` package to disk.

---

## 4. Element Style Schema & Material Parameter Contract (`MD_UI`)

### Layout, Position & Transform (`01. Layout, Position & Transform`)
- `bVisible` (`bool`)
- `bOverrideAnchor` (`bool`) + `AnchorPreset` (`"TopLeft"`, `"TopCenter"`, `"TopRight"`, `"CenterLeft"`, `"Center"`, `"CenterRight"`, `"BottomLeft"`, `"BottomCenter"`, `"BottomRight"`, `"StretchFill"`)
- `PositionOffset` (`{x, y}`, `-4000..4000`)
- `SizeOverride` (`{x, y}`, `0..4096`; `0` keeps base layout size)
- `Scale2D` (`{x, y}`, `0.1..4.0`)
- `RotationAngle` (`float`, `-360..360` degrees)
- `bOverrideZOrder` (`bool`) + `ZOrder` (`int`, `-100..1000`)

### Procedural Material & Wave FX (`03. Procedural Material & Wave FX`)
All procedural UI materials **must** use `MaterialDomain == MD_UI` (validated by `UUIForgeThemeDataAsset::IsValidUIMaterial`).
When `bOverrideShaderFX` is `true`, `UUIForgeController` also pushes `WaveAmplitude`, `HeatShimmerAmp` (both set to `Style.WaveAmplitude`), and `GlowIntensity` (`Style.GlowIntensity`) onto the element's `UMaterialInstanceDynamic`.

| Parameter Name | Type | Range / Values | Driven By |
| :--- | :--- | :--- | :--- |
| `Hover` | Scalar | `0.0 .. 1.0` | Smoothly interpolated `UButton::IsHovered()` state |
| `Pressed` | Scalar | `0.0 .. 1.0` | Smoothly interpolated `UButton::IsPressed()` state |
| `ActiveState` | Scalar | `0.0` or `1.0` | `Controller->SetElementActiveState(Name, bActive)` |
| `FillPercent` | Scalar | `0.0 .. 1.0` | `Controller->SetBarProgress(Name, Percent, DamageFlash)` |
| `DamageFlash` | Scalar | `0.0 .. 1.0+` | Triggered via `SetBarProgress(..., DamageFlash)`, decays smoothly in `Tick()` |
| `AnimSpeed` | Scalar | `0.0 .. 16.0` | `GlobalAnimSpeed * Style.AnimSpeedMultiplier` (or `0.0` if animation disabled) |
| `bEnableAnim` | Scalar | `0.0` or `1.0` | `Theme->bEnableMaterialAnimations && Style.bEnableMaterialAnimation` |
| `WaveAmplitude` / `HeatShimmerAmp` | Scalar | `0.0 .. 0.25` | `Style.WaveAmplitude` when `bOverrideShaderFX` is `true` |
| `GlowIntensity` | Scalar | `0.0 .. 5.0` | `Style.GlowIntensity` when `bOverrideShaderFX` is `true` |
| `TintColor` | Vector | RGBA `FLinearColor` | `Style.TintColor` |

---

## 5. Example Tool Calls

### Live Reposition, Anchor & Tilt a HUD Element
```json
{
  "tool": "uiforge_set_element_style",
  "arguments": {
    "theme_path": "/UIForgeStudio/Demo/DA_UIF_Theme_NeonCyber2026",
    "group_name": "PositioningLab",
    "element_name": "HUD_HeroWaveCTA",
    "style": {
      "bOverrideAnchor": true,
      "AnchorPreset": "BottomRight",
      "PositionOffset": {"x": -48.0, "y": -48.0},
      "SizeOverride": {"x": 320.0, "y": 72.0},
      "RotationAngle": -2.5,
      "bOverrideZOrder": true,
      "ZOrder": 10,
      "bOverrideShaderFX": true,
      "WaveAmplitude": 0.04,
      "GlowIntensity": 1.8
    }
  }
}
```
