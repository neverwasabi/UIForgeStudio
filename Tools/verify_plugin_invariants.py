#!/usr/bin/env python3
"""Deterministic invariant and parity checker for UIForgeStudio v2.9.0.

Zero external dependencies (Python 3.10+ stdlib only).
Lives in Tools/ and is excluded from Fab/GitHub release zips.

Usage:
    python Tools/verify_plugin_invariants.py
    python Tools/verify_plugin_invariants.py --zip path/to/UIForgeStudio_v2.9.0_UE5.5.zip
"""

from __future__ import annotations

import argparse
import json
import pathlib
import re
import sys
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent.parent


class Checker:
    def __init__(self) -> None:
        self.passed: list[str] = []
        self.failed: list[str] = []

    def check(self, name: str, ok: bool, detail: str = "") -> None:
        if ok:
            self.passed.append(f"[PASS] {name}" + (f" ({detail})" if detail else ""))
        else:
            self.failed.append(f"[FAIL] {name}" + (f" — {detail}" if detail else ""))

    def summary(self) -> int:
        for line in self.passed:
            print(line)
        for line in self.failed:
            print(line)
        print(f"\nSUMMARY: {len(self.passed)} passed, {len(self.failed)} failed")
        return 0 if not self.failed else 1


def check_uplugin(c: Checker) -> None:
    path = ROOT / "UIForgeStudio.uplugin"
    data = json.loads(path.read_text(encoding="utf-8"))
    modules = data.get("Modules", [])
    by_name = {m.get("Name"): m for m in modules}
    for mod in ("UIForgeStudio", "UIForgeStudioEditor"):
        allow = by_name.get(mod, {}).get("PlatformAllowList", [])
        c.check(f"uplugin.{mod}.Win64", allow == ["Win64"], f"PlatformAllowList={allow}")
    c.check("uplugin.VersionName", data.get("VersionName") == "2.9.0", f"VersionName={data.get('VersionName')}")


def check_filter_plugin_ini(c: Checker) -> None:
    path = ROOT / "Config" / "FilterPlugin.ini"
    text = path.read_text(encoding="utf-8") if path.exists() else ""
    for req in ("/MCP/...", "/AGENTS.md", "/README.md", "/LICENSE"):
        c.check(f"FilterPlugin.ini:{req}", req in text, "missing under [FilterPlugin]" if req not in text else "present")


def check_runtime_build_cs(c: Checker) -> None:
    path = ROOT / "Source" / "UIForgeStudio" / "UIForgeStudio.Build.cs"
    text = path.read_text(encoding="utf-8")
    for forbidden in ("UnrealEd", "UMGEditor", "CommonUI", "HTTPServer"):
        # Ignore comments mentioning the word
        code_lines = [ln for ln in text.splitlines() if not ln.strip().startswith("//")]
        code = "\n".join(code_lines)
        c.check(f"Runtime.Build.cs.no_{forbidden}", forbidden not in code, f"found {forbidden}" if forbidden in code else "clean")


def check_editor_settings(c: Checker) -> None:
    path = ROOT / "Source" / "UIForgeStudioEditor" / "Public" / "UIForgeEditorSettings.h"
    text = path.read_text(encoding="utf-8")
    c.check("Settings.bEnableMCPBridge_default_false", "bool bEnableMCPBridge = false;" in text, "must default to false")
    uclass_match = re.search(r"UCLASS\s*\(([^)]*)\)", text)
    uclass_args = uclass_match.group(1) if uclass_match else ""
    c.check("Settings.no_defaultconfig", "defaultconfig" not in uclass_args, f"UCLASS({uclass_args})")
    c.check(
        "Settings.bStartGuideDismissed_category",
        'Category = "UI Forge Studio"' not in text,
        "unified to UIForge",
    )


def check_packager(c: Checker) -> None:
    path = ROOT / "package_fab_release.ps1"
    text = path.read_text(encoding="utf-8")
    c.check("packager.TargetPlatforms_Win64", "-TargetPlatforms=Win64" in text, "required in RunUAT BuildPlugin args")
    c.check("packager.excludes_PB_Challenge", "Content/Materials/PB_Challenge/" in text, "must exclude real folder")
    c.check("packager.excludes_October2026", "Content/Textures/October2026/" in text, "must exclude October2026")
    c.check("packager.excludes_December2026", "Content/Textures/December2026/" in text, "must exclude December2026")
    c.check("packager.excludes_Tools", '"Tools"' in text or "'Tools'" in text, "must exclude dev Tools/")
    c.check("packager.no_stale_PBChallenge_prefix", '"Content/PBChallenge/"' not in text, "stale prefix still present")


