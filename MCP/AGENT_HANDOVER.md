# UI Forge Studio v2.9.0 -- AI Agent Handover Guide

Repository: **https://github.com/neverwasabi/UIForgeStudio**

This document describes the MCP tool workflow, all **45** loopback HTTP bridge routes, the optional background request watcher (`MCP/uiforge_motion_watcher.py`), safety rules, positioning & wave FX fields, adaptive overlay shaders (including negative inward `OverlayPadding` and `OverlayCornerRadius` rounded/pill cutout), and the **UE 5.5-5.9 (Win64)** UI-Domain Material parameter contract for AI agents editing **UI Forge Studio** themes and Widget Blueprints live inside Unreal Engine.

---

## 1. Prerequisites & Honest Execution Model
1. **Windows (Win64) only** -- macOS and Linux are not currently supported.
2. Unreal Engine **5.5-5.9** Editor is open with the **UIForgeStudio** plugin enabled.
3. Under **Edit -> Project Settings -> Plugins -> UI Forge Studio**, `bEnableMCPBridge` defaults to **`false`** (opt-in). Turn it **on** explicitly (default port `19880`, loopback `127.0.0.1` only).
4. Your MCP client (Claude Code, Cursor, Antigravity, Windsurf) launches `MCP/uiforge_mcp_server.py` (Python 3.10+, zero required external dependencies; uses `mcp.server.fastmcp` if installed or falls back to stdlib JSON-RPC 2.0, bypassing proxies via `ProxyHandler({})` with a `4 MiB` response cap).
5. **Read-Only Demo Guard:** Mutating `/UIForgeStudio/` plugin demo themes requires explicit `"allow_plugin_content": true` (default `false`). Widget CRUD routes and `wrap_safe_zone` operate strictly on mutable `/Game/` Widget Blueprints.
6. **Offline `Instant Generate` vs. Agent-Initiated MCP:**
   - **`Instant Generate`** runs 100% offline inside Unreal using **18** built-in UI motion archetypes and **11** adaptive overlay shaders x **16** curated color palettes (with smart inward/outward padding and `CornerRadius` variation) -- zero AI/API/internet needed.
   - **`Add to Agent Queue` & Live MCP (`127.0.0.1:19880`)** is **agent-initiated**: designers can queue requests across any number of widgets/screens in one go (carrying `element_name` and `theme_path` context), then tell their connected AI client *"Fulfill my UI Forge Studio queue"*. Clicking inside Unreal does **not** auto-wake an idle chat without a user prompt or an external watcher (`MCP/uiforge_motion_watcher.py`). All live edits support dry-run batches and single `FScopedTransaction` (`Ctrl+Z`) Undo.

---

## 2. Shipped v2.9.0 Plugin Assets (Verified Disk Counts)

Total shipped files under `Content/`: **266** (`265` `.uasset` + `1` `.umap` `L_UIF_Showcase.umap`). Zero `/Game/` hard references and zero game-specific screens or assets.

- **`Content/Demo/` (13 files: `12` `.uasset` + `1` `.umap`)**:
  - `WBP_UIF_Showcase` + `L_UIF_Showcase.umap`
  - **11 Starter Demo Themes** (read-only by default unless `allow_plugin_content: true`):
    - `/UIForgeStudio/Demo/DA_UIF_Theme_DarkFantasy_Flame`
    - `/UIForgeStudio/Demo/DA_UIF_Theme_DarkFantasy_Frost`
    - `/UIForgeStudio/Demo/DA_UIF_Theme_DarkFantasy_Void`
    - `/UIForgeStudio/Demo/DA_UIF_Theme_QuickStart_Simple`
    - `/UIForgeStudio/Demo/DA_UIF_Theme_NeonCyber2026`
    - `/UIForgeStudio/Demo/DA_UIF_Theme_LiquidGlass`
    - `/UIForgeStudio/Demo/DA_UIF_Theme_InfernoWave`
    - `/UIForgeStudio/Demo/DA_UIF_Theme_RoyalMythic`
    - `/UIForgeStudio/Demo/DA_UIF_Theme_FantasyRPG`
    - `/UIForgeStudio/Demo/DA_UIF_Theme_ArcadeFighter`
    - `/UIForgeStudio/Demo/DA_UIF_Theme_PureSprites9Slice`
