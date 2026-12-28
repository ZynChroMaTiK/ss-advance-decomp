"""Versioned runtime delivery for admitted campaign and original-wall consumers."""
import hashlib
import re
import io
import zipfile
import struct
from png_profile import require
import base_textures

CAPS={'campaign':['indexed-world-v1','static-maps-v1','linear-campaign-v1'],
      'textures':['original-walls-v1'],'graphics':['original-graphics-v1'],
      'arena':['indexed-world-v1','custom-arena-v1']}
MAX_PACKAGE=65*1024*1024

def flatten(entries):
    """Expose compiled maps as files, never archives inside the delivery archive."""
    result={}
    for name,data in entries.items():
        if name.endswith('.zip'):
            with zipfile.ZipFile(io.BytesIO(data)) as archive:
                for child in archive.namelist():result['content/'+name[:-4]+'/'+child]=archive.read(child)
        else:result['content/'+name]=data
    return result

def content_digest(entries):
    records=bytearray(b'SSAFILE2')
    for name,data in sorted(entries.items()):
        encoded=name.encode('ascii')
        require(name.startswith('content/') and len(encoded)<64,'invalid compiled content path')
        records+=encoded.ljust(64,b'\0')+struct.pack('<I',len(data))+hashlib.sha256(data).digest()
    return hashlib.sha256(records).hexdigest()

def validate_metadata(identity,release,title):
    """Shared editor/export contract; native admission remains authoritative."""
    require(all(isinstance(v,str) for v in (identity,release,title)),'runtime metadata must use strings')
    require(re.fullmatch(r'[a-z][a-z0-9_-]{0,47}',identity) is not None and identity!='base','invalid runtime package ID')
    require(re.fullmatch(r'(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})',release) is not None,'runtime release must be exact major.minor.patch')
    require(0<len(title)<=127 and all(32<=ord(c)<=126 for c in title),'runtime title must be 1..127 printable ASCII characters')


def package(entries,kind,identity,release,title,tool,version=2):
    validate_metadata(identity,release,title)
    content=tool.zip_bytes(entries)
    require(len(content)<=(8 if kind=='textures' else 64)*1024*1024,'runtime content exceeds consumer limit')
    caps=list(CAPS[kind])
    if kind=='arena':
        require(version==2,'arena packages require runtime format v2')
        require(set(entries)=={'map.wod','preview.json','scene.bin','starts.bin'} and len(content)<=8*1024*1024,'arena requires exactly four bounded compiled members')
        starts=entries['starts.bin'];require(len(starts)>=16 and starts[:8] in (b'SSAAST01',b'SSAAST02'),'invalid compiled arena starts')
        if starts[:8]==b'SSAAST02':caps.append('arena-items-v1')
    if kind=='graphics' and 'graphics.bin' not in entries:caps=[]
    if 'original-music.bin' in entries:
        require(version==2 and kind in ('graphics','campaign'),'original XM requires v2 replacements or campaign')
        caps.append('original-xm-v1')
    if 'original-sounds.bin' in entries:
        require(version==2 and kind in ('graphics','campaign'),'original sounds require v2 replacements or campaign')
        caps.append('original-sounds-v1')
    if kind=='campaign' and 'sounds.bin' in entries:
        caps.append('campaign-sounds-v1')
        if len(entries['sounds.bin'])>=16 and struct.unpack_from('<H',entries['sounds.bin'],12)[0]:caps.append('ambient-emitters-v1')
    if kind=='campaign' and 'graphics.bin' in entries:
        require(version==2,'combined campaign replacements require runtime format v2')
        caps.extend(['campaign-replacements-v1','original-graphics-v1'])
        if entries['graphics.bin'][:8] in (b'SSAGFX02',b'SSAGFX03'):caps.append('surface-decals-v1')
    if kind=='graphics' and entries.get('graphics.bin',b'')[:8] in (b'SSAGFX02',b'SSAGFX03'):caps.append('surface-decals-v1')
    if kind=='campaign' and 'music.bin' in entries:caps.append('xm-music-v1')
    if kind=='campaign' and entries.get('music.bin',b'')[:8]==b'SSAXM002':caps.append('event-music-v1')
    if kind=='campaign' and 'presentation.bin' in entries:caps.append('campaign-presentation-v1')
    if kind=='campaign':
        for name,data in entries.items():
            if name.endswith('.zip'):
                with zipfile.ZipFile(io.BytesIO(data)) as archive:
                    scene=archive.read('scene.bin');magic=scene[:8]
                    if (magic==b'SSAMAP02' or magic==b'SSAMAP03' and scene[50]==1) and 'static-sprites-v1' not in caps:
                        caps.append('static-sprites-v1')
                    if magic==b'SSAMAP03' and 'masked-portals-v1' not in caps:caps.append('masked-portals-v1')
                    if magic==b'SSAMAP04':
                        if scene[51]&8 and 'decorative-sprites-v1' not in caps:caps.append('decorative-sprites-v1')
                        if scene[51]&2 and 'region-events-v1' not in caps:caps.append('region-events-v1')
                        if scene[51]&1 and 'wide-coordinates-v1' not in caps:caps.append('wide-coordinates-v1')
                        if scene[50]&128 and 'sector-teleports-v1' not in caps:caps.append('sector-teleports-v1')
                        if scene[51]&32 and 'sector-tree-v1' not in caps:caps.append('sector-tree-v1')
                        if scene[50]&32 and 'architecture-v1' not in caps:caps.append('architecture-v1')
                        if scene[50]&16 and 'use-switches-v1' not in caps:caps.append('use-switches-v1')
                        if scene[50]&4 and 'sector-movers-v1' not in caps:caps.append('sector-movers-v1')
                        if 'original-gameplay-v1' not in caps:caps.append('original-gameplay-v1')
                        if scene[50]&1 and 'static-sprites-v1' not in caps:caps.append('static-sprites-v1')
                        if scene[50]&2 and 'masked-portals-v1' not in caps:caps.append('masked-portals-v1')
    require(version in (1,2),'unsupported runtime package version')
    require(kind!='graphics' or version==2,'original graphics require runtime format v2')
    files=flatten(entries) if version==2 else {'content.zip':content}
    manifest={'format':'ssa.runtime-mod','version':version,'id':identity,'release':release,'title':title,'kind':kind,
              'requiredCapabilities':caps,'baseRomSha256':base_textures.SHA256,
              'payload':'content/' if version==2 else 'content.zip',
              'payloadSha256':content_digest(files) if version==2 else hashlib.sha256(content).hexdigest()}
    result={'mod.json':tool.dump(manifest),**files}
    require(len(tool.zip_bytes(result))<=MAX_PACKAGE,'runtime package exceeds 65 MiB')
    return result

