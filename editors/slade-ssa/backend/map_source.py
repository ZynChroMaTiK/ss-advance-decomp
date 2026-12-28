"""Restricted SSA UDMF authoring interchange; does not pretend to compile WOD0."""
import json
import math
import re
import io
import zipfile
import zlib

from png_profile import require
from bounded_zip import open_zip

TOKEN = re.compile(r'\s+|//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|[A-Za-z_][A-Za-z0-9_]*|[-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?|[{}=;]', re.S)
KINDS = ('vertex', 'linedef', 'sidedef', 'sector', 'thing')
FIELDS = {
    'vertex': {'x', 'y'},
    'linedef': {'v1', 'v2', 'sidefront', 'sideback', 'blocking', 'twosided', 'dontpegtop', 'dontpegbottom'},
    'sidedef': {'sector', 'offsetx', 'offsety', 'texturetop', 'texturemiddle', 'texturebottom'},
    'sector': {'heightfloor', 'heightceiling', 'texturefloor', 'textureceiling', 'lightlevel'},
    'thing': {'x', 'y', 'height', 'angle', 'type'},
}


def make_zip(text, name='MAP01'):
    entries = [(name, b''), ('TEXTMAP', text.encode('utf-8')), ('ENDMAP', b'')]
    data = io.BytesIO()
    with zipfile.ZipFile(data, 'w', compression=zipfile.ZIP_STORED) as archive:
        for entry, content in entries:
            info = zipfile.ZipInfo(entry, (1980,1,1,0,0,0))
            info.external_attr = 0o100644 << 16
            archive.writestr(info, content)
    return data.getvalue()


def read_zip(data):
    require(len(data) <= 32 * 1024 * 1024, 'map ZIP exceeds limit')
    try:
        with open_zip(data, 3, 32 * 1024 * 1024) as archive:
            entries = archive.infolist()
            require(len(entries) == 3 and entries[1].filename == 'TEXTMAP' and entries[2].filename == 'ENDMAP', 'expected one SSA map in ZIP')
            require(re.fullmatch('[A-Za-z0-9_]{1,32}', entries[0].filename) is not None and entries[0].filename not in ('TEXTMAP','ENDMAP'), 'invalid map marker')
            require(entries[0].file_size == entries[2].file_size == 0, 'map markers must be empty')
            require(all(e.compress_type in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED) and not e.flag_bits & 1 for e in entries), 'unsupported ZIP compression/encryption')
            require(entries[1].file_size <= 8 * 1024 * 1024, 'map text exceeds limit')
            for e in (entries[0],entries[2]):
                archive.read(e)
            return archive.read(entries[1]).decode('utf-8')
    except (zipfile.BadZipFile, RuntimeError, zlib.error, EOFError) as error:
        raise ValueError('invalid SSA map ZIP: ' + str(error)) from error


def encode_source(text):
    """Canonical editable map: one UTF-8 .udmf file, no nested container."""
    data=text.encode('utf-8')
    require(len(data)<=8*1024*1024,'map text exceeds limit')
    return data


def read_source(data):
    """Read flat UDMF; retain bounded import of legacy three-entry map ZIPs."""
    if data.startswith(b'PK'):return read_zip(data)
    require(len(data)<=8*1024*1024,'map text exceeds limit')
    return data.decode('utf-8')


def room():
    text = 'namespace = "SSA";\n'
    blocks = []
    for i, (x, y) in enumerate(((0, 0), (0, 256), (256, 256), (256, 0))):
        blocks.append(('vertex', dict(x=x, y=y, user_ssa_id=f'vertex-{i}')))
    blocks.append(('sector', dict(heightfloor=0, heightceiling=128, texturefloor='SSA008',
                                  textureceiling='SSA016', lightlevel=255, user_ssa_id='sector-0')))
    for i in range(4):
        blocks.append(('sidedef', dict(sector=0, texturemiddle='SSAWALL', user_ssa_id=f'side-{i}')))
        blocks.append(('linedef', dict(v1=i, v2=(i+1) % 4, sidefront=i, blocking=True, user_ssa_id=f'line-{i}')))
    blocks.append(('thing', dict(x=128, y=128, angle=0, type=1, user_ssa_id='start-0', user_ssa_elevation='floor_relative')))
    for kind, values in blocks:
        text += kind + '\n{\n' + ''.join(f'    {key} = {json.dumps(value)};\n' for key, value in values.items()) + '}\n'
    return text


