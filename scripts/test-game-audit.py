"""Reproduce the focused game audit without changing installed assets or saves.

Build the Release game/checkers first. --coop additionally requires the isolated
tests/coop_acceptance build. --benchmark runs sequential GPU measurements.
Reports describe these checks only; older chained acceptance reports are separate.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/game-audit-2026-12-19"
BIN = ROOT / "build/native-windows/Release"
ROM = ROOT / "orig/SSA.gba"


def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    value = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(value)
    return value


def run(name, args):
    result = subprocess.run([str(a) for a in args], cwd=ROOT, capture_output=True, text=True, timeout=600)
    (OUT / f"{name}.log").write_text(result.stdout + result.stderr, encoding="utf-8")
    if result.returncode:
        raise RuntimeError(f"{name}: {result.returncode}\n{result.stdout[-1500:]}\n{result.stderr[-1500:]}")
    print(f"PASS {name}", flush=True)
    try:
        return json.loads(result.stdout)
    except ValueError:
        return result.stdout.strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--coop", action="store_true")
    parser.add_argument("--benchmark", action="store_true")
    args = parser.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)
    report = dict(scope=__doc__, checks={})
    for name in ("ssa_game_audit_check", "ssa_native_weapon_cadence_check", "ssa_native_weapon_fixes_check",
                 "ssa_native_alternate_weapons_check", "ssa_native_special_weapons_check", "ssa_native_gunrilla_check",
                 "ssa_native_vulkan_check"):
        report["checks"][name] = run(name, [BIN / f"{name}.exe", ROM])
    report["checks"]["archive"] = run("archives", [sys.executable, ROOT / "scripts/audit-pc-followup.py",
                                                    "--output", OUT / "archive-audit.json"])
    if args.coop:
        runner = module("game_audit_acceptance", ROOT / "scripts/test-coop-acceptance.py")
        campaign = module("game_audit_campaign", ROOT / "tests/coop_acceptance/campaign.py")
        fresh = ROOT / "build/coop-acceptance/game-audit-2026-12-19"
        fresh.mkdir(parents=True, exist_ok=True)
        runner.OUT = campaign.OUT = fresh
        for players in (2, 4, 16):
            campaign.build(players)
        before = runner.evidence()
        with ThreadPoolExecutor(max_workers=2) as workers:
            teams = list(workers.map(lambda pair: runner.run_team(*pair), runner.TEAMS))
        runner.validate(teams)
        assert runner.evidence() == before
        report["coop"] = dict(teams=teams, **before)
    if args.benchmark:
        report["benchmarks"] = {}
        for width, height, effects in ((1920, 1080, 0), (2560, 1440, 0), (3840, 2160, 0), (1920, 1080, 15)):
            name = f"vulkan-{width}x{height}-effects{effects}"
            report["benchmarks"][name] = run(name, [BIN / "ssa_vulkan_bench.exe", ROM, 60, width, height, "vulkan", effects])
    paths = [Path(__file__), ROOT / "CMakeLists.txt", ROM]
    for folder in ("src", "include/ssa", "platform/win32", "platform/vulkan"):
        paths += sorted(p for p in (ROOT / folder).rglob("*") if p.suffix in (".c", ".h", ".inc", ".vert", ".frag", ".comp", ".glsl"))
    paths += [BIN / f"{name}.exe" for name in report["checks"] if name.startswith("ssa_")]
    paths += sorted((ROOT / "tests").glob("test_*weapon*.c"))
    report["sha256"] = {p.relative_to(ROOT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
    report["result"] = "pass"
    (ROOT / "analysis/game-audit-validation.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
