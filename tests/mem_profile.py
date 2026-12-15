#!/usr/bin/env python3
"""Profile Rilfin Home idle RSS/PSS and attribute it by smaps mapping.

Uses the in-app test control channel (through RilfinApp) only. Samples live
memory at fixed intervals, writes raw smaps snapshots and a JSON/text summary
under $RILFIN_TEST_DIR/mem (default: the test root chosen by rilfinctl), and
always logs out/cleans up through RilfinApp.

Examples:
    python3 tests/mem_profile.py --binary result/bin/rilfin
    python3 tests/mem_profile.py --scenario all --binary result/bin/rilfin
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from rilfinctl import (RilfinControl, test_credentials, test_environment,
                       test_root)  # noqa: E402
from ui_live import RilfinApp, place_on_test_workspace  # noqa: E402

OUT_ROOT = test_root() / "mem"
MAPPING_RE = re.compile(
    r"^([0-9a-f]+-[0-9a-f]+)\s+(\S+)\s+([0-9a-f]+)\s+(\S+)\s+(\d+)\s*(.*)$")
FIELD_RE = re.compile(r"^(Size|Rss|Pss):\s+(\d+) kB$")

SCENARIOS = {
    "normal": {},
    "no-font": {"RILFIN_FONT_DIR": str(OUT_ROOT / "empty-fonts")},
    "no-mpris": {},
}


class LoginApp:
    """Launch Rilfin without signing in, with fresh config/cache dirs."""

    def __init__(self, binary: Path, extra_env: dict[str, str]):
        self.root = Path(tempfile.mkdtemp(prefix="rilfin-login.", dir=test_root()))
        env = test_environment()
        env["XDG_CONFIG_HOME"] = str(self.root / "config")
        env["XDG_CACHE_HOME"] = str(self.root / "cache")
        env.pop("DISPLAY", None)
        env["QT_ASSUME_STDERR_HAS_CONSOLE"] = "1"
        env.update(extra_env)
        self.log_path = self.root / "rilfin.log"
        self.log = open(self.log_path, "wb")
        self.proc = subprocess.Popen(
            [str(binary)], env=env, stdout=self.log, stderr=subprocess.STDOUT,
            stdin=subprocess.DEVNULL, start_new_session=True)
        self.ctl = RilfinControl(
            self.proc.pid,
            socket_override=self.root / "run" / f"rilfin-test-{self.proc.pid}.sock")
        try:
            self.ctl.wait_until_ready(30)
            if not place_on_test_workspace(self.proc.pid):
                raise SystemExit("could not move the rilfin-test window to workspace 9")
            self.ctl.wait_for(lambda s: not s["auth"]["authenticated"], 15,
                              description="login screen")
        except BaseException:
            self.close()
            raise

    def shot(self, name: str) -> str:
        path = self.ctl.screenshot(name)
        print("SHOT", path)
        return path

    def log_text(self) -> str:
        self.log.flush()
        return self.log_path.read_text(errors="replace")

    def close(self) -> None:
        self.proc.terminate()
        try:
            self.proc.wait(10)
        except subprocess.TimeoutExpired:
            self.proc.kill()
        self.log.close()
        shutil.rmtree(self.root, ignore_errors=True)


def categorize(path: str, is_anon: bool) -> str:
    if is_anon:
        return "anon/heap"
    lower = path.lower()
    if "/dev/nvidia" in lower or "libcuda" in lower or "gpucomp" in lower:
        return "nvidia"
    if "inter" in lower or lower.endswith((".ttf", ".otf", ".ttc")):
        return "fonts"
    if "libqt6" in lower or "/qt-6/" in lower or "/qt6/" in lower:
        return "qt"
    if ".so" in lower or ".so." in lower:
        return "system libs"
    if lower.endswith((".qml", ".qmlc")) or "qml" in lower:
        return "qml"
    return "other files"


def parse_smaps(pid: int) -> dict:
    text = Path(f"/proc/{pid}/smaps").read_text(errors="replace")
    totals = {"rss_kb": 0, "pss_kb": 0}
    categories: dict[str, dict[str, int]] = {}
    mappings: dict[str, dict[str, int]] = {}
    current_path = ""
    current_anon = True
    current_size = 0

    def flush() -> None:
        if not current_path and not current_anon:
            return
        key = current_path or "[anonymous]"
        entry = mappings.setdefault(
            key, {"rss_kb": 0, "pss_kb": 0, "size_kb": 0})
        entry["size_kb"] += current_size

    for line in text.splitlines():
        match = MAPPING_RE.match(line)
        if match:
            flush()
            current_size = 0
            rest = match.group(6).strip()
            current_path = rest
            current_anon = not rest or rest.startswith("[heap]") \
                or rest.startswith("[anon")
            continue
        field = FIELD_RE.match(line)
        if not field:
            continue
        name, value = field.group(1), int(field.group(2))
        if name == "Size":
            current_size = value
            continue
        if name == "Rss":
            totals["rss_kb"] += value
        elif name == "Pss":
            totals["pss_kb"] += value
        category = categorize(current_path, current_anon)
        bucket = categories.setdefault(category, {"rss_kb": 0, "pss_kb": 0})
        bucket[f"rss_kb" if name == "Rss" else "pss_kb"] += value
        key = current_path or "[anonymous]"
        bucket = mappings.setdefault(
            key, {"rss_kb": 0, "pss_kb": 0, "size_kb": 0})
        bucket[f"rss_kb" if name == "Rss" else "pss_kb"] += value
    flush()

    top = sorted(mappings.items(), key=lambda item: item[1]["pss_kb"],
                 reverse=True)[:15]
    return {
        "rss_kb": totals["rss_kb"],
        "pss_kb": totals["pss_kb"],
        "categories": categories,
        "top_mappings": [{"path": path, **values} for path, values in top],
    }


def summarize(pid: int, label: str, app: RilfinApp) -> dict:
    smaps = parse_smaps(pid)
    state = app.ctl.state()
    memory = state.get("memory", {})
    image_cache = state.get("imageCache", {})
    record = {
        "label": label,
        "timestamp": time.time(),
        "rss_kb": smaps["rss_kb"],
        "pss_kb": smaps["pss_kb"],
        "state_memory": memory,
        "image_cache": image_cache,
        "hero_title": state.get("heroTitle"),
        "categories": smaps["categories"],
        "top_mappings": smaps["top_mappings"],
    }
    raw = Path(f"/proc/{pid}/smaps").read_text(errors="replace")
    raw_path = OUT_ROOT / f"{label}.smaps"
    raw_path.write_text(raw)
    print(
        f"[{label}] RSS {smaps['rss_kb']} kB  PSS {smaps['pss_kb']} kB  "
        f"cache {image_cache.get('costKb', '?')}/{image_cache.get('limitKb', '?')} kB "
        f"({image_cache.get('count', '?')} images)")
    for category, values in sorted(
            smaps["categories"].items(), key=lambda item: item[1]["pss_kb"],
            reverse=True):
        print(f"  {category:14s} PSS {values['pss_kb']:8d} kB  "
              f"RSS {values['rss_kb']:8d} kB")
    for mapping in smaps["top_mappings"][:10]:
        print(f"    {mapping['pss_kb']:8d} kB  {mapping['path']}")
    return record


def run_scenario(scenario: str, stage: str, binary: Path, size: tuple[int, int],
                 samples: list[int], warm_scroll: bool) -> dict:
    OUT_ROOT.mkdir(parents=True, exist_ok=True)
    (OUT_ROOT / "empty-fonts").mkdir(parents=True, exist_ok=True)
    env = {"QSG_INFO": "1", **SCENARIOS[scenario]}
    label = f"baseline-{stage}-{scenario}"
    if stage == "login":
        app = LoginApp(binary, env)
    elif scenario == "no-mpris":
        app = RilfinApp(binary, extra_env=env, config={"showInMediaControls": False})
    else:
        app = RilfinApp(binary, extra_env=env)
    records = []
    try:
        if stage == "home":
            app.ctl.wait_for(lambda s: s.get("auth", {}).get("authenticated")
                             and not s.get("detailVisible"), 45, 0.5, "Home screen")
        app.ctl.resize(*size)
        time.sleep(2)
        if stage == "home" and warm_scroll:
            for _ in range(14):
                app.ctl.send("wheel 0 -120 1")
                time.sleep(0.15)
            time.sleep(5)
            for _ in range(14):
                app.ctl.send("wheel 0 120 1")
                time.sleep(0.15)
            time.sleep(3)
        start = time.time()
        for seconds in samples:
            remaining = start + seconds - time.time()
            if remaining > 0:
                time.sleep(remaining)
            records.append(summarize(app.proc.pid, f"{label}-{seconds}s", app))
        app.ctl.send("memoryTrim")
        time.sleep(0.3)
        records.append(summarize(app.proc.pid, f"{label}-trim", app))
        app.shot(f"mem-{stage}-{scenario}.png")
        log_path = OUT_ROOT / f"{label}-rilfin.log"
        log_path.write_text(app.log_text())
        gl_lines = [line for line in app.log_text().splitlines()
                    if any(key in line for key in
                           ("OpenGL", "GL_RENDERER", "RHI", "Backend", "renderer"))]
        for line in gl_lines:
            print("GL", line)
    finally:
        app.close()

    result = {"scenario": scenario, "stage": stage, "env": env, "records": records}
    (OUT_ROOT / f"{label}.json").write_text(json.dumps(result, indent=2))
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path,
                        default=Path(os.environ.get("RILFIN_BINARY", "result/bin/rilfin")))
    parser.add_argument("--scenario", default="normal",
                        choices=[*SCENARIOS, "all"])
    parser.add_argument("--stage", default="home", choices=["home", "login"],
                        help="measure the signed-in Home screen or the login screen")
    parser.add_argument("--samples", default="5,10,15,25,35,60",
                        help="comma-separated seconds after the screen is ready")
    parser.add_argument("--size", default="1920x1080",
                        help="window size to apply through the control channel")
    parser.add_argument("--warm-scroll", action="store_true",
                        help="scroll through Home once so all row artwork loads")
    args = parser.parse_args()

    if not all(test_credentials()):
        print("RILFIN_TEST_USER and RILFIN_TEST_PASS must be set", file=sys.stderr)
        return 2
    if not args.binary.exists():
        print(f"binary not found: {args.binary}", file=sys.stderr)
        return 2

    samples = sorted({int(value) for value in args.samples.split(",")})
    try:
        width, height = (int(part) for part in args.size.lower().split("x", 1))
    except ValueError:
        print(f"invalid size: {args.size}", file=sys.stderr)
        return 2
    scenarios = list(SCENARIOS) if args.scenario == "all" else [args.scenario]
    results = [run_scenario(name, args.stage, args.binary, (width, height), samples,
                            args.warm_scroll)
               for name in scenarios]

    print("SUMMARY")
    for result in results:
        final = result["records"][-1]
        print(f"  {result['stage']}/{result['scenario']:9s} "
              f"RSS {final['rss_kb']} kB  PSS {final['pss_kb']} kB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
