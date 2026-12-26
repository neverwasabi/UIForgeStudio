#!/usr/bin/env python3
"""
UI Forge Studio — MCP Stdio Server (Unreal Engine 5.5)

Bridges any MCP-compatible AI client (Antigravity, Claude Desktop, Cursor, Windsurf)
to the UE 5.5 UIForgeMCPEditorSubsystem loopback HTTP bridge at 127.0.0.1:19880.

Uses `mcp.server.fastmcp` when available, and falls back to a zero-dependency
Python 3.10+ stdlib JSON-RPC 2.0 stdio server automatically.
"""

from __future__ import annotations

import json
import os
import sys
import urllib.error
import urllib.request
from typing import Any

MAX_FRAME_BYTES = 10 * 1024 * 1024  # 10 MiB framing safety cap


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


def _http_request(method: str, endpoint: str, payload: dict[str, Any] | None = None) -> dict[str, Any]:
    url = f"{BASE_URL}/{endpoint.lstrip('/')}"
    data: bytes | None = None
    headers = {"Accept": "application/json"}
    if payload is not None:
        try:
            data = json.dumps(payload, allow_nan=False).encode("utf-8")
        except (TypeError, ValueError) as exc:
            return {"ok": False, "error": f"Invalid JSON payload: {exc}"}
        headers["Content-Type"] = "application/json; charset=utf-8"

    req = urllib.request.Request(url, data=data, headers=headers, method=method)
    try:
        with urllib.request.urlopen(req, timeout=HTTP_TIMEOUT) as resp:
            raw = resp.read().decode("utf-8")
            return json.loads(raw) if raw else {"ok": True}
    except urllib.error.HTTPError as exc:
        body = exc.read().decode("utf-8", errors="replace")
        try:
            err_json = json.loads(body)
            return {"ok": False, "http_status": exc.code, **err_json}
        except json.JSONDecodeError:
            return {"ok": False, "http_status": exc.code, "error": body or str(exc)}
    except urllib.error.URLError as exc:
        return {
            "ok": False,
            "error": (
                f"Cannot reach UE 5.5 UI Forge MCP bridge at {BASE_URL}: {exc.reason}. "
                "Ensure Unreal Editor is open with UIForgeStudio enabled and MCP Bridge turned on in Project Settings -> Plugins -> UI Forge Studio."
            ),
        }


# ---------------------------------------------------------------------------
# Tool Implementations
# ---------------------------------------------------------------------------

def uiforge_ping() -> dict[str, Any]:
    """Check connectivity and version of the running UE 5.5 UI Forge Studio Editor bridge."""
    return _http_request("GET", "ping")


def uiforge_catalog() -> dict[str, Any]:
    """Return the compact bridge schema, cached asset counts, routes, and built-in presets."""
    return _http_request("GET", "catalog")


def uiforge_list_themes() -> dict[str, Any]:
    """List all UUIForgeThemeDataAsset assets in the Unreal project and plugins."""
    return _http_request("GET", "themes")


def uiforge_list_presets(limit: int = 200, offset: int = 0) -> dict[str, Any]:
    """List valid MD_UI MaterialInterface presets (paginated via limit/offset) and quick presets."""
    safe_limit = max(1, min(200, int(limit)))
    safe_offset = max(0, int(offset))
    return _http_request("GET", f"presets?limit={safe_limit}&offset={safe_offset}")


def uiforge_inspect_theme(theme_path: str) -> dict[str, Any]:
    """Inspect global settings, fallback materials, groups, and element styles inside a theme DataAsset."""
    return _http_request("POST", "inspect_theme", {"theme_path": theme_path})


def uiforge_scan_widget(
    widget_path: str,
    theme_path: str = "",
    group_name: str = "Default",
) -> dict[str, Any]:
    """Scan a UWidgetBlueprint's WidgetTree for visual controls and optionally seed them into a theme."""
    payload: dict[str, Any] = {"widget_path": widget_path, "group_name": group_name}
    if theme_path:
        payload["theme_path"] = theme_path
    return _http_request("POST", "scan_widget", payload)


