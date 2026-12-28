"""Refresh legacy co-op evidence in an independent copy; preserve original reports."""
from pathlib import Path
import argparse
import datetime
import hashlib
import json
import os
import shlex
import shutil
import subprocess
import sys
import time
from contextlib import contextmanager

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/coop-audit-2026-12-22'
WORK = OUT / 'workspace'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write(path, value):
    path.write_text(json.dumps(value, indent=2) + '\n')


@contextmanager
def journal_lock():
    import msvcrt
    with (OUT / 'runs.lock').open('a+b') as stream:
        if stream.tell() == 0:
            stream.write(b'0')
            stream.flush()
        while True:
            stream.seek(0)
            try:
                msvcrt.locking(stream.fileno(), msvcrt.LK_NBLCK, 1)
                break
            except OSError:
                time.sleep(.01)
        try:
            yield
        finally:
            stream.seek(0)
            msvcrt.locking(stream.fileno(), msvcrt.LK_UNLCK, 1)


def copy_tree(source, target):
    shutil.copytree(source, target, ignore=shutil.ignore_patterns('__pycache__', '*.pyc'), dirs_exist_ok=True)


def history():
    files = []
    for folder in (ROOT / 'build').glob('coop-*'):
        if folder == OUT or folder.name.startswith('coop-audit-'):
            continue
        files.extend(p for p in folder.rglob('*') if p.is_file() and
                     p.suffix in ('.log', '.zip', '.bin', '.expected') and
                     'native' not in p.relative_to(folder).parts)
    return {p.relative_to(ROOT).as_posix(): sha(p) for p in files}


def prior_route():
    baseline = ROOT / 'build/route-acceptance-2026-12-20'
    old = json.loads((baseline / 'before-manifest.json').read_text())
    production = {name: expected for name, expected in old.items()
                  if name.startswith(('src/', 'include/', 'platform/'))}
    for name, expected in production.items():
        assert sha(ROOT / name) == expected, f'Production differs from prior route baseline: {name}'
    game = sha(ROOT / 'build/native-windows/Release/ssa_native_game.exe')
    assert game == sha(baseline / 'ssa_native_game_before.exe')
    return dict(result='pass', production_files=len(production), main_game_sha256=game,
                baseline_sha256={p.relative_to(ROOT).as_posix(): sha(p) for p in
                                 (baseline / 'before-manifest.json', baseline / 'ssa_native_game_before.exe')})


def prepare():
    assert not WORK.exists(), 'Use a fresh workspace; never overwrite its evidence'
    OUT.mkdir(exist_ok=True)
    WORK.mkdir()
    for name in ('analysis', 'scripts', 'tests', 'src', 'include', 'platform', 'editors', 'third_party', 'cmake'):
        if (ROOT / name).exists():
            copy_tree(ROOT / name, WORK / name)
    for name in ('CMakeLists.txt', 'AGENTS.md', 'DEVELOPMENT.md'):
        shutil.copy2(ROOT / name, WORK / name)
    (WORK / 'orig').mkdir()
    shutil.copy2(ROOT / 'orig/SSA.gba', WORK / 'orig/SSA.gba')
    (WORK / 'build').mkdir()
    (WORK / 'build/net-check').mkdir()
    copy_tree(ROOT / 'build/native-windows/Release', WORK / 'build/native-windows/Release')
    slade = Path('build/slade-ssa/bin/Release')
    copy_tree(ROOT / slade / 'ssa', WORK / slade / 'ssa')
    for path in (ROOT / slade).iterdir():
        if path.is_file():
            shutil.copy2(path, WORK / slade / path.name)
    (WORK / slade / 'ssa-selftest').mkdir()
    for path in (ROOT / 'build').iterdir():
        if path.is_dir() and path.name.startswith('coop-') and path.name not in ('coop-acceptance', 'coop-music-sanitizer', OUT.name):
            copy_tree(path, WORK / 'build' / path.name)
    acceptance = Path('build/coop-acceptance/native/Release')
    copy_tree(ROOT / acceptance, WORK / acceptance)
    production = [p for name in ('src', 'include', 'platform') for p in (ROOT / name).rglob('*')
                  if p.is_file() and '__pycache__' not in p.parts]
    preserved = production + list((ROOT / 'analysis').glob('*validation*.json')) + [
        ROOT / 'orig/SSA.gba', ROOT / 'build/native-windows/Release/ssa_native_game.exe']
    write(OUT / 'before.json', {p.relative_to(ROOT).as_posix(): sha(p) for p in preserved})
    write(OUT / 'snapshot.json', {p.relative_to(WORK).as_posix(): sha(p)
                                for name in ('src', 'include', 'platform', 'scripts', 'tests')
                                for p in (WORK / name).rglob('*') if p.is_file() and '__pycache__' not in p.parts})
    write(OUT / 'runs.json', [])
    write(OUT / 'historical-files.json', history())
    write(OUT / 'prior-route-preservation.json', prior_route())
    print('Prepared independent workspace', WORK, flush=True)


