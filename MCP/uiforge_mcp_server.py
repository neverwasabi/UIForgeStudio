#!/usr/bin/env python3
# Open-source under the MIT License. See LICENSE.
"""
UI Forge Studio -- MCP Stdio Server (Unreal Engine 5.5-5.9, Win64)

Bridges any MCP-compatible AI client (Antigravity, Claude Desktop, Cursor, Windsurf)
to the UE UIForgeMCPEditorSubsystem loopback HTTP bridge at 127.0.0.1:19880.

Uses `mcp.server.fastmcp` when available, and falls back to a zero-dependency
Python 3.10+ stdlib JSON-RPC 2.0 stdio server automatically.

Note: `bEnableMCPBridge` defaults to `false` (opt-in under
Project Settings -> Plugins -> UI Forge Studio).
"""

from __future__ import annotations

import json
import os
import sys
import urllib.error
import urllib.parse
import urllib.request
from typing import Any

MAX_FRAME_BYTES = 10 * 1024 * 1024  # 10 MiB stdio framing safety cap
MAX_RESPONSE_BYTES = 4 * 1024 * 1024  # 4 MiB HTTP response safety cap


def _configure_stdio_utf8() -> None:
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            try:
                stream.reconfigure(encoding="utf-8")
            except Exception:  # noqa: BLE001
                pass


def _resolve_loopback_host(raw_host: str) -> str:
    host = raw_host.strip().lower()
    if host in ("127.0.0.1", "localhost"):
        return host
    if host in ("::1", "[::1]"):
        return "[::1]"
    raise ValueError(
        f"Unsafe UIFORGE_HOST '{raw_host}'. Only loopback hosts (127.0.0.1, ::1, localhost) are permitted."
    )


def _resolve_port(raw_port: str) -> int:
    try:
        port = int(raw_port.strip())
    except ValueError as exc:
        raise ValueError(f"Invalid UIFORGE_PORT '{raw_port}': must be an integer in 1024..65535.") from exc
    if not (1024 <= port <= 65535):
        raise ValueError(f"Out-of-range UIFORGE_PORT {port}: must be in 1024..65535.")
    return port


def _resolve_timeout(raw_timeout: str) -> float:
    try:
        val = float(raw_timeout.strip())
    except ValueError:
        val = 15.0
    if val != val:  # NaN guard
        val = 15.0
    return max(1.0, min(120.0, val))


UIFORGE_HOST = _resolve_loopback_host(os.environ.get("UIFORGE_HOST", "127.0.0.1"))
UIFORGE_PORT = _resolve_port(os.environ.get("UIFORGE_PORT", "19880"))
BASE_URL = f"http://{UIFORGE_HOST}:{UIFORGE_PORT}/uiforge/v1"
HTTP_TIMEOUT = _resolve_timeout(os.environ.get("UIFORGE_TIMEOUT", "15.0"))


def _http_request(
    method: str,
    endpoint: str,
    payload: dict[str, Any] | None = None,
    query_params: dict[str, Any] | None = None,
) -> dict[str, Any]:
    url = f"{BASE_URL}/{endpoint.lstrip('/')}"
    if query_params:
        qs = urllib.parse.urlencode(query_params)
        if qs:
            url = f"{url}?{qs}"

    data: bytes | None = None
    headers = {"Accept": "application/json"}
    if payload is not None:
        try:
            data = json.dumps(payload, allow_nan=False).encode("utf-8")
        except (TypeError, ValueError) as exc:
            return {"ok": False, "error": f"Invalid JSON payload: {exc}"}
        headers["Content-Type"] = "application/json; charset=utf-8"

    req = urllib.request.Request(url, data=data, headers=headers, method=method)
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    try:
        with opener.open(req, timeout=HTTP_TIMEOUT) as resp:
            raw_bytes = resp.read(MAX_RESPONSE_BYTES + 1)
            if len(raw_bytes) > MAX_RESPONSE_BYTES:
                return {
                    "ok": False,
                    "error": f"HTTP response from '{endpoint}' exceeded {MAX_RESPONSE_BYTES} byte limit (4 MiB).",
                }
            raw = raw_bytes.decode("utf-8")
            return json.loads(raw) if raw else {"ok": True}
    except urllib.error.HTTPError as exc:
        body_bytes = exc.read(MAX_RESPONSE_BYTES + 1)
        if len(body_bytes) > MAX_RESPONSE_BYTES:
            return {
                "ok": False,
                "http_status": exc.code,
                "error": f"HTTP error response from '{endpoint}' exceeded {MAX_RESPONSE_BYTES} byte limit (4 MiB).",
            }
        body = body_bytes.decode("utf-8", errors="replace")
        try:
            err_json = json.loads(body)
            return {"ok": False, "http_status": exc.code, **err_json}
        except json.JSONDecodeError:
            return {"ok": False, "http_status": exc.code, "error": body or str(exc)}
    except urllib.error.URLError as exc:
        return {
            "ok": False,
            "error": (
                f"Cannot reach UE 5.5-5.9 UI Forge MCP bridge at {BASE_URL}: {exc.reason}. "
                "Ensure Unreal Editor is open with UIForgeStudio enabled and MCP Bridge turned on "
                "(opt-in, default false) in Project Settings -> Plugins -> UI Forge Studio."
            ),
        }


# ---------------------------------------------------------------------------
# Tool Implementations (45 HTTP routes + 3 convenience queue helpers)
# ---------------------------------------------------------------------------

def uiforge_ping() -> dict[str, Any]:
    """Check connectivity and version of the running UE 5.5-5.9 UI Forge Studio Editor bridge."""
    return _http_request("GET", "ping")


def uiforge_catalog() -> dict[str, Any]:
    """Return the compact bridge schema, cached asset counts, routes, and built-in presets."""
    return _http_request("GET", "catalog")


def uiforge_list_themes() -> dict[str, Any]:
    """List all UUIForgeThemeDataAsset assets in /UIForgeStudio and /Game."""
    return _http_request("GET", "themes")


def uiforge_list_materials(
    limit: int = 200,
    offset: int = 0,
    scope: str = "all",
    search: str = "",
) -> dict[str, Any]:
    """List valid MD_UI MaterialInterface assets (paginated via limit/offset, filterable by scope/search)."""
    params: dict[str, Any] = {
        "limit": max(1, min(200, int(limit))),
        "offset": max(0, int(offset)),
    }
    if scope:
        params["scope"] = scope
    if search:
        params["search"] = search
    return _http_request("GET", "materials", query_params=params)


def uiforge_list_textures(
    limit: int = 200,
    offset: int = 0,
    scope: str = "all",
    search: str = "",
) -> dict[str, Any]:
    """List UTexture2D UI sprite assets (paginated via limit/offset, filterable by scope/search)."""
    params: dict[str, Any] = {
        "limit": max(1, min(200, int(limit))),
        "offset": max(0, int(offset)),
    }
    if scope:
        params["scope"] = scope
    if search:
        params["search"] = search
    return _http_request("GET", "textures", query_params=params)


def uiforge_list_presets(
    limit: int = 200,
    offset: int = 0,
) -> dict[str, Any]:
    """List valid MD_UI MaterialInterface assets (paginated) alongside built-in quick presets (legacy/convenience route)."""
    params: dict[str, Any] = {
        "limit": max(1, min(200, int(limit))),
        "offset": max(0, int(offset)),
    }
    return _http_request("GET", "presets", query_params=params)


def uiforge_pending_batch() -> dict[str, Any]:
    """Inspect the currently staged dry-run batch (batch_id, theme_path, transaction_name, ops, diff)."""
    return _http_request("GET", "pending_batch")


def uiforge_inspect_theme(theme_path: str) -> dict[str, Any]:
    """Inspect global settings, fallback materials, groups, and element styles inside a theme DataAsset."""
    return _http_request("POST", "inspect_theme", {"theme_path": theme_path})


def uiforge_scan_widget(
    widget_path: str,
    theme_path: str = "",
    group_name: str = "Default",
    allow_plugin_content: bool = False,
) -> dict[str, Any]:
    """Scan a UWidgetBlueprint's WidgetTree for visual controls and optionally seed them into a theme."""
    payload: dict[str, Any] = {
        "widget_path": widget_path,
        "group_name": group_name,
        "allow_plugin_content": bool(allow_plugin_content),
    }
    if theme_path:
        payload["theme_path"] = theme_path
    return _http_request("POST", "scan_widget", payload)