def parse(text):
    require(len(text) <= 8 * 1024 * 1024, 'UDMF source exceeds editor limit')
    tokens, pos = [], 0
    for match in TOKEN.finditer(text):
        require(match.start() == pos, f'invalid UDMF token near offset {pos}')
        token = match.group()
        if not token.isspace() and not token.startswith(('//', '/*')):
            tokens.append(token)
        pos = match.end()
    require(pos == len(text), 'truncated UDMF token')
    index = 0

    def take(expected=None):
        nonlocal index
        require(index < len(tokens), 'unexpected end of UDMF')
        value = tokens[index]
        index += 1
        require(expected is None or value == expected, 'expected UDMF token ' + str(expected))
        return value

    def value():
        token = take()
        if token.startswith('"'):
            return json.loads(token)
        if token in ('true', 'false'):
            return token == 'true'
        number = float(token)
        require(math.isfinite(number), 'non-finite UDMF coordinate')
        return int(number) if number.is_integer() else number

    take('namespace'); take('=')
    namespace = value()
    require(isinstance(namespace, str) and namespace.upper() == 'SSA', 'UDMF namespace must be SSA')
    take(';')
    result = {kind: [] for kind in KINDS}
    identities = set()
    while index < len(tokens):
        kind = take()
        require(kind in KINDS, 'unsupported UDMF block: ' + kind)
        take('{')
        obj = {}
        while True:
            require(index < len(tokens), 'truncated UDMF block')
            if tokens[index] == '}':
                break
            key = take()
            require(key not in obj, 'duplicate UDMF property')
            extensions = {'user_ssa_id'} | {
                'linedef': {'user_ssa_trigger','user_ssa_middle','user_ssa_aliases'},
                'sector': {'user_ssa_mover','user_ssa_hazard','user_ssa_exit','user_ssa_surface','user_ssa_aliases'},
                'thing': {'user_ssa_definition','user_ssa_elevation','user_ssa_group'},
            }.get(kind, set())
            require(key in FIELDS[kind] or key in extensions, 'unsupported SSA UDMF property: ' + key)
            take('='); obj[key] = value(); take(';')
            require(index < len(tokens), 'truncated UDMF block')
        take('}')
        identity = obj.get('user_ssa_id')
        require(isinstance(identity, str) and 0 < len(identity) <= 128 and identity not in identities, 'missing/duplicate stable source ID; assign a unique user_ssa_id')
        identities.add(identity)
        if kind in ('vertex', 'thing'):
            require('x' in obj and 'y' in obj, 'missing required X/Y coordinate')
        for key in (extensions & obj.keys()):
            require(isinstance(obj[key], str), 'SSA property must be a string: ' + key)
        for field in ('x', 'y', 'height', 'heightfloor', 'heightceiling', 'offsetx', 'offsety'):
            if field in obj:
                require(type(obj[field]) is int and -32768 <= obj[field] <= 32767, 'WOD0 coordinate must be a signed 16-bit integer: ' + field)
        for field in ('blocking','twosided','dontpegtop','dontpegbottom'):
            if field in obj:
                require(type(obj[field]) is bool, 'map flag must be boolean: ' + field)
        if kind == 'thing':
            require(type(obj.get('type',1)) is int and obj.get('type',1) in (1,2,3,100,101,102,103,104), 'unsupported SSA placement kind')
            require(type(obj.get('angle',0)) is int and 0 <= obj.get('angle',0) <= 359, 'heading must be integer degrees 0..359')
            require(obj.get('user_ssa_elevation','floor_relative') in ('floor_relative','absolute'), 'unknown elevation policy')
        if 'lightlevel' in obj:
            require(type(obj['lightlevel']) is int and 0 <= obj['lightlevel'] <= 255, 'lightlevel must be 0..255')
        result[kind].append(obj)
    require(result['sector'] and result['vertex'], 'map needs geometry')
    from map_references import validate as validate_identities
    validate_identities(result)
    for side in result['sidedef']:
        require(type(side.get('sector')) is int and 0 <= side['sector'] < len(result['sector']), 'invalid side sector index')
    for line in result['linedef']:
        for field in ('v1', 'v2'):
            require(type(line.get(field)) is int and 0 <= line[field] < len(result['vertex']), 'invalid line vertex index')
        require(line['v1'] != line['v2'], 'zero-length line')
        start, end = (result['vertex'][line[field]] for field in ('v1','v2'))
        require((start['x'],start['y']) != (end['x'],end['y']), 'zero-length line coordinates')
        for field in ('sidefront', 'sideback'):
            side = line.get(field, -1)
            require(type(side) is int and -1 <= side < len(result['sidedef']), 'invalid line side index')
        require(line.get('sidefront', -1) >= 0, 'line needs front side')
    for sector in result['sector']:
        require(sector.get('heightfloor', 0) < sector.get('heightceiling', 128), 'floor must be below ceiling')
        for field in ('texturefloor', 'textureceiling'):
            value = sector.get(field)
            require(isinstance(value, str) and re.fullmatch(r'SSA\d{3}', value) is not None and int(value[3:]) < 256, 'invalid floor/ceiling palette proxy')
    return {'format': 'ssa.map-source.interchange', 'version': 1, 'namespace': 'SSA', **result,
            'editor': {'compiled': False, 'note': 'Validated interchange only; topology/BSP and WOD0 compilation require the separate room compiler.'}}


def normalize_legacy_portals(text):
    """Preserve indices and movement when importing old line policies."""
    source=parse(text)
    changes=[]
    for i,line in enumerate(source['linedef']):
        if line.get('dontpegbottom'):
            del line['dontpegbottom']
            changes.append(dict(kind='removed-bottom-peg',line=i))
        back=line.get('sideback',-1)
        if back<0 or line.get('blocking',False):
            continue
        sides=[source['sidedef'][j] for j in (line['sidefront'],back)]
        middles=[side.get('texturemiddle','-') for side in sides]
        if any(value!='-' for value in middles):
            changes.append(dict(kind='opened-screen',line=i,originalMiddles=middles))
            for side in sides:
                side['texturemiddle']='-'
    if not changes:
        return text,changes
    parts=['namespace = "SSA";\n']
    for kind in KINDS:
        for row in source[kind]:
            parts.append(kind+'\n{\n')
            parts.extend(f'    {k} = {json.dumps(v,ensure_ascii=False)};\n' for k,v in row.items())
            parts.append('}\n')
    updated=''.join(parts)
    require(parse(updated)==source,'map serialization changed references')
    return updated,changes
