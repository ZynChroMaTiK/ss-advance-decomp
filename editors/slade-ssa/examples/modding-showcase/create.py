"""Build documented SSA authoring mods using the real compiler/exporter.

Standard library only. Never overwrite an existing output or alter a ROM.
Draft assets deliberately live outside the playable mod's registry.
"""
import argparse
import hashlib
import io
import json
import math
from pathlib import Path
import shutil
import struct
import sys
import tempfile
import wave
import zipfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
sys.path.insert(0, str(ROOT / 'editors/slade-ssa/backend'))
import ssa_tool as tool
import base_textures
import campaign_compiler
from catalog import TEMPLATES, REFERENCES, definition
import map_compiler
import map_source
import package_resolver
from png_profile import encode
import runtime_mod


PURPOSES = {
    'campaign': 'Map order, entry, chapters, inventory and progression.',
    'map': 'Geometry/source, world palette, texture family and level bindings.',
    'palette': 'The single ordered 256-color RGB555 palette.',
    'family': 'Materials and case-insensitive map texture aliases.',
    'material': 'Indexed wall image, wrapping, scale, mips and opacity.',
    'sky': 'Panorama image, angular coverage, vertical offset and scrolling.',
    'palette-effects': 'Palette effect definitions.',
    'sprite': 'Indexed atlas frames, pivots, world size and view directions.',
    'animation': 'Named sequences of sprite frames with tick durations/events.',
    'object': 'Sprite prop, collision, interaction, health, drops and effects.',
    'pickup': 'Inventory grant, eligibility, message, sound and events.',
    'enemy': 'Appearance, health, movement, collider, AI, attacks and rewards.',
    'weapon': 'Appearance, ammunition, firing modes, timing and sounds.',
    'projectile': 'Appearance, motion, collider, damage, lifetime and impact.',
    'effect': 'Temporary appearance, velocity, animation and sound.',
    'behavior': 'AI state graph; only an empty graph is currently admitted.',
    'loadout': 'Starting health, armor, weapons and ammunition.',
    'script': 'Action graph and variables; only empty actions are admitted.',
    'trigger': 'Event/conditions, referenced script and one-shot policy.',
    'mover': 'Sector movement operation, speed, height, wait and sound.',
    'objective': 'Title, description, conditions and events.',
    'secret': 'Discovery conditions, message and reward.',
    'hazard': 'Affected sectors, periodic damage and conditions.',
    'music': 'XM module, gain, loop policy, FT2 profile and named cues.',
    'sound': 'PCM WAV, gain, spatial mode, looping and voice priority/limit.',
    'emitter': 'Positional sound, radius and activation.',
    'soundzone': 'Sector sound and transition duration.',
    'cutscene': 'Timed text/image panels, shared palette, skip/replay and audio.',
    'camera': 'Camera keyframes and interpolation.',
    'subtitles': 'Voice reference and timed subtitle cues.',
    'netricsa': 'Level title, description, strategy, tactics, images and statistics.',
    'dossier': 'Discoverable object/enemy reference entry.',
    'font': 'Indexed glyph atlas, metrics, kerning and fallback character.',
    'ui': 'UI elements, font references and bindings.',
    'locale': 'Language, fallback and string dictionary.',
}
RUNTIME = {'campaign', 'map', 'palette', 'family', 'material', 'sprite', 'object', 'music'}


def put(root, relative, value):
    tool.write_atomic(root / relative, tool.dump(value) if isinstance(value, dict) else value)


def asset(root, kind, name='main', **fields):
    manifest = tool.manifest(root)
    value = definition(kind, manifest['id'], name)
    value.update(fields)
    path = f'definitions/{kind}/{name}.{kind}.json'
    put(root, path, value)
    manifest['assets'][value['id']] = path
    tool.save_manifest(root, manifest)
    return value['id']


def colors(root):
    return tool.read_json(root / 'definitions/palette/main.palette.json')['colors']


