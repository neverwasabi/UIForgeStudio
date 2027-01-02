# UI Forge Studio v2.9.0

**UI Forge Studio** is a free, open-source (MIT) Unreal Engine **5.5-5.9** live UI studio plugin (**Windows / Win64 only**) with **zero PIE restarts**.

- **Live visual theming:** Edit UMG themes, pixel 9-slice insets, **8 sprite states** (5x2 button workflow), **4 material states**, and adaptive aura/motion FX live inside a 3-pane Slate workspace.
- **Clean Runtime module:** Ship `UUIForgeThemeDataAsset` and `UUIForgeController` with **zero `/Game/` or CommonUI lock-in**.
- **AI-agent ready (opt-in, agent-initiated):** Drive styling and WidgetTree construction safely over a loopback-only HTTP/MCP bridge (`127.0.0.1:19880`, **`bEnableMCPBridge = false` by default**) with **45** HTTP routes, dry-run staging (`batch` -> `pending_batch` -> `commit_batch` / `rollback_batch`), and single `FScopedTransaction` (`Ctrl+Z`) Undo, plus a built-in offline **`Instant Generate`** procedural engine that needs zero AI/API keys.

---

## Highlights (v2.9.0)

- **Dark / Soft-Stone Light Studio Theme, Canvas Zoom/Pan & Clipping, `Edit / Test` Click Mode & Quick Rename**: Switch between Obsidian Dark and eye-friendly matte Soft-Stone Light modes, zoom/pan freely around the clipped 16:9 canvas, toggle `Edit` (drag/select with 8 handles on images, buttons, text, bars, and containers) vs `Test` (interactive hover/press) mode live, and **Right-Click or press `F2`** on `ELEMENTS` rows or directly on the Canvas to rename widgets cleanly.
- **Guided `PROJECTS`-First Onboarding, Unified Context Chain & Non-Destructive Event Skins**: Left drawer opens directly on **`PROJECTS`** (`1. SCREENS (Shared Layouts)` with nested Popup/Tooltip hierarchy + `2. SKINS (Swappable Themes)` with `+ Event` and helper hints), top bar reads left-to-right as **`[ Project ] ▸ [ Screen ▾ ] ▸ [ SKIN: Default | <Variant> ▾ ] [ + Event ]`**, **`[ SHARED WBP ]`** / **`[ SKIN: DEFAULT | <VARIANT> ]`** scope badges clarify layout vs. skin impact, Variant editing adds a slim **`Compare Default`** canvas strip (read-only, never mutates Default), **`Demo Swatches (Read-Only) (11)`** stay collapsed by default, and plain-English **`i`** hover tooltips explain every panel.
- **Adaptive Overlay & Aura FX (11 Procedural `MD_UI` Shaders), Negative Padding & `CornerRadius` Cutouts**: Stack 11 pure-math, texture-free, aspect-aware overlay shaders under `/UIForgeStudio/Materials/Overlays/` (`M_UIF_AuraGlow`, `M_UIF_LightRays`, `M_UIF_FallingParticles`, `M_UIF_DiagonalSweep`, `M_UIF_RingPulse`, `M_UIF_RadialSegments`, `M_UIF_BlindWipe`, `M_UIF_WaveWarp`, `M_UIF_HalftoneShimmer`, `M_UIF_HexGridPulse`, `M_UIF_CheckerWipe`) with **negative inward `OverlayPadding` (`-256..+512 px`, `>= 4px` live overlay clamp floor)** to hug transparent PNG borders, aspect-corrected **rounded/pill `OverlayCornerRadius` cutout masks (`0.00..0.50`)** across all 11 shaders (`Color`, `Speed`, `Intensity`, `Opacity`, `Scale`, `Feather`, `CornerRadius`, `AspectRatio`), and **Save / Export / Import Pack...** persistence (`Saved/UIForgeStudio/`).
- **Offline `Instant Generate` Procedural Engine (Zero AI/API Needed)**: Generate fresh motion & overlay packs directly inside Unreal with **18** curated UI motion archetypes, **11** adaptive overlay shaders x **16** curated color palettes, smart inward/outward padding & `CornerRadius` variation, and **24+ randomized idea chips + `Shuffle`**.
- **Multi-Asset `Add to Agent Queue` & Opt-In Agent-Initiated Live MCP (`127.0.0.1:19880`)**: Queue custom motion or overlay requests across any number of widgets and screens in one go (carrying `element_name` and `theme_path` context), then tell your connected AI client (Claude Code, Cursor, Antigravity via `MCP/uiforge_mcp_server.py`) *"Fulfill my UI Forge Studio queue"*. Clicking inside Unreal does **not** auto-wake an idle chat without a prompt or watcher; all live edits support dry-run batch staging and single `FScopedTransaction` (`Ctrl+Z`) Undo.
- **100% Paginated Asset Browser**: Browse every plugin and project sprite/material smoothly with responsive pagination across large asset libraries.
- **Live 3-Pane Split Editor (`Window -> Tools -> UI Forge Live Studio`)**: Docked hierarchy / mode switcher, interactive 16:9 canvas viewport, and embedded live Inspector -- edit any theme without pressing Play, or click **Open in UI Forge Live Studio** on any `DA_UIF_Theme_*` asset.
- **Built-In Sample Project & UI Project Folders**: Fresh installs automatically open the read-only `DarkFantasyShowcase` Sample Project in **PROJECTS** so you immediately see a complete 7-screen `POPUP`/`MODAL` hierarchy (`MainMenu -> SettingsModal`, `ActionRPG_HUD -> InventoryLoadout / VictoryLootModal`, `SkillTree -> SkillTooltip`) and 3 swappable Skins (`Default`, `WinterFrost`, `VoidArcane`) — clone it into `/Game/UI/` in 1 click to start editing!
- **Precision Layout, 1-50px Step Controls & Movable X/Y Ruler Guidelines**: Adjust position, size, scale, rotation, anchor preset, and Z-order with configurable **1-50px** nudge/step controls and draggable X/Y ruler guidelines directly on the live canvas.
- **Context-Sensitive Inspector (All Widget Types + Containers & Native Interactive Controls)**: Automatically surfaces only relevant properties for Buttons, Images, Borders, Progress Bars, Text Blocks, Containers, and **native interactive input controls** — `UCheckBox` (Unchecked/Checked sprites), `USlider` (9-slice Track Bar + Runner Thumb gem + **live click-through dynamic active fill bar + linked `{0}%` value readout**), and `UEditableTextBox` (9-slice Normal/Focused backgrounds + typography) — keeping Unreal's standard `OnCheckStateChanged`, `OnValueChanged`, and `OnTextChanged`/`OnTextCommitted` events working live in Studio `TEST` mode and in game. Also supports `TextJustification`, `bOverrideAutoWrapText`, `bAutoWrapText`, `bAutoShrinkText`, `bLocked`, overhang clipping, focus rings, and double-tap guards.
- **Rich `TEXT EDITOR` Typography & `Comic Pop`**: Pick any `UFont` asset or click **`+ Import TTF`** to import `.ttf`/`.otf` fonts into `/Game/UIForgeAssets/Fonts/`, apply `MD_UI` fill/gradient materials (with 1-click **`Gold`** loading `M_UIF_TextGradient_Gold`), dial Undo-safe **Drop Shadow** (`X`/`Y` `-32..32 px` + quick navy/black/crimson color chips), or hit **`Comic Pop`** for an instant bold outline + drop shadow + gold gradient header.
- **Quick Swap, Pixel 9-Slice, Color & Hue, and Multi-State Overrides**:
  - One-click **Quick Swap** for sprites and `MD_UI` materials
  - **Pixel 9-Slice** (`SliceMarginPx`) auto-converted safely from texture dimensions to UV ratios
  - **Universal Color & Hue**: `TintColor`, `HueShift` (`-180..+180` deg), `Saturation` (`0..2`), and `Brightness` (`0.2..2.0`)
  - **8 Sprite States** (5x2 button workflow: `Idle`, `Hovered`, `Pressed`, `Disabled`, `Active`, `ActiveHovered`, `ActivePressed`, `ActiveDisabled`) and **4 Material States** (`Idle`, `Hovered`, `Pressed`, `Active`)