- **`Content/Templates/` (8 files)**:
  - `/UIForgeStudio/Templates/WBP_UIF_Template_ActionRPG_HUD` + `DA_UIF_Template_ActionRPG_HUD`
  - `/UIForgeStudio/Templates/WBP_UIF_Template_MainMenu` + `DA_UIF_Template_MainMenu`
  - `/UIForgeStudio/Templates/WBP_UIF_Template_InventoryLoadout` + `DA_UIF_Template_InventoryLoadout`
  - `/UIForgeStudio/Templates/WBP_UIF_Template_VictoryLootModal` + `DA_UIF_Template_VictoryLootModal`
- **`Content/Materials/` (98 files: `72` direct + `15` `Functions/` + `11` `Overlays/`)**:
  - **15 `MF_UI_*` Material Functions** (`/UIForgeStudio/Materials/Functions/`)
  - **11 Procedural `MD_UI` Overlay & Aura Master Shaders** (`/UIForgeStudio/Materials/Overlays/`, pure-math, zero textures):
    - `M_UIF_AuraGlow`, `M_UIF_LightRays`, `M_UIF_FallingParticles`, `M_UIF_DiagonalSweep`, `M_UIF_RingPulse`, `M_UIF_RadialSegments`, `M_UIF_BlindWipe`, `M_UIF_WaveWarp`, `M_UIF_HalftoneShimmer`, `M_UIF_HexGridPulse`, `M_UIF_CheckerWipe`
    - Standardized parameters: `Color` (vector), `Speed`, `Intensity`, `Opacity`, `Scale`, `Feather`, `CornerRadius` (`0.0..0.5`), `AspectRatio` (scalars)
  - **72 direct `MD_UI` materials & instances** under `/UIForgeStudio/Materials/` (including `M_UIF_TextGradient_Gold` for vertical gold gradient text fills)
- **`Content/Textures/` (147 clean UI sprites & backdrop)**:
  - `Badges`: **2**
  - `Buttons`: **51**
  - `Cards`: **14**
  - `DarkFantasyKit`: **37**
  - `SlotsAndBars`: **7**
  - `TalentTooltip`: **24**
  - `TopMenuTabs`: **12**
- **Multi-state fields supported on every style**: **8 sprite states** (`IdleSprite`, `HoveredSprite`, `PressedSprite`, `DisabledSprite`, `ActiveSprite`, `ActiveHoveredSprite`, `ActivePressedSprite`, `ActiveDisabledSprite`) and **4 material states** (`IdleMaterial`, `HoveredMaterial`, `PressedMaterial`, `ActiveMaterial`).

---

## 3. Complete HTTP Bridge Reference (All 45 Routes)

Base URL: `http://127.0.0.1:19880/uiforge/v1` (loopback only; rejects cross-origin `Origin` headers and non-loopback `Host` headers).