def uiforge_set_element_style(
    theme_path: str,
    element_name: str,
    style: dict[str, Any],
    group_name: str = "Default",
    dry_run: bool = False,
    allow_plugin_content: bool = False,
) -> dict[str, Any]:
    """Update one element's FUIForgeElementStyle fields (with Undo transaction & live refresh).

    Supports all v2.9.0 fields: layout/transform, TintColor, HueShift (-180..180), Saturation (0..2),
    Brightness (0.2..2.0), bLocked, TextJustification, bOverrideAutoWrapText, bAutoWrapText,
    bAutoShrinkText, FontObject (UFont path or "" to clear), TypefaceName, FontMaterial (MD_UI path or "" to clear),
    bOverrideTextShadow, ShadowOffset ({x, y} in -32..32), ShadowColor, nine_slice_px, material_fx,
    8 sprites (IdleSprite, HoveredSprite, PressedSprite,
    DisabledSprite, ActiveSprite, ActiveHoveredSprite, ActivePressedSprite, ActiveDisabledSprite),
    4 materials (IdleMaterial, HoveredMaterial, PressedMaterial, ActiveMaterial), audio, accessibility,
    and FXLayers (incl. negative inward OverlayPadding [-256..512] and OverlayCornerRadius [0.0..0.5]).
    Mutating /UIForgeStudio/ plugin demo themes requires allow_plugin_content=True.
    """
    return _http_request(
        "POST",
        "set_element_style",
        {
            "theme_path": theme_path,
            "group_name": group_name,
            "element_name": element_name,
            "style": style,
            "dry_run": bool(dry_run),
            "allow_plugin_content": bool(allow_plugin_content),
        },
    )


def uiforge_add_fx_layer(
    theme_path: str,
    element_name: str,
    layer: dict[str, Any],
    group_name: str = "Default",
    dry_run: bool = False,
    allow_plugin_content: bool = False,
) -> dict[str, Any]:
    """Add or update a stackable FX animation or adaptive Overlay/Aura layer on an element.

    Supports CustomMotionRecipe as well as adaptive overlay fields:
    bIsOverlayEffect (bool), OverlayPadding ({x, y} or number in -256..512 px; negative shrinks
    inward to hug transparent PNG borders, positive expands outward), OverlayScale (0.05..16.0),
    OverlayFeather (0.0..1.0), OverlayCornerRadius (0.0..0.5 aspect-corrected rounded/pill cutout),
    and OverlayColor ({r, g, b, a}). Mutating /UIForgeStudio/ requires allow_plugin_content=True.
    """
    return _http_request(
        "POST",
        "add_fx_layer",
        {
            "theme_path": theme_path,
            "group_name": group_name,
            "element_name": element_name,
            "layer": layer,
            "dry_run": bool(dry_run),
            "allow_plugin_content": bool(allow_plugin_content),
        },
    )


def uiforge_remove_fx_layer(
    theme_path: str,
    element_name: str,
    layer_name: str,
    group_name: str = "Default",
    dry_run: bool = False,
    allow_plugin_content: bool = False,
) -> dict[str, Any]:
    """Remove a named FX layer from an element."""
    return _http_request(
        "POST",
        "remove_fx_layer",
        {
            "theme_path": theme_path,
            "group_name": group_name,
            "element_name": element_name,
            "layer_name": layer_name,
            "dry_run": bool(dry_run),
            "allow_plugin_content": bool(allow_plugin_content),
        },
    )


def uiforge_clear_fx_layers(
    theme_path: str,
    element_name: str,
    group_name: str = "Default",
    dry_run: bool = False,
    allow_plugin_content: bool = False,
) -> dict[str, Any]:
    """Remove all FX layers from an element."""
    return _http_request(
        "POST",
        "clear_fx_layers",
        {
            "theme_path": theme_path,
            "group_name": group_name,
            "element_name": element_name,
            "dry_run": bool(dry_run),
            "allow_plugin_content": bool(allow_plugin_content),
        },
    )


def uiforge_apply_quick_preset(
    theme_path: str,
    element_name: str,
    preset_id: str,
    group_name: str = "Default",
    dry_run: bool = False,
    allow_plugin_content: bool = False,
) -> dict[str, Any]:
    """Apply a built-in quick animation/material preset (or 'None' to reset) to an element."""
    return _http_request(
        "POST",
        "apply_quick_preset",
        {
            "theme_path": theme_path,
            "group_name": group_name,
            "element_name": element_name,
            "preset_id": preset_id,
            "dry_run": bool(dry_run),
            "allow_plugin_content": bool(allow_plugin_content),
        },
    )


def uiforge_set_global_settings(
    theme_path: str,
    settings: dict[str, Any],
    dry_run: bool = False,
    allow_plugin_content: bool = False,
) -> dict[str, Any]:
    """Update global animation, juice, 9-slice margin, GenrePack, or fallback materials on a theme DataAsset."""
    return _http_request(
        "POST",
        "set_global_settings",
        {
            "theme_path": theme_path,
            "settings": settings,
            "dry_run": bool(dry_run),
            "allow_plugin_content": bool(allow_plugin_content),
        },
    )


def uiforge_save_theme(
    theme_path: str,
    allow_plugin_content: bool = False,
) -> dict[str, Any]:
    """Save a modified UUIForgeThemeDataAsset package to disk."""
    return _http_request(
        "POST",
        "save_theme",
        {
            "theme_path": theme_path,
            "allow_plugin_content": bool(allow_plugin_content),
        },
    )


def uiforge_batch(
    theme_path: str,
    ops: list[dict[str, Any]],
    dry_run: bool = False,
    transaction_name: str = "UI Forge MCP: Batch Edit",
    allow_plugin_content: bool = False,
) -> dict[str, Any]:
    """Validate and apply or dry-run stage up to 256 theme operations in a single Undo transaction."""
    return _http_request(
        "POST",
        "batch",
        {
            "theme_path": theme_path,
            "ops": ops,
            "dry_run": bool(dry_run),
            "transaction_name": transaction_name,
            "allow_plugin_content": bool(allow_plugin_content),
        },
    )


def uiforge_commit_batch(
    batch_id: str = "",
    allow_plugin_content: bool = False,
) -> dict[str, Any]:
    """Commit the currently staged dry-run batch atomically."""
    payload: dict[str, Any] = {"allow_plugin_content": bool(allow_plugin_content)}
    if batch_id:
        payload["batch_id"] = batch_id
    return _http_request("POST", "commit_batch", payload)


def uiforge_rollback_batch() -> dict[str, Any]:
    """Discard the currently staged dry-run batch without modifying assets."""
    return _http_request("POST", "rollback_batch", {})


def uiforge_get_motion_presets() -> dict[str, Any]:
    """List built-in motion presets, custom agent motion recipes, and pending generation requests."""
    return _http_request("GET", "presets/motion")


def uiforge_add_motion_presets(
    presets: list[dict[str, Any]] | dict[str, Any],
    request_id: str = "",
) -> dict[str, Any]:
    """Validate and upsert custom agent motion recipe(s) into Saved/UIForgeStudio/CustomMotionPresets.json.

    Each recipe uses: preset_id, display_name, description, prompt, cycle_sec, and
    terms: [{channel, wave, freq, amp, phase, decay}]. Optional request_id clears a specific queued request.
    """
    payload = dict(presets) if isinstance(presets, dict) else {"presets": presets}
    if request_id:
        payload["request_id"] = request_id
    return _http_request("POST", "presets/motion", payload)


def uiforge_request_motion_presets(
    prompt: str,
    count: int = 3,
    element_name: str = "",
    theme_path: str = "",
) -> dict[str, Any]:
    """Queue a custom motion preset request (prompt, count, optional element_name & theme_path)."""
    payload: dict[str, Any] = {
        "prompt": prompt,
        "count": max(1, min(12, int(count))),
    }
    if element_name:
        payload["element_name"] = element_name
    if theme_path:
        payload["theme_path"] = theme_path
    return _http_request("POST", "presets/motion/request", payload)


def uiforge_get_pending_motion_requests() -> dict[str, Any]:
    """Return pending custom motion generation requests queued from the UI Forge Studio popup."""
    resp = _http_request("GET", "presets/motion")
    if not resp.get("ok", False):
        return resp
    reqs = resp.get("pending_requests", [])
    return {"ok": True, "count": len(reqs), "pending_requests": reqs}


def uiforge_get_overlay_presets() -> dict[str, Any]:
    """List built-in 11 overlay/aura shaders, custom agent overlay presets, and pending generation requests."""
    return _http_request("GET", "presets/overlay")


def uiforge_add_overlay_presets(
    presets: list[dict[str, Any]] | dict[str, Any],
    request_id: str = "",
) -> dict[str, Any]:
    """Validate and upsert custom agent overlay/aura preset(s) into Saved/UIForgeStudio/CustomOverlayPresets.json.

    Supports padding (-256..512 px; negative shrinks inward) and corner_radius (0.0..0.5).
    Optional request_id clears a specific queued request.
    """
    payload = dict(presets) if isinstance(presets, dict) else {"presets": presets}
    if request_id:
        payload["request_id"] = request_id
    return _http_request("POST", "presets/overlay", payload)


def uiforge_request_overlay_presets(
    prompt: str,
    count: int = 3,
    element_name: str = "",
    theme_path: str = "",
) -> dict[str, Any]:
    """Queue a custom overlay/aura preset request (prompt, count, optional element_name & theme_path)."""
    payload: dict[str, Any] = {
        "prompt": prompt,
        "count": max(1, min(12, int(count))),
    }
    if element_name:
        payload["element_name"] = element_name
    if theme_path:
        payload["theme_path"] = theme_path
    return _http_request("POST", "presets/overlay/request", payload)


