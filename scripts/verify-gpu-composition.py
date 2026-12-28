"""Verify optional Vulkan device composition and preserved legacy renderers.

Requires normal Release, isolated co-op acceptance, the Vulkan-disabled game
under build/gpu-composition-2026-12-20/no-vulkan, and the preserved before game.
Hidden windows, disposable packages and muted audio; no installed assets/saves.
Performance runs remove SSA_VULKAN_VALIDATION entirely: its presence enables it.
"""
from concurrent.futures import ThreadPoolExecutor
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/gpu-composition-2026-12-20"
BIN = ROOT / "build/native-windows/Release"
BEFORE = OUT / "ssa_native_game_before.exe"
NO_VULKAN = OUT / "no-vulkan/Release/ssa_native_game.exe"
CACHE = {}
INPUTS = {}
CHECKPOINT = OUT / "verification-checkpoint.json"


def hashes(paths):
    return {p.relative_to(ROOT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}


def run(name, command, validation=False, timeout=300):
    command = [str(a) for a in command]
    cached = CACHE.get(name)
    if cached and cached["command"] == command and cached["validation"] == validation:
        log = ROOT / cached["log"]
        if log.exists() and hashlib.sha256(log.read_bytes()).hexdigest() == cached["log_sha256"]:
            print("REUSE", name, flush=True)
            return cached
    env = dict(os.environ)
    env.pop("SSA_VULKAN_VALIDATION", None)
    if validation:
        env["SSA_VULKAN_VALIDATION"] = "1"
    proc = subprocess.run([str(a) for a in command], cwd=ROOT, env=env, capture_output=True, text=True, timeout=timeout)
    path = OUT / (name + ".log")
    path.write_text(proc.stdout + proc.stderr, encoding="utf-8")
    if proc.returncode or "Vulkan validation:" in proc.stderr:
        raise RuntimeError(f"{name}: {proc.returncode}\n{proc.stdout[-1500:]}\n{proc.stderr[-2500:]}")
    result = dict(command=[str(a) for a in command], validation=validation, log=path.relative_to(ROOT).as_posix(),
                  log_sha256=hashlib.sha256(path.read_bytes()).hexdigest())
    try:
        result["output"] = json.loads(proc.stdout)
    except ValueError:
        result["output"] = proc.stdout.strip()
    print("PASS", name, flush=True)
    CACHE[name] = result
    CHECKPOINT.write_text(json.dumps(dict(sha256=INPUTS, cache=CACHE), indent=2) + "\n", encoding="utf-8")
    return result


def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def main():
    global CACHE, INPUTS, OUT, BEFORE, NO_VULKAN, CHECKPOINT
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--resume", action="store_true", help="Reuse matching successful logs only when all measured inputs are unchanged")
    parser.add_argument("--evidence-dir", type=Path, help="Use this directory's preserved before executable and Vulkan-disabled build; retain historical evidence")
    args = parser.parse_args()
    if args.evidence_dir:
        OUT = (ROOT / args.evidence_dir).resolve()
        BEFORE = OUT / "ssa_native_game_before.exe"
        NO_VULKAN = OUT / "no-vulkan/Release/ssa_native_game.exe"
        CHECKPOINT = OUT / "verification-checkpoint.json"
    OUT.mkdir(parents=True, exist_ok=True)
    paths = [Path(__file__), ROOT / "CMakeLists.txt", ROOT / "orig/SSA.gba", BEFORE, NO_VULKAN]
    for folder in ("src", "include/ssa", "platform/win32", "platform/vulkan"):
        paths += sorted(p for p in (ROOT / folder).rglob("*") if p.suffix in (".c", ".h", ".inc", ".vert", ".frag", ".comp", ".glsl"))
    for name in ("ssa_native_game", "ssa_native_vulkan_check", "ssa_presentation_check", "ssa_vulkan_present_check", "ssa_vulkan_compose_check", "ssa_vulkan_effects_check"):
        paths.append(BIN / (name + ".exe"))
    paths += [ROOT / "tests" / name for name in ("test_vulkan_compose.c", "test_vulkan_effects.c", "test_ray_bins.c", "test_overlay_bins.c", "test_presentation.c", "coop_acceptance/peer.c")]
    paths.append(ROOT / "build/coop-acceptance/native/Release/ssa_coop_acceptance.exe")
    initial = hashes(paths)
    INPUTS = initial
    if args.resume and CHECKPOINT.exists():
        checkpoint = json.loads(CHECKPOINT.read_text())
        assert checkpoint["sha256"] == initial, "Checkpoint sources/binaries changed; run without --resume"
        CACHE = checkpoint["cache"]
    report = dict(scope=__doc__, checks={}, performance={})
    checks = report["checks"]
    checks["portable-syntax"] = run("portable-syntax", ["wsl.exe", "-d", "Ubuntu", "--exec", "/bin/sh", "-lc",
        "cd /mnt/c/SeriousEngine/Coding/ss-advance-decomp && gcc -std=c11 -Wall -Wextra -Werror -fsyntax-only -Iinclude src/pc_renderer.c src/pc_scene.c"])
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output([str(vswhere), "-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"], text=True).strip()
    ctest = Path(vs) / "Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/ctest.exe"
    checks["ctest"] = run("ctest", [ctest, "--test-dir", "build/native-windows", "-C", "Release", "--output-on-failure"])
    for name, extra in (("ssa_native_vulkan_check", ["orig/SSA.gba"]), ("ssa_vulkan_compose_check", ["orig/SSA.gba"]), ("ssa_vulkan_effects_check", ["orig/SSA.gba"]),
                        ("ssa_vulkan_present_check", []), ("ssa_presentation_check", ["orig/SSA.gba", "build/coop-acceptance/render-continuation-2026-12-19/campaign-2.zip"])):
        checks[name] = run(name, [BIN / (name + ".exe"), *extra], validation=True)
    for source in ("overlay_bins", "presentation_values", "ray_bins"):
        checks[source] = run(source, ["wsl.exe", "-d", "Ubuntu", "--exec", "/bin/sh", "-lc",
            f"cd /mnt/c/SeriousEngine/Coding/ss-advance-decomp && gcc -std=c11 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -no-pie -g -Iinclude tests/test_{source}.c -o /tmp/ssa-{source} && ASAN_OPTIONS=detect_leaks=1 /tmp/ssa-{source}"])
    base = ["orig/SSA.gba", "--smoke", "--mute", "--smoke-frames", "600", "--smoke-look", "--smoke-present-each"]
    # Exact baseline file comparison, including the new Vulkan-disabled executable.
    for mode, options in (("original", ["--original-renderer"]), ("software", ["--resolution", "480x320"]),
                          ("software-wide", ["--resolution", "641x359"]), ("vulkan-capture", ["--vulkan", "--resolution", "641x359"])):
        shots = {}
        builds = [("before", BEFORE), ("after", BIN / "ssa_native_game.exe")]
        if mode != "vulkan-capture":
            builds.append(("no-vulkan", NO_VULKAN))
        for label, exe in builds:
            name = f"legacy-{mode}-{label}"
            shot = OUT / (name + ".bmp")
            extra = []
            if mode.startswith("software"):
                # Software is saved renderer 0; the application's default is
                # Vulkan. Use fresh isolated settings supported by both builds.
                profile = Path(tempfile.mkdtemp(prefix=name + "-", dir=OUT)) / "save.dat"
                payload = b"SSA" + bytes((24, 0, 80, 100, 202, 9, 9, 33, 16))
                settings = payload + zlib.crc32(payload).to_bytes(4, "little")
                Path(str(profile) + ".settings").write_bytes(settings)
                extra = ["--save-file", profile]
            checks[name] = run(name, [exe, *base, *options, *extra, "--smoke-resize", "--snapshot", shot])
            if mode.startswith("software") and label != "before":
                assert checks[name]["output"]["scene_readback_bytes"] == 0
            shots[label] = hashlib.sha256(shot.read_bytes()).hexdigest()
        assert len(set(shots.values())) == 1, (mode, shots)
        report.setdefault("legacy_bmp_sha256", {})[mode] = shots
    checks["no-vulkan-fallback"] = run("no-vulkan-fallback", [NO_VULKAN, *base, "--vulkan", "--resolution", "480x320"])
    checks["frontend-device-validation"] = run("frontend-device-validation", [BIN / "ssa_native_game.exe", *base, "--vulkan", "--vsync", "off", "--resolution", "auto", "--smoke-presentation", "--smoke-resize", "--snapshot", OUT / "device-final.bmp"], validation=True)
    # Alternate order to reduce simple warm-up/thermal-order bias.
    for resolution in ("1920x1080", "2560x1440", "3840x2160"):
        rows = {"before": [], "after": []}
        for repetition in range(2):
            builds = [("before", BEFORE), ("after", BIN / "ssa_native_game.exe")]
            if repetition:
                builds.reverse()
            for label, exe in builds:
                name = f"frontend-{resolution}-{label}-{repetition}"
                result = run(name, [exe, *base, "--vulkan", "--vsync", "off", "--resolution", resolution, "--smoke-presentation"])
                value = result["output"]
                # The existing loop checks the smoke limit after its bounded
                # catch-up batch. Slow baseline frames may stop at 601..607.
                assert 600 <= value["frames"] <= 607 and value["health"] == 82 and value["entities"] == 20 and value["pitch"] == -5440
                if label == "after":
                    assert value["resident_frames"] == value["scene_draws"] and value["resident_frames"] > 100
                    assert value["scene_readback_bytes"] == value["present_upload_bytes"] == value["materialize_bytes"] == 0
                result["draws_per_second"] = value["scene_draws"] / value["elapsed_seconds"]
                rows[label].append(result)
        report["performance"][resolution] = rows
    runner = module("gpu_acceptance", ROOT / "scripts/test-coop-acceptance.py")
    campaign = module("gpu_campaign", ROOT / "tests/coop_acceptance/campaign.py")
    fresh = OUT / "coop" if args.evidence_dir else ROOT / "build/coop-acceptance/gpu-composition-2026-12-20"
    fresh.mkdir(parents=True, exist_ok=True)
    runner.OUT = campaign.OUT = fresh
    for players in (2, 4, 16):
        campaign.build(players)
    evidence = runner.evidence()
    os.environ["SSA_COOP_GPU_COMPOSE"] = "1"
    os.environ["SSA_VULKAN_VALIDATION"] = "1"
    # Keep large campaign teams serial: simultaneous 16-player teams can
    # exhaust this machine and turn otherwise passing deadlines into failures.
    with ThreadPoolExecutor(max_workers=1) as workers:
        teams = list(workers.map(lambda pair: runner.run_team(*pair), runner.TEAMS))
    runner.validate(teams)
    assert runner.evidence() == evidence
    report["coop"] = dict(teams=teams, device_composition=True, validation=True, **evidence)
    assert hashes(paths) == initial, "Sources or binaries changed during verification"
    report.update(result="pass", sha256=initial)
    report_path = OUT / "composition-validation.json" if args.evidence_dir else ROOT / "analysis/gpu-composition-validation.json"
    report_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print("PASS current source/binary evidence and all checks", flush=True)


if __name__ == "__main__":
    main()