def run(script, linux=False, audit=False):
    assert script.startswith(('scripts/', 'tests/')) and script.endswith('.py')
    assert (WORK / script).resolve().is_relative_to(WORK)
    assert (WORK / script).is_file(), script
    log = OUT / f'{time.time_ns()}-{Path(script).stem}{"-audit" if audit else ""}.log'
    args = ['--audit-only'] if audit else []
    if linux:
        assert not audit, 'Linux entries run component scripts, not Windows audit wrappers'
        drive = WORK.drive[0].lower()
        path = '/mnt/' + drive + WORK.as_posix()[2:]
        cmake = '/mnt/' + ROOT.drive[0].lower() + ROOT.as_posix()[2:] + '/.venv-linux/lib'
        shell = (f'cd {shlex.quote(path)} && export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 '
                 f'UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 && '
                 f'export PATH="$(dirname "$(find {shlex.quote(cmake)} -path \'*/cmake/data/bin/cmake\' -print -quit)"):$PATH" && '
                 f'python3 {shlex.quote(script)}')
        command = ['wsl.exe', '-d', 'Ubuntu', '--exec', '/bin/sh', '-lc', shell]
    else:
        command = [sys.executable, str(WORK / script), *args]
    started = time.time()
    print('RUN', script, 'Linux' if linux else 'Windows', flush=True)
    env = dict(os.environ, PYTHONUNBUFFERED='1', PYTHONUTF8='1')
    with log.open('w', encoding='utf-8') as stream:
        result = subprocess.run(command, cwd=WORK, env=env, stdout=stream, stderr=subprocess.STDOUT)
    record = dict(script=script, linux=linux, audit=audit, returncode=result.returncode,
                  elapsed_seconds=round(time.time()-started, 2), log=log.name, log_sha256=sha(log))
    with journal_lock():
        records = json.loads((OUT / 'runs.json').read_text())
        records.append(record)
        write(OUT / 'runs.json', records)
    print('PASS' if result.returncode == 0 else 'FAIL', script, record['elapsed_seconds'], flush=True)
    if result.returncode:
        print(log.read_text(encoding='utf-8')[-10000:])
        raise SystemExit(result.returncode)


def verify_preserved():
    before = json.loads((OUT / 'before.json').read_text())
    for name, expected in before.items():
        assert sha(ROOT / name) == expected, f'Original changed: {name}'
    historical = json.loads((OUT / 'historical-files.json').read_text())
    for name, expected in historical.items():
        assert sha(ROOT / name) == expected, f'Historical artifact changed: {name}'
    assert prior_route() == json.loads((OUT / 'prior-route-preservation.json').read_text())
    print('Preserved', len(before), 'production, ROM, executable and historical report hashes')
    print('Preserved', len(historical), 'historical fixture and log hashes')