- **Motion FX Layers & `Ask Agent For More Animations`**: Stack up to 16 runtime FX layers (sheen sweeps, glow overlays, wave distortion, pulse/shake/orbit animations), apply quick presets, or request/register custom agent-authored motion recipes right from the editor.
- **Safe-Zone, Pseudo-Loc (+40%), Colorblind Sim, Contrast Auto-Fix & Pro UI Checklist**: Built-in `USafeZone` framing preview/wrapping, `+40%` pseudo-localization stress testing, Brettel/Vienot colorblind simulation, WCAG contrast auditing & auto-fix, binding audit, and automated Pro UI Checklist validation.
- **Loopback AI/MCP Bridge (`127.0.0.1:19880`, Opt-In)**: Disabled by default (`bEnableMCPBridge = false`). When enabled, exposes **45** `/uiforge/v1/*` routes (theme CRUD, full WidgetTree CRUD, FX/preset routes, combined legacy/convenience `GET /uiforge/v1/presets`, audits, projects/variants, safe-zone wrap, dry-run staging) and a zero-dependency Python 3.10+ stdio MCP server (**48** MCP tools in `MCP/uiforge_mcp_server.py`) plus an optional dual-queue watcher (`MCP/uiforge_motion_watcher.py`).

---

## Clean Content Separation