| # | Method | Route | Purpose |
| :--- | :--- | :--- | :--- |
| 1 | `GET` | `/uiforge/v1/ping` | Health check, plugin version (`2.9.0`), live UE engine version (`5.5-5.9`), bound port, `agent_connected`, and pending batch status |
| 2 | `GET` | `/uiforge/v1/catalog` | Compact discovery schema, cached asset counts, all routes, quick/FX presets, and sample `MD_UI` materials |
| 3 | `GET` | `/uiforge/v1/themes` | List all `UUIForgeThemeDataAsset` assets in `/UIForgeStudio` and `/Game` |
| 4 | `GET` | `/uiforge/v1/materials` | Paginated (`limit`, `offset`, `scope`, `search`) list of valid `MD_UI` `MaterialInterface` assets |
| 5 | `GET` | `/uiforge/v1/textures` | Paginated (`limit`, `offset`, `scope`, `search`) list of `UTexture2D` UI sprite assets |
| 6 | `GET` | `/uiforge/v1/pending_batch` | Inspect currently staged dry-run batch (`batch_id`, `theme_path`, `transaction_name`, `ops`, `diff`) |
| 7 | `POST` | `/uiforge/v1/inspect_theme` | Return global settings, groups, and per-element `FUIForgeElementStyle` + `FXLayers` JSON |
| 8 | `POST` | `/uiforge/v1/scan_widget` | Discover visual UMG controls in a `WBP_*` and optionally seed missing entries into a theme |
| 9 | `POST` | `/uiforge/v1/set_element_style` | Update one element style (all v2.9.0 fields incl. `nine_slice_px`, `material_fx`, HSV, 8 sprites, 4 materials, `audio`, `accessibility`, `dry_run`, `allow_plugin_content`) |
| 10 | `POST` | `/uiforge/v1/add_fx_layer` | Add or update a stackable FX animation, `CustomMotionRecipe`, or adaptive Overlay/Aura layer (max 16 per element) |
| 11 | `POST` | `/uiforge/v1/remove_fx_layer` | Remove a named FX layer from an element |
| 12 | `POST` | `/uiforge/v1/clear_fx_layers` | Remove all FX layers from an element |
| 13 | `POST` | `/uiforge/v1/apply_quick_preset` | Apply a built-in quick animation/material preset (or `"None"` to reset) |
| 14 | `POST` | `/uiforge/v1/set_global_settings` | Update theme-wide animation, juice, sprite preference, 9-slice defaults, `GenrePack`, and fallback materials |
| 15 | `POST` | `/uiforge/v1/save_theme` | Save the modified theme `.uasset` package to disk |
| 16 | `POST` | `/uiforge/v1/batch` | Validate and apply or dry-run stage (`dry_run: true`) up to 256 ops in one `FScopedTransaction` |
| 17 | `POST` | `/uiforge/v1/commit_batch` | Commit the currently staged dry-run batch atomically |
| 18 | `POST` | `/uiforge/v1/rollback_batch` | Discard the currently staged dry-run batch without modifying assets |
| 19 | `GET` | `/uiforge/v1/presets/motion` | Return built-in + custom motion recipes and queued `pending_requests` |
| 20 | `POST` | `/uiforge/v1/presets/motion` | Validate and upsert custom motion recipes (`cycle_sec` + `terms`) into `Saved/UIForgeStudio/CustomMotionPresets.json` (optional `request_id`) |
| 21 | `POST` | `/uiforge/v1/presets/motion/request` | Queue a custom motion preset request (`prompt`, `count`, optional `element_name` & `theme_path`) |
| 22 | `GET` | `/uiforge/v1/presets/overlay` | Return built-in 11 + custom overlay/aura presets and queued `pending_requests` |
| 23 | `POST` | `/uiforge/v1/presets/overlay` | Validate and upsert custom overlay presets into `Saved/UIForgeStudio/CustomOverlayPresets.json` (optional `request_id`) |
| 24 | `POST` | `/uiforge/v1/presets/overlay/request` | Queue a custom overlay/aura preset request (`prompt`, `count`, optional `element_name` & `theme_path`) |
| 25 | `GET` | `/uiforge/v1/projects` | List UI project folders under `/Game/UI/` with screens, default themes, and variant names |
| 26 | `POST` | `/uiforge/v1/add_widget` | Construct a UMG widget inside a mutable `/Game/...` `WBP_*` (optional `parent_name`, `padding`), optionally seed/style a theme, and auto-refresh Studio |
| 27 | `POST` | `/uiforge/v1/remove_widget` | Remove a widget (and descendants) from a mutable `/Game/...` `WBP_*`, optionally clean theme entries, and auto-refresh Studio |
| 28 | `POST` | `/uiforge/v1/inspect_widget_tree` | Inspect full `WidgetTree` hierarchy (names, classes, slots, layout, children) of a WidgetBlueprint |
| 29 | `POST` | `/uiforge/v1/duplicate_widget` | Duplicate a widget (and descendants) inside a mutable `/Game/...` `WBP_*` with optional offset, rename, and theme style copy |
| 30 | `POST` | `/uiforge/v1/rename_widget` | Rename a widget inside a mutable `/Game/...` `WBP_*` and migrate matching theme style keys |
| 31 | `POST` | `/uiforge/v1/reparent_widget` | Move a widget under `new_parent_name` inside a mutable `/Game/...` `WBP_*` with optional slot overrides |
| 32 | `POST` | `/uiforge/v1/save_widget` | Compile and save a mutable `/Game/...` WidgetBlueprint package to disk |
| 33 | `POST` | `/uiforge/v1/remove_element_style` | Remove an element style entry from a theme DataAsset (optional `prune_empty_groups`, `dry_run`, `allow_plugin_content`) |
| 34 | `POST` | `/uiforge/v1/apply_overlay_preset` | Apply a built-in or custom adaptive overlay/aura preset as an FX layer on an element |
| 35 | `POST` | `/uiforge/v1/apply_custom_motion_preset` | Apply a custom agent motion recipe preset as an FX layer on an element |
| 36 | `POST` | `/uiforge/v1/presets/motion/delete` | Delete a custom motion recipe preset by `preset_id` |
| 37 | `POST` | `/uiforge/v1/presets/overlay/delete` | Delete a custom overlay/aura preset by `preset_id` |
| 38 | `POST` | `/uiforge/v1/audit/checklist` | Run the automated Pro UI Checklist audit on a WidgetBlueprint (and optional theme) |
| 39 | `POST` | `/uiforge/v1/audit/contrast` | Audit text-to-background WCAG contrast ratios across a WidgetBlueprint (and optional theme) |
| 40 | `POST` | `/uiforge/v1/audit/auto_fix_contrast` | Automatically adjust failing text colors in a theme to meet `min_ratio` WCAG contrast |
| 41 | `POST` | `/uiforge/v1/audit/binding` | Report missing, orphaned, or mismatched widget-to-theme element bindings |
| 42 | `POST` | `/uiforge/v1/wrap_safe_zone` | Wrap the root canvas of a mutable `/Game/...` WidgetBlueprint in a `USafeZone` |
| 43 | `POST` | `/uiforge/v1/projects/create` | Create a new UI project folder under `/Game/UI/<project_name>/` (optional `template_id`) |
| 44 | `POST` | `/uiforge/v1/projects/duplicate_variant` | Duplicate a project theme into a seasonal/event variant pack under `/Game/UI/<project_name>/Variants/` |
| 45 | `GET` | `/uiforge/v1/presets` | Legacy/convenience combined listing of paginated `MD_UI` materials and built-in quick presets |

