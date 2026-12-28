"""Build an isolated authoring fixture and exercise the real native room path.

Requires build-windows.ps1 first. No original campaign playthrough or ROM writes.
"""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'editors/slade-ssa/backend'))
import ssa_tool as tool
import room_compiler
import map_source
from png_profile import encode, palette_bytes


def main():
    build = ROOT / 'build'
    executable = build / 'native-windows/Release'
    evidence = {'result': 'running', 'profile': 'ssa.room-preview/1', 'checks': []}
    def run(args):
        result = subprocess.run([str(a) for a in args], cwd=ROOT, capture_output=True, text=True, timeout=120)
        evidence['checks'].append({'command': [str(a) for a in args], 'exit_code': result.returncode,
                                   'output': result.stdout + result.stderr})
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)
        print(result.stdout.strip())
    try:
        with tempfile.TemporaryDirectory(prefix='room-validation-', dir=build) as temporary:
            work = Path(temporary)
            project = work / 'project'
            tool.init(project, 'room')
            tool.new_map(project, 'first')
            palette_path = project / 'definitions/palette/main.palette.json'
            palette = tool.read_json(palette_path)
            palette['colors'][8] = 4 | (5 << 5) | (6 << 10)
            palette['colors'][16] = 9 | (10 << 5) | (12 << 10)
            palette['colors'][20] = 8 | (14 << 5) | (18 << 10)
            palette['colors'][21] = 16 | (22 << 5) | (26 << 10)
            palette_path.write_bytes(tool.dump(palette))
            (project / 'palettes/main.pal').write_bytes(palette_bytes(palette['colors']))
            material = tool.read_json(project / 'definitions/material/wall.material.json')
            pixels = bytes(8 if y % 16 == 0 or (x + (8 if y // 16 % 2 else 0)) % 32 == 0
                           else 20 + ((x // 16 + y // 16) % 2) for y in range(64) for x in range(64))
            (project / material['image']).write_bytes(encode(64, 64, pixels, palette['colors']))
            tool.refresh_resources(project)
            entries = room_compiler.compile_room(project, 'room:map/first', tool)
            preview = build / 'ssa-room-preview.zip'
            tool.write_zip(preview, entries)
            bad_paths = []
            def invalid(name, entry, offset, replacement, repair_hash=False):
                changed = dict(entries)
                payload = bytearray(changed[entry])
                payload[offset:offset + len(replacement)] = replacement
                changed[entry] = bytes(payload)
                if repair_hash:
                    scene = bytearray(changed['scene.bin'])
                    scene[8:40] = hashlib.sha256(changed['map.wod']).digest()
                    changed['scene.bin'] = bytes(scene)
                path = work / (name + '.zip')
                tool.write_zip(path, changed)  # Recompute ZIP CRCs to test inner admission.
                bad_paths.append(path)
            invalid('wod-hash', 'map.wod', 4, b'\0\0')
            invalid('palette-range', 'scene.bin', 52, b'\0\x80')
            invalid('spawn-outside', 'scene.bin', 40, struct.pack('<h', -1000))
            invalid('reserved-field', 'scene.bin', 46, b'\1\0')
            invalid('texture-size', 'scene.bin', 572, struct.pack('<H', 256))
            invalid('profile-version', 'preview.json', 0, b'!')
            sector = struct.unpack_from('<I', entries['map.wod'], 36)[0]
            invalid('sector-leaves', 'map.wod', sector + 8, b'\1\0', True)
            nodes = struct.unpack_from('<I', entries['map.wod'], 40)[0]
            invalid('partition', 'map.wod', nodes + 4, b'\0\0', True)
            run([executable / 'ssa_room_preview_check.exe', ROOT / 'orig/SSA.gba', preview, *bad_paths])
            # Exercise the two-leaf compiler beyond an axis-aligned rectangle.
            source = map_source.parse(map_source.room())
            points = [(64, 0), (0, 64), (0, 192), (64, 256),
                      (192, 256), (256, 192), (256, 64), (192, 0)]
            source['vertex'] = [dict(x=x, y=y, user_ssa_id=f'v{i}') for i, (x, y) in enumerate(points)]
            side = source['sidedef'][0]
            source['sidedef'] = [dict(side, user_ssa_id=f's{i}') for i in range(8)]
            source['linedef'] = [dict(v1=i, v2=(i+1)%8, sidefront=i, blocking=True, user_ssa_id=f'l{i}') for i in range(8)]
            text = 'namespace = "SSA";\n'
            for kind in map_source.KINDS:
                for obj in source[kind]:
                    text += kind + ' { ' + ' '.join(f'{k} = {json.dumps(v)};' for k, v in obj.items()) + ' }\n'
            (project / 'maps/first.udmf').write_bytes(map_source.encode_source(text))
            octagon = work / 'octagon.zip'
            room_compiler.export(project, 'room:map/first', octagon, tool)
            run([executable / 'ssa_room_preview_check.exe', ROOT / 'orig/SSA.gba', octagon])
            for renderer, frames in (('software', 180), ('original', 1)):
                snapshot = build / ('ssa-room-preview-' + renderer + '.bmp')
                args = [executable / 'ssa_native_game.exe', ROOT / 'orig/SSA.gba', '--room-preview', preview,
                        '--smoke', '--smoke-frames', str(frames), '--mute', '--snapshot', snapshot]
                if renderer == 'original':
                    args.append('--original-renderer')
                run(args)
                evidence.setdefault('snapshots', {})[renderer] = str(snapshot.relative_to(ROOT))
            evidence['preview_sha256'] = hashlib.sha256(preview.read_bytes()).hexdigest()
            evidence['targeted_invalid_packages'] = len(bad_paths)
            evidence['result'] = 'pass'
    finally:
        (ROOT / 'analysis/modding-room-preview-validation.json').write_text(
            json.dumps(evidence, indent=2) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
