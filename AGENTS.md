# UI Forge Studio -- Agent & Contributor Guide (`v2.9.0`)

UI Forge Studio is a standalone **Unreal Engine 5.5-5.9 (Windows / Win64 only)** UMG theming, live 3-pane editing, procedural UI motion FX, accessibility auditing, and AI-bridge plugin.

> **Platform Support:** **Windows (Win64) only -- macOS and Linux are not currently supported.**

## Module Architecture

| Module | Type | Responsibility |
| --- | --- | --- |
| `UIForgeStudio` | Runtime | `UUIForgeThemeDataAsset`, `UUIForgeController`, `UUIForgeBlueprintLibrary`, `FUIForgeElementStyle`, `FUIFProceduralFXParams`, `FUIForgeFXLayer`, pixel 9-slice math, HSV color adjustments, audio/focus/double-tap hooks, pseudo-loc (`+40%`), and Brettel/Vienot colorblind simulation. |
| `UIForgeStudioEditor` | Editor | Live 3-pane split Slate workspace (`SUIForgeThemePreviewTab`), context-sensitive Inspector, UI Project Folders & variant packs, interactive canvas overlay with movable X/Y guidelines (`SUIForgeCanvasOverlay`), Pro UI Checklist & `USafeZone` helpers, and loopback-only AI Bridge (`UUIForgeMCPEditorSubsystem`). |

### Hard Decoupling Invariants
- **Zero `/Game/` hard asset dependencies** in the Runtime module or shipped plugin content (project assets are discovered dynamically via AssetRegistry only when requested).
- **Zero `CommonUI` / `MVVM` hard plugin dependencies**.
- **Zero game-specific screens or assets** shipped inside the plugin (optional future Companion Asset Packs remain separate).
- **Runtime (`UIForgeStudio`) is 100% decoupled from Editor (`UIForgeStudioEditor`)**.

### Shipped Plugin Content (Verified Disk Counts)
**311 total files under `Content/`** (`310` `.uasset` + `1` `.umap` `L_UIF_Showcase.umap`):

| Folder | Files | Breakdown |
| --- | --- | --- |
| `Content/Audio/` | **9** | `9` CC0 `USoundWave` `.uasset`s — `MUS_UIF_Sanctuary_Loop` + `8` one-shot UI SFX (`Hover`, `Click`, `Confirm`, `Toggle`, `Slider_Notch`, `Locked`, `Tooltip_Open`, `Box_Open`) |
| `Content/Demo/` | **41** | `40` `.uasset` + `1` `.umap` (`L_UIF_Showcase.umap`) — `WBP_UIF_Showcase`, `11` starter themes (incl. `DarkFantasy_{Flame,Frost,Void}`), and the built-in 28-asset read-only `DarkFantasyShowcase` Sample Project (`7` screens, `7` default themes, `Variants/{WinterFrost,VoidArcane}`) |
| `Content/Materials/` | **98** | `72` direct (incl. `M_UIF_TextGradient_Gold`) + `15` `Functions/` + `11` `Overlays/` |
| `Content/Templates/` | **16** | `4` DarkFantasyKit pure-`UUserWidget` `WBP_UIF_Template_*` + `12` themes (`Flame` default, `_Frost`, `_Void`) |
| `Content/Textures/` | **147** | `Badges`: `2`, `Buttons`: `51`, `Cards`: `14`, `DarkFantasyKit`: `37`, `SlotsAndBars`: `7`, `TalentTooltip`: `24`, `TopMenuTabs`: `12` |

---

## Local HTTP / MCP Bridge (`/uiforge/v1/*` -- 45 Routes)

The editor subsystem listens on **loopback only** (`127.0.0.1`, default port `19880`) and rejects non-loopback or cross-origin (`Origin` header) requests.