All shipped content (**311 total files** under `Content/`: **310 `.uasset`** + **1 `.umap`** `L_UIF_Showcase.umap`) is self-contained inside `/UIForgeStudio/` with **zero `/Game/` hard dependencies** and **zero game-specific screens or assets** (optional future Companion Asset Packs remain separate):

| Folder | Mount Path | Files | Breakdown |
| --- | --- | --- | --- |
| `Content/Audio/` | `/UIForgeStudio/Audio` | **9** | `9` CC0 `USoundWave` `.uasset`s — `MUS_UIF_Sanctuary_Loop` + `8` one-shot UI SFX |
| `Content/Demo/` | `/UIForgeStudio/Demo` | **41** | `40` `.uasset` files + `1` `.umap` (`L_UIF_Showcase.umap`): interactive `WBP_UIF_Showcase`, `11` starter themes, and the built-in 28-asset `DarkFantasyShowcase` Sample Project (`7` screens: `WBP_DF_MainMenu`, `WBP_DF_SettingsModal`, `WBP_DF_ActionRPG_HUD`, `WBP_DF_InventoryLoadout`, `WBP_DF_VictoryLootModal`, `WBP_DF_SkillTree`, `WBP_DF_SkillTooltip` × `Default`/`WinterFrost`/`VoidArcane` skins) |
| `Content/Materials/` | `/UIForgeStudio/Materials` | **98** | `72` direct `MD_UI` masters/instances (incl. `M_UIF_TextGradient_Gold`) + `15` `Functions/` + `11` procedural pure-math `Overlays/` |
| `Content/Templates/` | `/UIForgeStudio/Templates` | **16** | `4` upgraded DarkFantasyKit `WBP_UIF_Template_*` layouts (`ActionRPG_HUD`, `MainMenu`, `InventoryLoadout`, `VictoryLootModal`) × `3` themes each (`Flame`, `Frost`, `Void`) with 1-click theme pills |
| `Content/Textures/` | `/UIForgeStudio/Textures` | **147** | `Badges`: `2`, `Buttons`: `51`, `Cards`: `14`, `DarkFantasyKit`: `37`, `SlotsAndBars`: `7`, `TalentTooltip`: `24`, `TopMenuTabs`: `12` |

---

## Quick Start (4 Steps)

1. **Open the Live Studio**: Launch Unreal Editor and open **Window -> Tools -> UI Forge Live Studio**.
2. **Pick or Duplicate a Theme**: Choose a workspace template (`Action RPG HUD`, `Main Menu`, `Inventory`, or `Victory Modal`) or open any `DA_UIF_Theme_*` under `/UIForgeStudio/Demo/`, then duplicate it into `/Game/UIForgeThemes/`.
3. **Bind Your Widget in Blueprint (or C++)**:
   - **Blueprint**: In `Event Construct`, call **`Apply UI Forge Theme`** (`Target Widget = Self`, `Theme = DA_MyGameTheme`) and store the returned **`UUIForgeController`**.
   - **C++**:
     ```cpp
     #include "UIForgeBlueprintLibrary.h"
     #include "UIForgeController.h"

     Controller = UUIForgeBlueprintLibrary::ApplyUIForgeTheme(this, MyTheme, true);
     ```
4. **Style Live (No PIE Needed)**: Drag elements on the canvas with X/Y ruler guidelines, adjust 9-slice pixels, HSV controls, 8 sprite / 4 material states, and Motion FX layers, then save your theme asset.

---

## Installation

> **Platform Support:** **Windows (Win64) only -- macOS and Linux are not currently supported.**

### Option A -- Epic Fab (1-Click)
1. Install **UI Forge Studio** from Fab into your desired engine version (`UE 5.7`, `5.8`, or `5.9` on Windows / Win64).
2. Enable **UI Forge Studio** under **Edit -> Plugins** and restart the editor.

