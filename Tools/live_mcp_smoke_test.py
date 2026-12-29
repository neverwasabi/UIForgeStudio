#!/usr/bin/env python3
"""Live round-trip smoke test for UIForgeStudio v2.9.0 HTTP/MCP bridge.

Zero external dependencies (Python 3.10+ stdlib only).
Uses ProxyHandler({}) to bypass Windows system proxies/VPNs on loopback.
Lives in Tools/ and is excluded from Fab/GitHub release zips.

Usage:
    python Tools/live_mcp_smoke_test.py --widget /Game/UI/Test/WBP_Smoke.WBP_Smoke --theme /Game/UI/Test/DA_UIF_Theme_Smoke.DA_UIF_Theme_Smoke
"""

from __future__ import annotations

import argparse
import json
import sys
import urllib.error
import urllib.request
from typing import Any

MAX_RESPONSE_BYTES = 4 * 1024 * 1024


def http_json(base: str, method: str, route: str, body: dict[str, Any] | None = None) -> tuple[int, dict[str, Any]]:
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    url = base.rstrip("/") + "/" + route.lstrip("/")
    data = json.dumps(body).encode("utf-8") if body is not None else None
    headers = {"Content-Type": "application/json; charset=utf-8"} if data is not None else {}
    req = urllib.request.Request(url, data=data, headers=headers, method=method)
    try:
        with opener.open(req, timeout=15) as resp:
            raw = resp.read(MAX_RESPONSE_BYTES + 1)
            if len(raw) > MAX_RESPONSE_BYTES:
                raise RuntimeError(f"Response exceeded {MAX_RESPONSE_BYTES} bytes")
            return resp.status, json.loads(raw.decode("utf-8"))
    except urllib.error.HTTPError as exc:
        raw = exc.read(MAX_RESPONSE_BYTES)
        try:
            payload = json.loads(raw.decode("utf-8"))
        except Exception:
            payload = {"raw": raw.decode("utf-8", errors="ignore")}
        return exc.code, payload


