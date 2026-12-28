"""Run real-clock Windows co-op campaigns with separate players and no state edits."""
import argparse
from contextlib import ExitStack
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import re
import runpy
import socket
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/coop-acceptance'
EXE = OUT / 'native/Release/ssa_coop_acceptance.exe'
ROM = ROOT / 'orig/SSA.gba'
PRIOR = ROOT / 'analysis/coop-frontend-validation.json'
REPORT = ROOT / 'analysis/coop-acceptance-validation.json'
LOCAL = '127.0.0.1'
TEAMS = [(n, ff) for n in (2, 4, 16) for ff in (0, 1)]
SOURCES = [Path(__file__).resolve(), ROOT / 'CMakeLists.txt', ROOT / 'scripts/test-coop-gameplay-music.py',
           *(ROOT / 'tests/coop_acceptance' / n for n in ('campaign.py', 'peer.c', 'CMakeLists.txt')),
           *(ROOT / 'editors/slade-ssa/tests' / n for n in ('test_coop_compiler.py', 'test_boss_phases.py',
             'test_sounds.py', 'test_xm.py', 'map_fixtures.py', 'campaign_fixtures.py'))]


def hashes(paths):
    return {p.relative_to(ROOT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}


def evidence():
    paths = SOURCES.copy()
    for folder in ['src', 'include/ssa', 'platform/win32', 'editors/slade-ssa/backend']:
        paths.extend(sorted(p for p in (ROOT / folder).rglob('*') if p.suffix in
                            ('.c', '.h', '.inc', '.py', '.z', '.manifest')))
    return dict(source_sha256=hashes(paths), executable_sha256=hashes([EXE]),
                input_sha256=hashes([ROM, *(OUT / f'campaign-{n}.zip' for n in (2, 4, 16))]))


class Relay:
    """One guest. Drop a packet, then duplicate its retransmission for each class."""
    def __init__(self, host, files):
        self.host = (LOCAL, host)
        self.guests = {}
        self.sock = files.enter_context(socket.socket(socket.AF_INET, socket.SOCK_DGRAM))
        self.sock.bind((LOCAL, 0))
        self.port = self.sock.getsockname()[1]
        self.sock.settimeout(.02)
        self.lost = {}
        self.duplicates = set()

    def pump(self):
        try:
            data, source = self.sock.recvfrom(1200)
        except (socket.timeout, ConnectionResetError):
            return
        assert data[:4] == b'SSAN' and len(data) >= 32
        domain = data[28:32]  # Common Join probes legacy arena and co-op domains.
        if source == self.host:
            target = self.guests[domain]
        else:
            self.guests.setdefault(domain, source)
            assert source == self.guests[domain] and source[0] == LOCAL
            target = self.host
        kind = data[5]
        tag = {5: 'ACK', 1: 'HELLO'}.get(kind)
        if kind == 4:
            tag = {b'SSACMD01': 'command', b'SSACHS01': 'checksum', b'SSACTR01': 'vote'}.get(data[32:40])
        if tag and tag not in self.lost:
            self.lost[tag] = (data, source)
            return
        if tag and tag not in self.duplicates and (data, source) == self.lost[tag]:
            self.sock.sendto(data, target)
            self.duplicates.add(tag)
        self.sock.sendto(data, target)


def run_team(n, ff):
    folder = OUT / f'team-{n}-{ff}'
    folder.mkdir(exist_ok=True)
    logs = [folder / f'{i}.log' for i in range(n)]
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind((LOCAL, 0))
        port = sock.getsockname()[1]
    team = []
    with ExitStack() as files:
        relay = Relay(port, files) if ff else None
        deadline = time.monotonic() + 260
        try:
            for slot, log in enumerate(logs):
                dest = relay.port if relay and slot == 1 else port
                args = [EXE, ROM, OUT / f'campaign-{n}.zip', str(slot), str(n), str(ff), str(dest)]
                team.append(subprocess.Popen(args, cwd=folder, stdout=files.enter_context(log.open('wb')),
                                             stderr=subprocess.STDOUT))
                # Join in order to make test observer IDs deterministic; the game
                # assigns slots automatically, never accepts a guest slot option.
                marker = 'READY 0' if not slot else f'LOBBY {slot}'
                while marker not in log.read_text():
                    assert team[-1].poll() is None and time.monotonic() < deadline, log.read_text()
                    if relay:
                        relay.pump()
                    else:
                        time.sleep(.02)
            while any(p.poll() is None for p in team):
                assert time.monotonic() < deadline, f'Timeout {folder}'
                for p, log in zip(team, logs):
                    if p.returncode:
                        raise RuntimeError(f'{log}: {log.read_text()[-700:]}')
                if relay:
                    relay.pump()
                else:
                    time.sleep(.03)
            for p, log in zip(team, logs):
                assert p.returncode == 0, (log, log.read_text()[-700:])
        finally:
            for p in team:
                if p.poll() is None:
                    p.kill()
                p.wait()
    faults = []
    if relay:
        assert set(relay.lost) == relay.duplicates == {'ACK', 'HELLO', 'checksum', 'command', 'vote'}, (
            relay.lost.keys(), relay.duplicates)
        faults = sorted(relay.duplicates)
    result = parse_team(n, ff, logs)
    print(f"PASS {n} players FF {ff}, {result['ticks']} ticks, {len(faults)} lost and duplicated", flush=True)
    return dict(players=n, friendly_fire=ff, lost_then_duplicated=faults, **result)

def parse_team(n, ff, logs):
    team = None
    modes = []
    for slot, path in enumerate(logs):
        data = path.read_text()
        lines = re.findall(r'^(WIPE|EXIT|COMPLETE) (\d+) (\d+) (\d+) ([0-9a-f]{64})$', data, re.M)
        assert [(kind, int(level), int(gen)-ff) for kind, level, gen, _, _ in lines] == [
            ('WIPE', 0, 3), ('EXIT', 0, 4), ('EXIT', 1, 5), ('EXIT', 2, 6), ('COMPLETE', 2, 7)], path
        ticks = sum(int(row[3]) for row in lines[:-1])
        assert lines[-1][3] == lines[-2][3]
        passed = re.search(rf'^PASS {slot} (\d+) {ticks} (\d+)$', data, re.M)
        assert passed and int(passed[2]) > 0, (path, data[-400:])
        modes.append(['Software', 'Original', 'Vulkan'][int(passed[1])])
        if not slot:
            assert re.search(r'^OUTPUT [1-9]\d*$', data, re.M)
        assert re.search(r'^RETRY [01] 100$', data, re.M)
        stats = {key: [list(map(int, row.split())) for row in re.findall(
            rf'^{key} ([0-9 ]+)$', data, re.M)] for key in ('DEAD', 'RESTORED', 'HIT', 'KILLS')}
        (dead, ammo), = stats['DEAD']
        (alive, kept), = stats['RESTORED']
        assert alive >= dead+301 and ammo == kept < 100 and alive < int(lines[0][3])
        for key in ('HIT', 'KILLS'):
            assert [e[0] for e in stats[key]] == [1, 2], (key, path, stats)
        for hit, kill in zip(stats['HIT'], stats['KILLS']):
            assert 0 < hit[1] < kill[1] and 0 < hit[2] < 200 and 0 < kill[2] < 25
        result = dict(ticks=ticks, observations=stats, boundaries=[
            dict(kind=k, map=int(m), generation=int(g), tick=int(t), digest=d) for k,m,g,t,d in lines])
        if team is None:
            team = result
        assert team == result, f'Conflicting peer reports at {path}'
    assert modes == [('Original' if i == 1 else 'Vulkan' if i == 2 or (i == 0 and n == 2 and ff)
                      else 'Software') for i in range(n)]
    return dict(renderers=modes, **team)


def validate(teams):
    assert [(row['players'], row['friendly_fire']) for row in teams] == TEAMS
    for row in teams:
        n, ff = row['players'], row['friendly_fire']
        assert row['lost_then_duplicated'] == (['ACK', 'HELLO', 'checksum', 'command', 'vote'] if ff else [])
        actual = parse_team(n, ff, [OUT / f'team-{n}-{ff}/{i}.log' for i in range(n)])
        assert all(row[k] == v for k,v in actual.items())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--audit-only', action='store_true')
    args = parser.parse_args()
    assert __debug__, 'Validation requires Python assertions'
    if args.audit_only:
        report = json.loads(REPORT.read_text())
        assert report['result'] == 'pass'
        validate(report['teams'])
        for k, v in evidence().items():
            assert report[k] == v, f'Stale acceptance evidence: {k}'
    else:
        build = runpy.run_path(str(ROOT / 'tests/coop_acceptance/campaign.py'))['build']
        for n in (2, 4, 16):
            build(n)
        before = evidence()
        with ThreadPoolExecutor(max_workers=2) as workers:
            teams = list(workers.map(lambda args: run_team(*args), TEAMS))
        validate(teams)
        assert evidence() == before
        report = dict(result='pass', date='2026-12-19', teams=teams, **before,
            scope='Separate Windows processes using the launcher, real clocks, UDP loopback, hidden windows, '
                  'substituted file dialog, automated keyboard, button and focus events, muted host waveOut. '
                  'Native enemy health and authored player loadouts and starts. No live world edits. Boss phases covered by separate component tests.')
    subprocess.run([sys.executable, ROOT / 'scripts/test-coop-frontend.py', '--audit-only'], cwd=ROOT, check=True)
    report['regression_evidence_sha256'] = hashes([PRIOR])
    REPORT.write_text(json.dumps(report, indent=2) + '\n')
    print('PASS uninterrupted campaign acceptance and prior regression evidence')


if __name__ == '__main__':
    main()