- **Opt-In Bridge (`bEnableMCPBridge = false` by default):** Installing or enabling the plugin does **not** silently open port `19880`. Turn it on explicitly under **Edit -> Project Settings -> Plugins -> UI Forge Studio**.
- **Read-Only Demo Guard:** Mutating `/UIForgeStudio/` plugin demo themes requires explicit `"allow_plugin_content": true` (default `false`). All Widget CRUD routes and `wrap_safe_zone` operate **strictly on mutable `/Game/` Widget Blueprints**.
- **Override State Counts:** Every element style supports **8 sprite states** (5x2 button workflow: `IdleSprite`, `HoveredSprite`, `PressedSprite`, `DisabledSprite`, `ActiveSprite`, `ActiveHoveredSprite`, `ActivePressedSprite`, `ActiveDisabledSprite`) and **4 material states** (`IdleMaterial`, `HoveredMaterial`, `PressedMaterial`, `ActiveMaterial`).
- **Native Interactive Input Skinning:** `UUIForgeController` auto-discovers and skins `UCheckBox` (`IdleSprite`=Unchecked, `ActiveSprite`=Checked, `DisabledSprite`=Undetermined), `USlider` (full 3-layer click-through `Track` -> `Fill` -> `Runner Thumb` stack at the same `ZOrder` when `bEnableSliderActiveFill` or `SliderTravelStart`/`SliderTravelEnd` is set, with 100% bounding-box track fill, 1:1 mouse drag mapping clamped to `[SliderTravelStart, SlotW - SliderTravelEnd]`, `SliderFillColor`, `SliderFillHeight` [0=Auto, 1..64], `SliderFillInset` [-1=Auto, 0..256], `SliderFillOffsetY` [-64..64], `SliderFillCornerRadius` [0..32], `SliderThumbScale` [0.25..3.0], and live `LinkedValueTextElement` readout formatted with `SliderValueFormat`), and `UEditableTextBox` (`IdleSprite`/`HoveredSprite`/`ActiveSprite`/`DisabledSprite`=9-slice Normal/Hover/Focused/ReadOnly BG, auto 9-slice inner-well padding + `InputTextPadding` [-1=Auto], auto font sizing on resize, full `TEXT EDITOR` card, and `FontObject`/`TypefaceName`/`FontMaterial`/`FontSize`/`TextColor`) while preserving native UMG events (`OnCheckStateChanged`, `OnValueChanged`, `OnTextChanged`/`OnTextCommitted`).
- **Screen Audio & One-Shot UI SFX:** `UUIForgeThemeDataAsset` stores screen background music/jingles (`ScreenMusic`, `bLoopScreenMusic`, `ScreenMusicVolume`, `ScreenMusicFadeSec`), open/close one-shots (`ScreenOpenSound`, `ScreenCloseSound`), and Theme defaults (`DefaultHoverSound`, `DefaultClickSound`, `DefaultToggleSound`, `DefaultSliderTickSound`, `DefaultLockedSound`, `UIAudioVolume`, `UIAudioPitchJitter`), while every interactive control (`UButton`, `UCheckBox`, `USlider`, `UEditableTextBox`) supports per-element one-shot overrides with live `TEST`-mode auditioning and the **`ASSETS` -> `Audio`** starter library (`/UIForgeStudio/Audio/`).

**Quick-Start Health Check:**
```bash
curl http://127.0.0.1:19880/uiforge/v1/ping
```

**Golden Loop for AI Agents:**
1. `GET /uiforge/v1/ping` -> `GET /uiforge/v1/catalog` (discover routes, shaders, and presets).
2. `POST /uiforge/v1/inspect_theme` and/or `POST /uiforge/v1/inspect_widget_tree` (read current state before mutating).
3. `POST /uiforge/v1/batch` with `dry_run: true` -> review via `GET /uiforge/v1/pending_batch` -> `POST /uiforge/v1/commit_batch` -> `POST /uiforge/v1/save_theme`.

**Error Contract (HTTP Status Codes):**
- `400` -- Invalid JSON, missing/invalid field, read-only `/UIForgeStudio/` target without `"allow_plugin_content": true`, or rejected asset path / op validation error.
- `403` -- Rejected non-loopback request or cross-origin `Origin` header.
- `404` -- `theme_path` or `widget_path` not found.
- `500` -- Failed to save package or persist `CustomMotionPresets.json` / `CustomOverlayPresets.json`.

*(Note: staging a new `dry_run: true` batch replaces any previously staged pending batch; call `commit_batch` or `rollback_batch` explicitly when finished.)*

