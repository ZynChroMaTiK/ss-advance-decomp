"""Verify the repaired legacy route without replacing historical evidence.

Build the four route targets in build/native-windows Release. Run the Linux
tests/test_route_acceptance.py replay first. Production sources/binary must match
the preserved before manifest/executable under build/route-acceptance-2026-12-20.
"""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import traceback

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/route-acceptance-2026-12-20"
BIN = ROOT / "build/native-windows/Release"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def hashes(paths):
    return {p.relative_to(ROOT).as_posix(): sha(p) for p in sorted(set(paths))}


def run(name, command, expected=0):
    print("RUN", name, flush=True)
    p = subprocess.run([str(x) for x in command], cwd=ROOT, capture_output=True, text=True, timeout=600)
    path = OUT / (name + ".log")
    path.write_text(p.stdout + p.stderr, encoding="utf-8")
    assert p.returncode == expected, (name, p.returncode, path.read_text()[-6000:])
    rows = [json.loads(line) for line in p.stdout.splitlines() if line.startswith("{")]
    print("PASS", name, "(expected historical failure)" if expected else "", flush=True)
    return dict(command=[str(x) for x in command], exit_code=p.returncode, output=rows,
                log=path.relative_to(ROOT).as_posix(), log_sha256=sha(path))


def legacy_status():
    """Read the old acceptance records only; never invoke its report writer."""
    path = ROOT / "scripts/test-coop-acceptance.py"
    spec = importlib.util.spec_from_file_location("legacy_acceptance", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    source = ROOT / "analysis/coop-acceptance-validation.json"
    result = dict(report=source.relative_to(ROOT).as_posix(), report_sha256=sha(source),
                  scope="Existing legacy team logs only, not a fresh run or the full transitive audit")
    try:
        module.validate(json.loads(source.read_text())["teams"])
    except (AssertionError, KeyError, ValueError) as error:
        result.update(result="fail", error=str(error), traceback=traceback.format_exc(),
                      disposition="Separate legacy co-op evidence refresh remains open")
    else:
        result.update(result="pass")
    return result


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    before = json.loads((OUT / "before-manifest.json").read_text())
    production = {p: h for p, h in before.items() if p.startswith(("src/", "include/ssa/", "platform/"))}
    assert all(sha(ROOT / p) == h for p, h in production.items()), "Production source changed"
    assert sha(BIN / "ssa_native_game.exe") == sha(OUT / "ssa_native_game_before.exe"), "Game executable changed"
    historical = hashes(list((ROOT / "analysis").glob("*-validation.json")))
    historical.pop("analysis/route-acceptance-validation.json", None)
    names = ["ssa_native_playability_check", "ssa_native_audio_playability_check",
             "ssa_native_pc_playability_check", "ssa_native_profile_disk_check"]
    paths = [Path(__file__).resolve(), ROOT / "CMakeLists.txt", ROOT / "scripts/verify-audio-cleanup.py",
             ROOT / "tests/test_route_acceptance.py", ROOT / "orig/SSA.gba", BIN / "ssa_native_game.exe",
             OUT / "before-manifest.json", OUT / "ssa_native_game_before.exe"]
    paths += [ROOT / "tests" / p for p in ("test_native_playability.c", "test_audio_playability.c", "test_pc_playability.c", "test_profile_win32.c")]
    paths += [ROOT / p for p in production]
    paths += [BIN / (name + ".exe") for name in names]
    paths += [OUT / (name + "_before.exe") for name in names[:2]]
    initial = hashes(paths)
    checks, regressions = {}, {}
    for name in names[:2]:
        result = run("before-" + name, [OUT / (name + "_before.exe")], expected=1)
        assert result["output"][0]["result"] == "fail" and result["output"][0]["finished"] == 0
        assert result["output"][0]["frames"] == 10000
        regressions[name] = result
    for name in names:
        extra = [ROOT / "orig/SSA.gba", OUT / "verified-profile.dat"] if "profile" in name else []
        checks[name] = run(name, [BIN / (name + ".exe"), *extra])
    quiet = checks[names[0]]["output"][0]
    assert quiet["result"] == "pass" and quiet["finished"] == 1 and quiet["unreachable_pickups"] > 0
    assert all(row["output"][0] == quiet for row in checks.values()), "Observer changed gameplay"
    audio = checks[names[1]]["output"][1]
    assert audio["errors"] == audio["clipped_samples"] == audio["effect_recycles"] == audio["voice_recycles"] == 0
    assert audio["music_preserved"] == audio["music_events"] == 1 and audio["completion_song"] == 0x78
    assert audio["audio_frames"] == quiet["frames"] and audio["mixed_frames"] == quiet["frames"] * 800
    pc = checks[names[2]]["output"][1]
    assert pc["pc_failures"] == 0 and pc["pc_frames"] == pc["pc_pitched_frames"] == quiet["frames"] // 60
    assert checks[names[3]]["output"][1]["saved_completed"] == 1
    sanitizer_path = OUT / "sanitizer-validation.json"
    sanitizer = json.loads(sanitizer_path.read_text())
    assert sanitizer["result"] == "pass" and sanitizer["rom_sha256"] == sha(ROOT / "orig/SSA.gba")
    for name, digest in sanitizer["source_sha256"].items():
        assert sha(ROOT / name) == digest, name
    for name, row in sanitizer["tests"].items():
        assert row["output"] == checks[name]["output"], "MSVC/GCC mismatch: " + name
        assert sha(ROOT / row["log"]) == row["log_sha256"]
        assert sha(OUT / "linux" / name) == row["executable_sha256"]
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output([str(vswhere), "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"], text=True).strip()
    ctest = Path(vs) / "Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/ctest.exe"
    checks["ctest"] = run("ctest", [ctest, "--test-dir", ROOT / "build/native-windows", "-C", "Release", "--output-on-failure"])
    legacy = legacy_status()
    for name, digest in historical.items():
        assert sha(ROOT / name) == digest, "Historical report was modified: " + name
    assert hashes(paths) == initial
    report = dict(result="pass", completion=quiet, checks=checks, before_regressions=regressions,
                  sha256=initial, unchanged_production_files=len(production), unchanged_game=True,
                  sanitizer_report=hashes([sanitizer_path]), historical_reports=historical, legacy_acceptance=legacy,
                  scope="Test-fixture optional-pickup navigation only. Original gameplay completion assertions preserved and strengthened. No live gameplay/world edits, production code, asset or wire changes.",
                  limitations="Level-zero route only; not every campaign path, physical display/LAN/listening or full-engine sanitizer coverage. Legacy transitive co-op audit remains separate.")
    (ROOT / "analysis/route-acceptance-validation.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print("PASS route acceptance, matching Windows/Linux results and unchanged production", flush=True)
    print("Legacy co-op log audit:", legacy["result"], flush=True)


if __name__ == "__main__":
    main()
