"""Validate optional resident Vulkan water/godrays without replacing legacy evidence.

Requires all normal Release targets, isolated co-op acceptance, and a fresh
SSA_VULKAN=OFF game under build/gpu-effects-2026-12-20/no-vulkan. The two saved
before executables must remain in that dated directory. No installed assets,
profiles or saves are written. All performance runs are sequential, VSync off
where applicable, with Vulkan validation absent from the environment.
"""
import hashlib
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/gpu-effects-2026-12-20"
BIN = ROOT / "build/native-windows/Release"


def hashes(paths):
    return {p.relative_to(ROOT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}


def run(name, command, validation=False, stream=False, synchronization=False):
    command = [str(v) for v in command]
    env = dict(os.environ)
    env.pop("SSA_VULKAN_VALIDATION", None)
    env.pop("VK_LAYER_ENABLES", None)
    if validation:
        env["SSA_VULKAN_VALIDATION"] = "1"
    if synchronization:
        assert validation
        env["VK_LAYER_ENABLES"] = "VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT"
    print("RUN", name, flush=True)
    path = OUT / (name + ".log")
    if stream:
        with path.open("w", encoding="utf-8") as log:
            child = subprocess.Popen(command, cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            for line in child.stdout:
                log.write(line)
                log.flush()
                print(line.rstrip(), flush=True)
            code = child.wait()
        output = path.read_text()
        errors = output
    else:
        child = subprocess.run(command, cwd=ROOT, env=env, capture_output=True, text=True, timeout=600)
        code, output, errors = child.returncode, child.stdout, child.stderr
        path.write_text(output + errors, encoding="utf-8")
    if code or "Vulkan validation:" in errors:
        raise RuntimeError(f"{name} failed ({code})\n{output[-2000:]}\n{errors[-2000:]}")
    result = dict(command=command, validation=validation, synchronization=synchronization, log=path.relative_to(ROOT).as_posix(),
                  log_sha256=hashlib.sha256(path.read_bytes()).hexdigest())
    try:
        result["output"] = json.loads(output)
    except ValueError:
        result["output"] = output.strip()
    print("PASS", name, flush=True)
    return result


def settings(name, renderer=2, post=7):
    profile = Path(tempfile.mkdtemp(prefix=name + "-", dir=OUT)) / "save.dat"
    # Ordinary v24 profile encoder: decals, water, godrays and shadows enabled.
    payload = b"SSA" + bytes((24, renderer << 2, 80, 100, 202, 9, 9, 249, post))
    Path(str(profile) + ".settings").write_bytes(payload + zlib.crc32(payload).to_bytes(4, "little"))
    return profile


def main():
    global OUT
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pipeline", action="store_true", help="Validate deferred synchronization against the saved device-effects build in a separate evidence directory")
    parser.add_argument("--resume", action="store_true", help="Reuse successful composition logs only if its complete source/binary checkpoint still matches")
    parser.add_argument("--menu", action="store_true", help="Validate menu presentation transitions with separate baselines and evidence")
    parser.add_argument("--evidence-dir", type=Path, help="Write a fresh regression and its report here, preserving historical reports; prepare before executables and no-vulkan builds here first")
    args = parser.parse_args()
    if args.menu:
        args.pipeline = True
    if args.pipeline:
        OUT = ROOT / ("build/menu-presentation-2026-12-20" if args.menu else "build/gpu-pipeline-2026-12-20")
    if args.evidence_dir:
        OUT = args.evidence_dir.resolve()
    OUT.mkdir(parents=True, exist_ok=True)
    before_game, before_bench = OUT / "ssa_native_game_before.exe", OUT / "ssa_vulkan_bench_before.exe"
    no_vulkan = OUT / "no-vulkan/Release/ssa_native_game.exe"
    paths = [Path(__file__), ROOT / "CMakeLists.txt", ROOT / "orig/SSA.gba", before_game, before_bench, no_vulkan]
    for folder in ("src", "include/ssa", "platform/win32", "platform/vulkan"):
        paths += sorted(p for p in (ROOT / folder).rglob("*") if p.suffix in (".c", ".h", ".inc", ".vert", ".frag", ".comp", ".glsl"))
    for name in ("ssa_native_game", "ssa_native_vulkan_check", "ssa_vulkan_compose_check", "ssa_vulkan_effects_check", "ssa_vulkan_bench", "ssa_presentation_check", "ssa_vulkan_present_check"):
        paths.append(BIN / (name + ".exe"))
    paths += [ROOT / name for name in ("scripts/verify-gpu-composition.py", "scripts/verify-render-continuation.py", "scripts/benchmark-render-continuation.py",
        "tests/test_vulkan_effects.c", "tests/test_ray_bins.c", "tests/test_presentation.c", "tests/bench_vulkan.c", "tests/coop_acceptance/peer.c",
        "build/coop-acceptance/native/Release/ssa_coop_acceptance.exe")]
    if args.pipeline:
        paths += [ROOT / "tests/test_vulkan_pipeline.c", BIN / "ssa_vulkan_pipeline_check.exe"]
    if args.menu:
        paths += [ROOT / "tests/test_menu_presentation_win32.c", BIN / "ssa_menu_presentation_win32_check.exe",
                  OUT / "no-vulkan/Release/ssa_menu_presentation_win32_check.exe"]
    initial = hashes(paths)
    report = dict(scope=__doc__, pipeline=args.pipeline, menu=args.menu, before_renderer_mode="device" if args.pipeline else "vulkan", checks={}, renderer={}, frontend={})
    if args.menu:
        report["checks"]["menu-synchronization"] = run("menu-synchronization", [BIN / "ssa_menu_presentation_win32_check.exe", "orig/SSA.gba"], validation=True, synchronization=True)
        report["checks"]["menu-no-vulkan"] = run("menu-no-vulkan", [OUT / "no-vulkan/Release/ssa_menu_presentation_win32_check.exe", "orig/SSA.gba", "--no-vulkan"])
    if args.pipeline:
        report["checks"]["pipeline-synchronization"] = run("pipeline-synchronization", [BIN / "ssa_vulkan_pipeline_check.exe", "orig/SSA.gba"], validation=True, synchronization=True)
        report["checks"]["composition-synchronization"] = run("composition-synchronization", [BIN / "ssa_vulkan_compose_check.exe", "orig/SSA.gba"], validation=True, synchronization=True)
    report["checks"]["effects-synchronization"] = run("effects-synchronization", [BIN / "ssa_vulkan_effects_check.exe", "orig/SSA.gba"], validation=True, synchronization=True)
    report["checks"]["swapchain-synchronization"] = run("swapchain-synchronization", [BIN / "ssa_vulkan_present_check.exe"], validation=True, synchronization=True)
    composition_command = [sys.executable, "scripts/verify-gpu-composition.py", "--evidence-dir", OUT]
    if args.resume:
        composition_command.append("--resume")
    report["checks"]["composition-gate"] = run("composition-gate", composition_command, stream=True)
    report["checks"]["continuation-gate"] = run("continuation-gate", [sys.executable, "scripts/verify-render-continuation.py", "--evidence-dir", OUT / "continuation"], stream=True)
    for width, height in ((1920, 1080), (2560, 1440), (3840, 2160)):
        for effects in (0, 7):
            key = f"{width}x{height}-effects{effects}"
            rows = {"before": [], "device": []}
            for repeat in range(2):
                builds = [("before", before_bench, "device" if args.pipeline else "vulkan"), ("device", BIN / "ssa_vulkan_bench.exe", "device")]
                if repeat:
                    builds.reverse()
                for label, exe, mode in builds:
                    result = run(f"renderer-{key}-{label}-{repeat}", [exe, "orig/SSA.gba", "60", width, height, mode, effects])
                    if label == "device":
                        # Device views deliberately do not materialize CPU depth,
                        # water masks or counters. The raw diagnostic uses zeros.
                        result["cpu_depth_mask_statistics"] = "unavailable for device-only views"
                    rows[label].append(result)
                a, b = rows["before"][-1]["output"]["cases"], rows["device"][-1]["output"]["cases"]
                assert len(a) == len(b) == 8
                assert all(x["pixel_hash"] == y["pixel_hash"] for x, y in zip(a, b)), key
            report["renderer"][key] = rows
    for resolution in ("1920x1080", "2560x1440", "3840x2160"):
        rows = {"before": [], "after": []}
        for repeat in range(2):
            builds = [("before", before_game), ("after", BIN / "ssa_native_game.exe")]
            if repeat:
                builds.reverse()
            for label, exe in builds:
                name = f"frontend-effects-{resolution}-{label}-{repeat}"
                result = run(name, [exe, "orig/SSA.gba", "--smoke", "--mute", "--smoke-frames", "600", "--smoke-look", "--smoke-present-each",
                    "--vulkan", "--vsync", "off", "--resolution", resolution, "--smoke-presentation", "--save-file", settings(name)])
                value = result["output"]
                assert 600 <= value["frames"] <= 607 and value["health"] == 82 and value["entities"] == 20 and value["pitch"] == -5440
                if label == "after":
                    assert value["resident_frames"] == value["scene_draws"] and value["effects_metadata_bytes"] == value["resident_frames"] * 524288
                    assert value["scene_readback_bytes"] == value["effects_metadata_bytes"] and value["present_upload_bytes"] == value["materialize_bytes"] == 0
                    assert value["device_godray_spans"] > 0
                    if args.pipeline:
                        assert value["deferred_submissions"] >= value["resident_frames"]
                        assert value["deferred_presents"] > 0 and value["overlapping_prepares"] > 0
                result["draws_per_second"] = value["scene_draws"] / value["elapsed_seconds"]
                rows[label].append(result)
        report["frontend"][resolution] = rows
    for renderer, mode in ((0, "software"), (1, "original")):
        shots = {}
        for label, exe in (("before", before_game), ("after", BIN / "ssa_native_game.exe"), ("no-vulkan", no_vulkan)):
            name = f"legacy-effects-{mode}-{label}"
            shot = OUT / (name + ".bmp")
            report["checks"][name] = run(name, [exe, "orig/SSA.gba", "--level", "3", "--smoke", "--mute", "--smoke-frames", "120", "--smoke-look",
                "--smoke-present-each", "--resolution", "480x320", "--save-file", settings(name, renderer, 0), "--snapshot", shot])
            shots[label] = hashlib.sha256(shot.read_bytes()).hexdigest()
        assert len(set(shots.values())) == 1, (mode, shots)
        report.setdefault("legacy_effects_bmp_sha256", {})[mode] = shots
    name = "frontend-effects-resize-validation"
    report["checks"][name] = run(name, [BIN / "ssa_native_game.exe", "orig/SSA.gba", "--smoke", "--mute", "--smoke-frames", "600", "--smoke-look",
        "--smoke-present-each", "--smoke-presentation", "--smoke-resize", "--resolution", "auto", "--vsync", "off", "--save-file", settings(name), "--snapshot", OUT / "effects-resize.bmp"], validation=True, synchronization=True)
    assert hashes(paths) == initial, "Measured source or binaries changed during verification"
    reports = [OUT / "composition-validation.json", OUT / "continuation/verification.json", OUT / "continuation/benchmark/validation.json"]
    report.update(result="pass", sha256=initial, prerequisite_reports=hashes(reports))
    report_name = "menu-presentation-validation.json" if args.menu else "gpu-pipeline-validation.json" if args.pipeline else "gpu-effects-validation.json"
    ((OUT if args.evidence_dir else ROOT / "analysis") / report_name).write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print("PASS all GPU effects gates and unchanged source/binary evidence", flush=True)


if __name__ == "__main__":
    main()
