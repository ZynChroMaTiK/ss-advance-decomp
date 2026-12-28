"""Bounded, local-only audit probes; does not modify installed mods or profiles."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile
import time
import tracemalloc
from unittest.mock import patch
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / 'editors/slade-ssa/backend'), str(ROOT / 'editors/slade-ssa/tests')]
import mod_browser
import package_resolver
import png_profile
import source_mod
import ssa_tool as tool
from campaign_fixtures import campaign


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    report = {'date': '2026-10-27', 'python': sys.version, 'probes': {}}
    rom = ROOT / 'orig/SSA.gba'
    report['rom_sha256'] = hashlib.sha256(rom.read_bytes()).hexdigest()
    with tempfile.TemporaryDirectory(prefix='ssa-audit-') as temporary:
        work = Path(temporary)
        good = work / 'source'
        campaign(good)
        for case in ('nested-json', 'bad-deflate'):
            directory = work / case
            directory.mkdir()
            tool.pack(good, directory / 'good.gro')
            bad = directory / 'aaa-bad.gro'
            if case == 'nested-json':
                with zipfile.ZipFile(bad, 'w') as archive:
                    archive.writestr('mod.json', '[' * 20000 + '0' + ']' * 20000)
            else:
                with zipfile.ZipFile(bad, 'w', compression=zipfile.ZIP_DEFLATED) as archive:
                    archive.writestr('mod.json', b'{}')
                raw = bytearray(bad.read_bytes())
                offset = 30 + struct.unpack_from('<H', raw, 26)[0] + struct.unpack_from('<H', raw, 28)[0]
                raw[offset] = 7  # Invalid DEFLATE block type; bounded tiny fixture.
                bad.write_bytes(raw)
            try:
                result = mod_browser.discover(directory, rom, work / 'cache')
                outcome = {'catalogue_counts': struct.unpack_from('<II', result, 8)}
            except Exception as exc:
                outcome = {'escaped_exception': type(exc).__name__, 'message': str(exc), 'catalogue_returned': False}
            report['probes'][case] = outcome

        # Observe how many metadata objects exist before the 4096-entry gate.
        excessive = work / 'many.gro'
        with zipfile.ZipFile(excessive, 'w') as archive:
            for i in range(20000):
                archive.writestr(f'entries/{i:05}.txt', b'')
        counts = []
        original_infos = zipfile.ZipFile.infolist
        def infos(archive):
            value = original_infos(archive)
            counts.append(len(value))
            return value
        tracemalloc.start()
        try:
            with patch.object(zipfile.ZipFile, 'infolist', infos):
                package_resolver.snapshot(excessive, work / 'expanded', tool)
        except ValueError as exc:
            reason = str(exc)
        _, peak = tracemalloc.get_traced_memory()
        tracemalloc.stop()
        report['probes']['zip-metadata-limit'] = {'zip_bytes': excessive.stat().st_size, 'parsed_entries': counts, 'peak_python_bytes': peak, 'rejection': reason}

        # Warm a tiny legitimate campaign, then count real redundant snapshots.
        mods = work / 'valid-mods'
        mods.mkdir()
        tool.pack(good, mods / 'campaign.gro')
        mod_browser.discover(mods, rom, work / 'cache')
        observations = []
        original_snapshot = package_resolver.snapshot
        def snapshot(source, destination, backend, **options):
            start = time.perf_counter()
            value = original_snapshot(source, destination, backend, **options)
            observations.append({'source': Path(source).name, 'files': len(value), 'bytes': sum(map(len, value.values())), 'seconds': time.perf_counter() - start})
            return value
        start = time.perf_counter()
        with patch.object(package_resolver, 'snapshot', snapshot):
            mod_browser.discover(mods, rom, work / 'cache')
        report['probes']['warm-catalogue'] = {'seconds': time.perf_counter() - start, 'snapshots': observations}

        installed = []
        for name in ('heritage-graphics.gro', 'asterion-signal.gro'):
            source = ROOT / 'mods' / name
            if source.exists():
                start = time.perf_counter()
                files = package_resolver.snapshot(source, work / ('snapshot-' + source.stem), tool)
                installed.append({'name': name, 'source_sha256': hashlib.sha256(source.read_bytes()).hexdigest(),
                                  'files': len(files), 'bytes': sum(map(len, files.values())),
                                  'snapshot_seconds': time.perf_counter() - start})
                del files
        report['probes']['installed-snapshot-cost'] = installed

        # Decoder benchmark: filter zero requires no per-pixel reconstruction.
        data = png_profile.encode(1024, 1024, bytes(1024 * 1024), [0] * 256)
        start = time.perf_counter()
        for _ in range(3):
            decoded = png_profile.decode(data)
            assert decoded['pixels'] == bytes(1024 * 1024)
        report['probes']['filter-zero-png'] = {'dimensions': [1024, 1024], 'mean_seconds': (time.perf_counter() - start) / 3}
    report['source_sha256'] = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in (
        'src/net.c', 'src/graphics_overrides.c', 'platform/win32/vulkan_renderer.c',
        'platform/win32/game_mod_browser.inc', 'editors/slade-ssa/backend/source_mod.py',
        'editors/slade-ssa/backend/mod_browser.py', 'editors/slade-ssa/backend/package_resolver.py',
        'editors/slade-ssa/backend/png_profile.py', 'editors/slade-ssa/backend/ssa_tool.py')}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(report['probes'], indent=2))


if __name__ == '__main__':
    main()
