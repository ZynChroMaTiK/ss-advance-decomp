"""Exercise the Windows co-op launcher with two native hidden windows."""
from pathlib import Path
import argparse
import hashlib
import json
import socket
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/coop-frontend'
REPORT = ROOT / 'analysis/coop-frontend-validation.json'
PRIOR = ROOT / 'analysis/coop-checked-audio-validation.json'
EXE = ROOT / 'build/native-windows/Release/ssa_coop_frontend_check.exe'
GAME = EXE.with_name('ssa_native_game.exe')
INPUTS = [ROOT / 'orig/SSA.gba', ROOT / 'build/coop-gameplay-music/network-2-1.zip',
          ROOT / 'build/coop-gameplay-music/network-16-0.zip']
SOURCES = [ROOT / path for path in (
    'CMakeLists.txt', 'scripts/test-coop-frontend.py', 'tests/test_coop_frontend.c',
    'src/coop_lobby.c', 'include/ssa/coop_lobby.h', 'src/coop_lobby_internal.h', 'src/coop_agreement.c', 'src/menu.c', 'src/menu_multiplayer.inc', 'include/ssa/menu.h', 'src/multiplayer_config.c',
    'platform/win32/game.c', 'platform/win32/game_coop.inc', 'platform/win32/game_multiplayer.inc',
    'platform/win32/game_screens.inc', 'platform/win32/audio_win32.c',
    'include/ssa/coop_checked.h', 'src/coop_checked.c', 'src/coop_checked_audio.inc',
    'src/coop_checked_frame.inc', 'src/coop_checked_transition.inc', 'src/coop_music.inc',
    'include/ssa/coop_session.h', 'src/coop_session.c', 'src/coop_preview.c',
)]
EXPECTED = 'PASS co-op launcher host mode lobby auto slots host rules content mismatch cancel leave respawn veto retry advance complete return'


def hashes(paths):
    return {p.relative_to(ROOT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}


def evidence():
    return dict(source_sha256=hashes(SOURCES), executable_sha256=hashes([EXE, GAME]), input_sha256=hashes(INPUTS))


def run():
    OUT.mkdir(exist_ok=True)
    before = evidence()
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind(('127.0.0.1', 0))
        port = str(sock.getsockname()[1])
    shot = OUT / 'setup.bmp'
    shot.unlink(missing_ok=True)
    r = subprocess.run([EXE, *INPUTS, port, shot], cwd=OUT, capture_output=True, text=True, timeout=240)
    (OUT / 'native.log').write_text(r.stdout + r.stderr)
    assert r.returncode == 0 and r.stdout.strip() == EXPECTED, r.stdout + r.stderr
    assert shot.stat().st_size == 54 + 240 * 160 * 4 and shot.read_bytes()[:2] == b'BM'
    assert evidence() == before, 'Build or inputs changed during the launcher test'
    print(r.stdout.strip())
    return dict(result='pass', date='2026-12-23', native=EXPECTED, **before,
                scope='Two hidden Win32 windows running the real menu, message handlers, checked frame loop, '
                      'UDP loopback and Original/Software drawing. The common file dialog is substituted. '
                      'Keyboard messages, host mode selector, 16-player package then two players, rejected package, port validation, '
                      'Host-owned Friendly fire, auto slots, wrong content, cancelled lobby, leave and rejoin, requested respawn, declined '
                      'vote, retry, advance, completion and menu return. Host uses zero-volume waveOut. '
                      'Controlled placement, floor, focus, death timer and clock. No physical LAN or uninterrupted campaign.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--audit-only', action='store_true')
    if parser.parse_args().audit_only:
        subprocess.run([sys.executable, ROOT / 'scripts/test-coop-checked-audio.py', '--audit-only'],
                       cwd=ROOT, check=True)
        report = json.loads(REPORT.read_text())
        assert report['result'] == 'pass' and report['native'] == EXPECTED
        for key, current in evidence().items():
            assert current == report[key], f'Stale launcher evidence in {key}'
        report['regression_evidence_sha256'] = hashes([PRIOR])
        print('PASS co-op launcher and prior regression evidence')
    else:
        report = run()
    REPORT.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
