"""Run rendering checks sequentially so GPU timings do not compete.

Requires Release and isolated co-op acceptance builds. Uses hidden windows,
default graphics settings, muted audio and disposable fixture packages; does
not write installed packs, settings or saves. See the report for scope limits.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/render-continuation-2026-12-19"
BIN = ROOT / "build/native-windows/Release"


def run(name, command, validation=False, timeout=600):
    env = dict(os.environ)
    if validation:
        env["SSA_VULKAN_VALIDATION"] = "1"
    else:
        env.pop("SSA_VULKAN_VALIDATION", None)
    proc = subprocess.run([str(a) for a in command], cwd=ROOT, env=env,
                          capture_output=True, text=True, timeout=timeout)
    log = OUT / f"{name}.log"
    log.write_text(proc.stdout + proc.stderr, encoding="utf-8")
    if proc.returncode or "Validation Error" in proc.stderr:
        raise RuntimeError(f"{name}: {proc.returncode}\n{proc.stderr[-1500:]}")
    print(f"PASS {name}", flush=True)
    result = dict(command=[str(a) for a in command], log=log.relative_to(ROOT).as_posix(),
                  sha256=hashlib.sha256(log.read_bytes()).hexdigest(), validation=validation)
    try:
        result["output"] = json.loads(proc.stdout)
    except ValueError:
        result["output"] = proc.stdout.strip()
    return result


def main():
    global OUT
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--evidence-dir", type=Path, help="Write fresh evidence here without overwriting the historical reports")
    args = parser.parse_args()
    if args.evidence_dir:
        OUT = (ROOT / args.evidence_dir).resolve()
    OUT.mkdir(parents=True, exist_ok=True)
    manifest = json.loads((ROOT / "analysis/render-continuation-validation.json").read_text())
    paths = [ROOT / p for p in manifest["sha256"]] + [Path(__file__)]
    def hashes():
        return {p.relative_to(ROOT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
    before = hashes()
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output([str(vswhere), "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"], text=True).strip()
    ctest = Path(vs) / "Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/ctest.exe"
    checks = {}
    checks["ctest"] = run("ctest", [ctest, "--test-dir", "build/native-windows", "-C", "Release", "--output-on-failure"])
    for name, exe, extra in (
        ("vulkan-final", "ssa_native_vulkan_check", ["orig/SSA.gba"]),
        ("presentation-final", "ssa_presentation_check", ["orig/SSA.gba", "build/coop-acceptance/render-continuation-2026-12-19/campaign-2.zip"]),
        ("swapchain-final", "ssa_vulkan_present_check", [])):
        checks[name] = run(name, [BIN / (exe + ".exe"), *extra], validation=True)
    checks["presentation-sanitizer"] = run("presentation-sanitizer", ["wsl.exe", "-d", "Ubuntu", "--exec", "/bin/sh", "-lc",
        "cd /mnt/c/SeriousEngine/Coding/ss-advance-decomp && gcc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -no-pie -g -Iinclude tests/test_presentation_values.c -o /tmp/ssa-presentation-values && ASAN_OPTIONS=detect_leaks=1 /tmp/ssa-presentation-values"])
    base = [BIN / "ssa_native_game.exe", "orig/SSA.gba", "--smoke", "--mute", "--smoke-frames", "600", "--smoke-look", "--smoke-present-each"]
    for resolution in ("1920x1080", "2560x1440"):
        name = "frontend-unlocked-" + resolution
        checks[name] = run(name, [*base, "--vulkan", "--vsync", "off", "--resolution", resolution, "--smoke-presentation"])
        value = checks[name]["output"]
        assert value["frames"] == 600 and value["swapchain_presents"] > 600 and value["interpolated_subframes"] > 0
        checks[name]["draws_per_second"] = value["scene_draws"] / value["elapsed_seconds"]
    checks["frontend-resize-validation"] = run("frontend-resize-validation", [*base, "--vulkan", "--vsync", "off", "--resolution", "auto", "--smoke-presentation", "--smoke-resize"], validation=True)
    checks["frontend-original"] = run("frontend-original", [*base, "--original-renderer", "--smoke-resize"])
    profile = Path(tempfile.mkdtemp(prefix="software-", dir=OUT)) / "save.dat"
    payload = b"SSA" + bytes((24, 0, 80, 100, 202, 9, 9, 33, 16))
    Path(str(profile) + ".settings").write_bytes(payload + zlib.crc32(payload).to_bytes(4, "little"))
    checks["frontend-software"] = run("frontend-software", [*base, "--save-file", profile, "--resolution", "480x320", "--smoke-resize"])
    benchmark = [sys.executable, "scripts/benchmark-render-continuation.py", "--coop"]
    if args.evidence_dir:
        benchmark += ["--evidence-dir", str(OUT / "benchmark")]
    checks["paired-benchmark-and-coop"] = run("benchmark-acceptance", benchmark, timeout=1200)
    assert hashes() == before, "Sources or binaries changed during verification"
    report = dict(scope=__doc__, result="pass", checks=checks, sha256=before)
    report_path = OUT / "verification.json" if args.evidence_dir else ROOT / "analysis/render-continuation-additional-validation.json"
    report_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print("PASS current continuation evidence", flush=True)


if __name__ == "__main__":
    main()