def uiforge_set_element_style(
    theme_path: str,
    element_name: str,
    style: dict[str, Any],
    group_name: str = "Default",
) -> dict[str, Any]:
    """Update one element's FUIForgeElementStyle fields (with Undo transaction & live refresh).

    Supports layout/transform, TintColor, sprites (IdleSprite, HoveredSprite, PressedSprite,
    ActiveSprite, 9-slice), materials (IdleMaterial, HoveredMaterial, PressedMaterial,
    ActiveMaterial), shader FX, and hover/press juice overrides.
    """
    return _http_request(
        "POST",
        "set_element_style",
        {
            "theme_path": theme_path,
            "group_name": group_name,
            "element_name": element_name,
            "style": style,
        },
    )


def uiforge_set_global_settings(theme_path: str, settings: dict[str, Any]) -> dict[str, Any]:
    """Update global animation, juice, 9-slice margin, or fallback materials on a theme DataAsset."""
    return _http_request(
        "POST",
        "set_global_settings",
        {"theme_path": theme_path, "settings": settings},
    )


def uiforge_save_theme(theme_path: str) -> dict[str, Any]:
    """Save a modified UUIForgeThemeDataAsset package to disk."""
    return _http_request("POST", "save_theme", {"theme_path": theme_path})


def uiforge_batch(
    theme_path: str,
    ops: list[dict[str, Any]],
    dry_run: bool = False,
    transaction_name: str = "UI Forge MCP: Batch Edit",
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
        },
    )


def uiforge_commit_batch(batch_id: str = "") -> dict[str, Any]:
    """Commit the currently staged dry-run batch atomically."""
    payload: dict[str, Any] = {"batch_id": batch_id} if batch_id else {}
    return _http_request("POST", "commit_batch", payload)


def uiforge_rollback_batch() -> dict[str, Any]:
    """Discard the currently staged dry-run batch without modifying assets."""
    return _http_request("POST", "rollback_batch", {})


def uiforge_add_fx_layer(
    theme_path: str,
    element_name: str,
    layer: dict[str, Any],
    group_name: str = "Default",
    dry_run: bool = False,
) -> dict[str, Any]:
    """Add or update a stackable FX animation layer (including CustomMotionRecipe) on an element."""
    return _http_request(
        "POST",
        "add_fx_layer",
        {
            "theme_path": theme_path,
            "group_name": group_name,
            "element_name": element_name,
            "layer": layer,
            "dry_run": bool(dry_run),
        },
    )


def uiforge_remove_fx_layer(
    theme_path: str,
    element_name: str,
    layer_name: str,
    group_name: str = "Default",
    dry_run: bool = False,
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
        },
    )


def uiforge_apply_quick_preset(
    theme_path: str,
    element_name: str,
    preset_id: str,
    group_name: str = "Default",
    dry_run: bool = False,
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
        },
    )


def uiforge_get_motion_presets() -> dict[str, Any]:
    """List built-in motion presets, custom agent motion recipes, and pending generation requests."""
    return _http_request("GET", "presets/motion")


def uiforge_add_motion_presets(presets: list[dict[str, Any]] | dict[str, Any]) -> dict[str, Any]:
    """Validate and upsert custom agent motion recipe(s) into Saved/UIForgeStudio/CustomMotionPresets.json."""
    payload = presets if isinstance(presets, dict) else {"presets": presets}
    return _http_request("POST", "presets/motion", payload)


def uiforge_get_pending_motion_requests() -> dict[str, Any]:
    """Return pending custom motion generation requests queued from the UI Forge Studio popup."""
    resp = _http_request("GET", "presets/motion")
    if not resp.get("ok", False):
        return resp
    reqs = resp.get("pending_requests", [])
    return {"ok": True, "count": len(reqs), "pending_requests": reqs}


def uiforge_list_projects() -> dict[str, Any]:
    """List UI project folders under /Game/UI/ with screens, default themes, and variant packs."""
    return _http_request("GET", "projects")