def main() -> int:
    parser = argparse.ArgumentParser(description="UIForgeStudio live MCP round-trip smoke test.")
    parser.add_argument("--base-url", default="http://127.0.0.1:19880")
    parser.add_argument("--widget", default="", help="Mutable /Game/... WBP_* path for CRUD test")
    parser.add_argument("--theme", default="", help="Mutable /Game/... DA_UIF_Theme_* path for round-trip test")
    parser.add_argument("--demo-theme", default="/UIForgeStudio/Demo/DA_UIF_Theme_NeonCyber2026.DA_UIF_Theme_NeonCyber2026")
    args = parser.parse_args()

    passed = 0
    failed = 0

    def check(name: str, ok: bool, detail: str = "") -> None:
        nonlocal passed, failed
        if ok:
            passed += 1
            print(f"[PASS] {name}" + (f" ({detail})" if detail else ""))
        else:
            failed += 1
            print(f"[FAIL] {name}" + (f" — {detail}" if detail else ""))

    # 1. Ping & Catalog
    st, ping = http_json(args.base_url, "GET", "uiforge/v1/ping")
    check("ping.200", st == 200 and ping.get("ok") is True, f"status={st} version={ping.get('version')} engine={ping.get('engine')}")
    check("ping.version_2_9_0", ping.get("version") == "2.9.0", f"got {ping.get('version')}")

    st, cat = http_json(args.base_url, "GET", "uiforge/v1/catalog")
    check("catalog.200", st == 200 and cat.get("ok") is True, f"status={st} counts={cat.get('counts')}")

    # 2. Clear -> Upsert custom motion & overlay presets (self-brick regression test)
    st, mp = http_json(args.base_url, "GET", "uiforge/v1/presets/motion")
    orig_motion = mp.get("custom_presets", []) if st == 200 else []
    check("motion.get.200", st == 200, f"status={st}")
    st, res = http_json(args.base_url, "POST", "uiforge/v1/presets/motion", {
        "presets": [{
            "preset_id": "SmokeTestPulse",
            "display_name": "Smoke Test Pulse",
            "description": "Temp verification pulse",
            "prompt": "smoke test",
            "cycle_sec": 1.5,
            "terms": [{"channel": "ScaleX", "wave": "Sin", "freq": 1.0, "amp": 0.05, "phase": 0.0, "decay": 0.0}],
        }]
    })
    check("motion.upsert.200", st == 200 and res.get("ok") is True, f"status={st} res={res}")
    st, d_res = http_json(args.base_url, "POST", "uiforge/v1/presets/motion/delete", {"preset_id": "SmokeTestPulse"})
    check("motion.delete.200", st == 200 and d_res.get("ok") is True, f"status={st} res={d_res}")
    # Re-upsert after clearing/deleting last preset (must NOT self-brick!)
    st, res2 = http_json(args.base_url, "POST", "uiforge/v1/presets/motion", {
        "presets": [{
            "preset_id": "SmokeTestPulse2",
            "display_name": "Smoke Test Pulse 2",
            "description": "Post-delete re-upsert",
            "prompt": "smoke test",
            "cycle_sec": 1.5,
            "terms": [{"channel": "TranslateY", "wave": "Sin", "freq": 1.0, "amp": 4.0, "phase": 0.0, "decay": 0.0}],
        }]
    })
    check("motion.reupsert_after_delete.200", st == 200 and res2.get("ok") is True, f"status={st} res={res2}")
    http_json(args.base_url, "POST", "uiforge/v1/presets/motion/delete", {"preset_id": "SmokeTestPulse2"})
    if orig_motion:
        http_json(args.base_url, "POST", "uiforge/v1/presets/motion", {"presets": orig_motion})

    # Overlay Clear/Delete -> Upsert -> Re-Upsert (self-brick regression test)
    st, op_get = http_json(args.base_url, "GET", "uiforge/v1/presets/overlay")
    orig_overlay = op_get.get("custom_presets", []) if st == 200 else []
    check("overlay.get.200", st == 200, f"status={st}")
    st, ov1 = http_json(args.base_url, "POST", "uiforge/v1/presets/overlay", {
        "presets": [{
            "preset_id": "SmokeTestAura",
            "display_name": "Smoke Test Aura",
            "description": "Temp verification aura",
            "prompt": "smoke test",
            "material_path": "/UIForgeStudio/Materials/Overlays/M_UIF_AuraGlow.M_UIF_AuraGlow",
            "overlay_color": [0.2, 0.85, 1.0, 0.9],
            "overlay_padding": [-8.0, -8.0],
            "overlay_corner_radius": 0.12,
        }]
    })
    check("overlay.upsert.200", st == 200 and ov1.get("ok") is True, f"status={st} res={ov1}")
    st, ov_del = http_json(args.base_url, "POST", "uiforge/v1/presets/overlay/delete", {"preset_id": "SmokeTestAura"})
    check("overlay.delete.200", st == 200 and ov_del.get("ok") is True, f"status={st} res={ov_del}")
    st, ov2 = http_json(args.base_url, "POST", "uiforge/v1/presets/overlay", {
        "presets": [{
            "preset_id": "SmokeTestAura2",
            "display_name": "Smoke Test Aura 2",
            "description": "Post-delete re-upsert",
            "prompt": "smoke test",
            "material_path": "/UIForgeStudio/Materials/Overlays/M_UIF_AuraGlow.M_UIF_AuraGlow",
            "overlay_color": [1.0, 0.55, 0.1, 0.9],
            "overlay_padding": [-4.0, -4.0],
            "overlay_corner_radius": 0.08,
        }]
    })
    check("overlay.reupsert_after_delete.200", st == 200 and ov2.get("ok") is True, f"status={st} res={ov2}")
    http_json(args.base_url, "POST", "uiforge/v1/presets/overlay/delete", {"preset_id": "SmokeTestAura2"})
    if orig_overlay:
        http_json(args.base_url, "POST", "uiforge/v1/presets/overlay", {"presets": orig_overlay})

    # Hostile invalid overlay material must return 400
    st, bad_ov = http_json(args.base_url, "POST", "uiforge/v1/presets/overlay", {
        "presets": [{
            "preset_id": "SmokeBadMat",
            "display_name": "Bad Mat",
            "description": "Should fail",
            "prompt": "bad",
            "material_path": "/UIForgeStudio/Materials/Overlays/M_DOES_NOT_EXIST",
        }]
    })
    check("overlay.invalid_material.400", st == 400, f"status={st} res={bad_ov}")

    # 3. Hostile read-only /UIForgeStudio/ guard
    st, ro = http_json(args.base_url, "POST", "uiforge/v1/set_global_settings", {
        "theme_path": args.demo_theme,
        "settings": {"GlobalAnimSpeed": 1.5},
    })
    check("readonly.demo_theme.rejected", st in (400, 403), f"status={st} res={ro}")

    # 4. Theme GenrePack round-trip & Widget CRUD lifecycle (when --widget & --theme supplied)
    if args.theme:
        st, insp = http_json(args.base_url, "POST", "uiforge/v1/inspect_theme", {"theme_path": args.theme})
        check("theme.inspect.200", st == 200 and insp.get("ok") is True, f"status={st}")
        genre = insp.get("settings", {}).get("GenrePack", "GENERAL")
        st, wg = http_json(args.base_url, "POST", "uiforge/v1/set_global_settings", {
            "theme_path": args.theme,
            "settings": {"GenrePack": genre},
        })
        check("theme.genrepack_roundtrip.200", st == 200 and wg.get("ok") is True, f"genre={genre} status={st} res={wg}")

        # Dry-run out-of-range must fail with 400
        st, oor = http_json(args.base_url, "POST", "uiforge/v1/set_element_style", {
            "theme_path": args.theme,
            "group_name": "04. Images & Icons",
            "element_name": "SmokeRangeCheck",
            "dry_run": True,
            "style": {"PositionOffset": [99999, 0]},
        })
        check("dry_run.out_of_range.400", st == 400, f"status={st} res={oor}")

    if args.widget and args.theme:
        st, tree = http_json(args.base_url, "POST", "uiforge/v1/inspect_widget_tree", {"widget_path": args.widget})
        check("widget.inspect_tree.200", st == 200 and tree.get("ok") is True, f"status={st}")

        st, ap = http_json(args.base_url, "POST", "uiforge/v1/add_widget", {
            "widget_path": args.widget, "theme_path": args.theme,
            "name": "SmokePanel", "widget_type": "Panel", "x": 100, "y": 100, "width": 300, "height": 200,
            "group_name": "04. Images & Icons",
        })
        check("widget.add_panel_punct_group.200", st == 200 and ap.get("ok") is True, f"status={st} res={ap}")

        st, ab = http_json(args.base_url, "POST", "uiforge/v1/add_widget", {
            "widget_path": args.widget, "theme_path": args.theme,
            "name": "SmokeBtn", "widget_type": "Button", "x": 120, "y": 120, "width": 160, "height": 48,
            "text": "SMOKE",
        })
        check("widget.add_btn.200", st == 200 and ab.get("ok") is True, f"status={st} res={ab}")

        st, dup = http_json(args.base_url, "POST", "uiforge/v1/duplicate_widget", {
            "widget_path": args.widget, "theme_path": args.theme, "element_name": "SmokeBtn", "offset_x": 180, "offset_y": 0,
        })
        check("widget.duplicate.200", st == 200 and dup.get("ok") is True, f"status={st} res={dup}")

        st, ren = http_json(args.base_url, "POST", "uiforge/v1/rename_widget", {
            "widget_path": args.widget, "theme_path": args.theme,
            "element_name": "SmokeBtn", "new_name": "SmokeBtnRenamed",
        })
        check("widget.rename.200", st == 200 and ren.get("ok") is True, f"status={st} res={ren}")

        st, rep = http_json(args.base_url, "POST", "uiforge/v1/reparent_widget", {
            "widget_path": args.widget, "element_name": "SmokeBtnRenamed", "new_parent_name": "SmokePanel",
        })
        check("widget.reparent.200", st == 200 and rep.get("ok") is True, f"status={st} res={rep}")

        st, rem = http_json(args.base_url, "POST", "uiforge/v1/remove_widget", {
            "widget_path": args.widget, "theme_path": args.theme, "element_name": "SmokePanel",
        })
        check("widget.remove.200", st == 200 and rem.get("ok") is True, f"status={st} res={rem}")

        dup_name = dup.get("element_name") or dup.get("new_element_name")
        if dup.get("ok") and dup_name:
            http_json(args.base_url, "POST", "uiforge/v1/remove_widget", {
                "widget_path": args.widget, "theme_path": args.theme, "element_name": dup_name,
            })

        st, sav = http_json(args.base_url, "POST", "uiforge/v1/save_widget", {"widget_path": args.widget})
        check("widget.save.200", st == 200 and sav.get("ok") is True, f"status={st} res={sav}")

    print(f"\nSUMMARY: {passed} passed, {failed} failed")
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