| # | Method | Route | Summary |
| --- | --- | --- | --- |
| 1 | `GET` | `/uiforge/v1/ping` | Health check, plugin version (`2.9.0`), live dynamic engine version (`ENGINE_MAJOR.ENGINE_MINOR`), bound port, `agent_connected` heartbeat, and pending batch status. |
| 2 | `GET` | `/uiforge/v1/catalog` | Compact discovery schema, cached plugin asset counts, routes, quick/FX presets, and sample `MD_UI` material paths. |
| 3 | `GET` | `/uiforge/v1/themes` | List `UUIForgeThemeDataAsset` assets in `/UIForgeStudio` and `/Game`. |
| 4 | `GET` | `/uiforge/v1/materials` | Paginated (`limit`, `offset`, `scope`, `search`) list of valid `MD_UI` `MaterialInterface` assets. |
| 5 | `GET` | `/uiforge/v1/textures` | Paginated (`limit`, `offset`, `scope`, `search`) list of `UTexture2D` UI sprite assets. |
| 6 | `GET` | `/uiforge/v1/pending_batch` | Inspect the currently staged dry-run batch (`batch_id`, `theme_path`, `transaction_name`, `ops`, `diff`). |
| 7 | `POST` | `/uiforge/v1/inspect_theme` | Return global theme settings, screen groups, and full per-element styles. |
| 8 | `POST` | `/uiforge/v1/scan_widget` | Discover visual UMG widgets in a `WBP_*` and optionally seed them into a theme (respects `allow_plugin_content`). |
| 9 | `POST` | `/uiforge/v1/set_element_style` | Update one element style (`bClickThrough`, `FollowButtonElement`, `nine_slice_px`, `material_fx`, `HueShift`/`Saturation`/`Brightness`, `TextJustification`, `bLocked`, 8 sprites, 4 materials, `audio`, `accessibility`, `bOverrideAutoWrapText`, `bAutoWrapText`, `bAutoShrinkText`, `FontObject`, `TypefaceName`, `FontMaterial`, `bOverrideTextShadow`, `ShadowOffset`, `ShadowColor`, `FXLayers`). Supports `dry_run` and `allow_plugin_content`. |
| 10 | `POST` | `/uiforge/v1/add_fx_layer` | Add or update a named stackable FX or adaptive overlay layer on an element (max `16`; supports negative inward `OverlayPadding` in `-256..512` px and `OverlayCornerRadius` in `0.0..0.5`). Supports `dry_run` and `allow_plugin_content`. |
| 11 | `POST` | `/uiforge/v1/remove_fx_layer` | Remove a named FX layer from an element. Supports `dry_run` and `allow_plugin_content`. |
| 12 | `POST` | `/uiforge/v1/clear_fx_layers` | Remove all FX layers from an element. Supports `dry_run` and `allow_plugin_content`. |
| 13 | `POST` | `/uiforge/v1/apply_quick_preset` | Apply a named quick animation/material preset (or `None` to reset). Supports `dry_run` and `allow_plugin_content`. |
| 14 | `POST` | `/uiforge/v1/set_global_settings` | Update theme-wide animation, juice, sprite preference, 9-slice default, `GenrePack`, and fallback materials. Supports `dry_run` and `allow_plugin_content`. |
| 15 | `POST` | `/uiforge/v1/save_theme` | Save the modified theme `UPackage` to disk (respects `allow_plugin_content`). |
| 16 | `POST` | `/uiforge/v1/batch` | Validate and apply -- or stage with `dry_run: true` -- up to `256` ops in a single `FScopedTransaction` (respects `allow_plugin_content`). |
| 17 | `POST` | `/uiforge/v1/commit_batch` | Atomically commit the currently staged dry-run batch (respects `allow_plugin_content`). |
| 18 | `POST` | `/uiforge/v1/rollback_batch` | Discard the staged dry-run batch without modifying assets. |
| 19 | `GET` | `/uiforge/v1/presets/motion` | List built-in and custom registered motion presets plus queued `pending_requests`. |
| 20 | `POST` | `/uiforge/v1/presets/motion` | Validate and upsert custom motion recipe(s) (`cycle_sec` + `terms`) into `Saved/UIForgeStudio/CustomMotionPresets.json` (optional `request_id`). |
| 21 | `POST` | `/uiforge/v1/presets/motion/request` | Queue an **"Add to Agent Queue"** motion preset request (`prompt`, `count`, optional `element_name` & `theme_path`) for agent-initiated fulfillment. |
| 22 | `GET` | `/uiforge/v1/presets/overlay` | List built-in 11 procedural + custom agent overlay/aura presets and queued `pending_requests`. |
| 23 | `POST` | `/uiforge/v1/presets/overlay` | Validate and upsert custom overlay/aura preset(s) into `Saved/UIForgeStudio/CustomOverlayPresets.json` (optional `request_id`). |
| 24 | `POST` | `/uiforge/v1/presets/overlay/request` | Queue an **"Add to Agent Queue"** overlay/aura preset request (`prompt`, `count`, optional `element_name` & `theme_path`). |
| 25 | `GET` | `/uiforge/v1/projects` | List discovered UI project folders under `/Game/UI/`, grouped themes, and seasonal/event variant packs. |
| 26 | `POST` | `/uiforge/v1/add_widget` | Construct a UMG widget inside a mutable `/Game/...` `WBP_*` (optional `parent_name`, `padding`), optionally seed/style a theme, and auto-refresh Studio. |
| 27 | `POST` | `/uiforge/v1/remove_widget` | Remove a widget (and descendants) from a mutable `/Game/...` `WBP_*`, optionally clean theme entries, and auto-refresh Studio. |
| 28 | `POST` | `/uiforge/v1/inspect_widget_tree` | Inspect full `WidgetTree` hierarchy (names, classes, slots, layout, children) of a WidgetBlueprint. |
| 29 | `POST` | `/uiforge/v1/duplicate_widget` | Duplicate a widget (and descendants) inside a mutable `/Game/...` `WBP_*` (`offset_x`, `offset_y`, optional `new_name`, `copy_theme_style`); returns `"element_name"` (and optional `"label_element_name"` for buttons). |
| 30 | `POST` | `/uiforge/v1/rename_widget` | Rename a widget inside a mutable `/Game/...` `WBP_*` and migrate matching theme style keys. |
| 31 | `POST` | `/uiforge/v1/reparent_widget` | Move a widget under `new_parent_name` inside a mutable `/Game/...` `WBP_*` with optional `anchor`, `x`, `y`, `width`, `height`, `z_order`, `padding`. |
| 32 | `POST` | `/uiforge/v1/save_widget` | Compile and save a mutable `/Game/...` WidgetBlueprint package to disk. |
| 33 | `POST` | `/uiforge/v1/remove_element_style` | Remove an element style entry from a theme DataAsset (optional `prune_empty_groups`, `dry_run`, `allow_plugin_content`). |
| 34 | `POST` | `/uiforge/v1/apply_overlay_preset` | Apply a built-in or custom adaptive overlay/aura preset as an FX layer on an element. |
| 35 | `POST` | `/uiforge/v1/apply_custom_motion_preset` | Apply a custom agent motion recipe preset as an FX layer on an element. |
| 36 | `POST` | `/uiforge/v1/presets/motion/delete` | Delete a custom motion recipe preset by `preset_id` from `Saved/UIForgeStudio/CustomMotionPresets.json`. |
| 37 | `POST` | `/uiforge/v1/presets/overlay/delete` | Delete a custom overlay/aura preset by `preset_id` from `Saved/UIForgeStudio/CustomOverlayPresets.json`. |
| 38 | `POST` | `/uiforge/v1/audit/checklist` | Run the automated Pro UI Checklist audit on a WidgetBlueprint (and optional theme). |
| 39 | `POST` | `/uiforge/v1/audit/contrast` | Audit text-to-background WCAG contrast ratios across a WidgetBlueprint (and optional theme). |
| 40 | `POST` | `/uiforge/v1/audit/auto_fix_contrast` | Automatically adjust failing text colors in a theme to satisfy `min_ratio` WCAG contrast. |
| 41 | `POST` | `/uiforge/v1/audit/binding` | Report missing, orphaned, or mismatched widget-to-theme element bindings. |
| 42 | `POST` | `/uiforge/v1/wrap_safe_zone` | Wrap the root canvas of a mutable `/Game/...` WidgetBlueprint in a `USafeZone`. |
| 43 | `POST` | `/uiforge/v1/projects/create` | Create a new UI project folder under `/Game/UI/<project_name>/` (optional `template_id`). |
| 44 | `POST` | `/uiforge/v1/projects/duplicate_variant` | Duplicate a project theme into a seasonal/event variant pack under `/Game/UI/<project_name>/Variants/`. |
| 45 | `GET` | `/uiforge/v1/presets` | Legacy/convenience combined listing of paginated `MD_UI` materials and built-in quick presets. |

