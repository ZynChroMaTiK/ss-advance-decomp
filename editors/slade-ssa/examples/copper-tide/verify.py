"""Check the generated showcase with the existing Windows builds."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import zipfile

from create import CAMPAIGN, HERE, ROOT, ROM, tool
import mod_browser
import source_mod

PROJECT = ROOT/'build/copper-tide'
EXPORTS = PROJECT/'exports'
GAME = ROOT/'build/native-windows/Release/ssa_native_game.exe'
CHECK = ROOT/'build/tide-check/Release/copper_tide_check.exe'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def arena(package, options):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind(('127.0.0.1', 0))
        port = sock.getsockname()[1]
    peers = []
    try:
        for slot, role in enumerate((['--host', '2'], ['--join', '127.0.0.1'])):
            cmd = [GAME, ROM, *role, '--arena-mod', EXPORTS/package,
                   '--port', str(port), '--name', f'Tide{slot}', '--net-frames', '120',
                   '--resolution', '320x240', '--mute']
            peers.append(subprocess.Popen(cmd, **options))
        results = []
        for slot, peer in enumerate(peers):
            log = peer.communicate(timeout=75)[0]
            line = f'Arena peer{slot}: 120 synchronized simulation ticks'
            assert peer.returncode == 0 and line in log, (peer.returncode, log)
            results.append(next(l for l in log.splitlines() if line in l))
        return results
    finally:
        for peer in peers:
            if peer.poll() is None:
                peer.kill()
            peer.wait()


def native(work):
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = 0
    options = dict(cwd=work, startupinfo=startup, stdout=subprocess.PIPE,
                   stderr=subprocess.STDOUT, text=True,
                   env=dict(os.environ, LOCALAPPDATA=str(work/'local'), SSA_PYTHON=sys.executable))
    routes = {}
    for n in (1, 2, 4, 16):
        preview = EXPORTS/'campaign.zip'
        package = preview if n == 1 else EXPORTS/f'copper-tide-{n}p.zip'
        if n > 1:
            with zipfile.ZipFile(package) as z:
                assert z.read('campaign.zip') == preview.read_bytes()
                assert z.read('original-music.bin') and z.read('original-sounds.bin')
        result = subprocess.run([CHECK, ROM, package, *(['solo'] if n == 1 else [])],
                                timeout=300, **options)
        (PROJECT/f'route-{n}.log').write_text(result.stdout)
        exits = re.findall(rf'^EXIT {n} (\d+) (\d+)$', result.stdout, re.M)
        assert result.returncode == 0 and [i for i, _ in exits] == ['0', '1', '2'], result.stdout
        routes[str(n)] = [int(t) for _, t in exits]
        if n > 1:
            expected = f'UDP {n} {sum(routes[str(n)])} {3*n}'
            assert expected in result.stdout.splitlines(), result.stdout
        print(n, routes[str(n)], flush=True)

    pic = work/'opening.bmp'
    smoke = subprocess.run([GAME, ROM, '--mod', EXPORTS/'copper-tide.ssamod', '--mute',
                            '--resolution', '640x480', '--smoke', '--smoke-frames', '130',
                            '--snapshot', pic], timeout=75, **options)
    assert smoke.returncode == 0 and pic.stat().st_size > 1024, (smoke.returncode, smoke.stdout)
    shutil.copyfile(pic, PROJECT/pic.name)
    print('Combined mod launched', flush=True)
    matches = {}
    for package in ('dry-dock.ssamod', 'copper-tide-originals.ssamod'):
        matches[package] = arena(package, options)
        print(package, matches[package], flush=True)
    return dict(exit_ticks=routes, coop_loopback=[2, 4, 16], arena_loopback=matches,
                combined_launch_frames=130)


def browser(work):
    mods, cache = work/'mods', work/'cache'
    mods.mkdir()
    for file in ('copper-tide.gro', 'dry-dock.gro'):
        shutil.copyfile(EXPORTS/file, mods/file)
    src = mods/'copper-tide.gro'
    pid = os.getpid()
    prepared = source_mod.prepare(src, ROM, cache, CAMPAIGN, lease_pid=pid)
    assert digest(Path(prepared['path'])) == digest(EXPORTS/'copper-tide.ssamod')
    receipt = mod_browser.discover(mods, ROM, cache, lease_pid=pid, arenas=True)
    assert receipt[:8] == b'SSAMENU4' and struct.unpack_from('<II', receipt, 8) == (2, 3), receipt[:408]
    assert source_mod.prepare(src, ROM, cache, CAMPAIGN, lease_pid=pid)['cacheHit']
    print('Two sources, three choices and a matching cache hit', flush=True)
    with zipfile.ZipFile(src) as z:
        files = {k: z.read(k) for k in z.namelist()}
    files['images/sky-quay.png'] = files['images/sky-spillway.png']
    tool.write_zip(work/'changed.gro', files)
    edit = source_mod.prepare(work/'changed.gro', ROM, cache, CAMPAIGN, lease_pid=pid)
    stats = edit['artifacts']
    assert not edit['cacheHit'] and stats['mapHits'] == 2 and stats['mapMisses'] == 1, edit
    return dict(sources=2, choices=3, identical_cache_hit=True,
                sky_edit=stats, cleanup=edit['cleanup'])


def main():
    if not __debug__:
        raise RuntimeError('Assertions are required')
    files = [GAME, CHECK, *sorted(EXPORTS.iterdir()), *sorted(HERE.glob('*.py')),
             HERE/'playtest.c', HERE/'CMakeLists.txt', HERE/'README.md']
    hashes = {p.relative_to(ROOT).as_posix(): digest(p) for p in files}
    with tempfile.TemporaryDirectory(dir=ROOT/'build/tide-check') as tmp:
        work = Path(tmp)
        report = native(work)
        report['browser'] = browser(work)
    assert all(digest(ROOT/p) == h for p, h in hashes.items())
    report.update(result='pass', sha256=hashes,
                  limits='Scripted routes with one active player. Independent checked co-op peers in one process use UDP loopback, accelerated clocks, neutral teammates and Friendly fire off. Competitive arenas use two local processes. No manual play, remote LAN or listening test.')
    (ROOT/'analysis/copper-tide-validation.json').write_text(json.dumps(report, indent=2)+'\n')
    print('PASS Copper Tide')


if __name__ == '__main__':
    main()