def uiforge_get_pending_overlay_requests() -> dict[str, Any]:
    """Return pending custom overlay/aura generation requests queued from the UI Forge Studio popup."""
    resp = _http_request("GET", "presets/overlay")
    if not resp.get("ok", False):
        return resp
    reqs = resp.get("pending_requests", [])
    return {"ok": True, "count": len(reqs), "pending_requests": reqs}


def uiforge_get_pending_requests() -> dict[str, Any]:
    """Fetch both pending motion and pending overlay/aura generation requests in one call."""
    motion_resp = _http_request("GET", "presets/motion")
    overlay_resp = _http_request("GET", "presets/overlay")
    if not motion_resp.get("ok", False) and not overlay_resp.get("ok", False):
        return motion_resp
    motion_reqs = motion_resp.get("pending_requests", []) if motion_resp.get("ok", False) else []
    overlay_reqs = overlay_resp.get("pending_requests", []) if overlay_resp.get("ok", False) else []
    result: dict[str, Any] = {
        "ok": True,
        "count": len(motion_reqs) + len(overlay_reqs),
        "motion_requests": motion_reqs,
        "overlay_requests": overlay_reqs,
    }
    if not motion_resp.get("ok", False):
        result["motion_error"] = motion_resp.get("error", "Failed to fetch motion requests")
    if not overlay_resp.get("ok", False):
        result["overlay_error"] = overlay_resp.get("error", "Failed to fetch overlay requests")
    return result


def uiforge_list_projects() -> dict[str, Any]:
    """List UI project folders under /Game/UI/ with screens, default themes, and variant packs."""
    return _http_request("GET", "projects")


def uiforge_add_widget(
    widget_path: str,
    widget_type: str,
    name: str = "",
    x: float = 100.0,
    y: float = 100.0,
    width: float | None = None,
    height: float | None = None,
    z_order: int = 5,
    anchor: str = "TopLeft",
    text: str | None = None,
    font_size: int | None = None,
    text_color: dict[str, float] | list[float] | None = None,
    percent: float | None = None,
    fill_color: dict[str, float] | list[float] | None = None,
    visible: bool = True,
    theme_path: str = "",
    group_name: str = "",
    style: dict[str, Any] | None = None,
    parent_name: str = "",
    padding: dict[str, float] | list[float] | float | None = None,
) -> dict[str, Any]:
    """Add a UMG widget to a mutable /Game/... WidgetBlueprint, optionally seed/style a theme, and auto-refresh Studio.

    Supported widget_type values: Panel, Button, Text, Image, Bar, Overlay, HorizontalBox,
    VerticalBox, SizeBox, ScrollBox, Slider, CheckBox, TextInput.
    Default anchor is TopLeft so (x, y) is the exact top-left pixel coordinate on the 1600x900 canvas.
    """
    payload: dict[str, Any] = {
        "widget_path": widget_path,
        "widget_type": widget_type,
        "x": x,
        "y": y,
        "z_order": int(z_order),
        "anchor": anchor,
        "visible": bool(visible),
    }
    if name:
        payload["name"] = name
    if width is not None:
        payload["width"] = width
    if height is not None:
        payload["height"] = height
    if text is not None:
        payload["text"] = text
    if font_size is not None:
        payload["font_size"] = int(font_size)
    if text_color is not None:
        payload["text_color"] = text_color
    if percent is not None:
        payload["percent"] = percent
    if fill_color is not None:
        payload["fill_color"] = fill_color
    if theme_path:
        payload["theme_path"] = theme_path
    if group_name:
        payload["group_name"] = group_name
    if style is not None:
        payload["style"] = style
    if parent_name:
        payload["parent_name"] = parent_name
    if padding is not None:
        payload["padding"] = padding
    return _http_request("POST", "add_widget", payload)


def uiforge_remove_widget(
    widget_path: str,
    element_name: str,
    theme_path: str = "",
) -> dict[str, Any]:
    """Remove a widget (and its descendants) from a mutable /Game/... WidgetBlueprint and auto-refresh Studio."""
    payload: dict[str, Any] = {
        "widget_path": widget_path,
        "element_name": element_name,
    }
    if theme_path:
        payload["theme_path"] = theme_path
    return _http_request("POST", "remove_widget", payload)


# ---------------------------------------------------------------------------
# Widget CRUD (6 routes)
# ---------------------------------------------------------------------------

def uiforge_inspect_widget_tree(widget_path: str) -> dict[str, Any]:
    """Inspect the full WidgetTree hierarchy (names, classes, slots, layout, children) of a WidgetBlueprint."""
    return _http_request("POST", "inspect_widget_tree", {"widget_path": widget_path})


def uiforge_duplicate_widget(
    widget_path: str,
    element_name: str,
    theme_path: str = "",
    new_name: str = "",
    offset_x: float = 24.0,
    offset_y: float = 24.0,
    copy_theme_style: bool = True,
) -> dict[str, Any]:
    """Duplicate a widget (and descendants) inside a mutable /Game/... WidgetBlueprint and optionally copy its theme style."""
    payload: dict[str, Any] = {
        "widget_path": widget_path,
        "element_name": element_name,
        "offset_x": float(offset_x),
        "offset_y": float(offset_y),
        "copy_theme_style": bool(copy_theme_style),
    }
    if theme_path:
        payload["theme_path"] = theme_path
    if new_name:
        payload["new_name"] = new_name
    return _http_request("POST", "duplicate_widget", payload)


def uiforge_rename_widget(
    widget_path: str,
    element_name: str,
    new_name: str,
    theme_path: str = "",
) -> dict[str, Any]:
    """Rename a widget inside a mutable /Game/... WidgetBlueprint and migrate matching theme style keys."""
    payload: dict[str, Any] = {
        "widget_path": widget_path,
        "element_name": element_name,
        "new_name": new_name,
    }
    if theme_path:
        payload["theme_path"] = theme_path
    return _http_request("POST", "rename_widget", payload)


def uiforge_reparent_widget(
    widget_path: str,
    element_name: str,
    new_parent_name: str,
    anchor: str = "",
    x: float | None = None,
    y: float | None = None,
    width: float | None = None,
    height: float | None = None,
    z_order: int | None = None,
    padding: dict[str, float] | list[float] | float | None = None,
) -> dict[str, Any]:
    """Move a widget under a new parent panel inside a mutable /Game/... WidgetBlueprint with optional slot overrides."""
    payload: dict[str, Any] = {
        "widget_path": widget_path,
        "element_name": element_name,
        "new_parent_name": new_parent_name,
    }
    if anchor:
        payload["anchor"] = anchor
    if x is not None:
        payload["x"] = float(x)
    if y is not None:
        payload["y"] = float(y)
    if width is not None:
        payload["width"] = float(width)
    if height is not None:
        payload["height"] = float(height)
    if z_order is not None:
        payload["z_order"] = int(z_order)
    if padding is not None:
        payload["padding"] = padding
    return _http_request("POST", "reparent_widget", payload)


def uiforge_save_widget(widget_path: str) -> dict[str, Any]:
    """Compile and save a mutable /Game/... WidgetBlueprint package to disk."""
    return _http_request("POST", "save_widget", {"widget_path": widget_path})


def uiforge_remove_element_style(
    theme_path: str,
    element_name: str,
    prune_empty_groups: bool = False,
    dry_run: bool = False,
    allow_plugin_content: bool = False,
) -> dict[str, Any]:
    """Remove an element style entry from a theme DataAsset (optionally pruning empty groups)."""
    return _http_request(
        "POST",
        "remove_element_style",
        {
            "theme_path": theme_path,
            "element_name": element_name,
            "prune_empty_groups": bool(prune_empty_groups),
            "dry_run": bool(dry_run),
            "allow_plugin_content": bool(allow_plugin_content),
        },
    )


# ---------------------------------------------------------------------------
# Helper Routes (11 routes)
# ---------------------------------------------------------------------------

def uiforge_apply_overlay_preset(
    theme_path: str,
    element_name: str,
    preset_id: str,
    group_name: str = "Default",
    layer_name: str = "",
    dry_run: bool = False,
    allow_plugin_content: bool = False,
) -> dict[str, Any]:
    """Apply a built-in or custom adaptive overlay/aura preset as an FX layer on an element."""
    payload: dict[str, Any] = {
        "theme_path": theme_path,
        "element_name": element_name,
        "preset_id": preset_id,
        "group_name": group_name,
        "dry_run": bool(dry_run),
        "allow_plugin_content": bool(allow_plugin_content),
    }
    if layer_name:
        payload["layer_name"] = layer_name
    return _http_request("POST", "apply_overlay_preset", payload)


def uiforge_apply_custom_motion_preset(
    theme_path: str,
    element_name: str,
    preset_id: str,
    group_name: str = "Default",
    layer_name: str = "",
    dry_run: bool = False,
    allow_plugin_content: bool = False,
) -> dict[str, Any]:
    """Apply a custom agent motion recipe preset as an FX layer on an element."""
    payload: dict[str, Any] = {
        "theme_path": theme_path,
        "element_name": element_name,
        "preset_id": preset_id,
        "group_name": group_name,
        "dry_run": bool(dry_run),
        "allow_plugin_content": bool(allow_plugin_content),
    }
    if layer_name:
        payload["layer_name"] = layer_name
    return _http_request("POST", "apply_custom_motion_preset", payload)


