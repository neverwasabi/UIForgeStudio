# UI Forge Studio v2.9.0

**UI Forge Studio** is a free, open-source (MIT) Unreal Engine **5.5+** live UI studio plugin with **zero PIE restarts**.

- **Live visual theming:** Edit UMG themes, 9-slice pixels, 5×2 button states, and adaptive aura/motion FX live inside a 3-pane Slate workspace.
- **Clean Runtime module:** Ship `UUIForgeThemeDataAsset` and `UUIForgeController` with **zero `/Game/` or CommonUI lock-in**.
- **AI-agent ready:** Drive styling safely over a loopback-only HTTP/MCP bridge (`127.0.0.1:19880`) with dry-run staging (`batch` → `commit_batch` / `rollback_batch`) and single `FScopedTransaction` Undo.

---

## Highlights (v2.9.0)

- **Dark / Soft-Stone Light Studio Theme, Canvas Zoom/Pan & Clipping, and `Edit / Test` Click Mode**: Switch between Obsidian Dark and eye-friendly matte Soft-Stone Light modes, zoom/pan freely around the clipped 16:9 canvas, and toggle `Edit` (drag/select with 8 handles on images, buttons, text, bars, and containers) vs `Test` (interactive hover/press) mode live.
- **Guided `PROJECTS`-First Onboarding, Screen Hierarchy & `i` Info Badges**: Left drawer opens directly on **`PROJECTS`** (`PROJECTS | ELEMENTS | ASSETS | PRESETS | AI`) with a dismissible `1 → 2 → 3` Start Guide, collapsed **`> DEMO THEMES (8)`** to avoid accidental overwrites, **`To Project…`** escape hatch for saving open screens under any `/Game/UI/<Project>/` folder, nested **Popup / Tooltip screen hierarchy** (`+Link`, `+ New Popup/Tooltip…`, `x` unlink), and plain-English **`i`** hover tooltips beside every major panel.
- **Adaptive Overlay & Aura FX (11 New Procedural `MD_UI` Shaders) + Custom Preset Packs**: Stack 11 pure-math, texture-free, aspect-aware overlay shaders under `/UIForgeStudio/Materials/Overlays/` (`M_UIF_AuraGlow`, `M_UIF_LightRays`, `M_UIF_FallingParticles`, `M_UIF_DiagonalSweep`, `M_UIF_RingPulse`, `M_UIF_RadialSegments`, `M_UIF_BlindWipe`, `M_UIF_WaveWarp`, `M_UIF_HalftoneShimmer`, `M_UIF_HexGridPulse`, `M_UIF_CheckerWipe`) with a unified parameter contract (`Color`, `Speed`, `Intensity`, `Opacity`, `Scale`, `Feather`, `AspectRatio`), **Save / Export / Import Pack…** persistence (`Saved/UIForgeStudio/`), and **`Ask Agent +`** with 1-click **`Instant Generate`**.
- **100% Paginated Asset Browser**: Browse every plugin and project sprite/material smoothly with responsive pagination across large asset libraries.

- **Live 3-Pane Split Editor (`Window → Tools → UI Forge Live Studio`)**: Docked hierarchy / mode switcher, interactive 16:9 canvas viewport, and embedded live Inspector — edit any theme without pressing Play, or click **Open in UI Forge Live Studio** on any `DA_UIF_Theme_*` asset.
- **UI Project Folders & Seasonal Event Variant Packs**: Organize screens, themes, and templates into clean UI project folders and switch seasonal/event theme variant packs (e.g., Halloween, Winter) without duplicating Widget Blueprints.
- **Precision Layout, 1–50px Step Controls & Movable X/Y Ruler Guidelines**: Adjust position, size, scale, rotation, anchor preset, and Z-order with configurable **1–50px** nudge/step controls and draggable X/Y ruler guidelines directly on the live canvas.
- **Context-Sensitive Inspector (All Widget Types + Containers & Inputs)**: Automatically surfaces only relevant properties for Buttons, Images, Borders, Progress Bars, Text Blocks, Containers, and Input widgets (`TextJustification`, `bAutoWrapText`, `bAutoShrinkText`, `bLocked`, overhang clipping, focus rings, and double-tap guards).
- **Quick Swap, Pixel 9-Slice, Color & Hue, and 5×2 Button States**:
  - One-click **Quick Swap** for sprites and `MD_UI` materials
  - **Pixel 9-Slice** (`SliceMarginPx`) auto-converted safely from texture dimensions to UV ratios
  - **Universal Color & Hue**: `TintColor`, `HueShift` (`-180..+180°`), `Saturation` (`0..2`), and `Brightness` (`0.2..2.0`)
  - **5×2 Button State Matrix**: `Idle`, `Hovered`, `Pressed`, `Disabled`, and `Active` (+ Active Hovered / Pressed / Disabled) sprite and material overrides