def art(root, alternate=False):
    palette = colors(root)
    wall = bytes((10 if y % 16 < 2 or (x + (16 if y // 16 % 2 else 0)) % 32 < 2
                  else (23 if alternate else 16) + ((x + y) % 3))
                 for y in range(64) for x in range(64))
    prop = bytes((27 if alternate else 22) if 4 <= x < 28 and 2 <= y < 32
                 and (y > 23 or (x - 16) ** 2 + (y - 15) ** 2 < 145) else 0
                 for y in range(32) for x in range(32))
    put(root, 'images/wall.png', encode(64, 64, wall, palette))
    put(root, 'images/prop.png', encode(32, 32, prop, palette, True))
    sprite = asset(root, 'sprite', 'prop', image='images/prop.png', worldSize=[64, 64])
    asset(root, 'object', 'decoration', sprite=sprite)
    asset(root, 'object', 'solid', sprite=sprite,
          collision={'shape': 'cylinder', 'radius': 24 if alternate else 16, 'height': 64})


def layout(terraces=False, enclosure=False):
    """Clockwise rectangular cells sharing actual portal lines, not overlapping walls."""
    boxes = [(x, 0, x + 256, 256) for x in (0, 256, 512)]
    if enclosure:
        boxes.append((0, 256, 256, 512))
    data = {kind: [] for kind in ('vertex', 'linedef', 'sidedef', 'sector', 'thing')}
    vertices, edges = {}, {}
    for sector, (left, bottom, right, top) in enumerate(boxes):
        data['sector'].append(dict(heightfloor=16 if terraces and sector == 1 else 0,
                                   heightceiling=160 if sector == 1 else 192,
                                   texturefloor=f'SSA{8 + sector:03}', textureceiling=f'SSA{16 + sector:03}',
                                   lightlevel=255, user_ssa_id=f'sector{sector}'))
        polygon = [(left, bottom), (left, top), (right, top), (right, bottom)]
        for i, point in enumerate(polygon):
            end = polygon[(i + 1) % 4]
            for p in (point, end):
                if p not in vertices:
                    vertices[p] = len(vertices)
                    data['vertex'].append(dict(x=p[0], y=p[1], user_ssa_id=f'v{vertices[p]}'))
            a, b = vertices[point], vertices[end]
            index = len(data['sidedef'])
            side = dict(sector=sector, texturemiddle='SSAWALL', texturetop='-', texturebottom='-',
                        user_ssa_id=f'side{index}')
            data['sidedef'].append(side)
            if (b, a) in edges:
                line = data['linedef'][edges[b, a]]
                line.update(sideback=index, twosided=True, blocking=False)
                for current in (side, data['sidedef'][line['sidefront']]):
                    current.update(texturemiddle='-', texturetop='SSAWALL', texturebottom='SSAWALL')
            else:
                edges[a, b] = len(data['linedef'])
                data['linedef'].append(dict(v1=a, v2=b, sidefront=index, blocking=True,
                                            user_ssa_id=f'line{len(edges)}'))
    data['thing'].append(dict(type=1, x=128, y=128, angle=0, user_ssa_id='start'))
    data['sector'][2]['user_ssa_exit'] = 'leave'
    return data


def save_map(root, name, data):
    text = 'namespace = "SSA";\n'
    for kind, values in data.items():
        for value in values:
            text += kind + ' { ' + ' '.join(k + ' = ' + json.dumps(v) + ';' for k, v in value.items()) + ' }\n'
    put(root, f'maps/{name}.udmf', map_source.encode_source(text))


def campaign(root):
    tool.init(root, 'showcase')
    art(root)
    fence = bytes(28 if x % 16 < 3 or y % 32 < 3 else 0 for y in range(64) for x in range(64))
    put(root, 'images/fence.png', encode(64, 64, fence, colors(root), True))
    material = asset(root, 'material', 'fence', image='images/fence.png',
                     opacity={'mode': 'masked', 'transparentIndex': 0})
    family_path = 'definitions/family/main.family.json'
    family = tool.read_json(root / family_path)
    family['materials']['fence'] = material
    family['aliases']['FENCE'] = material
    put(root, family_path, family)
    names = ('gallery', 'terraces', 'fences')
    for i, name in enumerate(names):
        tool.new_map(root, name)
        data = layout(terraces=name == 'terraces', enclosure=name == 'fences')
        if name != 'terraces':
            for obj, x, y in [('decoration', 320, 80), ('solid', 400, 176)]:
                data['thing'].append(dict(type=100, x=x, y=y, angle=0, height=0,
                    user_ssa_id=obj, user_ssa_definition='showcase:object/' + obj))
        if name == 'fences':
            data['thing'].append(dict(type=100, x=128, y=384, angle=0, height=0,
                user_ssa_id='enclosed', user_ssa_definition='showcase:object/decoration'))
            for line in data['linedef']:
                if not line.get('twosided'):
                    continue
                sectors = {data['sidedef'][line[k]]['sector'] for k in ('sidefront', 'sideback')}
                if sectors in ({0, 1}, {0, 3}):
                    line['blocking'] = 3 in sectors
                    for k in ('sidefront', 'sideback'):
                        data['sidedef'][line[k]]['texturemiddle'] = 'FENCE'
        save_map(root, name, data)
        path = f'definitions/map/{name}.map.json'
        obj = tool.read_json(root / path)
        obj['exits'] = {'leave': 'showcase:map/' + names[i + 1] if i < 2 else 'end'}
        put(root, path, obj)
    identity = asset(root, 'campaign', title='SSA Modding Showcase',
                     maps=['showcase:map/' + n for n in names], entryMap='showcase:map/gallery')
    manifest = tool.manifest(root)
    manifest['title'] = 'SSA Modding Showcase'
    tool.save_manifest(root, manifest)
    put(root, 'music/example.xm', music())
    tune = asset(root, 'music', module='music/example.xm')
    for name in names:
        path = tool.manifest(root)['assets']['showcase:map/' + name]
        obj = tool.read_json(root / path);obj['music'] = {'level': tune}
        put(root, path, obj)
    tool.refresh_resources(root)
    return identity


def music():
    """A short original four-note melody, with one embedded looping triangle sample."""
    header = bytearray(336)
    header[:17] = b'Extended Module: '
    header[17:37] = b'SSA example melody'.ljust(20, b' ')
    header[37] = 26
    header[38:58] = b'SSA example writer'.ljust(20, b' ')
    struct.pack_into('<HI8H', header, 58, 0x104, 276, 1, 0, 2, 1, 1, 1, 6, 125)
    cells = bytearray()
    for row in range(32):
        cells.extend(bytes([48 + (0, 4, 7, 12)[row // 8], 1, 0x30, 0, 0]) if row % 8 == 0 else b'\x80')
        cells.append(0x80)
    pattern = struct.pack('<IBHH', 9, 0, 32, len(cells)) + cells
    instrument = bytearray(263)
    struct.pack_into('<I', instrument, 0, 263)
    instrument[4:26] = b'Triangle'.ljust(22, b' ')
    struct.pack_into('<HI', instrument, 27, 1, 40)
    sample = bytearray(40)
    struct.pack_into('<III', sample, 0, 64, 0, 64)
    sample[12], sample[14], sample[15] = 48, 1, 128
    pcm = [round(80 * (1 - 4 * abs(i / 64 - .5))) for i in range(64)]
    delta = bytes((v - (pcm[i - 1] if i else 0)) & 255 for i, v in enumerate(pcm))
    return header + pattern + instrument + sample + delta


def draft(root):
    tool.init(root, 'drafts')
    tool.new_map(root, 'main')
    art(root)
    put(root, 'music/example.xm', music())
    audio = io.BytesIO()
    with wave.open(audio, 'wb') as stream:
        stream.setparams((1, 2, 22050, 0, 'NONE', 'not compressed'))
        stream.writeframes(b''.join(struct.pack('<h', round(4000 * math.sin(i * 2 * math.pi * 440 / 22050)
            * (1 - i / 4410))) for i in range(4410)))
    put(root, 'sounds/example.wav', audio.getvalue())
    image = bytes(26 if 12 < x < 116 and 12 < y < 52 else 8 for y in range(64) for x in range(128))
    put(root, 'images/panel.png', encode(128, 64, image, colors(root)))
    # Register every type first, then wire references, without pretending empty
    # gameplay graphs are complete executable definitions.
    for kind in TEMPLATES:
        if kind not in ('map', 'palette', 'family'):
            asset(root, kind)
    for kind in TEMPLATES:
        path = f'definitions/{kind}/main.{kind}.json'
        obj = tool.read_json(root / path)
        for field, target in REFERENCES.get(kind, {}).items():
            obj[field] = f'drafts:{target}/main'
        if kind in ('sprite', 'font'):
            obj['image'] = 'images/prop.png'
        if kind == 'sprite':
            obj['worldSize'] = [64, 64]
        if kind in ('material', 'sky'):
            obj['image'] = 'images/wall.png'
        if kind == 'music':
            obj['module'] = 'music/example.xm'
        if kind == 'sound':
            obj['sample'] = 'sounds/example.wav'
        if kind == 'campaign':
            obj.update(title='Draft media and gameplay catalogue', maps=['drafts:map/main'],
                       chapters=[{'cutscene': 'drafts:cutscene/main'}])
        if kind == 'map':
            obj['music'] = {'level': 'drafts:music/main'}
        if kind == 'cutscene':
            obj['panels'] = [{'image': 'images/panel.png', 'text': 'Welcome to the SSA modding showcase.',
                              'durationMs': 3000},
                             {'text': 'This introduction is an editor example. Runtime playback is pending.',
                              'durationMs': 4000}]
        if kind == 'netricsa':
            obj.update(title='The workshop', description='A reference level for mod authors.',
                       strategic='Follow the rooms east to the exit.',
                       tactical='Compare decorative props, solid props and fences.',
                       illustrations=['images/panel.png'])
        if kind == 'dossier':
            obj.update(title='Workshop prop', text='A static billboard with optional cylinder collision.',
                       illustrations=['images/prop.png'])
        if kind == 'font':
            obj['glyphs'] = {'?': {'rect': [0, 0, 8, 8], 'advance': 8}}
        if kind == 'locale':
            obj['strings'] = {'level.workshop': 'The workshop', 'intro.welcome': 'Welcome to the workshop.'}
        obj['editor']['support'] = 'Authoring example only; see ASSET-CATALOGUE.md and GUIDE.md.'
        put(root, path, obj)
    tool.refresh_resources(root)


def catalogue():
    assert set(PURPOSES) == set(TEMPLATES), 'Document new definition kinds before generating the kit'
    lines = ['# Complete asset catalogue', '',
             'All paths below are relative to `draft-catalogue/` (or its unpacked `.gro`).',
             'Each definition has `format: ssa.<kind>`, `version: 1`, `id` and an optional',
             '`editor` object. Its generated JSON schema is `schemas/<kind>.schema.json`.',
             'The field lists below come directly from the current editor templates.',
             'JSON shapes are editor drafts; nested execution semantics are not frozen.', '',
             '| Kind | Purpose | Runtime status |', '| --- | --- | --- |']
    for kind in TEMPLATES:
        status = 'Bounded static profile; see GUIDE.' if kind in RUNTIME else 'Editor draft; runtime pending.'
        lines.append(f'| `{kind}` | {PURPOSES[kind]} | {status} |')
    for kind in TEMPLATES:
        lines += ['', '## ' + kind, '', PURPOSES[kind], '',
                  f'Example: `definitions/{kind}/main.{kind}.json`.', '',
                  'Fields: ' + ', '.join('`' + k + '`' for k in TEMPLATES[kind]) + '.', '']
        if REFERENCES.get(kind):
            lines.append('Typed references: ' + ', '.join(f'`{k}` → `{v}`' for k, v in REFERENCES[kind].items()) + '.')
        if kind in ('script', 'behavior'):
            lines.append('Empty graph is intentional. No executable action/state vocabulary is defined yet.')
    return ('\n'.join(lines) + '\n').encode('utf-8')


def docs(root, title):
    put(root, 'GUIDE.md', (HERE / 'GUIDE.md').read_bytes())
    put(root, 'ASSET-CATALOGUE.md', catalogue())
    put(root, 'README.md', (f'# {title}\n\nRead [GUIDE.md](GUIDE.md) for all features, current limitations and workflows.\n'
        'Read [ASSET-CATALOGUE.md](ASSET-CATALOGUE.md) for every definition type.\n\n'
        'The playable mod is `campaign/`; `draft-catalogue/` contains editor-only examples.\n'
        'When opened from a source pack, these names refer to sibling mods in the complete kit.\n').encode())
    if (root / 'EDITOR-README.txt').exists():
        put(root, 'EDITOR-README.txt', b'SLADE SSA example mod. Start with README.md and GUIDE.md.\n'
            b'Use Validate Mod for authoring checks; compile/export for runtime admission.\n'
            b'Static maps/campaigns/sprites/fences and original wall overrides are supported.\n'
            b'Other asset types in the draft catalogue do not yet execute in the game.\n')


def build(output, rom):
    output = output.resolve()
    if output.exists():
        raise ValueError('Output already exists; choose a new --output directory to preserve edits: ' + str(output))
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.ssa-showcase-', dir=output.parent) as temporary:
        stage = Path(temporary) / 'kit'
        stage.mkdir()
        exports = stage / 'exports'
        exports.mkdir()
        identity = campaign(stage / 'campaign')
        draft(stage / 'draft-catalogue')
        patch = stage / 'patch'
        tool.init(patch, 'showcase-patch')
        art(patch, alternate=True)
        tool.refresh_resources(patch)
        manifest = tool.manifest(patch)
        manifest['dependencies'] = [{'id': 'showcase', 'release': '0.1.0'}]
        manifest['overrides'] = {f'showcase:{suffix}': f'showcase-patch:{suffix}'
                                 for suffix in ('material/wall', 'sprite/prop', 'object/solid')}
        tool.save_manifest(patch, manifest)
        put(stage, 'linked.profile.json', {'format': 'ssa.build-profile', 'version': 1,
            'packages': ['campaign', 'patch'], 'campaign': identity, 'overrides': {}})
        projects = [('campaign', 'showcase'), ('draft-catalogue', 'draft-catalogue')]
        if rom:
            base_textures.create(stage / 'original-egypt', 'showcase-egypt', rom, 'egypt', tool)
            original = stage / 'original-egypt'
            obj = tool.read_json(original / 'definitions/material/tex000.material.json')
            from png_profile import decode
            im = decode((original / obj['image']).read_bytes(), colors(original))
            pixels = bytes(8 if (x // 8 + y // 8) % 2 else 24
                           for y in range(im['height']) for x in range(im['width']))
            put(original, obj['image'], encode(im['width'], im['height'], pixels, colors(original)))
            tool.refresh_resources(original)
            projects.append(('original-egypt', 'original-egypt'))
        for folder, title in projects + [('patch', 'Linked custom asset replacements')]:
            docs(stage / folder, title)
        docs(stage, 'SSA modding starter kit')
        report = {'result': 'running', 'definitionKinds': len(TEMPLATES), 'projects': {},
                  'runtimeCapabilities': {}, 'sourcePackRoundtrip': [], 'reproducibleExports': []}
        for folder, name in projects:
            source = stage / folder
            validation = tool.validate(source)
            if validation['errors']:
                raise ValueError('\n'.join(validation['errors']))
            report['projects'][folder] = validation
            package = exports / (name + '.gro')
            tool.pack(source, package)
            unpacked = Path(temporary) / ('unpack-' + name)
            tool.unpack(package, unpacked)
            before = {p.relative_to(source).as_posix(): p.read_bytes() for p in source.rglob('*') if p.is_file()}
            after = {p.relative_to(unpacked).as_posix(): p.read_bytes() for p in unpacked.rglob('*') if p.is_file()}
            assert before == after, 'Source roundtrip changed files: ' + name
            report['sourcePackRoundtrip'].append(name)
        linked, lock, _ = package_resolver.build(stage / 'linked.profile.json', tool)
        report['linkedReplacements'] = lock['overrides']
        put(stage, 'linked.content.lock.json', lock)
        tool.write_zip(exports / 'linked-campaign-preview.zip', linked)
        entries = campaign_compiler.compile_campaign(stage / 'campaign', identity, tool)
        tool.write_zip(exports / 'campaign-preview.zip', entries)
        # Maps retain campaign exit metadata for loading; these are diagnostic
        # previews of each campaign map, not a separate authoritative source.
        for i, name in enumerate(('gallery', 'terraces', 'fences')):
            put(exports, name + '-preview.zip', entries[f'maps/{i:03}.zip'])
        modes = [('showcase', stage / 'campaign', {'campaign_id': identity}),
                 ('showcase-linked', stage / 'linked.profile.json', {})]
        if rom:
            modes.append(('original-egypt', stage / 'original-egypt', {'rom': rom}))
        for name, source, kwargs in modes:
            dest = exports / (name + '.ssamod')
            runtime_mod.export(source, dest, tool, **kwargs)
            again = Path(temporary) / (name + '.ssamod')
            runtime_mod.export(source, again, tool, **kwargs)
            assert dest.read_bytes() == again.read_bytes(), 'Nondeterministic export: ' + name
            report['reproducibleExports'].append(name)
            with zipfile.ZipFile(dest) as archive:
                metadata = json.loads(archive.read('mod.json'))
            expected = set(runtime_mod.CAPS['textures'] if name == 'original-egypt' else
                           runtime_mod.CAPS['campaign'] + ['static-sprites-v1', 'masked-portals-v1', 'xm-music-v1'])
            assert set(metadata['requiredCapabilities']) == expected
            report['runtimeCapabilities'][name] = metadata['requiredCapabilities']
        report['result'] = 'pass'
        report['artifacts'] = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(exports.iterdir())}
        put(stage, 'validation.json', report)
        # Only publish a fully generated and validated kit; no edits are replaced.
        stage.rename(output)
    print('Created: ' + str(output))
    print('All ' + str(len(TEMPLATES)) + ' asset kinds documented; authoring, source roundtrip and runtime export checks passed.')
    print('Open exports/showcase.gro in SLADE SSA. Start with README.md.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT / 'build/ssa-modding-showcase')
    parser.add_argument('--rom', type=Path, help='Optionally create a separate local Egypt wall-replacement mod')
    args = parser.parse_args()
    build(args.output, args.rom.resolve() if args.rom else None)