### Offline `Instant Generate` vs. Agent-Initiated Live MCP
- **`Instant Generate` (100% Offline):** Built-in procedural generator inside Unreal (**18** UI motion archetypes + **11** adaptive overlay shaders x **16** curated color palettes + smart inward/outward padding & `CornerRadius`, zero AI/API/network required).
- **`Add to Agent Queue` & Live MCP (`127.0.0.1:19880` -- Agent-Initiated):** Designers can queue requests across any number of widgets/screens in one go (each queued item records `element_name` and `theme_path`), then prompt their connected AI client (Claude Code, Cursor, Antigravity via `MCP/uiforge_mcp_server.py`) with *"Fulfill my UI Forge Studio queue"*. Clicking inside Unreal does **not** auto-wake an idle chat without a user prompt or external watcher. All live edits support dry-run batches and single `FScopedTransaction` (`Ctrl+Z`) Undo.

### MCP Server Tools (`MCP/uiforge_mcp_server.py` -- 48 Tools / 45 HTTP Routes)
Zero-dependency Python 3.10+ stdio MCP server (via `FastMCP` or stdlib JSON-RPC 2.0 fallback, bypassing host proxy env vars via `ProxyHandler({})` with a `4 MiB` `MAX_RESPONSE_BYTES` cap):
- **Discovery & Inspection (7):** `uiforge_ping`, `uiforge_catalog`, `uiforge_list_themes`, `uiforge_list_materials`, `uiforge_list_textures`, `uiforge_list_presets`, `uiforge_pending_batch`
- **Theme Reading & Editing (9):** `uiforge_inspect_theme`, `uiforge_scan_widget`, `uiforge_set_element_style`, `uiforge_set_global_settings`, `uiforge_save_theme`, `uiforge_remove_element_style`, `uiforge_batch`, `uiforge_commit_batch`, `uiforge_rollback_batch`
- **WidgetTree CRUD (7):** `uiforge_inspect_widget_tree`, `uiforge_add_widget`, `uiforge_remove_widget`, `uiforge_duplicate_widget`, `uiforge_rename_widget`, `uiforge_reparent_widget`, `uiforge_save_widget`
- **FX Layers & Presets (6):** `uiforge_add_fx_layer`, `uiforge_remove_fx_layer`, `uiforge_clear_fx_layers`, `uiforge_apply_quick_preset`, `uiforge_apply_overlay_preset`, `uiforge_apply_custom_motion_preset`
- **Motion & Overlay Queues (11):** `uiforge_get_motion_presets`, `uiforge_add_motion_presets`, `uiforge_request_motion_presets`, `uiforge_delete_motion_preset`, `uiforge_get_pending_motion_requests`, `uiforge_get_overlay_presets`, `uiforge_add_overlay_presets`, `uiforge_request_overlay_presets`, `uiforge_delete_overlay_preset`, `uiforge_get_pending_overlay_requests`, `uiforge_get_pending_requests`
- **Audits & SafeZone (5):** `uiforge_audit_checklist`, `uiforge_audit_contrast`, `uiforge_auto_fix_contrast`, `uiforge_audit_binding`, `uiforge_wrap_safe_zone`
- **Projects & Variants (3):** `uiforge_list_projects`, `uiforge_create_project`, `uiforge_duplicate_project_variant`