### Option B -- GitHub Clone (Source / UE 5.5-5.9, Win64)
```bash
git clone https://github.com/neverwasabi/UIForgeStudio.git Plugins/UIForgeStudio
```
1. Place the repository at `<YourProject>/Plugins/UIForgeStudio/` (so `UIForgeStudio.uplugin` sits directly inside `Plugins/UIForgeStudio/`).
2. Right-click your `.uproject` -> **Generate Visual Studio project files**, build in your IDE (or let Unreal Editor compile on launch), and enable the plugin.

---

## Multi-Version Compatibility

- **Authored in UE 5.5**: All shipped `.uasset` and `.umap` files are authored in Unreal Engine **5.5** for forward compatibility across **UE 5.6 / 5.7 / 5.8 / 5.9** (UE assets upgrade forward cleanly, never backward). Fab initial code plugin submissions target the three latest engine releases (`5.7 / 5.8 / 5.9`); **UE 5.5** builds live on GitHub Releases.
- **Packaging per Engine Version**: Use the included `package_fab_release.ps1` script to stage a clean release, patch `"EngineVersion"`, optionally validate with `RunUAT BuildPlugin -TargetPlatforms=Win64`, and produce an unencrypted `UIForgeStudio_v2.9.0_UE<Major.Minor>.zip`:
  ```powershell
  .\package_fab_release.ps1 -EngineRoot "C:\Program Files\Epic Games\UE_5.5" -EngineVersion "5.5.0"
  ```

---

## AI / MCP Setup & Documentation

- **HTTP / MCP Route & Schema Reference (all 45 routes)**: [`AGENTS.md`](AGENTS.md)
- **Agent Handover & Material Contract**: [`MCP/AGENT_HANDOVER.md`](MCP/AGENT_HANDOVER.md)
- **Read-Only Demo Guard**: Mutating `/UIForgeStudio/` plugin demo themes requires explicit `"allow_plugin_content": true` (default `false`); Widget CRUD & `wrap_safe_zone` operate strictly on mutable `/Game/` Widget Blueprints.

The loopback bridge is **opt-in** (`bEnableMCPBridge` defaults to `false`). Enable it under **Edit -> Project Settings -> Plugins -> UI Forge Studio** (`Enable MCP Bridge`, default `127.0.0.1:19880`), then add `MCP/uiforge_mcp_server.py` (Python **3.10+**, zero `pip install` dependencies) to your MCP client config:

```json
{
  "mcpServers": {
    "uiforge-studio": {
      "command": "python",
      "args": ["C:/Path/To/Plugins/UIForgeStudio/MCP/uiforge_mcp_server.py"],
      "env": { "UIFORGE_HOST": "127.0.0.1", "UIFORGE_PORT": "19880" }
    }
  }
}
```

> **Path Note:** Replace `"C:/Path/To/Plugins/UIForgeStudio/MCP/uiforge_mcp_server.py"` with the actual full path to your installation:
> - **Project plugin install:** `<YourProject>/Plugins/UIForgeStudio/MCP/uiforge_mcp_server.py`
> - **Engine / Fab Marketplace install:** `<EngineRoot>/Engine/Plugins/Marketplace/UIForgeStudio/MCP/uiforge_mcp_server.py` (or `<EngineRoot>/Engine/Plugins/UIForgeStudio/MCP/uiforge_mcp_server.py`)

### Known Limitations
- **Windows (Win64) only -- macOS and Linux are not currently supported.** Both modules declare `PlatformAllowList: ["Win64"]`.
- **UE 5.5-5.9 Compatibility:** Locally verified on Win64 Editor (`UE 5.5` & `UE 5.9`); `UE 5.6-5.8` are guarded via `ENGINE_MINOR_VERSION` macros and packaged for Fab cloud builds via `package_fab_release.ps1`.
- **Local-dev bridge only (opt-in):** The `127.0.0.1:19880` HTTP/MCP bridge defaults to `false`, is loopback-only inside the Editor module, and is never compiled into shipping game builds.

---

## License

Released under the [MIT License](LICENSE).

---

## Support

**UI Forge Studio** is free and open-source under the MIT License. If it saves you time or ships in your project, optional support is always appreciated:

[![Support via PayPal](https://img.shields.io/badge/Support-PayPal-00457C?style=for-the-badge&logo=paypal&logoColor=white)](https://paypal.me/GhennadiiTihonov)