- **Motion FX Layers & `Ask Agent For More Animations`**: Stack up to 16 runtime FX layers (sheen sweeps, glow overlays, wave distortion, pulse/shake/orbit animations), apply quick presets, or request/register custom agent-authored `CustomMotionRecipe` presets right from the editor.
- **Safe-Zone, Pseudo-Loc (+40%), Colorblind Sim & Pro UI Checklist**: Built-in `USafeZone` framing preview, `+40%` pseudo-localization stress testing, Brettel/Viénot colorblind simulation, and automated Pro UI Checklist validation.
- **Loopback AI/MCP Bridge (`127.0.0.1:19880`)**: Local-only HTTP server (**22** `/uiforge/v1/*` routes, including motion + overlay preset queues), zero-dependency Python 3.10+ stdio MCP server (`MCP/uiforge_mcp_server.py`), and optional dual-queue watcher (`MCP/uiforge_motion_watcher.py`) with `FScopedTransaction` Undo support and safe **Dry-Run Batch** staging/commit/rollback.

---

## Clean Content Separation

All shipped content (**449 `.uasset` files** under `Content/` + `L_UIF_Showcase.umap`) is self-contained inside `/UIForgeStudio/` with **zero `/Game/` hard dependencies** in the Runtime module and **zero game-specific screens** in open-source or Fab builds:

| Folder | Mount Path | Contents |
| --- | --- | --- |
| `Content/Materials/` | `/UIForgeStudio/Materials` | **128** material assets (core `MD_UI` masters, **11** procedural pure-math `Overlays/`, `MI_UIF_*` instances, and `MF_UI_*` functions) |
| `Content/Textures/` | `/UIForgeStudio/Textures` | **304** crisp `UserInterface2D` RGBA UI sprites, button states, badges, bars, and cards |
| `Content/Templates/` | `/UIForgeStudio/Templates` | **8** assets: `4` `WBP_UIF_Template_*` & `4` `DA_UIF_Template_*` layouts (`ActionRPG_HUD`, `MainMenu`, `InventoryLoadout`, `VictoryLootModal`) |
| `Content/Demo/` | `/UIForgeStudio/Demo` | **9** `.uasset` files + `L_UIF_Showcase.umap`: interactive `WBP_UIF_Showcase` and `8` starter themes |

---

## Quick Start (4 Steps)

1. **Open the Live Studio**: Launch Unreal Editor and open **Window → Tools → UI Forge Live Studio**.
2. **Pick or Duplicate a Theme**: Choose a workspace template (`Material Lab`, `Action RPG HUD`, `Main Menu`, `Inventory`, or `Victory Modal`) or open any `DA_UIF_Theme_*` under `/UIForgeStudio/Demo/`, then duplicate it into `/Game/UIForgeThemes/`.
3. **Bind Your Widget in Blueprint (or C++)**:
   - **Blueprint**: In `Event Construct`, call **`Apply UI Forge Theme`** (`Target Widget = Self`, `Theme = DA_MyGameTheme`) and store the returned **`UUIForgeController`**.
   - **C++**:
     ```cpp
     #include "UIForgeBlueprintLibrary.h"
     #include "UIForgeController.h"

     Controller = UUIForgeBlueprintLibrary::ApplyUIForgeTheme(this, MyTheme, true);
     ```
