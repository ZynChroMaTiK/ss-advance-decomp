"""SLADE SSA authoring backend. Standard-library only; no game/runtime substitution."""
import argparse
import hashlib
import io
import json
import math
import os
from pathlib import Path, PurePosixPath
import re
import struct
import sys
import tempfile
import shutil
import zipfile
import zlib
from loading_progress import report as loading_status

from catalog import TEMPLATES, REFERENCES, PAYLOADS, REQUIRED_REFS, definition, schema, validate_shape
from png_profile import decode, encode, palette_bytes, require
from map_source import encode_source, read_source, room, parse as parse_map
from definition_checks import check as check_definition
from bounded_zip import open_zip

MAX_FILE = 32 * 1024 * 1024
MAX_PROJECT = 256 * 1024 * 1024
NAME = re.compile(r'^[a-z][a-z0-9_-]{0,47}$')
ID = re.compile(r'^[a-z][a-z0-9_-]{0,47}:[a-z0-9_-]+(?:/[a-z0-9_-]+)*$')
RESERVED = {'con', 'prn', 'aux', 'nul', *(f'com{i}' for i in range(10)), *(f'lpt{i}' for i in range(10))}
GENERATED_INDEX = 'authoring-index.json'
TRANSACTION = '.ssa-transaction'
CLEANUP = '.ssa-transaction-cleanup'


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, 'duplicate JSON key: ' + key)
        result[key] = value
    return result


def finite_float(text):
    value = float(text)
    require(math.isfinite(value), 'non-finite JSON number')
    return value


def bounded_integer(text):
    require(len(text.lstrip('-')) <= 16, 'JSON integer exceeds exact authoring range')
    value = int(text)
    require(abs(value) <= 9007199254740991, 'JSON integer exceeds exact authoring range')
    return value


def read_json(path):
    require(path.stat().st_size <= MAX_FILE, 'JSON file exceeds editor limit')
    return parse_json(path.read_text(encoding='utf-8'))


def parse_json(text):
    depth = 0
    quoted = escaped = False
    for char in text:
        if quoted:
            if escaped: escaped = False
            elif char == '\\': escaped = True
            elif char == '"': quoted = False
        elif char == '"': quoted = True
        elif char in '[{':
            depth += 1
            require(depth <= 64, 'JSON nesting exceeds 64 levels')
        elif char in ']}': depth -= 1
    try:
        return json.loads(text, object_pairs_hook=unique_object, parse_float=finite_float, parse_int=bounded_integer,
                          parse_constant=lambda s: (_ for _ in ()).throw(ValueError('non-finite JSON number')))
    except RecursionError as error:
        raise ValueError('JSON nesting exceeds decoder limits') from error


def dump(value):
    return (json.dumps(value, indent=2, ensure_ascii=False, allow_nan=False) + '\n').encode('utf-8')