def uiforge_delete_motion_preset(preset_id: str) -> dict[str, Any]:
    """Delete a custom motion recipe preset by preset_id from Saved/UIForgeStudio/CustomMotionPresets.json."""
    return _http_request("POST", "presets/motion/delete", {"preset_id": preset_id})


def uiforge_delete_overlay_preset(preset_id: str) -> dict[str, Any]:
    """Delete a custom overlay/aura preset by preset_id from Saved/UIForgeStudio/CustomOverlayPresets.json."""
    return _http_request("POST", "presets/overlay/delete", {"preset_id": preset_id})


def uiforge_audit_checklist(
    widget_path: str,
    theme_path: str = "",
) -> dict[str, Any]:
    """Run the automated Pro UI Checklist audit against a WidgetBlueprint (and optional theme)."""
    payload: dict[str, Any] = {"widget_path": widget_path}
    if theme_path:
        payload["theme_path"] = theme_path
    return _http_request("POST", "audit/checklist", payload)


def uiforge_audit_contrast(
    widget_path: str,
    theme_path: str = "",
    min_ratio: float = 4.5,
) -> dict[str, Any]:
    """Audit text-to-background WCAG contrast ratios across a WidgetBlueprint and optional theme."""
    payload: dict[str, Any] = {
        "widget_path": widget_path,
        "min_ratio": float(min_ratio),
    }
    if theme_path:
        payload["theme_path"] = theme_path
    return _http_request("POST", "audit/contrast", payload)


def uiforge_auto_fix_contrast(
    widget_path: str,
    theme_path: str,
    min_ratio: float = 4.5,
    dry_run: bool = False,
    allow_plugin_content: bool = False,
) -> dict[str, Any]:
    """Automatically adjust failing text colors in a theme to meet min_ratio WCAG contrast."""
    return _http_request(
        "POST",
        "audit/auto_fix_contrast",
        {
            "widget_path": widget_path,
            "theme_path": theme_path,
            "min_ratio": float(min_ratio),
            "dry_run": bool(dry_run),
            "allow_plugin_content": bool(allow_plugin_content),
        },
    )


def uiforge_audit_binding(
    widget_path: str,
    theme_path: str = "",
) -> dict[str, Any]:
    """Report missing, orphaned, or mismatched widget-to-theme element bindings."""
    payload: dict[str, Any] = {"widget_path": widget_path}
    if theme_path:
        payload["theme_path"] = theme_path
    return _http_request("POST", "audit/binding", payload)


def uiforge_wrap_safe_zone(widget_path: str) -> dict[str, Any]:
    """Wrap the root canvas of a mutable /Game/... WidgetBlueprint in a USafeZone container."""
    return _http_request("POST", "wrap_safe_zone", {"widget_path": widget_path})


def uiforge_create_project(
    project_name: str,
    template_id: str = "",
) -> dict[str, Any]:
    """Create a new UI project folder under /Game/UI/<project_name>/ (optionally seeded from a template)."""
    payload: dict[str, Any] = {"project_name": project_name}
    if template_id:
        payload["template_id"] = template_id
    return _http_request("POST", "projects/create", payload)


def uiforge_duplicate_project_variant(
    project_name: str,
    variant_name: str,
    source_theme_path: str = "",
) -> dict[str, Any]:
    """Duplicate a project's theme into a new seasonal/event variant pack under /Game/UI/<project_name>/Variants/."""
    payload: dict[str, Any] = {
        "project_name": project_name,
        "variant_name": variant_name,
    }
    if source_theme_path:
        payload["source_theme_path"] = source_theme_path
    return _http_request("POST", "projects/duplicate_variant", payload)


# ---------------------------------------------------------------------------
# FastMCP Path (Optional) + Stdlib JSON-RPC 2.0 Fallback
# ---------------------------------------------------------------------------

def _run_fastmcp() -> bool:
    try:
        from mcp.server.fastmcp import FastMCP  # type: ignore
    except ImportError:
        return False

    mcp = FastMCP("UIForgeStudio")
    # Existing (27 routes + 3 convenience queue helpers)
    mcp.tool()(uiforge_ping)
    mcp.tool()(uiforge_catalog)
    mcp.tool()(uiforge_list_themes)
    mcp.tool()(uiforge_list_materials)
    mcp.tool()(uiforge_list_textures)
    mcp.tool()(uiforge_list_presets)
    mcp.tool()(uiforge_pending_batch)
    mcp.tool()(uiforge_inspect_theme)
    mcp.tool()(uiforge_scan_widget)
    mcp.tool()(uiforge_set_element_style)
    mcp.tool()(uiforge_add_fx_layer)
    mcp.tool()(uiforge_remove_fx_layer)
    mcp.tool()(uiforge_clear_fx_layers)
    mcp.tool()(uiforge_apply_quick_preset)
    mcp.tool()(uiforge_set_global_settings)
    mcp.tool()(uiforge_save_theme)
    mcp.tool()(uiforge_batch)
    mcp.tool()(uiforge_commit_batch)
    mcp.tool()(uiforge_rollback_batch)
    mcp.tool()(uiforge_get_motion_presets)
    mcp.tool()(uiforge_add_motion_presets)
    mcp.tool()(uiforge_request_motion_presets)
    mcp.tool()(uiforge_get_pending_motion_requests)
    mcp.tool()(uiforge_get_overlay_presets)
    mcp.tool()(uiforge_add_overlay_presets)
    mcp.tool()(uiforge_request_overlay_presets)
    mcp.tool()(uiforge_get_pending_overlay_requests)
    mcp.tool()(uiforge_get_pending_requests)
    mcp.tool()(uiforge_list_projects)
    mcp.tool()(uiforge_add_widget)
    mcp.tool()(uiforge_remove_widget)
    # Widget CRUD (6 routes)
    mcp.tool()(uiforge_inspect_widget_tree)
    mcp.tool()(uiforge_duplicate_widget)
    mcp.tool()(uiforge_rename_widget)
    mcp.tool()(uiforge_reparent_widget)
    mcp.tool()(uiforge_save_widget)
    mcp.tool()(uiforge_remove_element_style)
    # Helper Routes (11 routes)
    mcp.tool()(uiforge_apply_overlay_preset)
    mcp.tool()(uiforge_apply_custom_motion_preset)
    mcp.tool()(uiforge_delete_motion_preset)
    mcp.tool()(uiforge_delete_overlay_preset)
    mcp.tool()(uiforge_audit_checklist)
    mcp.tool()(uiforge_audit_contrast)
    mcp.tool()(uiforge_auto_fix_contrast)
    mcp.tool()(uiforge_audit_binding)
    mcp.tool()(uiforge_wrap_safe_zone)
    mcp.tool()(uiforge_create_project)
    mcp.tool()(uiforge_duplicate_project_variant)
    mcp.run(transport="stdio")
    return True


