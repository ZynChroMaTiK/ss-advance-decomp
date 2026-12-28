"""Replay the quiet/audio/PC route with the actual native engine under sanitizers.

Fresh out-of-tree build and logs; no historical report or installed asset writes.
Compiler-only portability adjustments match the earlier native music replay.
"""
from pathlib import Path
import hashlib
import json
import os
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/route-acceptance-2026-12-20"
FLAGS = "-O1 -g -include limits.h -Wno-error=misleading-indentation -Wno-error=pedantic -Wno-error=parentheses"
LAUNCHER = '''for source in "$@"; do
  if [[ $source == */src/runtime_mod.c ]]; then
    exec "$@" -include ssa/room_preview.h -Wno-error=missing-field-initializers
  fi
done
exec "$@"
'''


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    cmake = shutil.which("cmake") or next((ROOT / ".venv-linux/lib").glob("python*/site-packages/cmake/data/bin/cmake"))
    OUT.mkdir(parents=True, exist_ok=True)
    build = OUT / "linux"
    launcher = OUT / "compile.sh"
    launcher.write_text(LAUNCHER)
    names = ("ssa_native_playability_check", "ssa_native_audio_playability_check", "ssa_native_pc_playability_check")
    with (OUT / "linux-build.log").open("w") as log:
        subprocess.run([cmake, "-S", ROOT, "-B", build, "-DSSA_SANITIZERS=ON", "-DSSA_VULKAN=OFF",
                        "-DCMAKE_C_FLAGS=" + FLAGS, "-DCMAKE_C_COMPILER_LAUNCHER=bash;" + str(launcher)],
                       stdout=log, stderr=subprocess.STDOUT, check=True)
        subprocess.run([cmake, "--build", build, "--target", *names, "-j4"], stdout=log, stderr=subprocess.STDOUT, check=True)
    env = dict(os.environ, ASAN_OPTIONS="detect_leaks=1:halt_on_error=1", UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1")
    results = {}
    for name in names:
        process = subprocess.run([build / name], cwd=ROOT, capture_output=True, text=True, timeout=300, env=env)
        log = OUT / ("linux-" + name + ".log")
        log.write_text(process.stdout + process.stderr)
        print(name, process.stdout.strip(), flush=True)
        assert process.returncode == 0, log.read_text()[-6000:]
        assert "runtime error:" not in process.stderr and "Sanitizer" not in process.stderr
        rows = [json.loads(line) for line in process.stdout.splitlines() if line.startswith("{")]
        assert rows[0]["result"] == "pass" and rows[0]["finished"] == 1 and rows[0]["unreachable_pickups"] > 0
        results[name] = dict(output=rows, log=log.relative_to(ROOT).as_posix(), log_sha256=sha(log), executable_sha256=sha(build / name))
    baseline = results[names[0]]["output"][0]
    assert all(row["output"][0] == baseline for row in results.values())
    paths = [Path(__file__).resolve(), ROOT / "CMakeLists.txt", ROOT / "third_party/libxmp/CMakeLists.txt"]
    for folder in ("src", "include/ssa", "third_party/libxmp"):
        paths += [p for p in (ROOT / folder).rglob("*") if p.suffix in (".c", ".h", ".inc")]
    paths += [ROOT / "tests" / name for name in ("test_native_playability.c", "test_audio_playability.c", "test_pc_playability.c")]
    report = dict(result="pass", tests=results, flags=FLAGS, compiler_launcher=LAUNCHER,
                  source_sha256={p.relative_to(ROOT).as_posix(): sha(p) for p in paths},
                  rom_sha256=sha(ROOT / "orig/SSA.gba"),
                  scope="Actual native level-zero route and sampled software PC rendering with ASan/UBSan/leak checking; not all engine paths, Windows devices or Vulkan.")
    (OUT / "sanitizer-validation.json").write_text(json.dumps(report, indent=2) + "\n")
    print("PASS native route sanitizer replay", flush=True)


if __name__ == "__main__":
    main()
