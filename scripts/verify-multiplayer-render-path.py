"""Fresh frontend rendering gate; build Release, no-Vulkan and acceptance first.

This checks multiplayer GPU residency, exact images, overlays and unchanged
lockstep campaigns. It is not a performance benchmark or physical LAN test.
"""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import time
import zlib

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / 'build/multiplayer-render-path-2026-12-23'
BIN = ROOT / 'build/native-windows/Release'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    result = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(result)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--evidence-dir', type=Path, required=True)
    parser.add_argument('--no-vulkan', type=Path, default=BASE / 'no-vulkan/Release')
    parser.add_argument('--before', type=Path, default=BASE / 'before/build/native-windows/Release/ssa_native_game.exe')
    args = parser.parse_args()
    out = args.evidence_dir.resolve()
    out.mkdir(parents=True, exist_ok=False)
    no_vk = args.no_vulkan.resolve()
    rom = ROOT / 'orig/SSA.gba'
    report = dict(result='running', checks={}, scope=__doc__)
    paths = [Path(__file__), ROOT / 'CMakeLists.txt', args.before.resolve()]
    for folder in ('src', 'include/ssa', 'platform/win32', 'platform/vulkan', 'tests'):
        paths += sorted(p for p in (ROOT / folder).rglob('*') if p.suffix in ('.c', '.h', '.inc', '.comp', '.vert', '.frag', '.py'))
    paths += sorted(BIN.glob('*.exe')) + sorted(no_vk.glob('*.exe'))
    paths.append(ROOT / 'build/coop-acceptance/native/Release/ssa_coop_acceptance.exe')
    frozen = {str(p.relative_to(ROOT)): digest(p) for p in paths}
    protected = json.loads((BASE / 'protected-before.json').read_text())
    (out / 'inputs.json').write_text(json.dumps(frozen, indent=2) + '\n')

    def run(name, command, *, cwd=None, validation=True, timeout=600):
        work = cwd or out / name
        work.mkdir(parents=True, exist_ok=True)
        env = dict(os.environ)
        env.pop('SSA_VULKAN_VALIDATION', None)
        env.pop('VK_LAYER_ENABLES', None)
        if validation:
            env.update(SSA_VULKAN_VALIDATION='1', VK_LAYER_ENABLES='VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT')
        command = list(map(str, command))
        start = time.perf_counter()
        result = subprocess.run(command, cwd=work, env=env, capture_output=True, text=True, timeout=timeout)
        log = out / (name + '.log')
        log.write_text(result.stdout + result.stderr, encoding='utf-8')
        report['checks'][name] = dict(command=command, code=result.returncode, seconds=time.perf_counter()-start,
                                     log=log.relative_to(ROOT).as_posix(), sha256=digest(log))
        assert result.returncode == 0 and 'Validation Error' not in result.stderr and 'Vulkan validation:' not in result.stderr, (name, result.stderr[-1500:])
        print('PASS', name, flush=True)

    try:
        # The legacy arena fixture binds UDP 24791; never overlap this with CTest.
        run('multiplayer', [sys.executable, ROOT / 'scripts/verify-multiplayer-renderers.py',
                           '--evidence-dir', out / 'multiplayer-cases', '--no-vulkan', no_vk])
        for label, arena, coop in (('main', 64, 16), ('no-vulkan', 0, 0)):
            folder = out / 'multiplayer-cases'
            assert f'Resident arena checks: {arena}' in (folder / (label + '-deathmatch/native.log')).read_text()
            assert f'resident checks: {coop}' in (folder / (label + '-coop/native.log')).read_text()
        report['resident_frames_checked'] = dict(deathmatch=64, coop=16)
        vswhere = Path(os.environ['ProgramFiles(x86)']) / 'Microsoft Visual Studio/Installer/vswhere.exe'
        vs = subprocess.check_output([str(vswhere), '-latest', '-products', '*', '-requires',
            'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', 'installationPath'], text=True).strip()
        ctest = Path(vs) / 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/ctest.exe'
        run('ctest', [ctest, '--test-dir', ROOT / 'build/native-windows', '-C', 'Release', '--output-on-failure'], validation=False)
        for label, binaries in (('main', BIN), ('no-vulkan', no_vk)):
            extra = ['--no-vulkan'] if label == 'no-vulkan' else []
            run('menu-' + label, [binaries / 'ssa_menu_presentation_win32_check.exe', rom, *extra])
            for case in ('pause', 'images', 'clock', 'death-clock'):
                run(case + '-' + label, [binaries / 'ssa_screen_effects_win32_check.exe', rom, case, *extra], validation=case not in ('clock', 'death-clock'))
        for name in ('pipeline', 'compose', 'effects'):
            run(name + '-synchronization', [BIN / ('ssa_vulkan_' + name + '_check.exe'), rom])
        run('swapchain-synchronization', [BIN / 'ssa_vulkan_present_check.exe'])
        # Identical smoke input and isolated profiles; compare all three renderers.
        captures = {}
        for mode, options in (('gba', ['--original-renderer']), ('software', ['--resolution', '641x359']),
                              ('vulkan', ['--vulkan', '--resolution', '641x359'])):
            builds = [('before', args.before.resolve()), ('after', BIN / 'ssa_native_game.exe')]
            if mode != 'vulkan':
                builds.append(('no-vulkan', no_vk / 'ssa_native_game.exe'))
            captures[mode] = {}
            for label, exe in builds:
                name = mode + '-' + label
                work = out / name
                work.mkdir()
                profile = work / 'save.dat'
                payload = b'SSA' + bytes((24, 0, 80, 100, 202, 9, 9, 33, 16))
                Path(str(profile) + '.settings').write_bytes(payload + zlib.crc32(payload).to_bytes(4, 'little'))
                shot = work / 'capture.bmp'
                run(name, [exe, rom, '--smoke', '--mute', '--smoke-frames', '600', '--smoke-look', '--smoke-present-each',
                           '--save-file', profile, *options, '--smoke-resize', '--snapshot', shot], cwd=work)
                captures[mode][label] = digest(shot)
            assert len(set(captures[mode].values())) == 1, captures[mode]
        report['captures'] = captures
        runner = module('mp_render_acceptance', ROOT / 'scripts/test-coop-acceptance.py')
        campaign = module('mp_render_campaign', ROOT / 'tests/coop_acceptance/campaign.py')
        runner.OUT = campaign.OUT = out / 'coop'
        runner.OUT.mkdir()
        for players in (2, 4, 16):
            campaign.build(players)
        evidence = runner.evidence()
        os.environ.update(SSA_COOP_GPU_COMPOSE='1', SSA_VULKAN_VALIDATION='1',
                          VK_LAYER_ENABLES='VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT')
        teams = [runner.run_team(*pair) for pair in runner.TEAMS]
        runner.validate(teams)
        assert evidence == runner.evidence()
        report['coop'] = dict(teams=teams, device_composition=True, **evidence)
        assert frozen == {str(p.relative_to(ROOT)): digest(p) for p in paths}, 'Sources/binaries changed'
        assert protected == {p: digest(ROOT / p) for p in protected}, 'Protected input changed'
        report.update(result='pass', protected_files_unchanged=len(protected), inputs='inputs.json')
    except Exception as error:
        report.update(result='fail', error=str(error))
        raise
    finally:
        (out / 'validation.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
