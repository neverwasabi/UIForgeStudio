# UI Forge Studio — Agent & Contributor Guide (`v2.9.0`)

UI Forge Studio is a standalone **Unreal Engine 5.5+** UMG theming, live 3-pane editing, procedural UI motion FX, accessibility auditing, and AI-bridge plugin.

## Module Architecture

| Module | Type | Responsibility |
| --- | --- | --- |
| `UIForgeStudio` | Runtime | `UUIForgeThemeDataAsset`, `UUIForgeController`, `UUIForgeBlueprintLibrary`, `FUIForgeElementStyle`, `FUIFProceduralFXParams`, `FUIForgeFXLayer`, pixel 9-slice math, HSV color adjustments, audio/focus/double-tap hooks, pseudo-loc (`+40%`), and Brettel/Viénot colorblind simulation. |
| `UIForgeStudioEditor` | Editor | Live 3-pane split Slate workspace (`SUIForgeThemePreviewTab`), context-sensitive Inspector, UI Project Folders & variant packs, interactive canvas overlay with movable X/Y guidelines (`SUIForgeCanvasOverlay`), Pro UI Checklist & `USafeZone` helpers, and loopback-only AI Bridge (`UUIForgeMCPEditorSubsystem`). |

### Hard Decoupling Invariants
- **Zero `/Game/` hard asset dependencies** in the Runtime module (project assets are discovered dynamically via AssetRegistry only when requested).
- **Zero `CommonUI` / `MVVM` hard plugin dependencies**.
- **Runtime (`UIForgeStudio`) is 100% decoupled from Editor (`UIForgeStudioEditor`)**.

---

## Local HTTP / MCP Bridge (`/uiforge/v1/*` — 22 Routes)

The editor subsystem listens on **loopback only** (`127.0.0.1`, default port `19880`) and rejects non-loopback or cross-origin (`Origin` header) requests.

**Quick-Start Health Check:**
```bash
curl http://127.0.0.1:19880/uiforge/v1/ping
```

**Golden Loop for AI Agents:**
1. `GET /uiforge/v1/ping` → `GET /uiforge/v1/catalog` (discover routes, shaders, and presets).
2. `POST /uiforge/v1/inspect_theme` (read current state before mutating).
3. `POST /uiforge/v1/batch` with `dry_run: true` → review `diff` → `POST /uiforge/v1/commit_batch` → `POST /uiforge/v1/save_theme`.

**Error Contract (HTTP Status Codes):**
- `400` — Invalid JSON, missing/invalid field, or rejected asset path / op validation error.
- `403` — Rejected non-loopback request or cross-origin `Origin` header.
- `404` — `theme_path` or `widget_path` not found.
- `500` — Failed to save package or persist `CustomMotionPresets.json` / `CustomOverlayPresets.json`.

*(Note: staging a new `dry_run: true` batch replaces any previously staged pending batch; call `commit_batch` or `rollback_batch` explicitly when finished.)*