def write_atomic(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temp = tempfile.mkstemp(prefix='.ssa-', dir=path.parent)
    try:
        with os.fdopen(fd, 'wb') as stream:
            stream.write(data)
        os.replace(temp, path)
    finally:
        if os.path.exists(temp):
            os.unlink(temp)


def safe_path(root, relative):
    require(isinstance(relative, str) and relative and len(relative) <= 240, 'invalid asset path')
    require('\\' not in relative and ':' not in relative and not relative.startswith('/'), 'invalid asset path: ' + relative)
    parts = relative.split('/')
    require(all(p and p not in ('.', '..') and not p.endswith(('.', ' ')) and
                not any(ord(c) < 32 or c in '<>"|?*' for c in p) and
                p.split('.')[0].lower() not in RESERVED for p in parts), 'unsafe asset path: ' + relative)
    target = root.joinpath(*parts)
    require(target.resolve().is_relative_to(root.resolve()), 'asset escapes mod root')
    return target


def manifest(root, graph=False):
    require(root.is_dir(), 'select an SSA mod directory')
    require(not any((root / name).exists() for name in (TRANSACTION, CLEANUP)), 'unfinished transaction: run recover before editing')
    m = read_json(root / 'mod.json')
    require(isinstance(m, dict), 'manifest must be an object')
    require(m.get('format') == 'ssa.mod' and type(m.get('version')) is int and m['version'] == 1, 'unsupported manifest')
    require(isinstance(m.get('id'), str) and NAME.fullmatch(m['id']) is not None and m['id'] != 'base', 'invalid/reserved package ID')
    require(set(m) <= {'format','version','id','title','release','dependencies','requiredCapabilities','assets','overrides','editor','graphics','soundtrack','sounds'}, 'unknown manifest fields')
    if 'sounds' in m:
        from sound_compiler import validate_mapping as validate_sounds
        validate_sounds(m)
    if 'soundtrack' in m:
        from original_music import validate_mapping as validate_soundtrack
        validate_soundtrack(m)
    if 'graphics' in m:
        from base_graphics import validate_mapping
        validate_mapping(m)
        for rel in m['graphics'].values():author_path(root,rel)
    for field, kind in (('title',str),('release',str),('dependencies',list),('requiredCapabilities',list),('overrides',dict),('editor',dict)):
        require(type(m.get(field)) is kind, 'invalid manifest ' + field)
    if graph:
        from package_resolver import check_manifest
        check_manifest(m)
    else:
        require(not m['dependencies'], 'use Link Campaign Profile to resolve dependencies')
        require(not m['requiredCapabilities'], 'use Link Campaign Profile to admit required capabilities')
        if m['overrides']:
            from base_textures import check_overrides
            check_overrides(m)
    require(isinstance(m.get('assets'), dict), 'manifest assets must be an ID-to-path registry')
    for rel in m['assets'].values():
        author_path(root, rel)
    return m


def author_path(root, rel):
    """Author-owned files cannot occupy generated or transaction namespaces."""
    path = safe_path(root, rel)
    for candidate in (rel, path.resolve().relative_to(root.resolve()).as_posix()):
        key = candidate.casefold()
        require(key not in (GENERATED_INDEX, 'resources.zip', '.vscode/settings.json', 'resources', 'schemas') and
                not key.startswith(('resources/', 'schemas/', '.ssa-')),
                'reserved generated path: ' + rel)
    return path


def check_payload_paths(root, obj):
    # Only file-valued fields; localized prose is not a path declaration.
    kind = obj.get('format', '').removeprefix('ssa.')
    for field in set(PAYLOADS.get(kind, ())) | ({'sourceMap'} if kind == 'map' else set()):
        if obj.get(field):
            author_path(root, obj[field])
    for field in ('mips', 'illustrations'):
        for rel in obj.get(field, []):
            author_path(root, rel)
    for panel in obj.get('panels', []):
        if isinstance(panel, dict) and panel.get('image'):
            author_path(root, panel['image'])


def save_manifest(root, m):
    write_atomic(root / 'mod.json', dump(m))


def add(root, kind, name):
    require(kind in TEMPLATES, 'unknown asset kind')
    require(NAME.fullmatch(name) is not None, 'name must be lowercase letters, digits, underscores or hyphens')
    m = manifest(root)
    asset = definition(kind, m['id'], name)
    rel = f'definitions/{kind}/{name}.{kind}.json'
    path = safe_path(root, rel)
    require(not path.exists() and asset['id'] not in m['assets'], 'asset already exists')
    m['assets'][asset['id']] = rel
    commit_files(root, {path: dump(asset), root / 'mod.json': dump(m)})
    return rel


def new_image(root, name, width, height, masked):
    require(NAME.fullmatch(name) is not None, 'invalid image name')
    require(type(width) is int and type(height) is int and 0 < width <= 4096 and 0 < height <= 4096, 'dimensions must be 1..4096')
    m = manifest(root)
    palette = read_json(safe_path(root, m['assets'][m['editor']['palette']]))['colors']
    rel = f'images/{name}.png'
    path = safe_path(root, rel)
    require(not path.exists(), 'image already exists')
    pixels = bytes([0 if masked else 1]) * (width * height)
    data = encode(width, height, pixels, palette, masked)
    write_atomic(path, data)
    return rel


def new_map(root, name):
    m = manifest(root)
    require(NAME.fullmatch(name) is not None, 'invalid map name')
    rel = f'maps/{name}.udmf'
    require(not safe_path(root, rel).exists(), 'map source already exists')
    definition_rel = f'definitions/map/{name}.map.json'
    definition_path = safe_path(root, definition_rel)
    obj = definition('map', m['id'], name)
    require(not definition_path.exists() and obj['id'] not in m['assets'], 'asset already exists')
    obj.update(sourceMap=rel, palette=m['editor']['palette'], family=m['id'] + ':family/main')
    source = encode_source(room())
    m['assets'][obj['id']] = definition_rel
    commit_files(root, {root / rel: source, definition_path: dump(obj), root / 'mod.json': dump(m)})
    return rel


def init(root, namespace):
    require(NAME.fullmatch(namespace) is not None and namespace != 'base', 'invalid package ID')
    require(not root.exists() or not any(root.iterdir()), 'new mod directory must be empty')
    root.mkdir(parents=True, exist_ok=True)
    m = {'format': 'ssa.mod', 'version': 1, 'id': namespace, 'title': namespace,
         'release': '0.1.0', 'dependencies': [], 'requiredCapabilities': [], 'assets': {}, 'overrides': {},
         'editor': {'variant': 'slade-ssa-0.2', 'contract': 'draft-2026-10-24', 'palette': namespace + ':palette/main'}}
    save_manifest(root, m)
    add(root, 'palette', 'main')
    write_atomic(root / 'palettes/main.pal', palette_bytes(read_json(root / 'definitions/palette/main.palette.json')['colors']))
    add(root, 'family', 'main')
    material = read_json(root / add(root, 'material', 'wall'))
    material['image'] = new_image(root, 'wall', 64, 64, False)
    write_atomic(root / 'definitions/material/wall.material.json', dump(material))
    family_path = root / 'definitions/family/main.family.json'
    family = read_json(family_path)
    family['materials'] = {'wall': material['id']}
    family['aliases'] = {'SSAWALL': material['id']}
    write_atomic(family_path, dump(family))
    # SLADE resource adapter. PLAYPAL and texture copies are explicitly editor-only.
    refresh_resources(root)
    associations = []
    for kind in TEMPLATES:
        rel = f'schemas/{kind}.schema.json'
        write_atomic(root / rel, dump(schema(kind)))
        associations.append({'fileMatch': ['*.' + kind + '.json'], 'url': '../' + rel})
    write_atomic(root / '.vscode/settings.json', dump({'json.schemas': associations}))
    write_atomic(root / 'EDITOR-README.txt', (
        'SLADE SSA authoring mod (draft contract)\n'
        'Open this directory in SLADE SSA. Edit images in SLADE graphics mode.\n'
        'SSA menu creates definitions/images, validates and exports source mods.\n'
        'Save the archive before validation. The game loads editable .gro mods directly.\n'
        'resources/ contains generated loose editor files. Refresh Resources after changing palette/materials.\n'
        'Use Serious Sam Advance (SSA draft) as the map game configuration.\n'
        'New maps are UDMF editing sources; admitted maps compile automatically when loading a campaign.\n').encode())
    return 'Created SSA mod: ' + str(root)


def apply_palette(root):
    """Explicit scene-wide palette migration from SLADE's palette editor."""
    m = manifest(root)
    palette_path = safe_path(root, m['assets'][m['editor']['palette']])
    obj = read_json(palette_path)
    data = (root / 'palettes/main.pal').read_bytes()
    require(len(data) == 768, 'palette editor file must contain exactly 256 RGB entries')
    colors = [(data[i] >> 3) | ((data[i+1] >> 3) << 5) | ((data[i+2] >> 3) << 10) for i in range(0,768,3)]
    require(data == palette_bytes(colors), 'palette colors must use exact RGB555 expansion (0,8,16,24,33,...,255)')
    updates = {}
    total = 0
    for path in root.rglob('*'):
        if path.is_file():
            safe_path(root, path.relative_to(root).as_posix())
            size = path.stat().st_size
            total += size
            require(size <= MAX_FILE and total <= MAX_PROJECT, 'mod exceeds palette migration size limits')
    for path in (p for p in root.rglob('*') if p.is_file() and p.suffix.lower() == '.png'):
        safe_path(root, path.relative_to(root).as_posix())
        image = decode(path.read_bytes(), obj['colors'])
        updates[path] = encode(image['width'], image['height'], image['pixels'], colors, image['masked'])
    obj['colors'] = colors
    updates[palette_path] = dump(obj)
    # Generate every dependent resource against the proposed palette first.
    for rel, value in resource_updates(root, updates).items():
        updates[safe_path(root, rel)] = value
    backup = root.parent / (root.name + '.palette-backup.gro')
    require(not backup.exists(), 'palette backup already exists; move it before another migration')
    write_source_zip(backup, {p.relative_to(root).as_posix(): p.read_bytes() for p in root.rglob('*') if p.is_file() and not p.relative_to(root).as_posix().startswith('.git/')})
    commit_files(root, updates)
    return f'Applied shared palette without changing indices. Backup: {backup}'


def commit_files(root, updates):
    """Recover interrupted multi-file writes before another mutation is allowed."""
    journal = root / TRANSACTION
    cleanup = root / CLEANUP
    require(journal.resolve().is_relative_to(root.resolve()), 'transaction path escapes mod')
    require(not journal.exists() and not cleanup.exists(), 'unfinished transaction: run recover before editing')
    for path in updates:
        rel = path.relative_to(root).as_posix()
        safe_path(root, rel)
        require(not rel.casefold().startswith('.ssa-'), 'reserved transaction target')
    journal.mkdir()
    original = {}
    try:
        for index, path in enumerate(updates):
            rel = path.relative_to(root).as_posix()
            safe_path(root, rel)
            original[rel] = str(index) if path.exists() else None
            if path.exists():
                (journal / str(index)).write_bytes(path.read_bytes())
        write_atomic(journal / 'journal.json', dump(original))
        try:
            for path, value in updates.items():
                if value is None:path.unlink(missing_ok=True)
                else:write_atomic(path, value)
        except BaseException:
            recover(root)
            raise
        # Atomic rename is the commit point. Cleanup may fail halfway through;
        # the renamed workspace can never be mistaken for rollback metadata.
        os.replace(journal, cleanup)
    finally:
        if journal.exists() and not (journal / 'journal.json').exists():
            os.replace(journal, cleanup)  # Preparation failed before any target writes.
        if cleanup.exists():
            shutil.rmtree(cleanup)


def recover(root):
    journal = root / TRANSACTION
    cleanup = root / CLEANUP
    require(journal.resolve().is_relative_to(root.resolve()), 'transaction path escapes mod')
    require(cleanup.resolve().is_relative_to(root.resolve()), 'cleanup path escapes mod')
    require(journal.is_dir() or cleanup.is_dir(), 'no pending transaction')
    restored = False
    if cleanup.exists():
        shutil.rmtree(cleanup)
    if journal.exists():
        metadata = journal / 'journal.json'
        if metadata.exists():
            original = read_json(metadata)
            require(isinstance(original, dict), 'invalid recovery journal')
            updates = {}
            # Validate every backup before restoring any target. A failed restore
            # retains the complete journal and can safely be retried.
            for rel, backup in original.items():
                path = safe_path(root, rel)
                require(not rel.casefold().startswith('.ssa-'), 'reserved recovery target')
                require(backup is None or (isinstance(backup, str) and backup.isascii() and backup.isdigit()), 'invalid recovery entry')
                updates[path] = None if backup is None else (journal / backup).read_bytes()
            for path, data in updates.items():
                if data is None:
                    path.unlink(missing_ok=True)
                else:
                    write_atomic(path, data)
            restored = True
        os.replace(journal, cleanup)
        shutil.rmtree(cleanup)
    return 'Restored mod files from interrupted operation.' if restored else 'Removed inactive transaction workspace; mod files retained.'


def resource_updates(root, replacements=None):
    replacements = replacements or {}
    def read(rel):
        path = safe_path(root, rel)
        return replacements[path] if path in replacements else path.read_bytes()
    m = manifest(root)
    if root / 'mod.json' in replacements:
        m = json.loads(replacements[root / 'mod.json'])
    for rel in m['assets'].values():
        check_payload_paths(root,json.loads(read(rel)))
    selected = m['editor'].get('family', m['id'] + ':family/main')
    require(selected in m['assets'], 'missing editor texture family')
    obj = json.loads(read(m['assets'][selected]))
    require(obj['format']=='ssa.family','editor family must be a texture family')
    check_payload_paths(root,obj)
    palette=json.loads(read(m['assets'][obj.get('editor',{}).get('palette',m['editor']['palette'])]))['colors']
    output={'resources/PLAYPAL':palette_bytes(palette)}
    for color in range(256):
        output[f'resources/flats/SSA{color:03}.png']=encode(64,64,bytes([color])*4096,palette)
    aliases=set()
    for alias,material_id in obj['aliases'].items():
        require(re.fullmatch('[A-Za-z0-9_]{1,8}',alias) is not None,'invalid legacy texture alias')
        require(alias.upper() not in aliases,'duplicate texture alias: '+alias)
        aliases.add(alias.upper());mat=json.loads(read(m['assets'][material_id]))
        image=read(mat['image']);decode(image,palette)
        require('layers' not in mat and 'animation' not in mat,'materials must use a single static image')
        output['resources/textures/'+alias.upper()+'.png']=image
    # Remove only known generated outputs, never unrelated authoring files.
    old={'resources.zip'}
    for asset_id,rel in m['assets'].items():
        if json.loads(read(rel))['format']=='ssa.family':old.add('resources/'+asset_id.split(':',1)[1]+'.zip')
    resource_root=root/'resources'
    if resource_root.is_dir():
        for path in resource_root.rglob('*'):
            if path.is_file():
                rel=path.relative_to(root).as_posix()
                if re.fullmatch(r'resources/(?:flats/SSA[0-9]{3}|textures/[A-Za-z0-9_]{1,8})\.png',rel):old.add(rel)
    for rel in old:
        if rel not in output and safe_path(root,rel).is_file():output[rel]=None
    # Keep existing projects' editor schemas in step with backend validation.
    output.update({f'schemas/{kind}.schema.json': dump(schema(kind)) for kind in TEMPLATES})
    for rel in output:
        path = safe_path(root, rel)
        require(path.resolve() == root.resolve().joinpath(*rel.split('/')), 'generated resource path is redirected: ' + rel)
    return output


def refresh_resources(root, family=None):
    replacements = {}
    if family:
        m = manifest(root)
        require(family in m['assets'] and read_json(safe_path(root, m['assets'][family]))['format'] == 'ssa.family', 'unknown texture family')
        m['editor']['family'] = family
        replacements[root / 'mod.json'] = dump(m)
    generated = resource_updates(root, replacements)
    replacements.update({safe_path(root, rel): value for rel, value in generated.items()})
    commit_files(root, replacements)
    return 'Refreshed editor palette and texture resources.'


def zip_bytes(entries):
    # Fixed metadata and stored entries make output independent of zlib versions.
    with io.BytesIO() as target:
        with zipfile.ZipFile(target, 'w', compression=zipfile.ZIP_STORED) as archive:
            for path, data in sorted(entries.items()):
                info = zipfile.ZipInfo(path, (1980, 1, 1, 0, 0, 0))
                info.external_attr = 0o100644 << 16
                archive.writestr(info, data)
        target.seek(0)
        with zipfile.ZipFile(target) as archive:
            require(archive.testzip() is None and set(archive.namelist()) == set(entries), 'archive verification failed')
            require(all(archive.read(name) == data for name, data in entries.items()), 'archive payload verification failed')
        return target.getvalue()


def write_zip(output, entries):
    write_atomic(output, zip_bytes(entries))


def write_source_zip(output, entries):
    require(not any(name.casefold()==GENERATED_INDEX for name in entries),'reserved authoring-index.json')
    require(len(entries)<=4096 and all(len(data)<=MAX_FILE for data in entries.values()) and
            sum(map(len,entries.values()))<=MAX_PROJECT,'editable archive exceeds mod limits')
    data=zip_bytes(entries)
    require(len(data)<=MAX_PROJECT+MAX_FILE,'editable archive exceeds container limit')
    write_atomic(output,data)


def write_project_zip(output, entries):
    require(not any(name.casefold() == GENERATED_INDEX for name in entries), 'reserved authoring-index.json')
    index = {name: hashlib.sha256(data).hexdigest() for name, data in sorted(entries.items())}
    entries = dict(entries)
    entries[GENERATED_INDEX] = dump({'format':'ssa.editor.archive', 'version':1, 'files':index, 'runtimeReady':False})
    require(len(entries) <= 100000 and all(len(data) <= MAX_FILE for data in entries.values()) and
            sum(map(len, entries.values())) <= MAX_PROJECT, 'indexed archive exceeds mod limits')
    data = zip_bytes(entries)
    require(len(data) <= MAX_PROJECT + MAX_FILE, 'indexed archive exceeds container limit')
    write_atomic(output, data)


def validate_audio(path, kind, spatial=None):
    data = path.read_bytes()
    if kind == 'music':
        require(path.suffix.lower() == '.xm', 'music payload must use .xm')
        from xm_profile import validate as validate_xm
        validate_xm(data)
        return 'XM structures, FT2 commands and embedded mono samples checked; decoder timing/playback validation pending'
    require(path.suffix.lower() == '.wav', 'sound payload must use .wav')
    from sound_compiler import wave
    _, _, channels = wave(data)
    require(spatial != 'mono' or channels == 1, 'positioned sound requires mono PCM')
    return 'Bounded PCM WAV sample rate, duration, channels and chunk profile checked'


def validate(root, linked=False):
    loading_status('Checking definitions')
    errors, warnings, files, registry = [], [], {}, {}
    try:
        m = manifest(root)
        require(not (root / '.ssa-transaction').exists(), 'unfinished transaction: run recover before editing')
    except (ValueError, OSError, TypeError, KeyError, RecursionError) as e:
        return {'result':'fail', 'scope':'authoring-draft', 'assets':0, 'errors':[str(e)], 'warnings':[], 'runtimeReady':False}
    total = 0
    for path in root.rglob('*'):
        if path.is_dir():
            continue
        rel = path.relative_to(root).as_posix()
        if rel.startswith('.git/'):
            continue
        try:
            safe_path(root, rel)
            require(rel.casefold() != GENERATED_INDEX, 'reserved authoring path: ' + rel)
            key = rel.casefold()
            require(key not in files, 'case-fold path collision: ' + rel)
            size = path.stat().st_size
            require(size <= MAX_FILE, 'file exceeds editor limit: ' + rel)
            total += size
            require(total <= MAX_PROJECT, 'mod exceeds 256 MiB editor limit')
            files[key] = rel
        except ValueError as e:
            errors.append(str(e))
    for rel in m.get('graphics', {}).values():
        if files.get(rel.casefold()) != rel:
            errors.append('missing or wrong-case original graphics path: ' + rel)
    for number,(asset_id, rel) in enumerate(m['assets'].items()):
        loading_status('Checking definitions',number,len(m['assets']),start=0,end=2000)
        try:
            require(ID.fullmatch(asset_id) is not None and (linked or asset_id.startswith(m['id'] + ':')), 'invalid registered ID: ' + asset_id)
            path = safe_path(root, rel)
            require(files.get(rel.casefold()) == rel, 'missing or wrong-case definition path: ' + rel)
            obj = read_json(path)
            require(isinstance(obj, dict), 'definition must be an object: ' + rel)
            require(obj.get('id') == asset_id and type(obj.get('version')) is int and obj['version'] == 1, 'definition identity/version mismatch: ' + rel)
            require(isinstance(obj.get('format'), str), 'definition format must be a string: ' + rel)
            kind = obj.get('format', '').removeprefix('ssa.')
            require(obj.get('format') == 'ssa.' + kind and kind in TEMPLATES, 'unknown definition format: ' + rel)
            validate_shape(obj, schema(kind), rel)
            check_payload_paths(root, obj)
            registry[asset_id] = (kind, obj)
        except (ValueError, OSError, KeyError, TypeError) as e:
            errors.append(str(e))
    palette = None
    for target,replacement in m.get('sounds',{}).items():
        if replacement not in registry or registry[replacement][0]!='sound':errors.append('sound replacement must reference a sound definition: '+target)
    for target,replacement in m.get('soundtrack',{}).items():
        if replacement not in registry or registry[replacement][0]!='music':
            errors.append('soundtrack replacement must be a registered music definition: '+target)
    for target, replacement in m['overrides'].items():
        if replacement not in registry or registry[replacement][0] != 'material':
            errors.append('base wall replacement must be a registered material: ' + str(replacement))
    try:
        palette_id = m['editor']['palette']
        require(palette_id in registry and registry[palette_id][0] == 'palette', 'missing mod palette')
        palette = registry[palette_id][1]['colors']
        palette_bytes(palette)
        family_id = m['editor'].get('family', m['id'] + ':family/main')
        require(isinstance(family_id, str) and family_id in registry and registry[family_id][0] == 'family', 'missing editor texture family')
    except (ValueError, KeyError, TypeError) as e:
        errors.append(str(e))
    for asset_id, (kind, obj) in registry.items():
        try:
            selected_palette=obj.get("palette") if kind in ("map","cutscene") else obj.get("editor",{}).get("palette",m["editor"]["palette"])
            require(selected_palette in registry and registry[selected_palette][0]=="palette", "missing asset palette")
            asset_palette=registry[selected_palette][1]["colors"]
            check_definition(kind, obj, registry, files, root, safe_path, asset_palette)
            if kind == 'palette':
                palette_bytes(obj['colors'])
            for field, expected in REFERENCES.get(kind, {}).items():
                ref = obj[field]
                if not ref:
                    require(field not in REQUIRED_REFS.get(kind, []) or kind=='enemy' and obj.get('baseType',0), f'{asset_id}: missing {field}')
                elif ref.startswith('base:'):
                    warnings.append(f'{asset_id}: ROM reference requires runtime binding: {ref}')
                else:
                    require(ref in registry and registry[ref][0] == expected, f'{asset_id}: unresolved/wrong-type {field}: {ref}')
            if kind == 'music':
                require(obj['playbackProfile'] == 'ft2-v1' and obj['loop'] in ('repeat', 'finish'), 'unsupported music profile/loop policy')
            if kind == 'map' and obj['palette']:
                if obj['sourceMap']:
                    source_path = safe_path(root, obj['sourceMap'])
                    require(files.get(obj['sourceMap'].casefold()) == obj['sourceMap'], 'missing/wrong-case map source')
                    source = parse_map(read_source(source_path.read_bytes()))
                    for line in source['linedef']:
                        require(not line.get('dontpegbottom'),'low railings require migration')
                        back=line.get('sideback',-1)
                        if back>=0 and not line.get('blocking'):
                            require(all(source['sidedef'][i].get('texturemiddle','-')=='-' for i in (line['sidefront'],back)),
                                    'passable screens require migration')
                    for block in ('linedef','sector','thing'):
                        for element in source[block]:
                            for field, expected in {'user_ssa_trigger':'trigger','user_ssa_middle':'material','user_ssa_mover':'mover','user_ssa_hazard':'hazard'}.items():
                                if element.get(field):
                                    ref = element[field]
                                    require(ref in registry and registry[ref][0] == expected, 'unresolved/wrong-type map reference: ' + ref)
                    family = registry[obj['family']][1]
                    aliases = {alias.upper() for alias in family['aliases']}
                    for side in source['sidedef']:
                        for slot in ('texturetop', 'texturemiddle', 'texturebottom'):
                            texture = side.get(slot, '-')
                            require(isinstance(texture, str) and (texture == '-' or texture.upper() in aliases),
                                    'map texture is outside the selected family: ' + str(texture))
                    for thing in source['thing']:
                        placement = thing.get('type', 1)
                        require(placement in (1,2,3,100,101,102,103,104), 'unsupported SSA placement kind')
                        if placement >= 100:
                            ref = thing.get('user_ssa_definition', '')
                            expected = {100:'object',101:'enemy',102:'pickup',103:'emitter',104:'trigger'}[placement]
                            require(ref in registry and registry[ref][0] == expected, 'missing/wrong-type placement definition: ' + ref)
            if kind == 'family':
                seen = set()
                for alias, ref in obj['aliases'].items():
                    require(re.fullmatch('[A-Za-z0-9_]{1,8}', alias) is not None and alias.upper() not in seen, 'invalid/ambiguous texture alias')
                    seen.add(alias.upper())
                    require(ref in registry and registry[ref][0] == 'material', 'unresolved material alias')
                for ref in obj['materials'].values():
                    require(ref in registry and registry[ref][0] == 'material', 'unresolved family material')
            if 'collision' in obj:
                shape = obj['collision'].get('shape')
                require(shape in ('none', 'cylinder', 'box', 'oriented_box'), 'invalid collision shape')
                if shape != 'none':
                    for field in ('radius', 'height') if shape == 'cylinder' else ('width','height','depth'):
                        require(type(obj['collision'].get(field)) in (int,float) and obj['collision'][field] > 0, 'collision dimensions must be positive: ' + field)
                    warnings.append(asset_id + ': custom collider integration is pending')
            if kind == 'animation':
                for sequence in obj['sequences'].values():
                    require(isinstance(sequence, dict) and isinstance(sequence.get('frames'), list), 'invalid animation sequence')
                    for frame in sequence['frames']:
                        require(isinstance(frame, dict), 'animation frame must be an object')
                        require(type(frame.get('ticks')) is int and frame['ticks'] > 0, 'animation duration must be positive integer ticks')
                        if obj['sprite'] in registry:
                            require(frame.get('frame') in {f['name'] for f in registry[obj['sprite']][1]['frames']}, 'unknown animation frame')
            payload_fields = PAYLOADS.get(kind, [])
            for field in payload_fields:
                rel = obj[field]
                if kind == 'map' and not rel and obj['sourceMap']:
                    source = safe_path(root, obj['sourceMap'])
                    parse_map(read_source(source.read_bytes()))
                    warnings.append(asset_id + ': interchange checked only; use Compile Map Preview for static-sector topology and WOD0 validation')
                    continue
                require(rel, f'{asset_id}: missing {field}')
                path = safe_path(root, rel)
                require(files.get(rel.casefold()) == rel, 'missing/wrong-case payload: ' + rel)
                if field == 'image':
                    require(path.suffix.lower() == '.png', 'image payload must use .png')
                    image = decode(path.read_bytes(), asset_palette)
                    if kind == 'material':
                        mode = obj['opacity'].get('mode')
                        require(type(obj['opacity'].get('transparentIndex', 0)) is int and obj['opacity'].get('transparentIndex', 0) == 0, 'transparentIndex must be 0')
                        require(mode in ('opaque', 'masked', 'blend'), 'invalid opacity mode')
                        require(mode == 'blend' or image['masked'] == (mode == 'masked'), 'material opacity disagrees with PNG tRNS')
                    if kind in ('sprite', 'font'):
                        for frame in obj['frames'] if kind == 'sprite' else obj['glyphs'].values():
                            x, y, w, h = frame['rect']
                            require(all(type(v) is int for v in (x, y, w, h)) and x >= 0 and y >= 0 and w > 0 and h > 0 and
                                    x + w <= image['width'] and y + h <= image['height'], 'sprite rectangle outside atlas')
                            if kind == 'font':
                                require(type(frame.get('advance')) is int and frame['advance'] >= 0, 'invalid glyph advance')
                elif kind in ('music', 'sound'):
                    warnings.append(asset_id + ': ' + validate_audio(path, kind, obj.get('spatial')))
                else:
                    warnings.append(asset_id + ': WOD0 compilation/runtime validation is pending')
            if kind == 'material':
                from material_image import load
                load(root,obj,asset_palette,sys.modules[__name__])
                for rel in obj['mips']:
                    require(isinstance(rel, str) and files.get(rel.casefold()) == rel, 'missing/wrong-case mip payload')
                    mip = decode(safe_path(root, rel).read_bytes(), asset_palette)
                    require(mip['masked'] == image['masked'], 'mip mask policy differs')
        except (ValueError, KeyError, TypeError, OSError, struct.error) as e:
            errors.append(asset_id + ': ' + str(e))
    # Also check images not yet assigned to definitions, so editing errors are visible.
    images=[rel for rel in files.values() if rel.lower().endswith('.png')]
    for number,rel in enumerate(images):
        loading_status('Checking images',number,len(images),start=2000,end=10000)
        try:
            # Generated palette proxies/resources are cheap editor previews,
            # not independent authored assets. Validate them directly so the
            # 256 solid-color proxies cannot crowd real work out of the cache.
            image=decode(safe_path(root, rel).read_bytes(), None,cache=not rel.startswith('resources/'))
            require(any(image["palette"]==palette_bytes(v[1]["colors"]) for v in registry.values() if v[0]=="palette"), "PNG palette is not declared by this mod")
        except (ValueError, OSError) as e:
            errors.append(rel + ': ' + str(e))
    if images:loading_status('Checking images',len(images),len(images),start=2000,end=10000)
    warnings.append('Editor draft validation only: nested gameplay semantics, dependencies/overrides and runtime support are not certified.')
    return {'result': 'fail' if errors else 'pass', 'scope': 'authoring-draft', 'assets': len(registry),
            'errors': errors, 'warnings': sorted(set(warnings)), 'runtimeReady': False}


def pack(root, output):
    require(output.suffix.lower() in ('.gro','.ssm','.ssaproj'), 'editable mod archives use .gro')
    require(not output.resolve().is_relative_to(root.resolve()), 'write exports outside the mod directory')
    from declaration_editor import has_graph,export
    if has_graph(root,sys.modules[__name__]):return export(root,output,sys.modules[__name__])
    report = validate(root)
    require(not report['errors'], '\n'.join(report['errors']))
    entries = {}
    for path in root.rglob('*'):
        if path.is_file():
            rel = path.relative_to(root).as_posix()
            if rel.startswith('.git/'):
                continue
            require(rel.casefold() != GENERATED_INDEX and not rel.startswith('.ssa-'), 'reserved authoring path: ' + rel)
            safe_path(root, rel)
            entries[rel] = path.read_bytes()
    if output.suffix.lower()=='.ssaproj':write_project_zip(output, entries)
    else:
        from flat_mod import canonical_entries
        entries=canonical_entries(entries,sys.modules[__name__])
        write_source_zip(output, entries)
    return f'Saved {len(entries)} editable mod files to {output}.'


def publish_import(stage, root):
    """Publish a validated directory, tolerating bounded Windows sharing races."""
    import time
    for attempt in range(5):
        require(not root.exists(), 'import destination changed during publication')
        try:
            os.rename(stage, root)
            return
        except PermissionError as error:
            if getattr(error, 'winerror', None) not in (5, 32) or attempt == 4:
                raise
            time.sleep(.05 * (2 ** attempt))


def validate_archive_source(root):
    from declaration_editor import has_graph,archive_validation
    if has_graph(root,sys.modules[__name__]):
        from sprite_editor import source_files
        return archive_validation(source_files(root),sys.modules[__name__])
    return validate(root)


def unpack(source, root):
    """Validate editable or legacy indexed source before publishing a mod."""
    require(source.suffix.lower() in ('.gro','.ssm','.ssaproj'), 'select an editable mod archive (.gro)')
    if source.suffix.lower() in ('.gro','.ssm'):
        from package_resolver import snapshot
        require(not root.exists() or (root.is_dir() and not any(root.iterdir())), 'destination must be absent or empty')
        root.parent.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='.ssa-import-',dir=root.parent) as scratch:
            stage=Path(scratch)/'mod';snapshot(source,stage,sys.modules[__name__])
            report=validate_archive_source(stage);require(not report['errors'],'\n'.join(report['errors']))
            if root.exists():root.rmdir()
            publish_import(stage,root)
        return 'Opened editable mod: '+str(root)
    require(not root.exists() or (root.is_dir() and not any(root.iterdir())), 'destination must be absent or empty')
    require(source.stat().st_size <= MAX_PROJECT + MAX_FILE, 'archive exceeds size limit')
    with open_zip(source, 100000, MAX_PROJECT + MAX_FILE) as archive:
        infos = archive.infolist()
        require(len(infos) <= 100000, 'too many archive entries')
        files, total = {}, 0
        for info in infos:
            name = info.filename
            safe_path(root, name)
            require(not info.is_dir() and name.casefold() not in files, 'duplicate/case-colliding archive path')
            require(not name.startswith(('.git/', '.ssa-')), 'reserved archive path')
            require(info.compress_type in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED) and not info.flag_bits & 1, 'unsupported compression/encryption')
            require((info.external_attr >> 16) & 0o170000 in (0,0o100000), 'archive links are not supported')
            total += info.file_size
            require(info.file_size <= MAX_FILE and total <= MAX_PROJECT, 'archive expands beyond mod limits')
            files[name.casefold()] = name
        require(files.get(GENERATED_INDEX) == GENERATED_INDEX, 'missing archive index')
        index = json.loads(archive.read(GENERATED_INDEX), object_pairs_hook=unique_object, parse_int=bounded_integer, parse_float=finite_float,
                           parse_constant=lambda s: (_ for _ in ()).throw(ValueError('non-finite JSON number')))
        require(isinstance(index, dict) and isinstance(index.get('files'), dict), 'invalid archive index shape')
        require(index.get('format') == 'ssa.editor.archive' and type(index.get('version')) is int and index['version'] == 1, 'invalid archive index')
        require(set(index['files']) == set(files.values()) - {GENERATED_INDEX}, 'archive membership differs from index')
        root.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='.ssa-import-', dir=root.parent) as scratch:
            stage = Path(scratch) / 'project'
            stage.mkdir()
            for name, digest in index['files'].items():
                data = archive.read(name)
                require(hashlib.sha256(data).hexdigest() == digest, 'archive hash mismatch: ' + name)
                write_atomic(safe_path(stage, name), data)
            report = validate_archive_source(stage)
            require(not report['errors'], '\n'.join(report['errors']))
            if root.exists():
                root.rmdir()  # Verified empty destination only.
            publish_import(stage, root)
    return 'Restored verified authoring mod: ' + str(root)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command', choices=['export-arena', 'arena-maps', 'arena-play', 'arena-editor-open', 'arena-editor-check', 'arena-editor-save', 'import-original-map', 'declaration-editor-open', 'declaration-editor-check', 'declaration-editor-save', 'profile-editor-open', 'profile-editor-scan', 'profile-editor-check', 'profile-editor-save', 'atlas-editor-open', 'atlas-editor-check', 'atlas-editor-preview', 'atlas-editor-save', 'supported-catalog', 'package-editor-open', 'package-editor-check', 'package-editor-save', 'exit-editor-open', 'exit-editor-check', 'exit-editor-save', 'graphics-editor-open', 'graphics-editor-check', 'graphics-editor-preview', 'graphics-editor-save', 'encounter-editor-open', 'encounter-editor-check', 'encounter-editor-save', 'control-editor-open', 'control-editor-check', 'control-editor-save', 'actor-editor-open', 'actor-editor-check', 'actor-editor-preview', 'actor-editor-save', 'entry-editor-open', 'entry-editor-check', 'entry-editor-preview', 'entry-editor-save', 'story-editor-open', 'story-editor-check', 'story-editor-preview', 'story-editor-save', 'family-editor-open', 'family-editor-check', 'family-editor-preview', 'family-editor-save', 'audio-editor-open', 'audio-editor-check', 'audio-editor-save', 'material-editor-open', 'material-editor-preview', 'material-editor-save', 'sprite-editor-open', 'sprite-editor-save', 'retarget-map-snapshot', 'init', 'flatten', 'add', 'image', 'map', 'palette', 'validate', 'resources', 'recover', 'pack', 'unpack', 'families', 'maps', 'campaigns', 'catalog', 'compile-room', 'compile-map', 'compile-arena', 'compile-coop', 'compile-campaign', 'link-campaign', 'resolve-profile', 'base-graphics-project', 'import-original-assets', 'convert-graphics', 'base-graphics-catalog', 'base-texture-catalog', 'base-texture-project', 'compile-texture-overrides', 'export-mod'])
    parser.add_argument('project', nargs='?', type=Path, metavar='mod')
    parser.add_argument('--name', default='untitled')
    parser.add_argument('--kind', choices=sorted(TEMPLATES))
    parser.add_argument('--width', type=int, default=32)
    parser.add_argument('--height', type=int, default=32)
    parser.add_argument('--masked', action='store_true')
    parser.add_argument('--output', type=Path)
    parser.add_argument('--source', type=Path)
    parser.add_argument('--family')
    parser.add_argument('--map-id')
    parser.add_argument('--original-map', type=int, choices=range(16), default=0)
    parser.add_argument('--map-conversion', choices=['draft','adapted'], default='draft')
    parser.add_argument('--campaign-id')
    parser.add_argument('--rom', type=Path)
    parser.add_argument('--game', type=Path)
    parser.add_argument('--cache-dir', type=Path)
    parser.add_argument('--frames', type=int)
    parser.add_argument('--base-family', choices=['egypt', 'rome'], default='egypt')
    from base_graphics import SELECTIONS
    parser.add_argument('--graphics-select', choices=SELECTIONS, default='all')
    parser.add_argument('--import-mode', choices=['references','replacements'], default='references')
    args = parser.parse_args()
    try:
        if args.command in ('catalog','supported-catalog'):
            from catalog import SUPPORTED_DEFINITIONS
            print('\n'.join(sorted(TEMPLATES) if args.command=='catalog' else SUPPORTED_DEFINITIONS))
            return 0
        require(args.project is not None, 'mod directory is required')
        if args.command == 'arena-maps':
            from arena_editor import maps
            result=maps(args.project,sys.modules[__name__])
        elif args.command == 'export-arena':
            from arena_editor import export
            require(args.output is not None and args.map_id,'--map-id and --output are required')
            result=export(args.project,args.map_id,args.output,sys.modules[__name__],runtime=True)
        elif args.command == 'arena-play':
            from arena_editor import play
            result=play(args.project,args.map_id,args.rom,args.game,sys.modules[__name__],cache=args.cache_dir,frames=args.frames)
        elif args.command == 'arena-editor-open':
            from arena_editor import inspect
            result=inspect(args.project,args.name,args.output,sys.modules[__name__])
        elif args.command in ('arena-editor-check','arena-editor-save'):
            from arena_editor import edit
            require(args.source is not None,'--source is required')
            result=edit(args.project,args.source,sys.modules[__name__],args.command=='arena-editor-check')
        elif args.command == 'import-original-map':
            from original_maps import create
            require(args.rom is not None,'--rom is required')
            result=create(args.project,args.name,args.rom,args.original_map,sys.modules[__name__],args.map_conversion)
        elif args.command == 'declaration-editor-open':
            from declaration_editor import inspect
            result=inspect(args.project,args.output,sys.modules[__name__])
        elif args.command in ('declaration-editor-check','declaration-editor-save'):
            from declaration_editor import edit
            require(args.source is not None,'--source is required')
            result=edit(args.project,args.source,sys.modules[__name__],args.command=='declaration-editor-check')
        elif args.command == 'profile-editor-open':
            from profile_editor import inspect
            result=inspect(args.project,args.output,sys.modules[__name__])
        elif args.command in ('profile-editor-scan','profile-editor-check','profile-editor-save'):
            from profile_editor import edit
            require(args.source is not None,'--source is required')
            result=edit(args.project,args.source,sys.modules[__name__],args.command.rsplit('-',1)[1],args.output)
        elif args.command == 'atlas-editor-open':
            from atlas_editor import inspect
            result=inspect(args.project,args.name,args.output,sys.modules[__name__])
        elif args.command in ('atlas-editor-check','atlas-editor-preview','atlas-editor-save'):
            from atlas_editor import edit
            require(args.source is not None,'--source is required')
            require(args.command!='atlas-editor-preview' or args.output is not None,'--output is required')
            result=edit(args.project,args.source,sys.modules[__name__],args.command=='atlas-editor-check',args.output if args.command=='atlas-editor-preview' else None)
        elif args.command == 'package-editor-open':
            from package_editor import inspect
            result=inspect(args.project,args.output,sys.modules[__name__])
        elif args.command in ('package-editor-check','package-editor-save'):
            from package_editor import edit
            require(args.source is not None,'--source is required')
            result=edit(args.project,args.source,sys.modules[__name__],args.command=='package-editor-check')
        elif args.command == 'exit-editor-open':
            from exit_editor import inspect
            result=inspect(args.project,args.name,args.output,sys.modules[__name__])
        elif args.command in ('exit-editor-check','exit-editor-save'):
            from exit_editor import edit
            require(args.source is not None,'--source is required')
            result=edit(args.project,args.source,sys.modules[__name__],args.command=='exit-editor-check')
        elif args.command == 'graphics-editor-open':
            from graphics_editor import inspect
            require(args.rom is not None,'--rom is required')
            result=inspect(args.project,args.rom,args.output,sys.modules[__name__])
        elif args.command in ('graphics-editor-check','graphics-editor-preview','graphics-editor-save'):
            from graphics_editor import edit
            require(args.source is not None and args.rom is not None,'--source and --rom are required')
            require(args.command!='graphics-editor-preview' or args.output is not None,'--output is required')
            result=edit(args.project,args.source,args.rom,sys.modules[__name__],args.command=='graphics-editor-check',args.output if args.command=='graphics-editor-preview' else None,int(args.name) if args.command=='graphics-editor-preview' else 0)
        elif args.command == 'encounter-editor-open':
            from encounter_editor import inspect
            result=inspect(args.project,args.name,args.output,sys.modules[__name__])
        elif args.command in ('encounter-editor-check','encounter-editor-save'):
            from encounter_editor import edit
            require(args.source is not None,'--source is required')
            result=edit(args.project,args.source,sys.modules[__name__],args.command=='encounter-editor-check')
        elif args.command == 'control-editor-open':
            from control_editor import inspect
            result=inspect(args.project,args.name,args.output,sys.modules[__name__])
        elif args.command in ('control-editor-check','control-editor-save'):
            from control_editor import edit
            require(args.source is not None,'--source is required')
            result=edit(args.project,args.source,sys.modules[__name__],args.command=='control-editor-check')
        elif args.command == 'actor-editor-open':
            from actor_editor import inspect
            result=inspect(args.project,args.name,args.output,sys.modules[__name__])
        elif args.command in ('actor-editor-check','actor-editor-preview','actor-editor-save'):
            from actor_editor import edit
            require(args.source is not None,'--source is required')
            require(args.command!='actor-editor-preview' or args.output is not None,'--output is required')
            result=edit(args.project,args.source,sys.modules[__name__],args.command=='actor-editor-check',args.output if args.command=='actor-editor-preview' else None)
        elif args.command == 'entry-editor-open':
            from entry_editor import inspect
            result=inspect(args.project,args.name,args.output,sys.modules[__name__])
        elif args.command in ('entry-editor-check','entry-editor-preview','entry-editor-save'):
            from entry_editor import edit
            require(args.source is not None,'--source is required')
            require(args.command!='entry-editor-preview' or args.output is not None,'--output is required')
            result=edit(args.project,args.source,sys.modules[__name__],args.command=='entry-editor-check',args.output if args.command=='entry-editor-preview' else None)
        elif args.command == 'story-editor-open':
            from story_editor import inspect
            result=inspect(args.project,args.name,args.output,sys.modules[__name__])
        elif args.command in ('story-editor-check','story-editor-preview','story-editor-save'):
            from story_editor import edit
            require(args.source is not None,'--source is required')
            require(args.command!='story-editor-preview' or args.output is not None,'--output is required')
            result=edit(args.project,args.source,sys.modules[__name__],args.command=='story-editor-check',args.output if args.command=='story-editor-preview' else None,int(args.name) if args.command=='story-editor-preview' else 0)
        elif args.command == 'family-editor-open':
            from family_editor import inspect
            result=inspect(args.project,args.name,args.output,sys.modules[__name__])
        elif args.command in ('family-editor-check','family-editor-preview','family-editor-save'):
            from family_editor import edit
            require(args.source is not None,'--source is required')
            require(args.command!='family-editor-preview' or args.output is not None,'--output is required')
            result=edit(args.project,args.source,sys.modules[__name__],args.command=='family-editor-check',args.output if args.command=='family-editor-preview' else None,args.name)
        elif args.command == 'audio-editor-open':
            from audio_editor import inspect
            result=inspect(args.project,args.name,args.output,sys.modules[__name__])
        elif args.command in ('audio-editor-check','audio-editor-save'):
            from audio_editor import edit
            require(args.source is not None,'--source is required')
            result=edit(args.project,args.source,sys.modules[__name__],args.command=='audio-editor-check')
        elif args.command == 'material-editor-open':
            from material_editor import inspect
            result=inspect(args.project,args.name,args.output,sys.modules[__name__])
        elif args.command in ('material-editor-preview','material-editor-save'):
            from material_editor import edit
            require(args.source is not None,'--source is required')
            require(args.command!='material-editor-preview' or args.output is not None,'--output is required')
            result=edit(args.project,args.source,sys.modules[__name__],args.output if args.command=='material-editor-preview' else None)
        elif args.command == 'sprite-editor-open':
            from sprite_editor import inspect
            result=inspect(args.project,args.name,args.output,sys.modules[__name__])
        elif args.command == 'sprite-editor-save':
            from sprite_editor import apply
            require(args.source is not None,'--source is required')
            result=apply(args.project,args.source,sys.modules[__name__])
        elif args.command == 'retarget-map-snapshot':
            from map_references import snapshot
            result=snapshot(args.project,args.output,sys.modules[__name__])
        elif args.command == 'export-mod':
            from runtime_mod import export
            require(args.output is not None,'--output is required')
            result=export(args.project,args.output,sys.modules[__name__],args.campaign_id,args.rom)
        elif args.command == 'base-graphics-project':
            from base_graphics import create
            require(args.rom is not None,'--rom is required')
            result=create(args.project,args.name,args.rom,sys.modules[__name__],args.graphics_select)
        elif args.command == 'import-original-assets':
            from base_graphics import import_original
            require(args.rom is not None,'--rom is required')
            result=import_original(args.project,args.rom,sys.modules[__name__],args.graphics_select,args.import_mode)
        elif args.command == 'convert-graphics':
            from base_graphics import convert
            require(args.rom is not None and args.output is not None,'--rom and --output are required')
            result=convert(args.project,args.output,args.rom,sys.modules[__name__])
        elif args.command == 'base-graphics-catalog':
            from base_graphics import catalog
            from base_textures import read_rom
            result=json.dumps({k:{n:v for n,v in im.items() if n not in ('pixels','palette','parts')} for k,im in catalog(read_rom(args.project)).items()},indent=2)
        elif args.command == 'base-texture-catalog':
            from base_textures import describe
            result=json.dumps(describe(args.project,args.base_family),indent=2)
        elif args.command in ('base-texture-project','compile-texture-overrides'):
            from base_textures import create,export
            require(args.rom is not None,'--rom is required')
            if args.command=='base-texture-project':
                from base_graphics import create
                result=create(args.project,args.name,args.rom,sys.modules[__name__],args.base_family)
            else:
                require(args.output is not None,'--output is required')
                result=export(args.project,args.rom,args.output,sys.modules[__name__])
        elif args.command in ('link-campaign','resolve-profile'):
            from package_resolver import export,build
            if args.command=='link-campaign':
                require(args.output is not None,'--output is required');result=export(args.project,args.output,sys.modules[__name__])
            else:result=json.dumps(build(args.project,sys.modules[__name__])[1],indent=2)
        elif args.command == 'init':
            result = init(args.project, args.name)
        elif args.command == 'add':
            result = add(args.project, args.kind, args.name)
        elif args.command == 'image':
            require(0 < args.width <= 4096 and 0 < args.height <= 4096, 'dimensions must be 1..4096')
            result = new_image(args.project, args.name, args.width, args.height, args.masked)
        elif args.command == 'map':
            result = new_map(args.project, args.name)
        elif args.command == 'flatten':
            from flat_mod import flatten
            result = flatten(args.project,sys.modules[__name__],args.output)
        elif args.command == 'resources':
            result = refresh_resources(args.project, args.family)
        elif args.command in ('families', 'maps', 'campaigns'):
            m = manifest(args.project)
            kind = {'families':'ssa.family','maps':'ssa.map','campaigns':'ssa.campaign'}[args.command]
            print('\n'.join(asset for asset, rel in m['assets'].items() if read_json(safe_path(args.project, rel)).get('format') == kind))
            return 0
        elif args.command == 'unpack':
            require(args.source is not None, '--source is required')
            result = unpack(args.source, args.project)
        elif args.command == 'palette':
            result = apply_palette(args.project)
        elif args.command == 'recover':
            result = recover(args.project)
        elif args.command == 'pack':
            require(args.output is not None, '--output is required')
            result = pack(args.project, args.output)
        elif args.command == 'compile-coop':
            require(args.output is not None and args.campaign_id and args.source is not None,'--campaign-id, --source spawn-plan.json and --output are required')
            from coop_compiler import export
            result = export(args.project,args.campaign_id,args.source,args.output,sys.modules[__name__])
        elif args.command == 'compile-campaign':
            require(args.output is not None and args.campaign_id,'--campaign-id and --output are required')
            from campaign_compiler import export
            result = export(args.project,args.campaign_id,args.output,sys.modules[__name__])
        elif args.command in ('compile-room', 'compile-map', 'compile-arena'):
            require(args.output is not None and args.map_id, '--map-id and --output are required')
            if args.command == 'compile-arena':
                from map_compiler import export_arena as export
            elif args.command == 'compile-map':
                from map_compiler import export
            else:
                from room_compiler import export
            result = export(args.project,args.map_id,args.output,sys.modules[__name__])
        else:
            result = validate(args.project)
            print(json.dumps(result, indent=2))
            return 1 if result['errors'] else 0
        print(result)
        return 0
    except (ValueError, OSError, KeyError, TypeError, struct.error, RecursionError, zipfile.BadZipFile, zlib.error, EOFError) as e:
        print('SSA: ' + str(e), file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
