"""Verify launcher fades/pause after Release and SSA_VULKAN=OFF builds.

Run verify-gpu-effects.py --menu --evidence-dir in the same fresh evidence
directory first. Preserve its before executables and all older evidence.
Tests use hidden windows and muted output, not physical display observation.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / "build/native-windows/Release"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--evidence-dir", type=Path, default=ROOT / "build/screen-effects-2026-12-22")
    args = parser.parse_args()
    out = args.evidence_dir.resolve()
    gate = out / "menu-presentation-validation.json"
    prerequisite = json.loads(gate.read_text())
    assert prerequisite["result"] == "pass"
    for table in ("sha256", "prerequisite_reports"):
        for name, expected in prerequisite[table].items():
            assert digest(ROOT / name) == expected, name
    checks_dir = out / time.strftime("checks-%Y%m%d-%H%M%S")
    checks_dir.mkdir()
    paths = [ROOT / "tests/test_screen_effects_win32.c", Path(__file__), BIN / "ssa_screen_effects_win32_check.exe",
             out / "no-vulkan/Release/ssa_screen_effects_win32_check.exe", out / "ssa_screen_effects_before_clock.exe"]
    initial = {str(p.relative_to(ROOT)).replace("\\", "/"): digest(p) for p in paths}
    checks = {}

    def run(name, command, validation=False, expected=0):
        env = dict(os.environ)
        env.pop("SSA_VULKAN_VALIDATION", None)
        env.pop("VK_LAYER_ENABLES", None)
        if validation:
            env["SSA_VULKAN_VALIDATION"] = "1"
            env["VK_LAYER_ENABLES"] = "VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT"
        command = [str(p) for p in command]
        result = subprocess.run(command, cwd=ROOT, env=env, capture_output=True, text=True, timeout=600)
        log = checks_dir / (name + ".log")
        log.write_text(result.stdout + result.stderr, encoding="utf-8")
        assert result.returncode == expected and "Vulkan validation:" not in result.stderr, (name, result.returncode, result.stderr[-2000:])
        values = [json.loads(line) for line in result.stdout.splitlines() if line.startswith("{")]
        checks[name] = dict(command=command, exit_code=result.returncode, validation=validation, output=values,
                            log=str(log.relative_to(ROOT)).replace("\\", "/"), log_sha256=digest(log))
        print("PASS", name, flush=True)
        return values

    rom = ROOT / "orig/SSA.gba"
    for case in ("pause", "images", "clock"):
        run(case, [BIN / "ssa_screen_effects_win32_check.exe", rom, case], validation=case != "clock")
        run(case + "-no-vulkan", [out / "no-vulkan/Release/ssa_screen_effects_win32_check.exe", rom, case, "--no-vulkan"])
    run("death-clock", [BIN / "ssa_screen_effects_win32_check.exe", rom, "death-clock"])
    old = run("before-clock-rejection", [out / "ssa_screen_effects_before_clock.exe", rom, "clock"], expected=1)
    old_fade = next(v for v in old if "reveal_presents" in v)
    assert old_fade["reveal_presents"] == 61 and old_fade["same_tick_presents"] == 0 and old_fade["fade_duration_us"] >= 1000000
    captures = checks_dir / "retry-captures"
    captures.mkdir()
    run("ordinary-retry", [BIN / "ssa_native_run_exit_win32_check.exe", rom, captures])
    for exe in ("ssa_audio_cleanup_check", "ssa_audio_cleanup_frontend_check"):
        run(exe, [BIN / (exe + ".exe"), rom, ROOT / "music/xm/111.xm"])
    performance = {}
    for width, height in ((1920, 1080), (2560, 1440), (3840, 2160)):
        pairs = []
        for repeat in range(2):
            row = {}
            builds = [("before", out / "ssa_screen_effects_before_clock.exe"), ("after", BIN / "ssa_screen_effects_win32_check.exe")]
            if repeat:
                builds.reverse()
            for label, exe in builds:
                values = run(f"fade-{width}-{label}-{repeat}", [exe, rom, "clock", width, height])
                fade = next(v for v in values if "reveal_presents" in v)
                assert fade["reveal_ticks"] >= 60 and fade["fade_duration_us"] >= 1000000
                if label == "after":
                    scene = next(v for v in values if "scene_draws" in v)
                    assert scene["scene_readback_bytes"] == scene["materialize_bytes"] == scene["present_upload_bytes"] == 0
                row[label] = dict(fade, presented_fps=(fade["reveal_presents"]-1)*1000000/fade["fade_duration_us"])
            pairs.append(row)
        performance[f"{width}x{height}"] = pairs
    assert initial == {name: digest(ROOT / name) for name in initial}
    for name, expected in prerequisite["sha256"].items():
        assert digest(ROOT / name) == expected, name
    before = json.loads((out / "before-manifest.json").read_text())
    allowed = {"CMakeLists.txt", "AGENTS.md", "DEVELOPMENT.md", "platform/win32/game.c", "include/ssa/pc_renderer.h",
               "platform/win32/vulkan_renderer.c", "platform/win32/vulkan_compose.inc", "platform/vulkan/compose.comp"}
    preserved = {name: expected for name, expected in before.items() if name not in allowed}
    for name, expected in preserved.items():
        assert digest(ROOT / name) == expected, name
    report = dict(result="pass", scope=__doc__, checks=checks, performance=performance, sha256=initial,
                  prerequisite_report={str(gate.relative_to(ROOT)).replace("\\", "/"): digest(gate)}, preserved_sha256=preserved)
    report_path = checks_dir / "validation.json"
    report_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print("PASS", report_path, flush=True)


if __name__ == "__main__":
    main()