### Optional Dual-Queue Watcher (`MCP/uiforge_motion_watcher.py`)
A zero-dependency Python 3.10+ loopback helper that polls **both** `/uiforge/v1/presets/motion` and `/uiforge/v1/presets/overlay` pending queues when you want an external terminal process to watch for newly queued items:
```bash
python MCP/uiforge_motion_watcher.py --host 127.0.0.1 --port 19880 --interval 2.0
```

---

## JSON Schema Examples (`v2.9.0`)

### `POST /uiforge/v1/set_element_style`
Includes `allow_plugin_content`, `dry_run`, `nine_slice_px`, `material_fx`, `HueShift` / `Saturation` / `Brightness`, `TextJustification`, `bLocked`, 8 sprites, 4 materials, `bOverrideAutoWrapText`, `bAutoWrapText`, `bAutoShrinkText`, `audio`, `accessibility`, and `FXLayers`:

```json
{
  "theme_path": "/Game/UIForgeThemes/DA_MyTheme.DA_MyTheme",
  "group_name": "02. Buttons",
  "element_name": "Btn_Play",
  "dry_run": false,
  "allow_plugin_content": false,
  "style": {
    "bVisible": true,
    "bLocked": false,
    "HueShift": 15.0,
    "Saturation": 1.15,
    "Brightness": 1.05,
    "TintColor": { "r": 1.0, "g": 1.0, "b": 1.0, "a": 1.0 },
    "bOverrideJustification": true,
    "TextJustification": "Center",
    "bOverrideAutoWrapText": true,
    "bAutoWrapText": true,
    "bAutoShrinkText": true,
    "nine_slice_px": {
      "enabled": true,
      "left_px": 16,
      "top_px": 16,
      "right_px": 16,
      "bottom_px": 16,
      "border_scale": 1.0
    },
    "material_fx": {
      "enabled": true,
      "WaveAmplitude": 0.03,
      "LiquidSpeed": 1.25,
      "GlowIntensity": 1.6,
      "FrothDensity": 0.4,
      "BorderThickness": 2.0,
      "BevelRadius": 10.0,
      "TintColor": { "r": 0.13, "g": 0.83, "b": 0.93, "a": 1.0 }
    },
    "audio": {
      "HoveredSound": null,
      "PressedSound": "/Game/Audio/SFX_UI_Click.SFX_UI_Click",
      "LockedClickSound": null
    },
    "accessibility": {
      "bEnableFocusRing": true,
      "FocusRingColor": { "r": 0.13, "g": 0.83, "b": 0.93, "a": 1.0 },
      "bEnableDoubleTapGuard": true,
      "DoubleTapCooldownSec": 0.35,
      "bAutoWrapText": true,
      "bAutoShrinkText": true
    }
  }
}
```