---

## 4. MCP Tools (`MCP/uiforge_mcp_server.py`) & Request Watcher

### Registered MCP Tools (48 Tools -- 1:1 Coverage of All 45 HTTP Routes + 3 Queue Helpers)
- **Discovery & Asset Browsing (7)**: `uiforge_ping`, `uiforge_catalog`, `uiforge_list_themes`, `uiforge_list_materials`, `uiforge_list_textures`, `uiforge_list_presets`, `uiforge_pending_batch`
- **Theme Reading & Editing (9)**: `uiforge_inspect_theme`, `uiforge_scan_widget`, `uiforge_set_element_style`, `uiforge_set_global_settings`, `uiforge_save_theme`, `uiforge_remove_element_style`, `uiforge_batch`, `uiforge_commit_batch`, `uiforge_rollback_batch`
- **WidgetTree CRUD (7)**: `uiforge_inspect_widget_tree`, `uiforge_add_widget`, `uiforge_remove_widget`, `uiforge_duplicate_widget`, `uiforge_rename_widget`, `uiforge_reparent_widget`, `uiforge_save_widget`
- **Stackable FX & Presets (6)**: `uiforge_add_fx_layer`, `uiforge_remove_fx_layer`, `uiforge_clear_fx_layers`, `uiforge_apply_quick_preset`, `uiforge_apply_overlay_preset`, `uiforge_apply_custom_motion_preset`
- **Motion & Overlay Queues (11)**:
  - `uiforge_get_motion_presets()` / `uiforge_add_motion_presets(presets, request_id="")` / `uiforge_request_motion_presets(...)` / `uiforge_delete_motion_preset(preset_id)` / `uiforge_get_pending_motion_requests()`
  - `uiforge_get_overlay_presets()` / `uiforge_add_overlay_presets(presets, request_id="")` / `uiforge_request_overlay_presets(...)` / `uiforge_delete_overlay_preset(preset_id)` / `uiforge_get_pending_overlay_requests()`
  - `uiforge_get_pending_requests()` -- fetches both `motion_requests` and `overlay_requests` in a single call
- **Audits & SafeZone (5)**: `uiforge_audit_checklist`, `uiforge_audit_contrast`, `uiforge_auto_fix_contrast`, `uiforge_audit_binding`, `uiforge_wrap_safe_zone`
- **Projects & Variants (3)**: `uiforge_list_projects`, `uiforge_create_project`, `uiforge_duplicate_project_variant`

### Optional Background Request Watcher (`MCP/uiforge_motion_watcher.py`)
Zero-dependency loopback watcher that polls both `/uiforge/v1/presets/motion` and `/uiforge/v1/presets/overlay` for queued **"Add to Agent Queue"** requests:

```bash
# Block until at least one pending motion or overlay request arrives, print JSON, and exit 0:
python MCP/uiforge_motion_watcher.py --once

# Continuous stream mode (prints JSON lines whenever new requests arrive):
python MCP/uiforge_motion_watcher.py --host 127.0.0.1 --port 19880 --interval 2.0
```

---

## 5. Recommended Agent Workflow

1. **Verify connection**
   - Call `uiforge_ping()` -> confirm `"ok": true`, `"version": "2.9.0"`, `"engine": "5.x"`, and `"agent_connected": true`.