TOOL_DEFS: list[dict[str, Any]] = [
    {
        "name": "uiforge_ping",
        "description": "Check connectivity and version of the UE 5.5-5.9 UI Forge Studio Editor bridge.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_catalog",
        "description": "Return compact bridge schema, cached asset counts, routes, and built-in presets.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_list_themes",
        "description": "List all UUIForgeThemeDataAsset assets in /UIForgeStudio and /Game.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_list_materials",
        "description": "List valid MD_UI MaterialInterface assets (paginated, filterable by scope and search).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "limit": {"type": "integer", "minimum": 1, "maximum": 200, "default": 200},
                "offset": {"type": "integer", "minimum": 0, "default": 0},
                "scope": {"type": "string", "default": "all", "description": "all, plugin, or project"},
                "search": {"type": "string", "default": ""},
            },
        },
    },
    {
        "name": "uiforge_list_textures",
        "description": "List UTexture2D UI sprite assets (paginated, filterable by scope and search).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "limit": {"type": "integer", "minimum": 1, "maximum": 200, "default": 200},
                "offset": {"type": "integer", "minimum": 0, "default": 0},
                "scope": {"type": "string", "default": "all", "description": "all, plugin, or project"},
                "search": {"type": "string", "default": ""},
            },
        },
    },
    {
        "name": "uiforge_list_presets",
        "description": "List valid MD_UI MaterialInterface assets (paginated) alongside built-in quick presets (legacy/convenience route).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "limit": {"type": "integer", "minimum": 1, "maximum": 200, "default": 200},
                "offset": {"type": "integer", "minimum": 0, "default": 0},
            },
        },
    },
    {
        "name": "uiforge_pending_batch",
        "description": "Inspect the currently staged dry-run batch (batch_id, theme_path, ops, diff).",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_inspect_theme",
        "description": "Inspect all global settings, groups, and element styles inside a UUIForgeThemeDataAsset.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string", "description": "Asset path like /UIForgeStudio/Demo/DA_UIF_Theme_NeonCyber2026"}
            },
            "required": ["theme_path"],
        },
    },
    {
        "name": "uiforge_scan_widget",
        "description": "Scan a WidgetBlueprint's WidgetTree for visual controls and optionally seed missing entries into a theme.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "widget_path": {"type": "string", "description": "WidgetBlueprint path like /UIForgeStudio/Demo/WBP_UIF_Showcase"},
                "theme_path": {"type": "string", "description": "Optional theme path to populate"},
                "group_name": {"type": "string", "default": "Default"},
                "allow_plugin_content": {"type": "boolean", "default": False, "description": "Set true only to explicitly mutate /UIForgeStudio/ demo assets."},
            },
            "required": ["widget_path"],
        },
    },
    {
        "name": "uiforge_set_element_style",
        "description": "Create or update an element's style inside a theme DataAsset (supports dry_run, Undo, and live refresh).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string"},
                "element_name": {"type": "string"},
                "group_name": {"type": "string", "default": "Default"},
                "dry_run": {"type": "boolean", "default": False},
                "allow_plugin_content": {"type": "boolean", "default": False, "description": "Required true to mutate /UIForgeStudio/ plugin demo themes."},
                "style": {
                    "type": "object",
                    "description": (
                        "Partial FUIForgeElementStyle fields (v2.9.0): bVisible, bClickThrough, FollowButtonElement, bLocked, bOverrideAnchor, AnchorPreset, "
                        "PositionOffset, SizeOverride, Scale2D, RotationAngle, bOverrideZOrder, ZOrder, bAllowOverhang, "
                        "TintColor, HueShift (-180..180), Saturation (0..2), Brightness (0.2..2.0), "
                        "8 sprites (IdleSprite, HoveredSprite, PressedSprite, DisabledSprite, ActiveSprite, "
                        "ActiveHoveredSprite, ActivePressedSprite, ActiveDisabledSprite), "
                        "bUse9Slice, bUseGlobalSliceMargin, SliceMargin, NineSliceBorderScale (0.05..2.0), nine_slice_px ({enabled, left_px, top_px, right_px, bottom_px, border_scale}), "
                        "4 materials (IdleMaterial, HoveredMaterial, PressedMaterial, ActiveMaterial), "
                        "bEnableMaterialAnimation, AnimSpeedMultiplier, bOverrideShaderFX, WaveAmplitude, GlowIntensity, "
                        "material_fx ({enabled, WaveAmplitude, LiquidSpeed, GlowIntensity, FrothDensity, BorderThickness, BevelRadius, TintColor}), "
                        "bOverrideJuice, HoverScale, PressScale, IdlePulseAmplitude, IdlePulseSpeed, "
                        "bOverrideText, TextOverride, bOverrideTextColor, TextColor, bOverrideFontSize, FontSize, "
                        "bOverrideTextOutline, OutlineSize, OutlineColor, FontObject (UFont path or \"\" to clear), "
                        "TypefaceName, FontMaterial (MD_UI material path or \"\" to clear), "
                        "bOverrideTextShadow (bool), ShadowOffset ({x, y} in -32..32), ShadowColor ({r, g, b, a}), "
                        "bOverrideJustification, TextJustification (Left|Center|Right), "
                        "bOverrideAutoWrapText, bAutoWrapText, bAutoShrinkText, "
                        "interactive controls (bEnableSliderActiveFill, SliderFillColor, SliderFillHeight [0..64], "
                        "SliderFillInset [-1..256], SliderFillOffsetY [-64..64], SliderFillCornerRadius [0..32], "
                        "SliderThumbScale [0.25..3.0], SliderTravelStart [-1..256], SliderTravelEnd [-1..256], "
                        "LinkedValueTextElement, SliderValueFormat, "
                        "InputTextPadding ({x, y}, -1=Auto)), "
                        "audio ({HoveredSound, PressedSound, LockedClickSound}), "
                        "accessibility ({bEnableFocusRing, FocusRingColor, bEnableDoubleTapGuard, DoubleTapCooldownSec, bAutoWrapText, bAutoShrinkText}), "
                        "and FXLayers (incl. CustomMotionRecipe, bIsOverlayEffect, negative inward OverlayPadding [-256..512], "
                        "OverlayScale, OverlayFeather, OverlayCornerRadius [0.0..0.5], OverlayColor)."
                    ),
                },
            },
            "required": ["theme_path", "element_name", "style"],
        },
    },
    {
        "name": "uiforge_add_fx_layer",
        "description": (
            "Add or update a stackable FX animation or adaptive Overlay/Aura layer (incl. CustomMotionRecipe, "
            "bIsOverlayEffect, OverlayPadding in -256..512 px where negative shrinks inward, OverlayScale, "
            "OverlayFeather, OverlayCornerRadius in 0.0..0.5, and OverlayColor) on an element."
        ),
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string"},
                "element_name": {"type": "string"},
                "group_name": {"type": "string", "default": "Default"},
                "layer": {
                    "type": "object",
                    "description": (
                        "FX layer fields: LayerName, bEnabled, LayerType, Material, Sprite, BlendMode, Opacity, "
                        "Speed, Intensity, TintColor, ZOffset, CustomMotionRecipe, bIsOverlayEffect, "
                        "OverlayPadding ({x, y} or number in -256..512 px; negative shrinks inward), "
                        "OverlayScale (0.05..16.0), OverlayFeather (0.0..1.0), "
                        "OverlayCornerRadius (0.0..0.5 rounded/pill cutout), OverlayColor."
                    ),
                },
                "dry_run": {"type": "boolean", "default": False},
                "allow_plugin_content": {"type": "boolean", "default": False},
            },
            "required": ["theme_path", "element_name", "layer"],
        },
    },
    {
        "name": "uiforge_remove_fx_layer",
        "description": "Remove a named FX layer from an element.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string"},
                "element_name": {"type": "string"},
                "layer_name": {"type": "string"},
                "group_name": {"type": "string", "default": "Default"},
                "dry_run": {"type": "boolean", "default": False},
                "allow_plugin_content": {"type": "boolean", "default": False},
            },
            "required": ["theme_path", "element_name", "layer_name"],
        },
    },
    {
        "name": "uiforge_clear_fx_layers",
        "description": "Remove all FX layers from an element.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string"},
                "element_name": {"type": "string"},
                "group_name": {"type": "string", "default": "Default"},
                "dry_run": {"type": "boolean", "default": False},
                "allow_plugin_content": {"type": "boolean", "default": False},
            },
            "required": ["theme_path", "element_name"],
        },
    },
    {
        "name": "uiforge_apply_quick_preset",
        "description": "Apply a built-in quick animation/material preset (or 'None' to clear/reset).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string"},
                "element_name": {"type": "string"},
                "preset_id": {"type": "string"},
                "group_name": {"type": "string", "default": "Default"},
                "dry_run": {"type": "boolean", "default": False},
                "allow_plugin_content": {"type": "boolean", "default": False},
            },
            "required": ["theme_path", "element_name", "preset_id"],
        },
    },
    {
        "name": "uiforge_set_global_settings",
        "description": "Update global animation, hover/press juice, 9-slice margin, GenrePack, or fallback UI materials on a theme DataAsset.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string"},
                "settings": {"type": "object"},
                "dry_run": {"type": "boolean", "default": False},
                "allow_plugin_content": {"type": "boolean", "default": False},
            },
            "required": ["theme_path", "settings"],
        },
    },
    {
        "name": "uiforge_save_theme",
        "description": "Save a modified UUIForgeThemeDataAsset package to disk.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string"},
                "allow_plugin_content": {"type": "boolean", "default": False},
            },
            "required": ["theme_path"],
        },
    },
    {
        "name": "uiforge_batch",
        "description": "Validate and apply or dry-run stage up to 256 theme operations in one Undo transaction.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string"},
                "ops": {"type": "array", "items": {"type": "object"}},
                "dry_run": {"type": "boolean", "default": False},
                "transaction_name": {"type": "string", "default": "UI Forge MCP: Batch Edit"},
                "allow_plugin_content": {"type": "boolean", "default": False},
            },
            "required": ["theme_path", "ops"],
        },
    },
    {
        "name": "uiforge_commit_batch",
        "description": "Commit the currently staged dry-run batch atomically.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "batch_id": {"type": "string", "default": ""},
                "allow_plugin_content": {"type": "boolean", "default": False},
            },
        },
    },
    {
        "name": "uiforge_rollback_batch",
        "description": "Discard the currently staged dry-run batch without modifying assets.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_get_motion_presets",
        "description": "List built-in motion presets, custom agent motion recipes, and pending generation requests.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_add_motion_presets",
        "description": (
            "Validate and upsert custom motion recipe(s) into Saved/UIForgeStudio/CustomMotionPresets.json. "
            "Schema: preset_id, display_name, description, prompt, cycle_sec, "
            "terms: [{channel, wave, freq, amp, phase, decay}]. Optional request_id."
        ),
        "inputSchema": {
            "type": "object",
            "properties": {
                "presets": {"description": "Array of recipe objects or {'presets': [...]}"},
                "request_id": {"type": "string", "default": "", "description": "Optional queued request ID to mark fulfilled."},
            },
            "required": ["presets"],
        },
    },
    {
        "name": "uiforge_request_motion_presets",
        "description": "Queue a custom motion generation request for agent-initiated fulfillment.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "prompt": {"type": "string"},
                "count": {"type": "integer", "minimum": 1, "maximum": 12, "default": 3},
                "element_name": {"type": "string", "default": ""},
                "theme_path": {"type": "string", "default": ""},
            },
            "required": ["prompt"],
        },
    },
    {
        "name": "uiforge_get_pending_motion_requests",
        "description": "Return pending custom motion generation requests queued from the UI Forge Studio popup.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_get_overlay_presets",
        "description": "List built-in 11 overlay/aura shaders, custom agent overlay presets, and pending generation requests.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_add_overlay_presets",
        "description": "Validate and upsert custom overlay/aura preset(s) into Saved/UIForgeStudio/CustomOverlayPresets.json (supports padding -256..512 and corner_radius 0.0..0.5).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "presets": {"description": "Array of overlay preset objects or {'presets': [...]}"},
                "request_id": {"type": "string", "default": "", "description": "Optional queued request ID to mark fulfilled."},
            },
            "required": ["presets"],
        },
    },
    {
        "name": "uiforge_request_overlay_presets",
        "description": "Queue a custom overlay/aura generation request for agent-initiated fulfillment.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "prompt": {"type": "string"},
                "count": {"type": "integer", "minimum": 1, "maximum": 12, "default": 3},
                "element_name": {"type": "string", "default": ""},
                "theme_path": {"type": "string", "default": ""},
            },
            "required": ["prompt"],
        },
    },
    {
        "name": "uiforge_get_pending_overlay_requests",
        "description": "Return pending custom overlay/aura generation requests queued from the UI Forge Studio popup.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_get_pending_requests",
        "description": "Fetch both pending motion_requests and pending overlay_requests queued from UI Forge Studio.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_list_projects",
        "description": "List UI project folders under /Game/UI/ with screens, default themes, and variant names.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_add_widget",
        "description": (
            "Add a UMG widget (Panel, Button, Text, Image, Bar, Overlay, HorizontalBox, VerticalBox, "
            "SizeBox, ScrollBox, Slider, CheckBox, TextInput) to a mutable /Game/... WidgetBlueprint, "
            "optionally seed and style it in a mutable /Game/... theme asset, and auto-refresh the live Studio canvas."
        ),
        "inputSchema": {
            "type": "object",
            "properties": {
                "widget_path": {"type": "string", "description": "Mutable /Game/... WidgetBlueprint path"},
                "widget_type": {
                    "type": "string",
                    "description": "Panel, Button, Text, Image, Bar, Overlay, HorizontalBox, VerticalBox, SizeBox, ScrollBox, Slider, CheckBox, or TextInput",
                },
                "name": {"type": "string", "description": "Optional widget name (auto-generated if omitted)"},
                "x": {"type": "number", "default": 100.0},
                "y": {"type": "number", "default": 100.0},
                "width": {"type": "number", "description": "Width in px [8..4096] (per-type default if omitted)"},
                "height": {"type": "number", "description": "Height in px [8..4096] (per-type default if omitted)"},
                "z_order": {"type": "integer", "default": 5},
                "anchor": {
                    "type": "string",
                    "default": "TopLeft",
                    "description": "TopLeft, TopCenter, TopRight, CenterLeft, Center, CenterRight, BottomLeft, BottomCenter, BottomRight, or StretchFill",
                },
                "text": {"type": "string", "description": "Optional label/hint text (max 256 chars)"},
                "font_size": {"type": "integer", "description": "Font size [8..96], default 18"},
                "text_color": {"description": "RGBA object {r,g,b,a} or [r,g,b,a]"},
                "percent": {"type": "number", "description": "Fill percent [0..1] for Bar/Slider"},
                "fill_color": {"description": "RGBA object {r,g,b,a} or [r,g,b,a] for Bar/Panel/Image/Button"},
                "visible": {"type": "boolean", "default": True},
                "theme_path": {"type": "string", "description": "Optional mutable /Game/... theme DataAsset path to seed"},
                "group_name": {"type": "string", "description": "Optional theme group override (semantic group by default)"},
                "style": {"type": "object", "description": "Optional partial FUIForgeElementStyle applied immediately when theme_path is set"},
                "parent_name": {"type": "string", "default": "", "description": "Optional parent panel widget name (defaults to RootCanvas)"},
                "padding": {"description": "Optional slot padding (number, [l,t,r,b], or {left,top,right,bottom})"},
            },
            "required": ["widget_path", "widget_type"],
        },
    },
    {
        "name": "uiforge_remove_widget",
        "description": "Remove a widget (and descendants) from a mutable /Game/... WidgetBlueprint, optionally clean matching entries from a mutable /Game/... theme asset, and auto-refresh the live Studio canvas.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "widget_path": {"type": "string", "description": "Mutable /Game/... WidgetBlueprint path"},
                "element_name": {"type": "string", "description": "Widget name to remove (root widgets are protected)"},
                "theme_path": {"type": "string", "description": "Optional mutable /Game/... theme DataAsset path to remove matching element keys from"},
            },
            "required": ["widget_path", "element_name"],
        },
    },
    # Widget CRUD (6)
    {
        "name": "uiforge_inspect_widget_tree",
        "description": "Inspect the full WidgetTree hierarchy (names, classes, slots, layout, children) of a WidgetBlueprint.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "widget_path": {"type": "string"},
            },
            "required": ["widget_path"],
        },
    },
    {
        "name": "uiforge_duplicate_widget",
        "description": "Duplicate a widget (and descendants) inside a mutable /Game/... WidgetBlueprint and optionally copy its theme style.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "widget_path": {"type": "string"},
                "element_name": {"type": "string"},
                "theme_path": {"type": "string", "default": ""},
                "new_name": {"type": "string", "default": ""},
                "offset_x": {"type": "number", "default": 24.0},
                "offset_y": {"type": "number", "default": 24.0},
                "copy_theme_style": {"type": "boolean", "default": True},
            },
            "required": ["widget_path", "element_name"],
        },
    },
    {
        "name": "uiforge_rename_widget",
        "description": "Rename a widget inside a mutable /Game/... WidgetBlueprint and migrate matching theme style keys.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "widget_path": {"type": "string"},
                "element_name": {"type": "string"},
                "new_name": {"type": "string"},
                "theme_path": {"type": "string", "default": ""},
            },
            "required": ["widget_path", "element_name", "new_name"],
        },
    },
    {
        "name": "uiforge_reparent_widget",
        "description": "Move a widget under a new parent panel inside a mutable /Game/... WidgetBlueprint with optional slot overrides.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "widget_path": {"type": "string"},
                "element_name": {"type": "string"},
                "new_parent_name": {"type": "string"},
                "anchor": {"type": "string", "default": ""},
                "x": {"type": "number"},
                "y": {"type": "number"},
                "width": {"type": "number"},
                "height": {"type": "number"},
                "z_order": {"type": "integer"},
                "padding": {"description": "Optional slot padding (number, [l,t,r,b], or {left,top,right,bottom})"},
            },
            "required": ["widget_path", "element_name", "new_parent_name"],
        },
    },
    {
        "name": "uiforge_save_widget",
        "description": "Compile and save a mutable /Game/... WidgetBlueprint package to disk.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "widget_path": {"type": "string"},
            },
            "required": ["widget_path"],
        },
    },
    {
        "name": "uiforge_remove_element_style",
        "description": "Remove an element style entry from a theme DataAsset (optionally pruning empty groups).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string"},
                "element_name": {"type": "string"},
                "prune_empty_groups": {"type": "boolean", "default": False},
                "dry_run": {"type": "boolean", "default": False},
                "allow_plugin_content": {"type": "boolean", "default": False},
            },
            "required": ["theme_path", "element_name"],
        },
    },
    # Helper Routes (11)
    {
        "name": "uiforge_apply_overlay_preset",
        "description": "Apply a built-in or custom adaptive overlay/aura preset as an FX layer on an element.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string"},
                "element_name": {"type": "string"},
                "preset_id": {"type": "string"},
                "group_name": {"type": "string", "default": "Default"},
                "layer_name": {"type": "string", "default": ""},
                "dry_run": {"type": "boolean", "default": False},
                "allow_plugin_content": {"type": "boolean", "default": False},
            },
            "required": ["theme_path", "element_name", "preset_id"],
        },
    },
    {
        "name": "uiforge_apply_custom_motion_preset",
        "description": "Apply a custom agent motion recipe preset as an FX layer on an element.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string"},
                "element_name": {"type": "string"},
                "preset_id": {"type": "string"},
                "group_name": {"type": "string", "default": "Default"},
                "layer_name": {"type": "string", "default": ""},
                "dry_run": {"type": "boolean", "default": False},
                "allow_plugin_content": {"type": "boolean", "default": False},
            },
            "required": ["theme_path", "element_name", "preset_id"],
        },
    },
    {
        "name": "uiforge_delete_motion_preset",
        "description": "Delete a custom motion recipe preset by preset_id from Saved/UIForgeStudio/CustomMotionPresets.json.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "preset_id": {"type": "string"},
            },
            "required": ["preset_id"],
        },
    },
    {
        "name": "uiforge_delete_overlay_preset",
        "description": "Delete a custom overlay/aura preset by preset_id from Saved/UIForgeStudio/CustomOverlayPresets.json.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "preset_id": {"type": "string"},
            },
            "required": ["preset_id"],
        },
    },
    {
        "name": "uiforge_audit_checklist",
        "description": "Run the automated Pro UI Checklist audit against a WidgetBlueprint (and optional theme).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "widget_path": {"type": "string"},
                "theme_path": {"type": "string", "default": ""},
            },
            "required": ["widget_path"],
        },
    },
    {
        "name": "uiforge_audit_contrast",
        "description": "Audit text-to-background WCAG contrast ratios across a WidgetBlueprint and optional theme.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "widget_path": {"type": "string"},
                "theme_path": {"type": "string", "default": ""},
                "min_ratio": {"type": "number", "default": 4.5},
            },
            "required": ["widget_path"],
        },
    },
    {
        "name": "uiforge_auto_fix_contrast",
        "description": "Automatically adjust failing text colors in a theme to meet min_ratio WCAG contrast.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "widget_path": {"type": "string"},
                "theme_path": {"type": "string"},
                "min_ratio": {"type": "number", "default": 4.5},
                "dry_run": {"type": "boolean", "default": False},
                "allow_plugin_content": {"type": "boolean", "default": False},
            },
            "required": ["widget_path", "theme_path"],
        },
    },
    {
        "name": "uiforge_audit_binding",
        "description": "Report missing, orphaned, or mismatched widget-to-theme element bindings.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "widget_path": {"type": "string"},
                "theme_path": {"type": "string", "default": ""},
            },
            "required": ["widget_path"],
        },
    },
    {
        "name": "uiforge_wrap_safe_zone",
        "description": "Wrap the root canvas of a mutable /Game/... WidgetBlueprint in a USafeZone container.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "widget_path": {"type": "string"},
            },
            "required": ["widget_path"],
        },
    },
    {
        "name": "uiforge_create_project",
        "description": "Create a new UI project folder under /Game/UI/<project_name>/ (optionally seeded from a template).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "project_name": {"type": "string"},
                "template_id": {"type": "string", "default": ""},
            },
            "required": ["project_name"],
        },
    },
    {
        "name": "uiforge_duplicate_project_variant",
        "description": "Duplicate a project's theme into a new seasonal/event variant pack under /Game/UI/<project_name>/Variants/.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "project_name": {"type": "string"},
                "variant_name": {"type": "string"},
                "source_theme_path": {"type": "string", "default": ""},
            },
            "required": ["project_name", "variant_name"],
        },
    },
]

