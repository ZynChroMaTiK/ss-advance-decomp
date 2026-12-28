"""Sequential Vulkan comparisons; optionally refresh isolated co-op acceptance.

Build Release targets and tests/coop_acceptance first. A preserved pre-change
ssa_vulkan_bench_before.exe enables same-workload comparisons. No installed
packages, settings or saves are modified. Correctness tests run separately.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/render-continuation-2026-12-19"
BIN = ROOT / "build/native-windows/Release"


def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    value = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(value)
    return value


def hashes(paths):
    return {p.relative_to(ROOT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}


def main():
    global OUT
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--coop", action="store_true")
    parser.add_argument("--evidence-dir", type=Path, help="Write fresh evidence here while retaining the historical benchmark baseline")
    args = parser.parse_args()
    if args.evidence_dir:
        OUT = (ROOT / args.evidence_dir).resolve()
    OUT.mkdir(parents=True, exist_ok=True)
    paths = [Path(__file__), ROOT / "CMakeLists.txt", ROOT / "orig/SSA.gba"]
    for folder in ("src", "include/ssa", "platform/win32", "platform/vulkan"):
        paths += sorted(p for p in (ROOT / folder).rglob("*") if p.suffix in (".c", ".h", ".inc", ".vert", ".frag", ".comp", ".glsl"))
    paths += [BIN / (name + ".exe") for name in ("ssa_native_game", "ssa_vulkan_bench", "ssa_native_vulkan_check", "ssa_presentation_check", "ssa_vulkan_present_check")]
    paths += [ROOT / "tests" / name for name in ("test_vulkan_renderer.c", "test_vulkan_present.c", "test_presentation.c", "test_presentation_values.c")]
    before = ROOT / "build/render-continuation-2026-12-19/ssa_vulkan_bench_before.exe"
    if before.exists():
        paths.append(before)
    initial = hashes(paths)
    report = dict(scope=__doc__, benchmarks={})
    for width, height, effects in ((1920, 1080, 0), (2560, 1440, 0), (3840, 2160, 0), (1920, 1080, 15)):
        key = f"{width}x{height}-effects{effects}"
        result = {}
        for label, exe in (("before", before), ("after", BIN / "ssa_vulkan_bench.exe")):
            if not exe.exists():
                continue
            command = [str(exe), "orig/SSA.gba", "60", str(width), str(height), "vulkan", str(effects)]
            run = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, check=True, timeout=180)
            (OUT / f"final-{label}-{key}.json").write_text(run.stdout, encoding="utf-8")
            (OUT / f"final-{label}-{key}.log").write_text(run.stderr, encoding="utf-8")
            result[label] = json.loads(run.stdout)
            print(label, key, [(v["scene"], v["ms"]) for v in result[label]["cases"]], flush=True)
        if "before" in result:
            fields = ["depth_hash", "water_hash", "actor_pixels", "wall_pixels"]
            if not effects:
                fields.append("pixel_hash")
            assert all(all(a[k] == b[k] for k in fields) for a, b in zip(result["before"]["cases"], result["after"]["cases"]))
            result["matched_fields"] = fields
        report["benchmarks"][key] = result
    if args.coop:
        runner = module("render_acceptance", ROOT / "scripts/test-coop-acceptance.py")
        campaign = module("render_campaign", ROOT / "tests/coop_acceptance/campaign.py")
        fresh = OUT / "coop" if args.evidence_dir else ROOT / "build/coop-acceptance/render-continuation-2026-12-19"
        fresh.mkdir(parents=True, exist_ok=True)
        runner.OUT = campaign.OUT = fresh
        for players in (2, 4, 16):
            campaign.build(players)
        evidence = runner.evidence()
        # Preserve every team and deadline without overlapping heavy teams.
        with ThreadPoolExecutor(max_workers=1) as workers:
            teams = list(workers.map(lambda pair: runner.run_team(*pair), runner.TEAMS))
        runner.validate(teams)
        assert runner.evidence() == evidence
        report["coop"] = dict(teams=teams, **evidence)
    assert hashes(paths) == initial
    report["sha256"] = initial
    report["result"] = "pass"
    report_path = OUT / "validation.json" if args.evidence_dir else ROOT / "analysis/render-continuation-validation.json"
    report_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
