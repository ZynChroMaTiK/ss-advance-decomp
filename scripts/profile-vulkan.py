"""Run the isolated Vulkan timestamp diagnostic against an ordinary benchmark.

The game and its settings are untouched. Use a fresh evidence directory. GPU
ranges are deliberately serialized, so these measurements identify expensive
passes; they are not normal frontend FPS or a performance improvement claim.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def run(exe, args, out, name, validation):
    env = dict(os.environ)
    env.pop("SSA_VULKAN_VALIDATION", None)
    env.pop("VK_LAYER_ENABLES", None)
    if validation:
        env["SSA_VULKAN_VALIDATION"] = "1"
        env["VK_LAYER_ENABLES"] = "VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT"
    command = [str(exe), str(args.rom), str(args.frames), *name[0].split("x"), "device", str(name[1])]
    stem = f"{name[0]}-mask{name[1]}-pair{name[2]}-{name[3]}"
    print("RUN", stem, flush=True)
    telemetry = None
    with (out / (stem + "-gpu.csv")).open("w") as stream:
        try:
            telemetry = subprocess.Popen(
                ["nvidia-smi", "--query-gpu=timestamp,temperature.gpu,pstate,clocks.sm,clocks.mem,power.draw,utilization.gpu",
                 "--format=csv", "--loop-ms=500"], stdout=stream, stderr=subprocess.STDOUT)
        except OSError:
            stream.write("NVIDIA telemetry unavailable\n")
        try:
            child = subprocess.run(command, cwd=ROOT, env=env, text=True, capture_output=True, timeout=300)
        except subprocess.TimeoutExpired as error:
            for suffix, value in (("stdout", error.stdout), ("stderr", error.stderr)):
                if isinstance(value, bytes):
                    value = value.decode("utf-8", errors="replace")
                (out / (stem + f".{suffix}.log")).write_text(value or "", encoding="utf-8")
            raise
        finally:
            if telemetry and telemetry.poll() is None:
                telemetry.terminate()
                telemetry.wait(timeout=10)
    (out / (stem + ".stdout.log")).write_text(child.stdout, encoding="utf-8")
    (out / (stem + ".stderr.log")).write_text(child.stderr, encoding="utf-8")
    if child.returncode or "Vulkan validation:" in child.stderr:
        raise RuntimeError(f"{stem} failed ({child.returncode}): {child.stderr[-2000:]}")
    result = json.loads(child.stdout)
    if len(result["cases"]) != 8:
        raise RuntimeError("Expected eight benchmark scenes")
    snapshots = [json.loads(line.removeprefix("GPU_PROFILE "))
                 for line in child.stderr.splitlines() if line.startswith("GPU_PROFILE ")]
    if name[3] == "profile":
        if len(snapshots) != 16:
            raise RuntimeError("Missing GPU timestamp snapshots")
        for index, case in enumerate(result["cases"]):
            a, b = snapshots[index * 2:index * 2 + 2]
            case["gpu"] = {}
            for group in a:
                elapsed = b[group]["ms"] - a[group]["ms"]
                calls = b[group]["calls"] - a[group]["calls"]
                if elapsed < 0 or calls < 0 or (calls == 0 and elapsed != 0):
                    raise RuntimeError("Invalid cumulative GPU timing")
                case["gpu"][group] = {"ms": elapsed / args.frames, "calls": calls / args.frames}
            gpu = case["gpu"]
            if gpu["total"]["calls"] < 1 or gpu["scene"]["calls"] < 1:
                raise RuntimeError("Missing submission or scene measurements")
            if gpu["ao"]["calls"] != bool(name[1] & 4) or gpu["aa"]["calls"] != bool(name[1] & 1):
                raise RuntimeError("Postprocessing dispatch counts do not match enabled features")
            if sum(value["ms"] for group, value in gpu.items() if group != "total") > gpu["total"]["ms"] + .001:
                raise RuntimeError("GPU ranges overlap or exceed their submission")
    return dict(command=command, validation=validation, log_prefix=stem, **result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native", type=Path, required=True, help="Isolated ssa_vulkan_profile.exe")
    parser.add_argument("--reference", type=Path, default=ROOT / "build/native-windows/Release/ssa_vulkan_bench.exe")
    parser.add_argument("--rom", type=Path, default=ROOT / "orig/SSA.gba")
    parser.add_argument("--evidence-dir", type=Path, required=True)
    parser.add_argument("--resolutions", nargs="+", default=["1920x1080", "2560x1440", "3840x2160"])
    parser.add_argument("--masks", nargs="+", type=int, default=[0, 7])
    parser.add_argument("--frames", type=int, default=30)
    parser.add_argument("--repeat", type=int, default=2)
    parser.add_argument("--validation", action="store_true", help="Correctness run; do not interpret its timing as performance")
    args = parser.parse_args()
    if args.frames < 1 or args.repeat < 1 or any(mask < 0 or mask > 7 for mask in args.masks):
        parser.error("positive frames/repeat and masks 0..7 required; motion blur depends on wall time")
    for resolution in args.resolutions:
        try:
            w, h = map(int, resolution.split("x"))
            assert 0 < w <= 8192 and 0 < h <= 8192
        except (ValueError, AssertionError):
            parser.error("resolutions must be positive WIDTHxHEIGHT, up to 8192")
    args.native = args.native.resolve()
    args.reference = args.reference.resolve()
    args.rom = args.rom.resolve()
    out = args.evidence_dir.resolve()
    out.mkdir(parents=True, exist_ok=False)
    inputs = [args.native, args.reference, args.rom, Path(__file__)]
    initial = {str(path): hashlib.sha256(path.read_bytes()).hexdigest() for path in inputs}
    report = dict(result="running", diagnostic_only=True, input_sha256=initial, runs=[])
    for resolution in args.resolutions:
        for mask in args.masks:
            for repeat in range(args.repeat):
                order = ("reference", "profile") if repeat % 2 == 0 else ("profile", "reference")
                pair = {}
                for kind in order:
                    pair[kind] = run(args.native if kind == "profile" else args.reference, args, out,
                                     (resolution, mask, repeat, kind), args.validation)
                    report["runs"].append(dict(resolution=resolution, mask=mask, repeat=repeat, kind=kind, **pair[kind]))
                    (out / "results.json").write_text(json.dumps(report, indent=2) + "\n")
                if [case["pixel_hash"] for case in pair["reference"]["cases"]] != [case["pixel_hash"] for case in pair["profile"]["cases"]]:
                    raise RuntimeError("Instrumented and reference image hashes differ")
                print("PASS", resolution, mask, repeat, "eight matching images", flush=True)
    if any(hashlib.sha256(Path(path).read_bytes()).hexdigest() != digest for path, digest in initial.items()):
        raise RuntimeError("An input changed during measurement")
    report["result"] = "pass"
    (out / "results.json").write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main()