TOOL_DISPATCH = {
    "uiforge_ping": lambda args: uiforge_ping(),
    "uiforge_catalog": lambda args: uiforge_catalog(),
    "uiforge_list_themes": lambda args: uiforge_list_themes(),
    "uiforge_list_materials": lambda args: uiforge_list_materials(
        args.get("limit", 200),
        args.get("offset", 0),
        args.get("scope", "all"),
        args.get("search", ""),
    ),
    "uiforge_list_textures": lambda args: uiforge_list_textures(
        args.get("limit", 200),
        args.get("offset", 0),
        args.get("scope", "all"),
        args.get("search", ""),
    ),
    "uiforge_list_presets": lambda args: uiforge_list_presets(
        args.get("limit", 200),
        args.get("offset", 0),
    ),
    "uiforge_pending_batch": lambda args: uiforge_pending_batch(),
    "uiforge_inspect_theme": lambda args: uiforge_inspect_theme(args["theme_path"]),
    "uiforge_scan_widget": lambda args: uiforge_scan_widget(
        args["widget_path"],
        args.get("theme_path", ""),
        args.get("group_name", "Default"),
        args.get("allow_plugin_content", False),
    ),
    "uiforge_set_element_style": lambda args: uiforge_set_element_style(
        args["theme_path"],
        args["element_name"],
        args["style"],
        args.get("group_name", "Default"),
        args.get("dry_run", False),
        args.get("allow_plugin_content", False),
    ),
    "uiforge_add_fx_layer": lambda args: uiforge_add_fx_layer(
        args["theme_path"],
        args["element_name"],
        args["layer"],
        args.get("group_name", "Default"),
        args.get("dry_run", False),
        args.get("allow_plugin_content", False),
    ),
    "uiforge_remove_fx_layer": lambda args: uiforge_remove_fx_layer(
        args["theme_path"],
        args["element_name"],
        args["layer_name"],
        args.get("group_name", "Default"),
        args.get("dry_run", False),
        args.get("allow_plugin_content", False),
    ),
    "uiforge_clear_fx_layers": lambda args: uiforge_clear_fx_layers(
        args["theme_path"],
        args["element_name"],
        args.get("group_name", "Default"),
        args.get("dry_run", False),
        args.get("allow_plugin_content", False),
    ),
    "uiforge_apply_quick_preset": lambda args: uiforge_apply_quick_preset(
        args["theme_path"],
        args["element_name"],
        args["preset_id"],
        args.get("group_name", "Default"),
        args.get("dry_run", False),
        args.get("allow_plugin_content", False),
    ),
    "uiforge_set_global_settings": lambda args: uiforge_set_global_settings(
        args["theme_path"],
        args["settings"],
        args.get("dry_run", False),
        args.get("allow_plugin_content", False),
    ),
    "uiforge_save_theme": lambda args: uiforge_save_theme(
        args["theme_path"],
        args.get("allow_plugin_content", False),
    ),
    "uiforge_batch": lambda args: uiforge_batch(
        args["theme_path"],
        args["ops"],
        args.get("dry_run", False),
        args.get("transaction_name", "UI Forge MCP: Batch Edit"),
        args.get("allow_plugin_content", False),
    ),
    "uiforge_commit_batch": lambda args: uiforge_commit_batch(
        args.get("batch_id", ""),
        args.get("allow_plugin_content", False),
    ),
    "uiforge_rollback_batch": lambda args: uiforge_rollback_batch(),
    "uiforge_get_motion_presets": lambda args: uiforge_get_motion_presets(),
    "uiforge_add_motion_presets": lambda args: uiforge_add_motion_presets(
        args["presets"],
        args.get("request_id", ""),
    ),
    "uiforge_request_motion_presets": lambda args: uiforge_request_motion_presets(
        args["prompt"],
        args.get("count", 3),
        args.get("element_name", ""),
        args.get("theme_path", ""),
    ),
    "uiforge_get_pending_motion_requests": lambda args: uiforge_get_pending_motion_requests(),
    "uiforge_get_overlay_presets": lambda args: uiforge_get_overlay_presets(),
    "uiforge_add_overlay_presets": lambda args: uiforge_add_overlay_presets(
        args["presets"],
        args.get("request_id", ""),
    ),
    "uiforge_request_overlay_presets": lambda args: uiforge_request_overlay_presets(
        args["prompt"],
        args.get("count", 3),
        args.get("element_name", ""),
        args.get("theme_path", ""),
    ),
    "uiforge_get_pending_overlay_requests": lambda args: uiforge_get_pending_overlay_requests(),
    "uiforge_get_pending_requests": lambda args: uiforge_get_pending_requests(),
    "uiforge_list_projects": lambda args: uiforge_list_projects(),
    "uiforge_add_widget": lambda args: uiforge_add_widget(
        args["widget_path"],
        args["widget_type"],
        args.get("name", ""),
        args.get("x", 100.0),
        args.get("y", 100.0),
        args.get("width"),
        args.get("height"),
        args.get("z_order", 5),
        args.get("anchor", "TopLeft"),
        args.get("text"),
        args.get("font_size"),
        args.get("text_color"),
        args.get("percent"),
        args.get("fill_color"),
        args.get("visible", True),
        args.get("theme_path", ""),
        args.get("group_name", ""),
        args.get("style"),
        args.get("parent_name", ""),
        args.get("padding"),
    ),
    "uiforge_remove_widget": lambda args: uiforge_remove_widget(
        args["widget_path"],
        args["element_name"],
        args.get("theme_path", ""),
    ),
    # Widget CRUD (6)
    "uiforge_inspect_widget_tree": lambda args: uiforge_inspect_widget_tree(args["widget_path"]),
    "uiforge_duplicate_widget": lambda args: uiforge_duplicate_widget(
        args["widget_path"],
        args["element_name"],
        args.get("theme_path", ""),
        args.get("new_name", ""),
        args.get("offset_x", 24.0),
        args.get("offset_y", 24.0),
        args.get("copy_theme_style", True),
    ),
    "uiforge_rename_widget": lambda args: uiforge_rename_widget(
        args["widget_path"],
        args["element_name"],
        args["new_name"],
        args.get("theme_path", ""),
    ),
    "uiforge_reparent_widget": lambda args: uiforge_reparent_widget(
        args["widget_path"],
        args["element_name"],
        args["new_parent_name"],
        args.get("anchor", ""),
        args.get("x"),
        args.get("y"),
        args.get("width"),
        args.get("height"),
        args.get("z_order"),
        args.get("padding"),
    ),
    "uiforge_save_widget": lambda args: uiforge_save_widget(args["widget_path"]),
    "uiforge_remove_element_style": lambda args: uiforge_remove_element_style(
        args["theme_path"],
        args["element_name"],
        args.get("prune_empty_groups", False),
        args.get("dry_run", False),
        args.get("allow_plugin_content", False),
    ),
    # Helper Routes (11)
    "uiforge_apply_overlay_preset": lambda args: uiforge_apply_overlay_preset(
        args["theme_path"],
        args["element_name"],
        args["preset_id"],
        args.get("group_name", "Default"),
        args.get("layer_name", ""),
        args.get("dry_run", False),
        args.get("allow_plugin_content", False),
    ),
    "uiforge_apply_custom_motion_preset": lambda args: uiforge_apply_custom_motion_preset(
        args["theme_path"],
        args["element_name"],
        args["preset_id"],
        args.get("group_name", "Default"),
        args.get("layer_name", ""),
        args.get("dry_run", False),
        args.get("allow_plugin_content", False),
    ),
    "uiforge_delete_motion_preset": lambda args: uiforge_delete_motion_preset(args["preset_id"]),
    "uiforge_delete_overlay_preset": lambda args: uiforge_delete_overlay_preset(args["preset_id"]),
    "uiforge_audit_checklist": lambda args: uiforge_audit_checklist(
        args["widget_path"],
        args.get("theme_path", ""),
    ),
    "uiforge_audit_contrast": lambda args: uiforge_audit_contrast(
        args["widget_path"],
        args.get("theme_path", ""),
        args.get("min_ratio", 4.5),
    ),
    "uiforge_auto_fix_contrast": lambda args: uiforge_auto_fix_contrast(
        args["widget_path"],
        args["theme_path"],
        args.get("min_ratio", 4.5),
        args.get("dry_run", False),
        args.get("allow_plugin_content", False),
    ),
    "uiforge_audit_binding": lambda args: uiforge_audit_binding(
        args["widget_path"],
        args.get("theme_path", ""),
    ),
    "uiforge_wrap_safe_zone": lambda args: uiforge_wrap_safe_zone(args["widget_path"]),
    "uiforge_create_project": lambda args: uiforge_create_project(
        args["project_name"],
        args.get("template_id", ""),
    ),
    "uiforge_duplicate_project_variant": lambda args: uiforge_duplicate_project_variant(
        args["project_name"],
        args["variant_name"],
        args.get("source_theme_path", ""),
    ),
}


