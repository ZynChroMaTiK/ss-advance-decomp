"""Run authoring and optional native integration tests, recording actual evidence."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / 'backend'))
from png_profile import decode, palette_bytes


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--native', action='store_true')
    args = parser.parse_args()
    suite = unittest.defaultTestLoader.discover(str(HERE / 'tests'))
    tests = unittest.TextTestRunner(verbosity=2).run(suite)
    report = {'scope': 'SLADE SSA authoring development variant',
              'upstream': json.loads((ROOT / 'tools/slade-ssa.lock.json').read_text()),
              'python_tests': tests.testsRun, 'python_passed': tests.wasSuccessful(),
              'native': 'not run', 'runtime_mod_loading': 'flat-v2-and-legacy-v1', 'wod0_compiler': 'static-connected-convex-sectors',
              'campaign_preview': 'linear-entry-checkpoints',
              'package_resolution': 'static-campaign-build-profile-v1',
              'original_texture_overrides': 'single-family-preview-v1',
              'manual_editing_session': 'not performed', 'timestamp_utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())}
    success = tests.wasSuccessful()
    if args.native and success:
        exe = ROOT / 'build/slade-ssa/bin/Release/SLADE-SSA.exe'
        results = exe.parent / 'ssa-selftest'
        env = dict(os.environ, SSA_PYTHON=sys.executable)
        startup = subprocess.STARTUPINFO()
        startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        startup.wShowWindow = 0
        link_fixture = tempfile.TemporaryDirectory(prefix='ssa-editor-link-')
        try:
            sys.path.insert(0, str(HERE / 'tests'))
            from link_fixtures import linked
            env['SSA_LINK_TEST_PROFILE'] = str(linked(Path(link_fixture.name)))
            from texture_fixtures import project, ROM
            env['SSA_TEXTURE_TEST_PROJECT'] = str(project(Path(link_fixture.name)/'textures',count=1))
            env['SSA_TEXTURE_TEST_ROM'] = str(ROM)
            for flag, result_name in (('--ssa-self-test', 'result.txt'), ('--ssa-integration-test', 'integration-result.txt')):
                result_path = results / result_name
                if result_path.exists():
                    result_path.unlink()  # Only a named test output, never user project data.
                process = subprocess.run([str(exe), flag, '-nosplash'], cwd=exe.parent, env=env,
                                         startupinfo=startup, timeout=90, check=True)
                result = result_path.read_text(encoding='utf-8')
                if not result.startswith('PASS'):
                    raise ValueError(result)
                report[flag.removeprefix('--ssa-')] = result.strip()
            zip_safety = (results / 'zip-safety.txt').read_text(encoding='utf-8').strip()
            if not zip_safety.startswith('PASS'):
                raise ValueError(zip_safety)
            report['zip_safety'] = zip_safety
            colors = [i | (i << 5) | (i << 10) for i in range(32)] * 8
            for name in ('opaque', 'masked'):
                image = decode((results / (name + '.png')).read_bytes(), colors)
                if image['pixels'] != bytes(range(256)) * 2 or image['masked'] != (name == 'masked'):
                    raise ValueError('native PNG changed indices or mask mode: ' + name)
            report['native'] = 'pass'
            report['executable_sha256'] = hashlib.sha256(exe.read_bytes()).hexdigest()
            report['resource_sha256'] = hashlib.sha256((exe.parent / 'ssa-editor.zip').read_bytes()).hexdigest()
        except (OSError, ValueError, subprocess.SubprocessError) as error:
            report['native'] = 'fail'
            report['native_error'] = str(error)
            success = False
        finally:
            link_fixture.cleanup()
    report['result'] = 'pass' if success else 'fail'
    output = ROOT / 'analysis/slade-ssa-validation.json'
    output.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(output)
    return 0 if success else 1


if __name__ == '__main__':
    sys.exit(main())
