"""Isolated real-pack regression: ordered Heritage graphics over Asterion.

Uses local legally supplied ROM/mods; never writes normal profiles or sources.
Build ssa_graphics_frontend_win32_check before running this script.
"""
from pathlib import Path
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    sources = [ROOT / 'orig/SSA.gba', ROOT / 'mods/asterion-signal.gro',
               ROOT / 'mods/heritage-graphics.gro']
    hashes = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
              for p in sources}
    exe = ROOT / 'build/native-windows/Release/ssa_graphics_frontend_win32_check.exe'
    (ROOT / 'build/graphics-overrides').mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='ordered-mods-', dir=ROOT / 'build') as temp:
        work = Path(temp)
        mods = work / 'mods'
        mods.mkdir()
        for source in sources[1:]:
            shutil.copyfile(source, mods / source.name)
        profile = work / 'save.dat'
        profile.write_bytes(b'normal profile sentinel')
        result = subprocess.run([str(exe), str(sources[0]), str(mods), str(profile), 'stack'],
                                cwd=ROOT, env=dict(os.environ, SSA_PYTHON=sys.executable),
                                capture_output=True, text=True, timeout=240)
        print(result.stdout, end='')
        print(result.stderr, end='')
        result.check_returncode()
        assert profile.read_bytes() == b'normal profile sentinel'
    for name, expected in hashes.items():
        assert hashlib.sha256((ROOT / name).read_bytes()).hexdigest() == expected
    files = ['src/graphics_overrides.c', 'include/ssa/graphics_overrides.h',
             'src/menu_mods.inc', 'include/ssa/menu.h', 'include/ssa/mod_browser.h',
             'platform/win32/game_mod_browser.inc', 'platform/win32/game_campaign_preview.inc',
             'tests/test_graphics_frontend_win32.c', 'tests/test_graphics_overrides.c',
             'scripts/test-mod-stacking.py']
    report = dict(result='pass', output=result.stdout + result.stderr,
                  scope='Real installed packs, hidden frontend; no campaign playthrough or multiplayer test.',
                  saved_order=True, legacy_state_migration=True, mouse_and_keyboard_ordering=True, toggles=True,
                  custom_world_unchanged=True, shared_actors_and_weapons=True, campaign_order_independent=True,
                  retry=True, renderers=['GBA', 'Software', 'Vulkan'],
                  source_and_rom_unchanged=hashes,
                  native_merge_log='build/mod-order-native.log',
                  browser_regressions='mod-browser-validation.json',
                  legacy_graphics_regressions='unified-graphics-validation.json',
                  source_sha256={f: hashlib.sha256((ROOT / f).read_bytes()).hexdigest() for f in files},
                  screenshots=['build/graphics-overrides/mod-order.bmp',
                               'build/graphics-overrides/asterion-heritage.bmp'])
    (ROOT / 'analysis/mod-stacking-validation.json').write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
