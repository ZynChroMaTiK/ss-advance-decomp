"""Checked-owner PCM comparisons and muted real-device campaign transitions."""
from pathlib import Path
import argparse
import hashlib
import json
import re
import runpy
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
CHECKED = runpy.run_path(str(ROOT / 'scripts/test-coop-checked.py'))
EXE = CHECKED['EXE']
ROM = ROOT / 'orig/SSA.gba'
OUT = ROOT / 'build/coop-checked-output'
REPORT = ROOT / 'analysis/coop-checked-audio-validation.json'
PRIOR = ROOT / 'analysis/coop-visuals-validation.json'
MUSIC = ROOT / 'analysis/coop-gameplay-music-validation.json'
SOURCES = [ROOT / p for p in (
    'CMakeLists.txt', 'scripts/test-coop-checked-audio.py', 'scripts/test-coop-checked.py',
    'tests/coop_checked_audio.inc', 'tests/test_coop_checked.c', 'tests/test_coop_selection.c',
    'src/coop_checked.c', 'src/coop_checked_audio.inc', 'src/coop_checked_frame.inc',
    'src/coop_checked_transition.inc', 'src/coop_audio_device.c', 'src/coop_session.c',
    'src/coop_music.inc', 'src/audio.c', 'platform/win32/coop_audio_win32.h',
    'platform/win32/coop_audio_win32.c', 'include/ssa/coop_audio_device.h',
    'include/ssa/coop_session.h', 'include/ssa/coop_checked.h',
)] + sorted((ROOT / 'src').glob('coop_*sounds.inc'))
PACKAGES = [ROOT / f'build/coop-audio-device/output-1-{i}.zip' for i in (0, 3)]
NETWORK = [(ROOT / f'build/coop-gameplay-music/network-{n}-{ff}.zip', n, ff)
           for n in (2, 4, 16) for ff in (0, 1)]


def hashes(paths):
    return {p.relative_to(ROOT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}


def evidence():
    return dict(source_sha256=hashes(SOURCES), executable_sha256=hashes([EXE]),
                input_sha256=hashes([ROM, *PACKAGES, *(p for p, _, _ in NETWORK)]))


def run():
    out = OUT
    out.mkdir(exist_ok=True)
    before = evidence()
    comparisons = []
    for package in PACKAGES + [row[0] for row in NETWORK[:2]]:
        result = subprocess.run([EXE, ROM, package], cwd=out, capture_output=True, text=True, timeout=120)
        assert result.returncode == 0, result.stdout + result.stderr
        data, failed = result.stdout.splitlines()
        assert failed == 'PASS wait gain reentry write failure verified tick retained close'
        row = re.fullmatch(r'PASS mixed (\d+) frames (\d+) steps (\d+) player (\d+) effects (\d+) replacement', data)
        assert row, data
        frames, steps, player, effects, xm = map(int, row.groups())
        assert frames == 96480 and steps and player and (effects or package == PACKAGES[0])
        assert xm == (package == NETWORK[1][0])
        comparisons.append(dict(package=package.name, frames=frames, footsteps=steps, player=player,
                                effects=effects, replacement=xm))
        print(package.name, data, flush=True)
    teams, devices = [], []
    for package, n, ff in NETWORK:
        teams.append(CHECKED['processes'](out, ROM, package, n, ff, audio=True))
        for slot in range(n):
            log = (out / f'peer-{n}-{ff}-{slot}.log').read_text()
            m = re.search(rf'^OUTPUT {slot} (\d+) (\d+) (\d+) (\d+) (\d+)$', log, re.M)
            assert m, log
            rate, submitted, recycled, resets, peak = map(int, m.groups())
            assert rate == {2: 8000, 4: 44100, 16: 48000}[n] and resets == 4 and peak
            assert submitted >= 12 and submitted == recycled + 12
            devices.append(dict(players=n, friendly_fire=ff, slot=slot, rate=rate, submitted=submitted,
                                recycled=recycled, resets=resets, peak=peak))
        print(f'PASS {n} muted waveOut peers, Friendly fire {ff}', flush=True)
    assert evidence() == before
    return dict(result='pass', date='2026-12-19', **before, comparisons=comparisons, processes=teams,
                devices=devices, scope='Real checked loopback owners. Direct PCM uses a separate native session '
                'with the same mixer. Windows waveOut gain zero with pre-gain peak checks. Controlled placement, '
                'inventory, floors, inputs and larger-team death timers. No listening test, physical LAN, '
                'launcher or uninterrupted campaign.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--audit-only', action='store_true')
    if parser.parse_args().audit_only:
        subprocess.run([sys.executable, ROOT / 'scripts/test-coop-visuals.py', '--audit-only'], check=True, cwd=ROOT)
        report = json.loads(REPORT.read_text())
        assert report['result'] == 'pass' and len(report['devices']) == 44
        assert sum(row['frames'] for row in report['comparisons']) == 385920
        assert report['processes'] == json.loads(MUSIC.read_text())['processes']
        for key, current in evidence().items():
            assert current == report[key], f'Stale checked audio evidence in {key}'
        report['regression_evidence_sha256'] = hashes([PRIOR, MUSIC])
        print('PASS checked live audio, matching quiet lifecycle digests and prior evidence')
    else:
        report = run()
    REPORT.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