def _write_jsonrpc(msg: dict[str, Any], use_content_length: bool) -> None:
    payload_bytes = json.dumps(msg, ensure_ascii=False).encode("utf-8")
    out_buf = sys.stdout.buffer
    if use_content_length:
        header = f"Content-Length: {len(payload_bytes)}\r\n\r\n".encode("ascii")
        out_buf.write(header + payload_bytes)
    else:
        out_buf.write(payload_bytes + b"\n")
    out_buf.flush()


def _process_single_jsonrpc(msg: Any) -> dict[str, Any] | None:
    if not isinstance(msg, dict):
        return {
            "jsonrpc": "2.0",
            "id": None,
            "error": {"code": -32600, "message": "Invalid Request: expected JSON object."},
        }

    method = msg.get("method")
    req_id = msg.get("id")
    params = msg.get("params")
    if params is None:
        params = {}
    elif not isinstance(params, dict):
        if req_id is None:
            return None
        return {
            "jsonrpc": "2.0",
            "id": req_id,
            "error": {"code": -32602, "message": "Invalid params: expected JSON object."},
        }

    # Notifications have no id -> no response required.
    if req_id is None:
        return None

    if method == "initialize":
        client_proto = params.get("protocolVersion", "2024-11-05")
        return {
            "jsonrpc": "2.0",
            "id": req_id,
            "result": {
                "protocolVersion": client_proto,
                "capabilities": {"tools": {}},
                "serverInfo": {"name": "UIForgeStudio", "version": "2.9.0"},
            },
        }

    if method == "ping":
        return {"jsonrpc": "2.0", "id": req_id, "result": {}}

    if method == "tools/list":
        return {"jsonrpc": "2.0", "id": req_id, "result": {"tools": TOOL_DEFS}}

    if method == "tools/call":
        tool_name = params.get("name", "")
        arguments = params.get("arguments") or {}
        if not isinstance(arguments, dict):
            return {
                "jsonrpc": "2.0",
                "id": req_id,
                "error": {"code": -32602, "message": "Invalid params: 'arguments' must be an object."},
            }
        fn = TOOL_DISPATCH.get(tool_name)
        if fn is None:
            return {
                "jsonrpc": "2.0",
                "id": req_id,
                "error": {"code": -32601, "message": f"Unknown tool: {tool_name}"},
            }
        try:
            result = fn(arguments)
            is_err = not bool(result.get("ok", True))
            return {
                "jsonrpc": "2.0",
                "id": req_id,
                "result": {
                    "content": [{"type": "text", "text": json.dumps(result, indent=2)}],
                    "isError": is_err,
                },
            }
        except KeyError as exc:
            return {
                "jsonrpc": "2.0",
                "id": req_id,
                "error": {"code": -32602, "message": f"Missing required parameter: {exc}"},
            }
        except Exception as exc:  # noqa: BLE001
            return {
                "jsonrpc": "2.0",
                "id": req_id,
                "result": {
                    "content": [{"type": "text", "text": json.dumps({"ok": False, "error": str(exc)})}],
                    "isError": True,
                },
            }

    return {
        "jsonrpc": "2.0",
        "id": req_id,
        "error": {"code": -32601, "message": f"Method not found: {method}"},
    }