4. **Style Live (No PIE Needed)**: Drag elements on the canvas with X/Y ruler guidelines, adjust 9-slice pixels, HSV controls, button states, and Motion FX layers, then save your theme asset.

---

## Installation

### Option A — Epic Fab (1-Click)
1. Install **UI Forge Studio** from Fab into your desired engine version (`UE 5.7`, `5.8`, or `5.9`).
2. Enable **UI Forge Studio** under **Edit → Plugins** and restart the editor.

### Option B — GitHub Clone (Source / UE 5.5+)
```bash
git clone https://github.com/neverwasabi/UIForgeStudio.git Plugins/UIForgeStudio
```
1. Place the repository at `<YourProject>/Plugins/UIForgeStudio/` (so `UIForgeStudio.uplugin` sits directly inside `Plugins/UIForgeStudio/`).
2. Right-click your `.uproject` → **Generate Visual Studio project files**, build in your IDE (or let Unreal Editor compile on launch), and enable the plugin.

---

## Multi-Version Compatibility

- **Authored in UE 5.5**: All shipped `.uasset` and `.umap` files are authored in Unreal Engine **5.5** for forward compatibility across **UE 5.6 / 5.7 / 5.8 / 5.9** (UE assets upgrade forward cleanly, never backward). Fab initial code plugin submissions target the three latest engine releases (`5.7 / 5.8 / 5.9`); **UE 5.5** builds live on GitHub Releases.
- **Packaging per Engine Version**: Use the included `package_fab_release.ps1` script to stage a clean release, patch `"EngineVersion"`, optionally validate with `RunUAT BuildPlugin`, and produce an unencrypted `UIForgeStudio_v2.9.0_UE<Major.Minor>.zip`:
  ```powershell
  .\package_fab_release.ps1 -EngineRoot "C:\Program Files\Epic Games\UE_5.5" -EngineVersion "5.5.0"
  ```

---

## AI / MCP Setup & Documentation

- **HTTP / MCP Route & Schema Reference**: [`AGENTS.md`](AGENTS.md)
- **Agent Handover & Material Contract**: [`MCP/AGENT_HANDOVER.md`](MCP/AGENT_HANDOVER.md)

Enable the loopback-only bridge under **Edit → Project Settings → Plugins → UI Forge Studio** (`Enable MCP Bridge`, default `127.0.0.1:19880`), then add `MCP/uiforge_mcp_server.py` (Python **3.10+**, zero `pip install` dependencies) to your MCP client config:

```json
{
  "mcpServers": {
    "uiforge-studio": {
      "command": "python",
      "args": ["Plugins/UIForgeStudio/MCP/uiforge_mcp_server.py"],
      "env": { "UIFORGE_HOST": "127.0.0.1", "UIFORGE_PORT": "19880" }
    }
  }
}
```

### Known Limitations
- **Locally verified on Win64 Editor (UE 5.5 & UE 5.9)** with `0` errors and `0` plugin compiler warnings across `UnrealEditor`, `UnrealGame Development`, and `UnrealGame Shipping`; `UE 5.6–5.8` are guarded via `ENGINE_MINOR_VERSION` macros and packaged for Fab cloud builds via `package_fab_release.ps1`.
- **Local-dev bridge only:** The `127.0.0.1:19880` HTTP/MCP bridge is loopback-only inside the Editor module and is never compiled into shipping game builds.

---

## License

Released under the [MIT License](LICENSE).

---

## Support

**UI Forge Studio** is free and open-source under the MIT License. If it saves you time or ships in your project, optional support is always appreciated:

[![Support via PayPal](https://img.shields.io/badge/Support-PayPal-00457C?style=for-the-badge&logo=paypal&logoColor=white)](https://paypal.me/GhennadiiTihonov)
