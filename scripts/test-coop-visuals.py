"""Verify observer presentation on the private Windows checked owner."""
from pathlib import Path
import argparse
import hashlib
import json
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
REPORT = ROOT / 'analysis/coop-visuals-validation.json'
PRIOR = ROOT / 'analysis/coop-gameplay-music-validation.json'
EXE = ROOT / 'build/native-windows/Release/ssa_coop_checked_check.exe'
INPUTS = [ROOT / 'orig/SSA.gba', *(ROOT / f'build/coop-player-sounds/players-{n}.zip' for n in (2, 4, 16))]
SOURCES = [ROOT / name for name in (
    'CMakeLists.txt', 'scripts/test-coop-visuals.py', 'tests/test_coop_checked.c',
    'tests/coop_visuals.inc', 'tests/test_coop_selection.c', 'src/coop_checked.c',
    'src/coop_session.c', 'src/coop_internal.h', 'src/coop_visuals.inc', 'src/coop_respawn.inc',
    'src/coop_effect_sounds.c', 'src/coop_melee.c', 'src/coop_weapons.c', 'src/coop_digest.c',
    'src/native_custom.inc', 'src/native_game.c', 'src/actor_projection.c', 'src/pc_scene.c',
    'src/particle_create.c', 'src/actor_animation.c', 'src/display.c', 'src/sprite_oam.c',
)] + sorted((ROOT / 'include/ssa').glob('*.h'))
EXPECTED = [
    'PASS 16 particle types 100 live 102 dropped 93 sound cues',
    'PASS checked visuals 6 teams 44 observers 15400 steps 870 draws '
    '37 original 37 software 37 Vulkan differences',
    'PASS Original co-op HUD: 132 renderer/observer cases, isolated stats and first-person weapon layers',
]


def hashes(paths):
    return {p.relative_to(ROOT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}


def evidence():
    return dict(source_sha256=hashes(SOURCES), executable_sha256=hashes([EXE]), input_sha256=hashes(INPUTS))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--audit-only', action='store_true')
    if parser.parse_args().audit_only:
        subprocess.run([sys.executable, ROOT / 'scripts/test-coop-gameplay-music.py', '--audit-only'],
                       cwd=ROOT, check=True)
        report = json.loads(REPORT.read_text())
        assert report['result'] == 'pass' and report['native'] == EXPECTED
        for key, value in evidence().items():
            assert report[key] == value, f'Stale visual evidence in {key}'
        report['regression_evidence_sha256'] = hashes([PRIOR])
        print('PASS co-op visuals and prior regression evidence')
    else:
        before = evidence()
        out = ROOT / 'build/coop-visuals'
        out.mkdir(exist_ok=True)
        result = subprocess.run([EXE, *INPUTS], cwd=out, capture_output=True, text=True, timeout=600)
        (out / 'native.log').write_text(result.stdout + result.stderr)
        assert result.returncode == 0 and result.stdout.splitlines() == EXPECTED, result.stdout + result.stderr
        assert before == evidence(), 'Visual fixtures or build changed during execution'
        report = dict(result='pass', date='2026-12-19', native=result.stdout.splitlines(), **before,
                      scope='Windows checked loopback UDP, 2/4/16 players and both Friendly fire settings. '
                            'Controlled placement, god mode, input and time. Compare pixels with and without '
                            'the detached effects layer in Original, Software and Vulkan. A separate direct '
                            'session injects a burst through the original creator for capacity and retirement. '
                            'No physical LAN, full campaign, pixel parity with the ROM or launcher claim.')
        print(result.stdout.strip())
    REPORT.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