def seal():
    """Bind the successful chained audit to its sources, inputs and actual logs."""
    verify_preserved()
    records = json.loads((OUT / 'runs.json').read_text())
    latest = {}
    for record in records:
        assert sha(OUT / record['log']) == record['log_sha256']
        latest[(record['script'], record['linux'], record['audit'])] = record
    assert all(row['returncode'] == 0 for row in latest.values()), 'Unresolved failed step'
    final = latest[('scripts/test-coop-acceptance.py', False, True)]
    assert final['returncode'] == 0
    # Keep successful reruns in order: an intermediate audit may require an
    # earlier run even if the same fixture is deliberately refreshed again later.
    replay = [dict(script=row['script'], linux=row['linux'], audit=row['audit']) for row in records
              if row['returncode'] == 0]
    write(OUT / 'replay.json', replay)
    manifest = {}
    reports = {}

    def bind(path, expected=None):
        path = path.resolve()
        assert path.is_relative_to(WORK), f'Evidence outside workspace: {path}'
        actual = sha(path)
        assert expected is None or actual == expected, f'Stale evidence: {path}'
        manifest[path.relative_to(OUT).as_posix()] = actual
        return path

    def visit(path):
        path = bind(path)
        key = path.relative_to(WORK).as_posix()
        if key in reports:
            return
        report = json.loads(path.read_text())
        reports[key] = sha(path)
        for field in ('source_sha256', 'executable_sha256', 'input_sha256'):
            hashes = report.get(field, {})
            if isinstance(hashes, str):
                if field == 'executable_sha256':
                    hashes = {'build/native-windows/Release/ssa_mod_browser_win32_check.exe': hashes,
                              'build/native-windows/Release/ssa_native_game.exe': report['main_game_sha256']}
                elif key == 'analysis/native-player-lifecycle-validation.json':
                    hashes = {'src/player_lifecycle.c': hashes}
                else:
                    raise AssertionError((key, field))
            for name, expected in hashes.items():
                relative = Path(name)
                if len(relative.parts) == 1 and not (WORK / relative).is_file():
                    relative = Path('src' if field == 'source_sha256' else 'build/native-windows/Release') / relative
                bound = bind(WORK / relative, expected)
                if field in ('source_sha256', 'executable_sha256'):
                    assert sha(ROOT / bound.relative_to(WORK)) == expected, f'Workspace build/source differs: {name}'
        for name, expected in report.get('regression_evidence_sha256', {}).items():
            bound = bind(WORK / name, expected)
            visit(bound)

    visit(WORK / 'analysis/coop-acceptance-validation.json')
    # Native reports summarize measurements; preserve their raw logs and captures too.
    for name in ('coop-', 'arena-'):
        for directory in (WORK / 'build').glob(name + '*'):
            for path in directory.rglob('*'):
                if path.is_file() and path.suffix in ('.log', '.bmp', '.expected'):
                    bind(path)
    for path in (WORK / 'build/net-check').glob('*.bmp'):
        bind(path)
    for directory in ('build/native-tests', 'build/coop-digest-values'):
        for path in (WORK / directory).rglob('*'):
            if path.is_file():
                bind(path)
    for path in OUT.glob('*.log'):
        manifest[path.relative_to(OUT).as_posix()] = sha(path)
    for name in ('before.json', 'historical-files.json', 'prior-route-preservation.json',
                 'snapshot.json', 'runs.json', 'replay.json'):
        manifest[name] = sha(OUT / name)
    acceptance = json.loads((WORK / 'analysis/coop-acceptance-validation.json').read_text())
    original = json.loads((ROOT / 'analysis/coop-acceptance-validation.json').read_text())
    snapshot = json.loads((OUT / 'snapshot.json').read_text())
    changed = {name: dict(before=expected, after=sha(ROOT / name))
               for name, expected in snapshot.items() if sha(ROOT / name) != expected}
    assert set(changed) <= {'tests/test_coop_prion.c', 'tests/test_coop_damage_sounds.c',
                            'scripts/verify-coop-audit.py'}, changed
    now = datetime.datetime.now(datetime.timezone.utc)
    report = dict(result='pass', date=now.date().isoformat(), sealed_at_utc=now.isoformat(),
                  evidence_directory=OUT.relative_to(ROOT).as_posix(),
                  chained_reports=reports, teams=acceptance['teams'],
                  executed_steps=len(records), successful_final_steps=len(latest),
                  retained_failed_attempts=[r for r in records if r['returncode']],
                  historical_acceptance_date=original['date'],
                  changed_test_and_runner_sources=changed,
                  preserved_original_entries=len(json.loads((OUT / 'before.json').read_text())),
                  preserved_historical_artifacts=len(json.loads((OUT / 'historical-files.json').read_text())),
                  prior_route_preservation=json.loads((OUT / 'prior-route-preservation.json').read_text()),
                  manifest=manifest, verifier_sha256=sha(Path(__file__)),
                  scope='Fresh Windows component, audio, network, launcher and six campaign-team runs; '
                        'full legacy chained audit with original assertions. Selected Linux ASan/UBSan component '
                        'refreshes and native music replay. Unchanged leaf evidence is hash-validated. '
                        'Controlled component fixtures; final acceptance has no live gameplay edits. '
                        'No production changes, new FPS, physical LAN/display, listening or full-engine sanitizer claim.')
    write(OUT / 'validation.json', report)
    print('PASS sealed', len(reports), 'chained reports and', len(manifest), 'artifact hashes')