2. **Check pending user requests (optional)**
   - Call `uiforge_get_pending_requests()` -> inspect `motion_requests` and `overlay_requests`, then fulfill them via `uiforge_add_motion_presets(presets, request_id=...)` and/or `uiforge_add_overlay_presets(presets, request_id=...)`.
3. **Discover available UI themes, materials & sprites**
   - Call `uiforge_list_themes()`, `uiforge_list_materials()`, and `uiforge_list_textures()`.
4. **Inspect before editing**
   - Call `uiforge_inspect_widget_tree(widget_path=...)` and `uiforge_inspect_theme(theme_path=...)`.
5. **Apply live edits (single call or atomic dry-run batch)**
   - Call `uiforge_set_element_style(...)`, `uiforge_add_fx_layer(...)`, or `uiforge_batch(..., dry_run=True)` -> inspect `uiforge_pending_batch()` -> `uiforge_commit_batch()`.
6. **Audit quality & accessibility (optional)**
   - Call `uiforge_audit_checklist(...)`, `uiforge_audit_contrast(...)` (or `uiforge_auto_fix_contrast(...)`), and `uiforge_audit_binding(...)`.
7. **Persist changes**
   - Call `uiforge_save_theme(theme_path=...)` and/or `uiforge_save_widget(widget_path=...)`.

---

## 6. Element Style Schema & Material Parameter Contract (`MD_UI`)

### Layout, Position & Transform
- `bVisible` (`bool`), `bLocked` (`bool`)
- `bOverrideAnchor` (`bool`) + `AnchorPreset` (`"TopLeft"`, `"TopCenter"`, `"TopRight"`, `"CenterLeft"`, `"Center"`, `"CenterRight"`, `"BottomLeft"`, `"BottomCenter"`, `"BottomRight"`, `"StretchFill"`)
- `PositionOffset` (`{x, y}`, `-4000..4000`)
- `SizeOverride` (`{x, y}`, `0..4096`; `0` keeps base layout size)
- `Scale2D` (`{x, y}`, `0.1..4.0`)
- `RotationAngle` (`float`, `-360..360` degrees)
- `bOverrideZOrder` (`bool`) + `ZOrder` (`int`, `-100..1000`)
- `bAllowOverhang` (`bool`)

### Text Typography & `Comic Pop` (`TEXT EDITOR`)
- `FontObject` (`UFont` asset path or `""`/`null` to clear; Studio provides **`+ Import TTF`** into `/Game/UIForgeAssets/Fonts/`)
- `TypefaceName` (`string`, optional typeface inside `FontObject`; empty string clears to `NAME_None`)
- `FontMaterial` (`MD_UI` `UMaterialInterface` path or `""`/`null` to clear; e.g., `/UIForgeStudio/Materials/M_UIF_TextGradient_Gold.M_UIF_TextGradient_Gold`)
- `bOverrideTextShadow` (`bool`) + `ShadowOffset` (`{x, y}`, `-32..32` px) + `ShadowColor` (`{r, g, b, a}`)
- One-click **`Comic Pop`** preset in Studio applies a 3px dark outline + `(0, 3)` drop shadow + `M_UIF_TextGradient_Gold`.

### Adaptive Overlay & Aura FX Contract (`FUIForgeFXLayer` & `M_UIF_*`)
All 11 shaders under `/UIForgeStudio/Materials/Overlays/` share the same aspect-corrected contract driven automatically by `UUIForgeController`:

| Layer Field / Preset JSON Key | Shader Parameter | Type | Range | Notes |
| :--- | :--- | :--- | :--- | :--- |
| `OverlayColor` / `color` | `Color`, `TintColor` | Vector | RGBA (`RGB 0..10`, `A 0..1`) | Primary emissive color |
| `Speed` / `speed` | `Speed` | Scalar | `0.0 .. 8.0` | Multiplied by `GlobalAnimSpeed * AnimSpeedMultiplier` |
| `Intensity` / `intensity` | `Intensity` | Scalar | `0.0 .. 5.0` | Emissive glow strength |
| `Opacity` / `opacity` | `Opacity` | Scalar | `0.0 .. 1.0` | Overall alpha multiplier |
| `OverlayScale` / `scale` | `Scale` | Scalar | `0.05 .. 16.0` (`0.1..8.0` in presets) | Pattern / ray / particle density scale |
| `OverlayFeather` / `feather` | `Feather` | Scalar | `0.0 .. 1.0` | Edge falloff softness |
| `OverlayCornerRadius` / `corner_radius` | `CornerRadius` | Scalar | `0.0 .. 0.5` | **Aspect-corrected rounded-rectangle cutout SDF** (`0.0` = sharp rectangle bypass; `0.5` = pill/circle cutout) |
| `OverlayPadding` / `padding` | *(Layout + `AspectRatio`)* | `Vector2D` | **`-256.0 .. +512.0` px** | **Negative shrinks inward** to hug transparent PNG borders; **positive expands outward** for halos/rays. Final overlay box is clamped to `>= 4.0 px` and kept centered on the widget |

