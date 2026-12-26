#!/usr/bin/env python3
# Open-source under the MIT License. See LICENSE.
"""
UI Forge Studio — Motion & Overlay Request Loopback Watcher

Zero-dependency Python 3.10+ script that polls the local UE 5.5
UIForgeMCPEditorSubsystem loopback HTTP bridge for queued "Ask Agent +"
motion and overlay/aura preset requests.

Usage:
    python uiforge_motion_watcher.py --once
    python uiforge_motion_watcher.py --host 127.0.0.1 --port 19880 --interval 2.0
"""

from __future__ import annotations

import argparse
import json
import math
import sys
import time
import urllib.error
import urllib.request
from typing import Any

MAX_RESPONSE_BYTES = 1024 * 1024  # 1 MiB bounded read cap
HTTP_TIMEOUT_SEC = 5.0


def _resolve_loopback_host(raw_host: str) -> str:
    host = raw_host.strip().lower()
    if host in ("127.0.0.1", "localhost"):
        return host
    if host in ("::1", "[::1]"):
        return "[::1]"
    raise ValueError(
        f"Unsafe host '{raw_host}'. Only loopback hosts (127.0.0.1, localhost, ::1) are permitted."
    )


def _resolve_port(raw_port: int) -> int:
    if not (1024 <= raw_port <= 65535):
        raise ValueError(f"Out-of-range port {raw_port}: must be in 1024..65535.")
    return raw_port


def _resolve_interval(raw_interval: float) -> float:
    if not math.isfinite(raw_interval) or raw_interval <= 0.0:
        raise ValueError(f"Invalid interval {raw_interval}: must be a finite positive number.")
    return max(0.2, min(300.0, raw_interval))


def _fetch_pending_requests(url: str) -> list[dict[str, Any]] | None:
    """Fetch pending_requests from the loopback bridge. Returns None on transient errors."""
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    req = urllib.request.Request(url, headers={"Accept": "application/json"}, method="GET")
    try:
        with opener.open(req, timeout=HTTP_TIMEOUT_SEC) as resp:
            raw = resp.read(MAX_RESPONSE_BYTES + 1)
            if len(raw) > MAX_RESPONSE_BYTES:
                print(
                    json.dumps({"ok": False, "error": f"Response exceeded {MAX_RESPONSE_BYTES} bytes."}),
                    file=sys.stderr,
                    flush=True,
                )
                return None
            data = json.loads(raw.decode("utf-8"))
    except (urllib.error.URLError, TimeoutError, OSError, UnicodeDecodeError, json.JSONDecodeError):
        return None

    if not isinstance(data, dict):
        return None
    pending = data.get("pending_requests")
    if not isinstance(pending, list):
        return []
    return [item for item in pending if isinstance(item, dict)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Watch the local UI Forge Studio loopback bridge for queued motion and overlay preset requests."
    )
    parser.add_argument("--host", default="127.0.0.1", help="Loopback host (127.0.0.1, localhost, or ::1).")
    parser.add_argument("--port", type=int, default=19880, help="Bridge HTTP port (default: 19880).")
    parser.add_argument("--interval", type=float, default=2.0, help="Poll interval in seconds (default: 2.0).")
    parser.add_argument(
        "--once",
        action="store_true",
        help="Exit 0 after printing JSON as soon as at least one pending request arrives.",
    )
    args = parser.parse_args(argv)

    try:
        host = _resolve_loopback_host(args.host)
        port = _resolve_port(args.port)
        interval = _resolve_interval(args.interval)
    except ValueError as exc:
        print(f"Error: {exc}", file=sys.stderr, flush=True)
        return 2

    endpoints: list[tuple[str, str]] = [
        ("motion", f"http://{host}:{port}/uiforge/v1/presets/motion"),
        ("overlay", f"http://{host}:{port}/uiforge/v1/presets/overlay"),
    ]
    seen_ids: dict[str, set[str]] = {"motion": set(), "overlay": set()}

    try:
        while True:
            all_pending: list[dict[str, Any]] = []
            new_items: list[dict[str, Any]] = []

            for kind, url in endpoints:
                pending = _fetch_pending_requests(url)
                if pending:
                    for req_obj in pending:
                        tagged = dict(req_obj)
                        tagged["kind"] = kind
                        all_pending.append(tagged)

                        req_id = str(req_obj.get("request_id", ""))
                        if req_id and req_id in seen_ids[kind]:
                            continue
                        if req_id:
                            seen_ids[kind].add(req_id)
                        new_items.append(tagged)
                elif pending == []:
                    seen_ids[kind].clear()

            if args.once and all_pending:
                print(json.dumps({"pending_requests": all_pending}, ensure_ascii=False, indent=2), flush=True)
                return 0

            if new_items:
                print(json.dumps({"pending_requests": new_items}, ensure_ascii=False), flush=True)

            time.sleep(interval)
    except KeyboardInterrupt:
        return 0


if __name__ == "__main__":
    raise SystemExit(main())