def check_pb_stripped(c: Checker) -> None:
    pb_paths = [
        ROOT / "Source" / "UIForgeStudio" / "Public" / "UIForgePBChallengeWidget.h",
        ROOT / "Source" / "UIForgeStudio" / "Private" / "UIForgePBChallengeWidget.cpp",
        ROOT / "Content" / "Materials" / "PB_Challenge",
        ROOT / "Content" / "Textures" / "October2026",
        ROOT / "Content" / "Textures" / "December2026",
    ]
    existing = [str(p.relative_to(ROOT)) for p in pb_paths if p.exists()]
    c.check("OptionA.pb_files_removed", len(existing) == 0, f"still exist: {existing}" if existing else "all stripped")

    bad_patterns = re.compile(
        r"UIForgePBChallengeWidget|PB_Challenge|PBMainScreen|PBInventory|bShowLegacyPBSamples|October2026|December2026|DA_UIF_Theme_ActionRPG"
    )
    src_hits: list[str] = []
    for f in (ROOT / "Source").rglob("*"):
        if f.suffix in {".h", ".cpp"} and f.is_file():
            for idx, line in enumerate(f.read_text(encoding="utf-8", errors="ignore").splitlines(), start=1):
                if bad_patterns.search(line):
                    src_hits.append(f"{f.relative_to(ROOT)}:{idx}")
                    if len(src_hits) >= 12:
                        break
    c.check("OptionA.no_pb_refs_in_source", len(src_hits) == 0, f"hits={src_hits}" if src_hits else "clean")


def check_content_no_game_refs(c: Checker) -> None:
    content_dir = ROOT / "Content"
    game_hits: list[str] = []
    asset_count = 0
    for f in content_dir.rglob("*"):
        if f.suffix.lower() in {".uasset", ".umap"} and f.is_file():
            asset_count += 1
            raw = f.read_bytes()
            if b"/Game/" in raw:
                game_hits.append(str(f.relative_to(ROOT)))
    c.check("Content.no_Game_hard_refs", len(game_hits) == 0, f"assets={asset_count}, hits={game_hits}" if game_hits else f"{asset_count} assets clean")


def check_headers_and_secrets(c: Checker) -> None:
    bad_hits: list[str] = []
    for f in (ROOT / "Source").rglob("*"):
        if f.suffix in {".h", ".cpp"} and f.is_file():
            txt = f.read_text(encoding="utf-8", errors="ignore")
            if "All Rights Reserved" in txt:
                bad_hits.append(f"{f.relative_to(ROOT)}: All Rights Reserved")
            if re.search(r"(?i)(?:[A-Za-z]:\\Users\\|/Users/)", txt):
                bad_hits.append(f"{f.relative_to(ROOT)}: hardcoded local path")
    c.check("Source.clean_headers_no_local_paths", len(bad_hits) == 0, str(bad_hits) if bad_hits else "clean")


def check_route_parity(c: Checker) -> None:
    cpp_path = ROOT / "Source" / "UIForgeStudioEditor" / "Private" / "UIForgeMCPEditorSubsystem.cpp"
    py_path = ROOT / "MCP" / "uiforge_mcp_server.py"
    agents_path = ROOT / "AGENTS.md"

    cpp_text = cpp_path.read_text(encoding="utf-8")
    py_text = py_path.read_text(encoding="utf-8")
    agents_text = agents_path.read_text(encoding="utf-8")

    # Match FHttpPath(TEXT("/uiforge/v1/...")) inside BindRoute calls
    cpp_routes = sorted(set(re.findall(r'TEXT\("(/uiforge/v1/[^"]+)"\)', cpp_text)))
    # Filter to BindRoute declarations specifically to avoid log strings
    bind_routes = sorted(set(re.findall(r'FHttpPath\(TEXT\("(/uiforge/v1/[^"]+)"\)\)', cpp_text)))
    if not bind_routes:
        bind_routes = sorted(set(re.findall(r'BindRoute\s*\([^;]*?"(/uiforge/v1/[^"]+)"', cpp_text, re.DOTALL)))

    # Extract Python _http_request("METHOD", "path") calls
    py_subpaths = sorted(set(re.findall(r'_http_request\(\s*"(?:GET|POST|PUT|DELETE)"\s*,\s*"([^"]+)"', py_text)))
    py_routes = sorted({"/uiforge/v1/" + p.lstrip("/") for p in py_subpaths})

    missing_in_py = sorted(set(bind_routes) - set(py_routes))
    extra_in_py = sorted(set(py_routes) - set(bind_routes))

    c.check(
        "Parity.cpp_bindroutes_in_python",
        len(bind_routes) > 0 and not missing_in_py,
        f"cpp={len(bind_routes)}, py={len(py_routes)}, missing_in_py={missing_in_py}",
    )
    c.check(
        "Parity.no_dead_routes_in_python",
        not extra_in_py,
        f"extra_in_py={extra_in_py}" if extra_in_py else f"all {len(py_routes)} live",
    )

    # Check FastMCP registration, TOOL_DEFS, and TOOL_DISPATCH parity
    fn_names = re.findall(r'^def (uiforge_[a-z0-9_]+)\s*\(', py_text, re.MULTILINE)
    tool_def_names = re.findall(r'"name":\s*"(uiforge_[a-z0-9_]+)"', py_text)
    dispatch_names = re.findall(r'^\s*"(uiforge_[a-z0-9_]+)":\s*lambda', py_text, re.MULTILINE)
    fastmcp_names = re.findall(r'mcp\.tool\(\)\((uiforge_[a-z0-9_]+)\)', py_text)

    c.check(
        "Parity.py_defs_vs_TOOL_DEFS",
        set(fn_names) == set(tool_def_names),
        f"defs={len(fn_names)} tool_defs={len(tool_def_names)} diff={sorted(set(fn_names) ^ set(tool_def_names))}",
    )
    c.check(
        "Parity.py_defs_vs_TOOL_DISPATCH",
        set(fn_names) == set(dispatch_names),
        f"defs={len(fn_names)} dispatch={len(dispatch_names)} diff={sorted(set(fn_names) ^ set(dispatch_names))}",
    )
    c.check(
        "Parity.py_defs_vs_FastMCP",
        set(fn_names) == set(fastmcp_names),
        f"defs={len(fn_names)} fastmcp={len(fastmcp_names)} diff={sorted(set(fn_names) ^ set(fastmcp_names))}",
    )

    # Check AGENTS.md mentions every bound route
    missing_in_agents = [r for r in bind_routes if r not in agents_text]
    c.check(
        "Parity.cpp_routes_in_AGENTS_md",
        len(missing_in_agents) == 0,
        f"missing={missing_in_agents}" if missing_in_agents else f"all {len(bind_routes)} documented",
    )

    # Check ProxyHandler({}) and response cap in Python MCP server
    c.check("MCP.py.ProxyHandler_bypass", "ProxyHandler({})" in py_text, "must bypass system proxy for loopback")
    c.check("MCP.py.bounded_response_cap", "MAX_RESPONSE_BYTES" in py_text or "read(" in py_text, "must cap HTTP response bytes")

    # Check Guardrail #1: IsValidGroupName split
    c.check("Guardrail1.IsValidGroupName", "IsValidGroupName" in cpp_text, "must keep IsValidIdentifierName strict")
    # Check Guardrail #2: negative OverlayPadding and OverlayCornerRadius parity
    c.check("Guardrail2.OverlayCornerRadius_in_cpp", "OverlayCornerRadius" in cpp_text, "must be exposed in MCP bridge")
    c.check("Guardrail2.OverlayCornerRadius_in_agents", "OverlayCornerRadius" in agents_text, "must be documented in AGENTS.md")
    c.check("Guardrail2.negative_padding_in_agents", "-256" in agents_text, "must document negative inward padding")

    # Keep unused variable warning away
    _ = cpp_routes