def check():
    verify_preserved()
    report = json.loads((OUT / 'validation.json').read_text())
    assert report['result'] == 'pass' and report['verifier_sha256'] == sha(Path(__file__))
    published = ROOT / 'analysis/coop-audit-validation.json'
    if published.exists() and json.loads(published.read_text()).get('evidence_directory') == report['evidence_directory']:
        assert published.read_bytes() == (OUT / 'validation.json').read_bytes(), 'Audit summary copy differs'
    for name, expected in report['manifest'].items():
        assert sha(OUT / name) == expected, f'Sealed evidence changed: {name}'
    for name in report['chained_reports']:
        record = json.loads((WORK / name).read_text())
        for field in ('source_sha256', 'executable_sha256'):
            hashes = record.get(field, {})
            if isinstance(hashes, str):
                if field == 'source_sha256':
                    assert name == 'analysis/native-player-lifecycle-validation.json'
                    hashes = {'src/player_lifecycle.c': hashes}
                else:
                    hashes = {'build/native-windows/Release/ssa_mod_browser_win32_check.exe': hashes,
                              'build/native-windows/Release/ssa_native_game.exe': record['main_game_sha256']}
            for source, expected in hashes.items():
                relative = Path(source)
                if len(relative.parts) == 1 and not (ROOT / relative).is_file():
                    relative = Path('src' if field == 'source_sha256' else 'build/native-windows/Release') / relative
                assert sha(ROOT / relative) == expected, f'Current source/build changed: {source}'
    print('PASS current source, preserved history and sealed co-op audit evidence')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prepare', action='store_true')
    parser.add_argument('--linux', action='store_true')
    parser.add_argument('--audit-only', action='store_true')
    parser.add_argument('--preserved', action='store_true')
    parser.add_argument('--seal', action='store_true')
    parser.add_argument('--check', action='store_true')
    parser.add_argument('--evidence-dir', type=Path, default=OUT)
    parser.add_argument('--replay', type=Path, help='Execute a sealed replay.json in a freshly prepared workspace')
    parser.add_argument('scripts', nargs='*')
    options = parser.parse_args()
    OUT = options.evidence_dir.resolve()
    WORK = OUT / 'workspace'
    assert OUT.is_relative_to(ROOT / 'build') and OUT != ROOT / 'build'
    assert __debug__, 'Assertions must remain enabled'
    if options.prepare:
        prepare()
    if options.replay:
        for row in json.loads(options.replay.read_text()):
            run(row['script'], row['linux'], row['audit'])
    for script in options.scripts:
        run(script, options.linux, options.audit_only)
    if options.preserved:
        verify_preserved()
    if options.seal:
        seal()
    if options.check:
        check()