#### Field Reference & Clamps
- `HueShift`: `float`, degrees `-180.0 .. +180.0` (default `0.0`).
- `Saturation`: `float`, multiplier `0.0 .. 2.0` (default `1.0`).
- `Brightness`: `float`, value multiplier `0.2 .. 2.0` (default `1.0`).
- `TextJustification`: `"Left"`, `"Center"`, or `"Right"` (paired with `bOverrideJustification: true`).
- `FontObject`: optional `UFont` asset path (or `""`/`null` to clear). Studio's `TEXT EDITOR` includes **`+ Import TTF`** to import `.ttf`/`.otf` files into `/Game/UIForgeAssets/Fonts/`.
- `TypefaceName`: optional typeface identifier string inside `FontObject` (empty string resets to `NAME_None`).
- `FontMaterial`: optional `MD_UI` `UMaterialInterface` path (or `""`/`null` to clear), e.g., `/UIForgeStudio/Materials/M_UIF_TextGradient_Gold.M_UIF_TextGradient_Gold` (1-click **`Gold`** button in Studio).
- `bOverrideTextShadow`: `bool` (enables Drop Shadow override; **`Comic Pop`** 1-click button sets 3px dark outline + `(0, 3)` drop shadow + `M_UIF_TextGradient_Gold`).
- `ShadowOffset`: `{x, y}` in **`-32.0 .. +32.0` px** (default `{0, 3}`).
- `ShadowColor`: `{r, g, b, a}` `FLinearColor` (default `{0.02, 0.03, 0.06, 0.92}`).
- `bLocked`: `bool` (pushes `Locked` / `LockAlpha = 1.0` when true).
- `nine_slice_px`: pixel insets (`left_px`, `top_px`, `right_px`, `bottom_px`, clamped `>= 0`) safely normalized to `0..0.49` UV margins against texture dimensions, plus optional `border_scale` (`0.05..2.0`, also accepted top-level as `NineSliceBorderScale` / `nine_slice_border_scale`) scaling rendered corner/border thickness cleanly on compact widgets.
- `OverlayPadding` (inside `FXLayers`): **`-256.0 .. +512.0` px** (**negative shrinks inward** to hug transparent PNG borders; positive expands outward; live overlay box clamped to **`>= 4px`**).
- `OverlayCornerRadius` (inside `FXLayers`): **`0.00 .. 0.50`** aspect-corrected rounded/pill cutout SDF (`0.0` = sharp rectangle bypass, `0.5` = pill/circle).

