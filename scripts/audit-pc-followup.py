"""Read-only malformed-archive audit; writes evidence, never installed mods.

Run from any directory with --output PATH. The temporary 116-byte malformed
fixtures are deleted after discovery; a valid fixture campaign sits beside each.
An escaped exception is recorded as a finding, not treated as test success.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / 'editors/slade-ssa/backend'), str(ROOT / 'editors/slade-ssa/tests')]
import mod_browser
import ssa_tool as tool
from campaign_fixtures import campaign


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    report = {'date': '2026-10-27', 'python': sys.version, 'probes': {}}
    with tempfile.TemporaryDirectory(prefix='ssa-followup-audit-') as temporary:
        root = Path(temporary)
        campaign(root / 'source')
        for name, flags, version in (
            ('patched-data', 32, 20),
            ('strong-encryption', 64, 20),
            ('extract-version', 0, 99),
        ):
            mods = root / name
            mods.mkdir()
            tool.pack(root / 'source', mods / 'good.gro')
            bad = mods / 'aaa-bad.gro'
            with zipfile.ZipFile(bad, 'w') as archive:
                archive.writestr('mod.json', '{}')
            data = bytearray(bad.read_bytes())
            central = data.index(b'PK\x01\x02')
            struct.pack_into('<HH', data, 4, version, flags)
            struct.pack_into('<HH', data, central + 6, version, flags)
            bad.write_bytes(data)
            outcome = {'zip_bytes': len(data)}
            try:
                catalogue = mod_browser.discover(mods, ROOT / 'orig/SSA.gba', root / 'cache')
                outcome['catalogue_counts'] = struct.unpack_from('<II', catalogue, 8)
                outcome['isolated'] = outcome['catalogue_counts'] == (2, 1)
            except Exception as error:
                outcome.update(escaped_exception=type(error).__name__, message=str(error), isolated=False)
            report['probes'][name] = outcome
    names = (
        'editors/slade-ssa/backend/bounded_zip.py',
        'editors/slade-ssa/backend/mod_browser.py',
        'editors/slade-ssa/backend/package_resolver.py',
        'editors/slade-ssa/backend/source_mod.py',
        'editors/slade-ssa/overlay/src/MainEditor/SSA/SSAIntegration.cpp',
        'tools/slade-ssa/src/Archive/Formats/ZipArchive.cpp',
        'tools/slade-ssa/src/Archive/Archive.cpp',
        'platform/win32/game_mod_browser.inc',
        'platform/win32/vulkan_renderer.c',
        'src/pc_scene.c',
    )
    report['source_sha256'] = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in names}
    inputs = ('orig/SSA.gba', 'mods/heritage-graphics.gro', 'mods/asterion-signal.gro')
    report['input_sha256'] = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest()
                            for name in inputs if (ROOT / name).is_file()}
    report['absent_optional_inputs'] = [name for name in inputs[1:] if not (ROOT / name).is_file()]
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(report['probes'], indent=2))


if __name__ == '__main__':
    main()
