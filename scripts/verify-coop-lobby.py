"""Verify the host-owned co-op lobby without overwriting historical evidence.

Build the main and SSA_VULKAN=OFF frontend targets and the isolated campaign
acceptance executable first. This runner uses copies of the sealed audit's
fixtures; it never rewrites the old prerequisite reports.
"""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import argparse
import hashlib
import importlib.util
import json
import os
import shutil
import socket
import subprocess

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / 'build/coop-lobby-2026-12-23'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def sources():
    paths = [ROOT / 'CMakeLists.txt', Path(__file__).resolve(),
             ROOT / 'scripts/test-coop-acceptance.py']
    for folder in ('include/ssa', 'src', 'platform/win32', 'platform/vulkan', 'tests'):
        paths.extend(p for p in (ROOT / folder).rglob('*') if p.suffix in ('.c', '.h', '.inc', '.comp', '.py'))
    return {p.relative_to(ROOT).as_posix(): sha(p) for p in sorted(set(paths))}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--evidence-dir', type=Path, required=True)
    parser.add_argument('--native', type=Path, default=BASE / 'native/Release')
    parser.add_argument('--no-vulkan', type=Path, default=BASE / 'no-vulkan/Release')
    parser.add_argument('--acceptance', type=Path, default=BASE / 'acceptance/Release/ssa_coop_acceptance.exe')
    parser.add_argument('--fixtures', type=Path, default=ROOT / 'build/coop-audit-2026-12-22/workspace/build')
    args = parser.parse_args()
    out = args.evidence_dir.resolve()
    out.mkdir(parents=True, exist_ok=False)
    (out / 'build').mkdir()
    before = sources()
    rom = ROOT / 'orig/SSA.gba'
    fixtures = []
    for n in (2, 16):
        name = f'network-{n}-{int(n == 2)}.zip'
        dest = out / name
        shutil.copy2(args.fixtures / 'coop-gameplay-music' / name, dest)
        fixtures.append(dest)
    binaries, checks = {}, []
    env = dict(os.environ, SSA_VULKAN_VALIDATION='1',
               VK_LAYER_ENABLES='VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT')

    def run(label, exe, extra=(), timeout=180):
        exe = exe.resolve()
        binaries[str(exe.relative_to(ROOT))] = sha(exe)
        r = subprocess.run([str(exe), *map(str, extra)], cwd=out, env=env,
                           capture_output=True, text=True, timeout=timeout)
        log = out / f'{label}.log'
        log.write_text(r.stdout + r.stderr)
        passed = 'PASS' in r.stdout
        for line in r.stdout.splitlines():
            if line.startswith('{'):
                passed |= json.loads(line).get('result') == 'pass'
        assert r.returncode == 0 and passed, f'{label}: {r.stdout}{r.stderr}'
        checks.append(dict(name=label, log=log.name, sha256=sha(log), output=r.stdout.strip()))
        print(f'PASS {label}', flush=True)

    run('lobby', args.native / 'ssa_coop_lobby_check.exe')
    run('menu', args.native / 'ssa_menu_multiplayer_check.exe', [rom])
    run('arena-selector', args.native / 'ssa_arena_selection_menu_check.exe', [rom])
    run('deathmatch', args.native / 'ssa_multiplayer_win32_check.exe', [rom])
    for prefix, directory, suffix in [('native', args.native, []), ('no-vulkan', args.no_vulkan, ['--no-vulkan'])]:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
            sock.bind(('127.0.0.1', 0))
            port = sock.getsockname()[1]
        run(prefix + '-frontend', directory / 'ssa_coop_frontend_check.exe',
            [rom, *fixtures, port, out / f'{prefix}-setup.bmp'])
        run(prefix + '-menus', directory / 'ssa_menu_presentation_win32_check.exe', [rom, *suffix])
        run(prefix + '-pause', directory / 'ssa_screen_effects_win32_check.exe', [rom, 'pause', *suffix])
        run(prefix + '-images', directory / 'ssa_screen_effects_win32_check.exe', [rom, 'images', *suffix])
        binaries[str((directory / 'ssa_native_game.exe').resolve().relative_to(ROOT))] = sha(directory / 'ssa_native_game.exe')

    spec = importlib.util.spec_from_file_location('acceptance', ROOT / 'scripts/test-coop-acceptance.py')
    acceptance = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(acceptance)
    acceptance.OUT = out / 'teams'
    acceptance.OUT.mkdir()
    acceptance.EXE = args.acceptance.resolve()
    binaries[str(acceptance.EXE.relative_to(ROOT))] = sha(acceptance.EXE)
    for n in (2, 4, 16):
        shutil.copy2(args.fixtures / 'coop-acceptance' / f'campaign-{n}.zip', acceptance.OUT / f'campaign-{n}.zip')
    initial = acceptance.evidence()
    with ThreadPoolExecutor(max_workers=2) as workers:
        teams = list(workers.map(lambda pair: acceptance.run_team(*pair), acceptance.TEAMS))
    acceptance.validate(teams)
    assert initial == acceptance.evidence(), 'Acceptance inputs changed during the run'
    assert before == sources(), 'Sources changed during the run'
    for name, digest in binaries.items():
        assert sha(ROOT / name) == digest, f'Executable changed during the run: {name}'
    report = dict(result='pass', date='2026-12-23', checks=checks, teams=teams,
                  scope='Host-owned co-op lobby, automatic slots and host rules; hidden Windows menu/input '
                        'and existing presentation regressions; six separate-process 2/4/16-player '
                        'campaign teams, both Friendly fire settings, UDP loopback with loss/duplication. '
                        'Original, Software, Vulkan and a Vulkan-disabled frontend. Substituted picker, '
                        'muted output; no physical LAN, display, listening or new FPS claim.',
                  source_sha256=before, executable_sha256=binaries,
                  acceptance=initial,
                  artifact_sha256={str(p.relative_to(out)): sha(p) for p in sorted(out.rglob('*')) if p.is_file()})
    (out / 'validation.json').write_text(json.dumps(report, indent=2) + '\n')
    print('PASS host-owned co-op lobby validation', flush=True)


if __name__ == '__main__':
    main()