### `POST /uiforge/v1/presets/motion` (Upsert Custom Motion Recipe)
Exact schema uses `cycle_sec` and `terms: [{channel, wave, freq, amp, phase, decay}]` (plus optional `request_id` on upsert to clear a specific queued request):

```json
{
  "request_id": "motion_req_1",
  "presets": [
    {
      "preset_id": "FlagInWind",
      "display_name": "Flag in Wind",
      "description": "Gentle horizontal cloth ripple with subtle sway.",
      "prompt": "crisp flag in wind wave idle animation for banner ribbons",
      "cycle_sec": 2.4,
      "terms": [
        { "channel": "TranslateY", "wave": "Sin", "freq": 1.0, "amp": 3.5, "phase": 0.0, "decay": 0.0 },
        { "channel": "RotateDeg", "wave": "Sin", "freq": 0.5, "amp": 2.2, "phase": 0.4, "decay": 0.0 },
        { "channel": "ScaleX", "wave": "Sin", "freq": 1.0, "amp": 0.015, "phase": 1.2, "decay": 0.0 }
      ]
    }
  ]
}
```

### `POST /uiforge/v1/presets/motion/request`
Queue a motion preset request with `prompt` and `count` (plus optional `element_name` and `theme_path`):

```json
{
  "prompt": "Create a crisp Flag in Wind wave idle animation for banner ribbons.",
  "count": 3,
  "theme_path": "/Game/UIForgeThemes/DA_MyTheme.DA_MyTheme",
  "element_name": "Banner_EventTitle"
}
```

### `POST /uiforge/v1/add_fx_layer` (Adaptive Overlay with Negative Padding & `CornerRadius`)
```json
{
  "theme_path": "/Game/UIForgeThemes/DA_MyTheme.DA_MyTheme",
  "element_name": "Btn_Play",
  "dry_run": false,
  "allow_plugin_content": false,
  "layer": {
    "LayerName": "PillGlossSweep",
    "bEnabled": true,
    "LayerType": "MaterialOverlay",
    "Material": "/UIForgeStudio/Materials/Overlays/M_UIF_DiagonalSweep.M_UIF_DiagonalSweep",
    "Sprite": null,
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
```

### Safe Dry-Run Batch Workflow (`batch` -> `pending_batch` -> `commit_batch` / `rollback_batch`)
1. `POST /uiforge/v1/batch` with `"dry_run": true`, `"theme_path"`, `"transaction_name"`, and `"ops": [ ... ]`.
2. Inspect returned `batch_id`, `ops`, and `diff` (or call `GET /uiforge/v1/pending_batch`).
3. Call `POST /uiforge/v1/commit_batch` (atomic single `FScopedTransaction` with rollback on failure) or `POST /uiforge/v1/rollback_batch`.

---

## UE 5.5-5.9 Contribution Guidelines

- Use `TObjectPtr<>` + `UPROPERTY()` for all `UObject` members; trace Slate-held `UObject`s and `FSlateBrush` arrays in `FGCObject::AddReferencedObjects`.
- Wrap all editor asset mutations in `FScopedTransaction` and call `Modify()` / `MarkPackageDirty()` / `OnThemeChanged.Broadcast()`.
- Always validate numeric inputs with `FMath::IsFinite` and explicit clamping; ignore `ETextCommit::OnCleared` on Slate commit handlers.
- Use `FSlateColor` (never bare `FLinearColor`) on Slate color attributes, `TArray<FVector2f>` for `FSlateDrawElement::MakeLines`, and `WeakSelf.Pin()` in deferred Slate lambdas.
- Keep Editor typography `>= 9pt` and include `"Components/TextWidgetTypes.h"` wherever `UTextLayoutWidget` is accessed.
- Do not call `PlaySound2D` in non-game editor worlds, commandlets, or tearing-down worlds.
- Clear Slate container children (`ClearChildren()` / `SetContent(SNullWidget::NullWidget)`) before freeing `FSlateBrush` arrays.
- Verify plugin compiles cleanly with UnrealBuildTool for **Win64** Editor (`UE 5.5-5.9`, guarded via `ENGINE_MINOR_VERSION`) before opening a PR; keep PRs self-contained with zero `/Game/` references.