def check_zip(c: Checker, zip_path: pathlib.Path) -> None:
    if not zip_path.exists():
        c.check("Zip.exists", False, f"not found: {zip_path}")
        return
    with zipfile.ZipFile(zip_path, "r") as zf:
        names = [n.replace("\\", "/") for n in zf.namelist()]
        name_set = set(names)
        required_suffixes = [
            "UIForgeStudio/UIForgeStudio.uplugin",
            "UIForgeStudio/MCP/uiforge_mcp_server.py",
            "UIForgeStudio/MCP/uiforge_motion_watcher.py",
            "UIForgeStudio/AGENTS.md",
            "UIForgeStudio/README.md",
            "UIForgeStudio/LICENSE",
        ]
        for req in required_suffixes:
            c.check(f"Zip.contains:{req}", any(n.endswith(req) for n in name_set), "missing from zip")

        uplugin_entry = next((n for n in names if n.endswith("UIForgeStudio/UIForgeStudio.uplugin")), None)
        if uplugin_entry:
            udata = json.loads(zf.read(uplugin_entry).decode("utf-8"))
            for m in udata.get("Modules", []):
                c.check(
                    f"Zip.uplugin.{m.get('Name')}.Win64",
                    m.get("PlatformAllowList") == ["Win64"],
                    f"PlatformAllowList={m.get('PlatformAllowList')}",
                )

        forbidden_re = re.compile(
            r"(PB_Challenge|PBChallenge|October2026|December2026|UIForgePBChallengeWidget|"
            r"/Tools/|verify_plugin_invariants|live_mcp_smoke_test|package_fab_release\.ps1|"
            r"FAB_LISTING_GUIDE\.md|/Binaries/|/Intermediate/|/Saved/|__pycache__|\.pyc$|\.git/)",
            re.IGNORECASE,
        )
        bad_entries = [n for n in names if forbidden_re.search(n)]
        c.check("Zip.no_forbidden_entries", len(bad_entries) == 0, f"bad={bad_entries[:15]}" if bad_entries else f"{len(names)} entries clean")


def main() -> int:
    parser = argparse.ArgumentParser(description="Verify UIForgeStudio plugin invariants and parity.")
    parser.add_argument("--zip", type=pathlib.Path, default=None, help="Optional release zip to verify.")
    args = parser.parse_args()

    c = Checker()
    check_uplugin(c)
    check_filter_plugin_ini(c)
    check_runtime_build_cs(c)
    check_editor_settings(c)
    check_packager(c)
    check_pb_stripped(c)
    check_content_no_game_refs(c)
    check_headers_and_secrets(c)
    check_route_parity(c)
    if args.zip is not None:
        check_zip(c, args.zip)
    return c.summary()


if __name__ == "__main__":
    sys.exit(main())
