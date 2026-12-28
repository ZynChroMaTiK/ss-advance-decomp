"""Isolated audit probes; records behavior without changing editor/game code.

These observations are not acceptance tests: an invalid fixture returning pass
records a finding. Re-run after fixes to see which observations change.
"""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import time
import wave
import zipfile

ROOT = Path(__file__).resolve().parents[1]
BACKEND = ROOT / 'editors/slade-ssa/backend'
sys.path.insert(0, str(BACKEND))
import ssa_tool as tool
import png_profile as png
import map_source


def edit(root, rel, update):
    path = root / rel
    obj = tool.read_json(path)
    update(obj)
    path.write_bytes(tool.dump(obj))


def validation(root):
    try:
        result = tool.validate(root)
        return {key: result[key] for key in ('result', 'errors', 'warnings', 'runtimeReady')}
    except Exception as error:
        return {'uncaught': type(error).__name__, 'message': str(error)}


def sprite(root):
    rel = tool.add(root, 'sprite', 'test')
    edit(root, rel, lambda obj: obj.update(image='images/wall.png'))
    return 'audit:sprite/test'


def main():
    observations = []
    (ROOT / 'build').mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='ssa-modding-audit-', dir=ROOT / 'build') as scratch:
        scratch = Path(scratch).resolve()
        assert scratch.is_relative_to((ROOT / 'build').resolve())

        def case(name, mutate, operation=validation):
            root = scratch / name
            tool.init(root, 'audit')
            tool.new_map(root, 'first')
            mutate(root)
            try:
                result = operation(root)
            except Exception as error:
                result = {'operation_rejected': type(error).__name__, 'message': str(error)}
            observations.append({'case': name, 'observed': result})

        case('baseline', lambda root: None)
        case('manifest_unknown_and_unsupported', lambda root: edit(root, 'mod.json', lambda m: m.update(
            unknownField=True, requiredCapabilities=['does-not-exist'],
            dependencies=[{'id': 'missing', 'version': 'impossible'}],
            overrides={'base:missing': 'audit:missing'})))
        case('boolean_format_versions', lambda root: (
            edit(root, 'mod.json', lambda m: m.update(version=True)),
            edit(root, 'definitions/material/wall.material.json', lambda m: m.update(version=True))))

        def campaign(root):
            rel = tool.add(root, 'campaign', 'test')
            edit(root, rel, lambda obj: obj.update(entryMap='audit:map/first', maps=['audit:map/missing'],
                 chapters=[{'cutscene': 'audit:cutscene/missing'}]))
        case('dangling_campaign_edges', campaign)

        def animation(root):
            asset = sprite(root)
            rel = tool.add(root, 'animation', 'test')
            edit(root, rel, lambda obj: obj.update(sprite=asset,
                sequences={'idle': {'frames': [{'frame': 'does-not-exist', 'ticks': 1}]}}))
        case('missing_animation_frame', animation)

        def collision(root):
            asset = sprite(root)
            rel = tool.add(root, 'object', 'test')
            edit(root, rel, lambda obj: obj.update(sprite=asset,
                collision={'shape': 'cylinder', 'radius': -100, 'height': -50}))
        case('negative_collision_bounds', collision)

        def panels(root):
            rel = tool.add(root, 'cutscene', 'test')
            edit(root, rel, lambda obj: obj.update(palette='audit:palette/main',
                panels=[{'image': '../missing.png', 'durationMs': -1}]))
            rel = tool.add(root, 'netricsa', 'test')
            edit(root, rel, lambda obj: obj.update(illustrations=['missing.png']))
        case('invalid_cutscene_and_netricsa_payloads', panels)

        def transparency(root):
            tool.new_image(root, 'masked', 2, 2, True)
            edit(root, 'definitions/material/wall.material.json', lambda obj: obj.update(
                image='images/masked.png', opacity={'mode': 'masked', 'transparentIndex': 99}))
        case('contradictory_transparent_index', transparency)

        def mutate_map(root, before, after):
            path = root / 'maps/first.udmf'
            text = map_source.read_source(path.read_bytes())
            assert before in text
            path.write_bytes(map_source.encode_source(text.replace(before, after, 1)))
        case('missing_vertex_coordinate', lambda r: mutate_map(r, 'x = 0;', ''))
        case('invalid_floor_proxy', lambda r: mutate_map(r, '"SSA008"', '"NOT_A_COLOR"'))
        case('unresolved_map_trigger', lambda r: mutate_map(r, 'blocking = true;',
            'blocking = true; user_ssa_trigger = "audit:trigger/missing";'))
        case('fractional_timing', lambda r: edit(r, tool.add(r, 'projectile', 'test'),
            lambda obj: obj.update(lifetimeTicks=-0.5)))

        def malformed_png(root):
            colors = tool.read_json(root / 'definitions/palette/main.palette.json')['colors']
            data = png.SIGNATURE + png.chunk(b'IHDR', struct.pack('>IIBBBBB', 1, 1, 8, 3, 0, 0, 0))
            data += png.chunk(b'PLTE', png.palette_bytes(colors))
            data += png.chunk(b'IDAT', b'invalid-zlib') + png.chunk(b'IEND', b'')
            (root / 'images/wall.png').write_bytes(data)
        case('corrupt_png_deflate', malformed_png)
        case('nonstring_format', lambda r: edit(r, 'definitions/material/wall.material.json',
            lambda obj: obj.update(format=17)))
        case('oversized_json_integer', lambda r: edit(r, tool.add(r, 'effect', 'test'),
            lambda obj: obj.update(lifetimeTicks=10 ** 400)))

        case('wrong_case_mip_path', lambda r: edit(r, 'definitions/material/wall.material.json',
            lambda obj: obj.update(mips=['images/WALL.png'])))

        def family(root):
            rel = tool.add(root, 'family', 'second')
            edit(root, rel, lambda obj: obj.update(materials={'wall': 'audit:material/wall'},
                aliases={'SSAWALL': 'audit:material/wall'}))

        def refresh(root):
            result = {'validation': validation(root)}
            try:
                result['refresh'] = tool.refresh_resources(root)
            except Exception as error:
                result['refresh_error'] = str(error)
            return result
        case('same_alias_in_separate_families', family, refresh)

        def migrate(root):
            original_palette = (root / 'definitions/palette/main.palette.json').read_bytes()
            original_image = (root / 'images/wall.png').read_bytes()
            original_resources = (root / 'resources/PLAYPAL').read_bytes()
            colors = tool.read_json(root / 'definitions/palette/main.palette.json')['colors']
            colors[1] = 31
            (root / 'palettes/main.pal').write_bytes(png.palette_bytes(colors))
            result = {}
            try:
                result['migration'] = tool.apply_palette(root)
            except Exception as error:
                result['migration_error'] = str(error)
            result.update(palette_changed=(root / 'definitions/palette/main.palette.json').read_bytes() != original_palette,
                image_changed=(root / 'images/wall.png').read_bytes() != original_image,
                resources_changed=(root / 'resources/PLAYPAL').read_bytes() != original_resources,
                backup_exists=(root.parent / (root.name + '.palette-backup.gro')).exists())
            return result
        case('failed_palette_migration_mutates_project', family, migrate)

        def excluded_payload(root):
            (root / 'images/wall.bak').write_bytes((root / 'images/wall.png').read_bytes())
            edit(root, 'definitions/material/wall.material.json', lambda obj: obj.update(image='images/wall.bak'))

        def export(root):
            result = {'validation': validation(root)}
            output = root.parent / (root.name + '.ssaproj')
            tool.pack(root, output)
            with zipfile.ZipFile(output) as archive:
                result['payload_present'] = 'images/wall.bak' in archive.namelist()
            return result
        case('registered_payload_omitted_from_archive', excluded_payload, export)

        def index_collision(root):
            rel = tool.add(root, 'locale', 'test')
            (root / 'authoring-index.json').write_bytes((root / rel).read_bytes())
            edit(root, 'mod.json', lambda m: m['assets'].update({'audit:locale/test': 'authoring-index.json'}))

        def export_index(root):
            result = {'validation': validation(root)}
            output = root.parent / (root.name + '.ssaproj')
            tool.pack(root, output)
            with zipfile.ZipFile(output) as archive:
                result['exported_definition_format'] = json.loads(archive.read('authoring-index.json'))['format']
            return result
        case('registered_definition_replaced_by_generated_index', index_collision, export_index)

        def lower_count_limits(root):
            rel = tool.add(root, 'font', 'test')
            edit(root, rel, lambda obj: obj.update(image='images/wall.png',
                 glyphs={'A': {'rect': [-1, -1, 9999, 9999], 'advance': -3}}))
        case('invalid_font_glyph', lower_count_limits)

        def stereo_positioned_sound(root):
            rel = tool.add(root, 'sound', 'test')
            sample = root / 'stereo.wav'
            with wave.open(str(sample), 'wb') as stream:
                stream.setnchannels(2)
                stream.setsampwidth(2)
                stream.setframerate(44100)
                stream.writeframes(bytes(16))
            edit(root, rel, lambda obj: obj.update(sample='stereo.wav', spatial='mono'))
        case('stereo_positioned_sound', stereo_positioned_sound)

    baseline = subprocess.run([sys.executable, '-m', 'unittest', 'discover', '-s',
        str(ROOT / 'editors/slade-ssa/tests'), '-v'], capture_output=True, text=True)
    previous = json.loads((ROOT / 'analysis/slade-ssa-validation.json').read_text())
    exe = ROOT / 'build/slade-ssa/bin/Release/SLADE-SSA.exe'
    current = hashlib.sha256(exe.read_bytes()).hexdigest() if exe.exists() else None
    report = {'scope': 'modding contract, authoring tools and runtime boundaries',
        'timestamp_utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
        'baseline_test_exit_code': baseline.returncode, 'baseline_test_log': baseline.stdout + baseline.stderr,
        'native_tests_this_audit': 'not run by this script; see slade-ssa-validation.json',
        'previous_native_result': previous.get('native'),
        'previous_native_timestamp': previous.get('timestamp_utc'),
        'executable_matches_previous_native_report': current == previous.get('executable_sha256'),
        'observations': observations}
    output = ROOT / 'analysis/modding-support-followup.json'
    output.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({'report': str(output), 'baseline_exit': baseline.returncode,
                      'observations': observations}, indent=2))
    return baseline.returncode


if __name__ == '__main__':
    sys.exit(main())