# ---------------------------------------------------------------------------
# FastMCP Path (Optional) + Stdlib JSON-RPC 2.0 Fallback
# ---------------------------------------------------------------------------

def _run_fastmcp() -> bool:
    try:
        from mcp.server.fastmcp import FastMCP  # type: ignore
    except ImportError:
        return False

    mcp = FastMCP("UIForgeStudio")
    mcp.tool()(uiforge_ping)
    mcp.tool()(uiforge_catalog)
    mcp.tool()(uiforge_list_themes)
    mcp.tool()(uiforge_list_presets)
    mcp.tool()(uiforge_inspect_theme)
    mcp.tool()(uiforge_scan_widget)
    mcp.tool()(uiforge_set_element_style)
    mcp.tool()(uiforge_set_global_settings)
    mcp.tool()(uiforge_save_theme)
    mcp.tool()(uiforge_batch)
    mcp.tool()(uiforge_commit_batch)
    mcp.tool()(uiforge_rollback_batch)
    mcp.tool()(uiforge_add_fx_layer)
    mcp.tool()(uiforge_remove_fx_layer)
    mcp.tool()(uiforge_apply_quick_preset)
    mcp.tool()(uiforge_get_motion_presets)
    mcp.tool()(uiforge_add_motion_presets)
    mcp.tool()(uiforge_get_pending_motion_requests)
    mcp.tool()(uiforge_list_projects)
    mcp.run(transport="stdio")
    return True


TOOL_DEFS: list[dict[str, Any]] = [
    {
        "name": "uiforge_ping",
        "description": "Check connectivity and version of the UE 5.5 UI Forge Studio Editor bridge.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_catalog",
        "description": "Return compact bridge schema, cached asset counts, routes, and built-in presets.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_list_themes",
        "description": "List all UUIForgeThemeDataAsset assets in /Game and /UIForgeStudio.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_list_presets",
        "description": "List valid MD_UI MaterialInterface assets (paginated) and quick presets.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "limit": {"type": "integer", "minimum": 1, "maximum": 200, "default": 200},
                "offset": {"type": "integer", "minimum": 0, "default": 0},
            },
        },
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
        "description": "Scan a WidgetBlueprint's WidgetTree for UButton/UBorder/UImage/UProgressBar controls and optionally add missing entries into a theme.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "widget_path": {"type": "string", "description": "WidgetBlueprint path like /UIForgeStudio/Demo/WBP_UIF_Showcase"},
                "theme_path": {"type": "string", "description": "Optional theme path to populate"},
                "group_name": {"type": "string", "default": "Default"},
            },
            "required": ["widget_path"],
        },
    },
    {
        "name": "uiforge_set_element_style",
        "description": "Create or update an element's style inside a theme DataAsset (supports Undo and live PIE refresh).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string"},
                "element_name": {"type": "string"},
                "group_name": {"type": "string", "default": "Default"},
                "style": {
                    "type": "object",
                    "description": "Partial FUIForgeElementStyle fields (bVisible, bOverrideAnchor, AnchorPreset, PositionOffset, SizeOverride, Scale2D, RotationAngle, bOverrideZOrder, ZOrder, TintColor, IdleMaterial, HoveredMaterial, PressedMaterial, ActiveMaterial, IdleSprite, HoveredSprite, PressedSprite, ActiveSprite, bUse9Slice, bUseGlobalSliceMargin, SliceMargin, bEnableMaterialAnimation, AnimSpeedMultiplier, bOverrideShaderFX, WaveAmplitude, GlowIntensity, bOverrideJuice, HoverScale, PressScale, IdlePulseAmplitude, IdlePulseSpeed).",
                },
            },
            "required": ["theme_path", "element_name", "style"],
        },
    },
    {
        "name": "uiforge_set_global_settings",
        "description": "Update global animation, hover/press juice, 9-slice margin, or fallback UI materials on a theme DataAsset.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string"},
                "settings": {"type": "object"},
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
            },
        },
    },
    {
        "name": "uiforge_rollback_batch",
        "description": "Discard the currently staged dry-run batch without modifying assets.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_add_fx_layer",
        "description": "Add or update a stackable FX animation layer (incl. CustomMotionRecipe) on an element.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "theme_path": {"type": "string"},
                "element_name": {"type": "string"},
                "group_name": {"type": "string", "default": "Default"},
                "layer": {"type": "object"},
                "dry_run": {"type": "boolean", "default": False},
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
            },
            "required": ["theme_path", "element_name", "layer_name"],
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
            },
            "required": ["theme_path", "element_name", "preset_id"],
        },
    },
    {
        "name": "uiforge_get_motion_presets",
        "description": "List built-in motion presets, custom agent motion recipes, and pending generation requests.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_add_motion_presets",
        "description": "Validate and upsert custom motion recipe(s) into Saved/UIForgeStudio/CustomMotionPresets.json.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "presets": {"description": "Array of recipe objects or {'presets': [...]}"},
            },
            "required": ["presets"],
        },
    },
    {
        "name": "uiforge_get_pending_motion_requests",
        "description": "Return pending custom motion generation requests queued from the UI Forge Studio popup.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
    {
        "name": "uiforge_list_projects",
        "description": "List UI project folders under /Game/UI/ with screens, default themes, and variant names.",
        "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False},
    },
]