def _dispatch_decoded_payload(raw_bytes: bytes, use_content_length: bool) -> None:
    try:
        decoded = json.loads(raw_bytes.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        _write_jsonrpc(
            {
                "jsonrpc": "2.0",
                "id": None,
                "error": {"code": -32700, "message": f"Parse error: {exc}"},
            },
            use_content_length,
        )
        return

    if isinstance(decoded, list):
        if not decoded:
            _write_jsonrpc(
                {
                    "jsonrpc": "2.0",
                    "id": None,
                    "error": {"code": -32600, "message": "Invalid Request: empty batch."},
                },
                use_content_length,
            )
            return
        responses: list[dict[str, Any]] = []
        for item in decoded:
            resp = _process_single_jsonrpc(item)
            if resp is not None:
                responses.append(resp)
        if responses:
            payload_bytes = json.dumps(responses, ensure_ascii=False).encode("utf-8")
            out_buf = sys.stdout.buffer
            if use_content_length:
                out_buf.write(f"Content-Length: {len(payload_bytes)}\r\n\r\n".encode("ascii") + payload_bytes)
            else:
                out_buf.write(payload_bytes + b"\n")
            out_buf.flush()
        return

    resp = _process_single_jsonrpc(decoded)
    if resp is not None:
        _write_jsonrpc(resp, use_content_length)


def _run_stdlib_stdio() -> None:
    in_buf = sys.stdin.buffer
    while True:
        line = in_buf.readline(MAX_FRAME_BYTES + 1)
        if not line:
            break
        if len(line) > MAX_FRAME_BYTES:
            _write_jsonrpc(
                {"jsonrpc": "2.0", "id": None, "error": {"code": -32600, "message": "Frame exceeds 10 MiB limit."}},
                False,
            )
            continue

        stripped = line.strip()
        if not stripped:
            continue

        lower = stripped.lower()
        if lower.startswith(b"content-length:"):
            try:
                length = int(stripped.split(b":", 1)[1].strip())
            except ValueError:
                _write_jsonrpc(
                    {"jsonrpc": "2.0", "id": None, "error": {"code": -32600, "message": "Malformed Content-Length header."}},
                    True,
                )
                continue

            if length < 0 or length > MAX_FRAME_BYTES:
                _write_jsonrpc(
                    {"jsonrpc": "2.0", "id": None, "error": {"code": -32600, "message": "Content-Length out of bounds (0..10 MiB)."}},
                    True,
                )
                continue

            # Consume remaining headers until blank line.
            while True:
                hdr = in_buf.readline(MAX_FRAME_BYTES + 1)
                if not hdr or hdr.strip() == b"":
                    break

            payload = in_buf.read(length)
            if len(payload) < length:
                break
            _dispatch_decoded_payload(payload, use_content_length=True)
            continue

        _dispatch_decoded_payload(stripped, use_content_length=False)


def main() -> None:
    _configure_stdio_utf8()
    if not _run_fastmcp():
        _run_stdlib_stdio()


if __name__ == "__main__":
    main()