### Core Procedural UI Material Parameters (`MD_UI`)
All procedural UI materials **must** use `MaterialDomain == MD_UI` (validated by `UUIForgeThemeDataAsset::IsValidUIMaterial`).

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

## 7. Example Tool Calls

### Add a Widget to a Mutable `/Game/...` Screen (`uiforge_add_widget`)
```json
{
  "tool": "uiforge_add_widget",
  "arguments": {
    "widget_path": "/Game/UI/MyGame/WBP_HUD",
    "widget_type": "Button",
    "name": "Btn_StartMatch",
    "parent_name": "RootCanvas",
    "x": 640,
    "y": 760,
    "width": 320,
    "height": 64,
    "z_order": 10,
    "anchor": "TopLeft",
    "text": "START MATCH",
    "font_size": 20,
    "theme_path": "/Game/UI/MyGame/DA_HUD_Theme",
    "style": { "bOverrideJuice": true, "HoverScale": 1.06 }
  }
}
```

### Add an Inset Rounded-Pill Sheen Overlay on a Sprite Button
```json
{
  "tool": "uiforge_add_fx_layer",
  "arguments": {
    "theme_path": "/Game/UI/MyGame/DA_HUD_Theme",
    "group_name": "02. Buttons",
    "element_name": "Btn_StartMatch",
    "layer": {
      "LayerName": "PillGlossSweep",
      "bEnabled": true,
      "LayerType": "MaterialOverlay",
      "Material": "/UIForgeStudio/Materials/Overlays/M_UIF_DiagonalSweep.M_UIF_DiagonalSweep",
      "BlendMode": "Additive",
      "Opacity": 0.78,
      "Speed": 1.0,
      "Intensity": 1.2,
      "ZOffset": 1,
      "bIsOverlayEffect": true,
      "OverlayPadding": { "x": -10.0, "y": -10.0 },
      "OverlayScale": 1.0,
      "OverlayFeather": 0.35,
      "OverlayCornerRadius": 0.45,
      "OverlayColor": { "r": 0.55, "g": 0.92, "b": 1.0, "a": 1.0 }
    }
  }
}
```

### Upsert Custom Agent Motion Presets (`uiforge_add_motion_presets`)
```json
{
  "tool": "uiforge_add_motion_presets",
  "arguments": {
    "request_id": "motion_req_1",
    "presets": [
      {
        "preset_id": "FlagInWind",
        "display_name": "Flag in Wind",
        "description": "Gentle cloth wave sway for banners",
        "prompt": "flag in wind idle banner animation",
        "cycle_sec": 2.4,
        "terms": [
          { "channel": "TranslateY", "wave": "Sin", "freq": 1.0, "amp": 3.5, "phase": 0.0, "decay": 0.0 },
          { "channel": "RotateDeg", "wave": "Sin", "freq": 0.5, "amp": 2.2, "phase": 0.4, "decay": 0.0 }
        ]
      }
    ]
  }
}
```

### Upsert Custom Agent Overlay Presets (`uiforge_add_overlay_presets`)
```json
{
  "tool": "uiforge_add_overlay_presets",
  "arguments": {
    "request_id": "overlay_req_1",
    "presets": [
      {
        "preset_id": "PillCyberHex",
        "display_name": "Pill Cyber Hex",
        "description": "Tightly inset rounded-pill cyan hex pulse for translucent PNG badges",
        "prompt": "rounded cyber hex shield hugging transparent icon",
        "material_path": "/UIForgeStudio/Materials/Overlays/M_UIF_HexGridPulse.M_UIF_HexGridPulse",
        "color": { "r": 0.12, "g": 0.92, "b": 1.0, "a": 1.0 },
        "padding": { "x": -12.0, "y": -12.0 },
        "speed": 1.1,
        "intensity": 1.2,
        "opacity": 0.82,
        "scale": 1.25,
        "feather": 0.32,
        "corner_radius": 0.28,
        "z_offset": 1
      }
    ]
  }
}
```