TOOL_DISPATCH = {
    "uiforge_ping": lambda args: uiforge_ping(),
    "uiforge_catalog": lambda args: uiforge_catalog(),
    "uiforge_list_themes": lambda args: uiforge_list_themes(),
    "uiforge_list_presets": lambda args: uiforge_list_presets(args.get("limit", 200), args.get("offset", 0)),
    "uiforge_inspect_theme": lambda args: uiforge_inspect_theme(args["theme_path"]),
    "uiforge_scan_widget": lambda args: uiforge_scan_widget(
        args["widget_path"],
        args.get("theme_path", ""),
        args.get("group_name", "Default"),
    ),
    "uiforge_set_element_style": lambda args: uiforge_set_element_style(
        args["theme_path"],
        args["element_name"],
        args["style"],
        args.get("group_name", "Default"),
    ),
    "uiforge_set_global_settings": lambda args: uiforge_set_global_settings(
        args["theme_path"],
        args["settings"],
    ),
    "uiforge_save_theme": lambda args: uiforge_save_theme(args["theme_path"]),
    "uiforge_batch": lambda args: uiforge_batch(
        args["theme_path"],
        args["ops"],
        args.get("dry_run", False),
        args.get("transaction_name", "UI Forge MCP: Batch Edit"),
    ),
    "uiforge_commit_batch": lambda args: uiforge_commit_batch(args.get("batch_id", "")),
    "uiforge_rollback_batch": lambda args: uiforge_rollback_batch(),
    "uiforge_add_fx_layer": lambda args: uiforge_add_fx_layer(
        args["theme_path"],
        args["element_name"],
        args["layer"],
        args.get("group_name", "Default"),
        args.get("dry_run", False),
    ),
    "uiforge_remove_fx_layer": lambda args: uiforge_remove_fx_layer(
        args["theme_path"],
        args["element_name"],
        args["layer_name"],
        args.get("group_name", "Default"),
        args.get("dry_run", False),
    ),
    "uiforge_apply_quick_preset": lambda args: uiforge_apply_quick_preset(
        args["theme_path"],
        args["element_name"],
        args["preset_id"],
        args.get("group_name", "Default"),
        args.get("dry_run", False),
    ),
    "uiforge_get_motion_presets": lambda args: uiforge_get_motion_presets(),
    "uiforge_add_motion_presets": lambda args: uiforge_add_motion_presets(args["presets"]),
    "uiforge_get_pending_motion_requests": lambda args: uiforge_get_pending_motion_requests(),
    "uiforge_list_projects": lambda args: uiforge_list_projects(),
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