| # | Method | Route | Summary |
| --- | --- | --- | --- |
| 1 | `GET` | `/uiforge/v1/ping` | Health check, plugin version (`2.9.0`), engine version (e.g., `5.5–5.9`), bound port, and pending batch status. |
| 2 | `GET` | `/uiforge/v1/catalog` | Compact discovery schema, cached plugin asset counts, routes, quick/FX presets, and sample `MD_UI` material paths. |
| 3 | `GET` | `/uiforge/v1/themes` | List `UUIForgeThemeDataAsset` assets in `/UIForgeStudio` and `/Game`. |
| 4 | `GET` | `/uiforge/v1/presets` | List `MD_UI` materials with scalar/vector parameters plus built-in quick presets. |
| 5 | `GET` | `/uiforge/v1/presets/motion` | List built-in and custom registered motion FX presets (including `CustomMotionRecipe` metadata). |
| 6 | `GET` | `/uiforge/v1/projects` | List discovered UI project folders, grouped themes, and seasonal/event variant packs. |
| 7 | `POST` | `/uiforge/v1/inspect_theme` | Return global theme settings, screen groups, and full per-element styles. |
| 8 | `POST` | `/uiforge/v1/scan_widget` | Discover leaf/container/input UMG widgets in a `WBP_*` and optionally seed them into a theme. |
| 9 | `POST` | `/uiforge/v1/set_element_style` | Update one element style (`nine_slice_px`, `material_fx`, `HueShift`/`Saturation`/`Brightness`, `TextJustification`, `bLocked`, `audio`, `accessibility`, `FXLayers`, transform). Supports `dry_run`. |
| 10 | `POST` | `/uiforge/v1/set_global_settings` | Update theme-wide animation, juice, sprite preference, 9-slice default, and fallback materials. |
| 11 | `POST` | `/uiforge/v1/save_theme` | Save the modified theme `UPackage` to disk. |
| 12 | `POST` | `/uiforge/v1/add_fx_layer` | Add or update a named stackable FX layer on an element (max `16`). |
| 13 | `POST` | `/uiforge/v1/remove_fx_layer` | Remove a named FX layer from an element. |
| 14 | `POST` | `/uiforge/v1/apply_quick_preset` | Apply a named quick or custom motion preset (e.g., `IdlePulse`, `NeonWave`, `FlameShimmer`, `GlassSheen`, `ElectricRim`, `BouncePress`, `MythicAura`, `None`, or a custom registered preset). |
| 15 | `POST` | `/uiforge/v1/presets/motion/request` | Queue an **"Ask Agent +"** motion preset request from the editor UI with prompt, target widget type, and optional reference theme/element. |
| 16 | `POST` | `/uiforge/v1/presets/motion` | Register or update custom motion preset(s) in `Saved/UIForgeStudio/CustomMotionPresets.json` (auto-clears matching queued requests and returns `cleared_requests`). |
| 17 | `GET` | `/uiforge/v1/presets/overlay` | List built-in 11 procedural + custom agent overlay/aura presets and pending generation requests. |
| 18 | `POST` | `/uiforge/v1/presets/overlay/request` | Queue an **"Ask Agent +"** overlay/aura preset request and return a self-contained agent prompt. |
| 19 | `POST` | `/uiforge/v1/presets/overlay` | Register or update custom overlay/aura preset(s) in `Saved/UIForgeStudio/CustomOverlayPresets.json` (auto-clears matching queued requests and returns `cleared_requests`). |
| 20 | `POST` | `/uiforge/v1/batch` | Validate and apply—or stage with `dry_run: true`—up to `256` ops in a single `FScopedTransaction`. |
| 21 | `POST` | `/uiforge/v1/commit_batch` | Atomically commit the currently staged dry-run batch. |
| 22 | `POST` | `/uiforge/v1/rollback_batch` | Discard the staged dry-run batch without modifying assets. |

### Optional Dual-Queue Watcher (`MCP/uiforge_motion_watcher.py`)
A zero-dependency Python 3.10+ loopback helper that watches **both** `/uiforge/v1/presets/motion` and `/uiforge/v1/presets/overlay` pending queues so connected agents can respond automatically:
```bash
python MCP/uiforge_motion_watcher.py --host 127.0.0.1 --port 19880 --interval 2.0
```

---

## JSON Schema Examples (`v2.9.0`)

### `POST /uiforge/v1/set_element_style`
Includes `nine_slice_px`, `material_fx`, `HueShift` / `Saturation` / `Brightness`, `TextJustification`, `bLocked`, `audio`, and `accessibility`:

```json
{
  "theme_path": "/Game/UIForgeThemes/DA_MyTheme.DA_MyTheme",
  "group_name": "01. Elements",
  "element_name": "Btn_Play",
  "dry_run": false,
  "style": {
    "bVisible": true,
    "bLocked": false,
    "HueShift": 15.0,
    "Saturation": 1.15,
    "Brightness": 1.05,
    "TintColor": { "r": 1.0, "g": 1.0, "b": 1.0, "a": 1.0 },
    "bOverrideJustification": true,
    "TextJustification": "Center",
    "nine_slice_px": {
      "enabled": true,
      "left_px": 16,
      "top_px": 16,
      "right_px": 16,
      "bottom_px": 16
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
- `bLocked`: `bool` (pushes `Locked` / `LockAlpha = 1.0` when true).
- `nine_slice_px`: pixel insets (`left_px`, `top_px`, `right_px`, `bottom_px`, clamped `>= 0`) safely normalized to `0..0.49` UV margins against texture dimensions.

### `POST /uiforge/v1/presets/motion` (`CustomMotionRecipe` Example — `"Flag in Wind"`)
Register a custom motion preset that immediately appears in the Live Studio FX preset picker:

```json
{
  "preset_id": "FlagInWind",
  "display_name": "Flag in Wind",
  "description": "Gentle horizontal cloth ripple with subtle skew sway and trailing rim sheen.",
  "category": "Organic",
  "tags": ["banner", "cloth", "idle", "wind", "wave"],
  "recipe": {
    "CustomMotionRecipe": {
      "schema_version": 1,
      "loop_duration_sec": 2.4,
      "easing": "SineInOut",
      "transform_osc": {
        "pivot": { "x": 0.0, "y": 0.5 },
        "translation_amp_px": { "x": 2.0, "y": 3.5 },
        "translation_freq_hz": { "x": 0.42, "y": 0.84 },
        "rotation_amp_deg": 2.2,
        "rotation_freq_hz": 0.42,
        "shear_amp_deg": { "x": 3.0, "y": 1.2 },
        "scale_amp": { "x": 0.015, "y": 0.0 }
      },
      "material_fx": {
        "enabled": true,
        "WaveAmplitude": 0.045,
        "LiquidSpeed": 1.35,
        "GlowIntensity": 1.1
      },
      "fx_layers": [
        {
          "LayerName": "WindRippleSheen",
          "bEnabled": true,
          "LayerType": "WaveDistort",
          "BlendMode": "Additive",
          "Material": "/UIForgeStudio/Materials/M_UIF_WaveRippleCTA.M_UIF_WaveRippleCTA",
          "Sprite": null,
          "Opacity": 0.28,
          "Speed": 1.35,
          "Intensity": 1.0,
          "TintColor": { "r": 0.90, "g": 0.96, "b": 1.0, "a": 1.0 },
          "ZOffset": 1
        }
      ]
    }
  }
}
```

### `POST /uiforge/v1/presets/motion/request`
Queue an animation request created by the editor's **Ask Agent For More Animations** button:

```json
{
  "prompt": "Create a crisp Flag in Wind wave idle animation for banner ribbons.",
  "widget_type": "UImage",
  "theme_path": "/Game/UIForgeThemes/DA_MyTheme.DA_MyTheme",
  "element_name": "Banner_EventTitle"
}
```

### `POST /uiforge/v1/add_fx_layer`
```json
{
  "theme_path": "/Game/UIForgeThemes/DA_MyTheme.DA_MyTheme",
  "element_name": "Btn_Play",
  "layer": {
    "LayerName": "DiagonalSheen",
    "bEnabled": true,
    "LayerType": "SheenSweep",
    "BlendMode": "Additive",
    "Material": "/UIForgeStudio/Materials/MI_UIF_Holo_Prism.MI_UIF_Holo_Prism",
    "Sprite": null,
    "Opacity": 0.38,
    "Speed": 1.15,
    "Intensity": 1.2,
    "TintColor": { "r": 0.82, "g": 0.96, "b": 1.0, "a": 1.0 },
    "ZOffset": 2
  }
}
```

### Safe Dry-Run Batch Workflow (`batch` → `commit_batch` / `rollback_batch`)
1. `POST /uiforge/v1/batch` with `"dry_run": true`, `"theme_path"`, `"transaction_name"`, and `"ops": [ ... ]`:
```json
{
  "theme_path": "/Game/UIForgeThemes/DA_MyTheme.DA_MyTheme",
  "transaction_name": "Restyle Fight Buttons",
  "dry_run": true,
  "ops": [
    {
      "op": "set_element_style",
      "group_name": "02. Buttons",
      "element_name": "Btn_Play",
      "style": {
        "HueShift": 15.0,
        "Brightness": 1.05
      }
    }
  ]
}
```
2. Inspect returned `batch_id`, `ops`, and `diff` (also displayed in the Editor **AI** drawer).
3. Either `POST /uiforge/v1/commit_batch` with `{ "batch_id": "batch_1" }` (commits in one Undo-able `FScopedTransaction` with full rollback on failure) or `POST /uiforge/v1/rollback_batch`.

---

## UE 5.5+ Contribution Guidelines

- Use `TObjectPtr<>` + `UPROPERTY()` for all `UObject` members; trace Slate-held `UObject`s and `FSlateBrush` arrays in `FGCObject::AddReferencedObjects`.
- Wrap all editor asset mutations in `FScopedTransaction` and call `Modify()` / `MarkPackageDirty()` / `OnThemeChanged.Broadcast()`.
- Always validate numeric inputs with `FMath::IsFinite` and explicit clamping; ignore `ETextCommit::OnCleared` on Slate commit handlers.
- Use `FSlateColor` (never bare `FLinearColor`) on Slate color attributes, `TArray<FVector2f>` for `FSlateDrawElement::MakeLines`, and `WeakSelf.Pin()` in deferred Slate lambdas.
- Keep Editor typography `>= 9pt` and include `"Components/TextWidgetTypes.h"` wherever `UTextLayoutWidget` is accessed.
- Do not call `PlaySound2D` in non-game editor worlds, commandlets, or tearing-down worlds.
- Clear Slate container children (`ClearChildren()` / `SetContent(SNullWidget::NullWidget)`) before freeing `FSlateBrush` arrays.
- Verify plugin compiles cleanly with UnrealBuildTool for Win64 Editor (locally verified on **UE 5.5 & UE 5.9**; `5.6–5.8` guarded via `ENGINE_MINOR_VERSION`) before opening a PR; keep PRs self-contained with zero `/Game/` references.
