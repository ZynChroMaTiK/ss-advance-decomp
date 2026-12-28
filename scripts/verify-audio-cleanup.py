"""Verify retryable Windows audio cleanup and preserve prior rendering evidence.

Build main Release, isolated co-op acceptance, and the no-vulkan Release game,
menu presentation and both audio cleanup targets under the evidence directory.
Preserve ssa_native_game_before.exe and ssa_vulkan_bench_before.exe there first.
Real output tests are muted. Fault cases substitute driver calls, not hardware.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / "build/native-windows/Release"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def hashes(paths):
    return {p.relative_to(ROOT).as_posix(): sha(p) for p in sorted(set(paths))}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--evidence-dir", type=Path, default=ROOT / "build/audio-cleanup-2026-12-20")
    parser.add_argument("--resume", action="store_true", help="Reuse matching composition checkpoint in the rendering gate")
    args = parser.parse_args()
    out = args.evidence_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    no_vulkan = out / "no-vulkan/Release"
    rom, xm = ROOT / "orig/SSA.gba", ROOT / "music/xm/111.xm"
    commands = {
        "faults": [BIN / "ssa_audio_cleanup_check.exe", rom, xm],
        "frontend-faults": [BIN / "ssa_audio_cleanup_frontend_check.exe", rom, xm],
        "no-vulkan-faults": [no_vulkan / "ssa_audio_cleanup_check.exe", rom, xm],
        "no-vulkan-frontend-faults": [no_vulkan / "ssa_audio_cleanup_frontend_check.exe", rom, xm],
        "status": [BIN / "ssa_audio_status_check.exe"],
        "timing-original": [BIN / "ssa_native_audio_timing_check.exe", rom],
        "timing-xm": [BIN / "ssa_native_audio_timing_check.exe", rom, ROOT / "music/xm"],
        "music-backends": [BIN / "ssa_xm_style_win32_check.exe", rom, ROOT / "music/xm", out / "missing-bank"],
        "coop-driver-faults": [BIN / "ssa_coop_audio_win32_faults_check.exe"],
        "native-audio": [BIN / "ssa_native_audio_check.exe", rom],
    }
    paths = [Path(__file__), ROOT / "scripts/verify-gpu-effects.py", ROOT / "CMakeLists.txt", rom,
             ROOT / "soundfonts/SC-55.sf2", BIN / "ssa_native_game.exe", no_vulkan / "ssa_native_game.exe",
             ROOT / "build/coop-acceptance/native/Release/ssa_coop_acceptance.exe",
             BIN / "ssa_native_audio_playability_check.exe", BIN / "ssa_native_playability_check.exe",
             ROOT / "analysis/menu-presentation-validation.json"]
    paths += list((ROOT / "music/xm").glob("*"))
    paths += [command[0] for command in commands.values()]
    for folder in ("src", "include/ssa", "platform/win32", "tests"):
        paths += [p for p in (ROOT / folder).rglob("*") if p.suffix in (".c", ".h", ".inc", ".cpp")]
    initial = hashes(paths)
    results = {}

    def run(name, command, stream=False):
        log = out / ("audio-" + name + ".log")
        print("RUN", name, flush=True)
        with log.open("w", encoding="utf-8") as f:
            if stream:
                process = subprocess.Popen([str(x) for x in command], cwd=ROOT, stdout=subprocess.PIPE,
                                           stderr=subprocess.STDOUT, text=True)
                for line in process.stdout:
                    f.write(line)
                    f.flush()
                    print(line.rstrip(), flush=True)
                code = process.wait()
            else:
                process = subprocess.run([str(x) for x in command], cwd=ROOT, stdout=f, stderr=subprocess.STDOUT, timeout=600)
                code = process.returncode
        if code:
            raise RuntimeError(f"{name} failed ({code})\n{log.read_text()[-4000:]}")
        results[name] = dict(command=[str(x) for x in command], log=log.relative_to(ROOT).as_posix(), log_sha256=sha(log))
        print("PASS", name, flush=True)

    for name, command in commands.items():
        run(name, command)
    # The route fixture now filters unreachable optional pickups. Completion
    # is mandatory again; matching quiet/audio failures are not acceptance.
    diagnostics = {}
    for name in ("ssa_native_audio_playability_check", "ssa_native_playability_check"):
        print("DIAGNOSTIC", name, flush=True)
        process = subprocess.run([str(BIN / (name + ".exe"))], cwd=ROOT, capture_output=True, text=True, timeout=600)
        log = out / (name + "-diagnostic.log")
        log.write_text(process.stdout + process.stderr, encoding="utf-8")
        rows = [json.loads(line) for line in process.stdout.splitlines() if line.startswith("{")]
        assert process.returncode == 0 and rows and rows[0]["result"] == "pass", log
        diagnostics[name] = dict(exit_code=process.returncode, output=rows,
                                 log=log.relative_to(ROOT).as_posix(), log_sha256=sha(log))
    audio_route, quiet_route = diagnostics.values()
    assert audio_route["output"][0] == quiet_route["output"][0], "Audio changed the route outcome"
    assert audio_route["output"][1]["errors"] == 0
    previous = json.loads((ROOT / "analysis/menu-presentation-validation.json").read_text())["sha256"]
    portable = {name: digest for name, digest in previous.items() if name.startswith(("src/", "include/ssa/"))}
    assert all(sha(ROOT / name) == digest for name, digest in portable.items()), "Portable core changed; reassess the route diagnostic"
    known_issues = []
    command = [sys.executable, ROOT / "scripts/verify-gpu-effects.py", "--menu", "--evidence-dir", out]
    if args.resume:
        command.append("--resume")
    run("rendering-gates", command, stream=True)
    assert hashes(paths) == initial, "Source/binary/input changed during verification"
    prerequisites = [out / "menu-presentation-validation.json", out / "composition-validation.json",
                     out / "continuation/verification.json", out / "continuation/benchmark/validation.json"]
    for path in prerequisites:
        assert json.loads(path.read_text())["result"] == "pass", path
    for check in results.values():
        assert sha(ROOT / check["log"]) == check["log_sha256"]
    report = dict(result="pass", scope=__doc__, checks=results, known_issues=known_issues, route_diagnostics=diagnostics,
                  sha256=initial, prerequisite_reports=hashes(prerequisites),
                  limitations="Driver failures are simulated. Real waveOut timing and music-backend tests are muted; no listening, hardware-failure or full-engine sanitizer claim.")
    (ROOT / "analysis/audio-cleanup-validation.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print("PASS retryable audio cleanup, native timing, backend transitions and rendering regression gates", flush=True)


if __name__ == "__main__":
    main()