def export(source,output,tool,campaign_id=None,rom=None):
    require(output.suffix.lower()=='.ssamod','runtime export requires .ssamod')
    require(output.resolve()!=source.resolve() and not output.resolve().is_relative_to(source.resolve()),'runtime output would modify its source')
    if rom is not None:require(output.resolve()!=rom.resolve(),'runtime output would modify ROM')
    if source.is_file():
        require(campaign_id is None and rom is None,'linked profile export does not take --campaign-id or --rom')
        import package_resolver as resolver
        profile=tool.read_json(source)
        for value in profile.get('packages',[]) if isinstance(profile,dict) else []:
            if isinstance(value,str):
                path=(source.parent/value).resolve()
                require(output.resolve()!=path and not output.resolve().is_relative_to(path),'runtime output would modify a source package')
        entries,lock,_=resolver.build(source,tool);identity=lock['resolvedCampaign'].split(':',1)[0]
        release=next(p['release'] for p in lock['packages'] if p['id']==identity)
        title=entries['campaign.bin'][144:272].split(b'\0',1)[0].decode('ascii');kind='campaign'
    else:
        m=tool.manifest(source);identity,release,title=m['id'],m['release'],m['title']
        if campaign_id and (m.get('graphics') or m.get('soundtrack') or m.get('sounds')):
            require(rom is not None,'combined campaign export requires --rom')
            from campaign_compiler import compile_campaign
            from base_graphics import compile_overrides
            entries=compile_campaign(source,campaign_id,tool)
            if m.get('graphics'):entries['graphics.bin']=compile_overrides(source,rom,tool)['graphics.bin']
            if m.get('soundtrack'):
                from original_music import compile_bank
                entries['original-music.bin']=compile_bank(source,tool)
            if m.get('sounds'):
                from sound_compiler import original
                entries['original-sounds.bin']=original(source,tool)
            kind='campaign'
        elif m.get('graphics') or m['overrides'] or m.get('soundtrack') or m.get('sounds'):
            from original_music import compile_replacements
            require(rom is not None and campaign_id is None,'original graphics export requires --rom and no campaign')
            entries=compile_replacements(source,rom,tool);kind='graphics'
        else:
            require(campaign_id and rom is None,'campaign export requires --campaign-id and no --rom')
            from campaign_compiler import compile_campaign
            entries=compile_campaign(source,campaign_id,tool);kind='campaign'
    tool.write_zip(output,package(entries,kind,identity,release,title,tool))
    suffix=' --level N (matching original family)' if kind=='textures' else ''
    return f'Exported runtime mod: {output}\n{identity} {release}: {kind}. Run with --mod "{output}"{suffix}. Original profiles stay disabled.'
