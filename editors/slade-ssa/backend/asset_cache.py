"""Disposable, content-addressed compiler artifacts; no executable cache data.

The active context is private to one source compilation. Runtime packages still
pass native admission. The cache lock protects reads/publication/eviction; callers
receive independent bytes, never paths that cleanup could invalidate.
"""
from contextlib import contextmanager
from contextvars import ContextVar
from collections import OrderedDict
import hashlib,json,os,re,stat,struct,time,zipfile
from pathlib import Path
from png_profile import require
from bounded_zip import open_zip

ACTIVE=ContextVar('ssa_asset_cache',default=None)
MAGIC=b'SSAART01'
OWNER=b'SSA compiler artifact cache v1\n'
MAX_ARTIFACT=8*1024*1024
MAX_CACHE=512*1024*1024
MAX_ENTRIES=1024
MAX_AGE=30*24*60*60
MAX_IMAGE_MEMORY=64*1024*1024
MAX_IMAGE_ENTRIES=8192
CATEGORIES=('map','material','image','graphics','sprite','wave','xm','presentation')


def key_value(value):
    """Typed, deterministic inputs: binary data contributes length and SHA-256."""
    if isinstance(value,(bytes,bytearray)):
        return ['bytes',len(value),hashlib.sha256(value).hexdigest()]
    if isinstance(value,dict):return ['object',[[k,key_value(v)] for k,v in sorted(value.items())]]
    if isinstance(value,(list,tuple)):return ['array',[key_value(v) for v in value]]
    return ['value',type(value).__name__,value]


def stage_result(category,inputs,build,members,validate=None):
    state=ACTIVE.get()
    if state is None:return build()
    key=hashlib.sha256(state['tool'].dump({'compiler':state['compiler'],'stage':category+'-v1',
                                         'inputs':key_value(inputs)})).hexdigest()
    if category=='image' and state.get('memory_images'):
        images=state['images'];cached=images.pop(key,None)
        if cached is not None:
            images[key]=cached;state['hits']+=1;state['imageHits']+=1
            return dict(cached[0])
        result=build()
        if validate:validate(result)
        state['misses']+=1;state['imageMisses']+=1
        size=sum(map(len,result.values()))
        if size<=MAX_IMAGE_MEMORY:
            while images and (len(images)>=MAX_IMAGE_ENTRIES or state['image_bytes']+size>MAX_IMAGE_MEMORY):
                _,(_,old_size)=images.popitem(last=False);state['image_bytes']-=old_size
            images[key]=(dict(result),size);state['image_bytes']+=size
        return result
    return artifact(state,key,build,members,category,validate)


def bytes_result(category,inputs,build,expected_size=None):
    if ACTIVE.get() is None:return build()
    def check(result):
        require(expected_size is None or len(result['data.bin'])==expected_size,'invalid compiled asset size')
    return stage_result(category,inputs,lambda:{'data.bin':build()},{'data.bin'},check)['data.bin']


def image_result(data,palette,build):
    if ACTIVE.get() is None:return build()
    def compile_image():
        image=build()
        return {'image.json':ACTIVE.get()['tool'].dump({k:image[k] for k in ('width','height','masked')}),
                'palette.bin':image['palette'],'pixels.bin':image['pixels']}
    def check(result):
        info=json.loads(result['image.json']);plte=result['palette.bin']
        require(isinstance(info,dict) and set(info)=={'width','height','masked'} and type(info['masked']) is bool and
                all(type(info[k]) is int and 1<=info[k]<=4096 for k in ('width','height')) and
                info['width']*info['height']==len(result['pixels.bin']) and len(plte)==768 and
                all(((v>>3)<<3|(v>>3)>>2)==v for v in plte),'invalid indexed image artifact')
        if palette is not None:
            from png_profile import palette_bytes
            require(plte==palette_bytes(palette),'invalid cached image palette')
    result=stage_result('image',[data,palette],compile_image,{'image.json','palette.bin','pixels.bin'},check)
    return dict(json.loads(result['image.json']),palette=result['palette.bin'],pixels=result['pixels.bin'])


def wave_result(data,build):
    if ACTIVE.get() is None:return build()
    def compile_wave():
        pcm,rate,channels=build()
        return {'pcm.bin':pcm,'format.bin':struct.pack('<II',rate,channels)}
    def check(result):
        from sound_compiler import RATES
        require(len(result['format.bin'])==8,'invalid cached PCM format')
        rate,channels=struct.unpack('<II',result['format.bin']);n=len(result['pcm.bin'])
        require(rate in RATES and channels in (1,2) and 0<n<=2*1024*1024 and n%(channels*2)==0 and
                n//(channels*2)<=rate*10,'invalid cached PCM data')
    result=stage_result('wave',data,compile_wave,{'pcm.bin','format.bin'},check)
    return (result['pcm.bin'],*struct.unpack('<II',result['format.bin']))


def xm_result(data,build):
    if ACTIVE.get() is None:return build()
    def check(result):
        info=json.loads(result['info.json'])
        limits={'channels':(1,32),'patterns':(1,256),'instruments':(0,128),'samples':(0,2048)}
        require(isinstance(info,dict) and set(info)==set(limits) and
                all(type(info[k]) is int and lo<=info[k]<=hi for k,(lo,hi) in limits.items()),'invalid XM artifact')
    result=stage_result('xm',data,lambda:{'info.json':ACTIVE.get()['tool'].dump(build())},{'info.json'},check)
    return json.loads(result['info.json'])


def sprite_columns(image,rect):
    x,y,w,h=rect
    require(all(type(v) is int for v in rect) and w>0 and h>0 and 0<=x<=image['width']-w and
            0<=y<=image['height']-h,'sprite frame outside image')
    return bytes_result('sprite',[image,rect],lambda:bytes(image['pixels'][(y+yy)*image['width']+x+xx]
                                                        for xx in range(w) for yy in range(h)),w*h)


def plain(path):
    try:status=path.lstat()
    except FileNotFoundError:return
    require(not stat.S_ISLNK(status.st_mode) and not getattr(status,'st_file_attributes',0)&0x400,
            'artifact cache links/reparse points are unsupported')


@contextmanager
def session(cache,compiler,tool,lock,*,memory_images=False):
    # Source compilation repeatedly validates thousands of small images. Keep
    # those decoded bytes locally instead of churning the smaller disk cache.
    # Whole prepared packages and expensive compiled stages remain persistent.
    state={'root':Path(cache)/'.artifacts-v1','compiler':compiler,'tool':tool,'lock':lock,
           'memory_images':memory_images,'images':OrderedDict(),'image_bytes':0,
           'hits':0,'misses':0,'pruned':0,**{kind+suffix:0 for kind in CATEGORIES for suffix in ('Hits','Misses')}}
    token=ACTIVE.set(state)
    try:yield state
    finally:ACTIVE.reset(token)


def dependencies(root,identity,tool):
    """Conservative transitive graph: definitions, file payloads and UDMF actors.

    Family aliases are dependencies even when currently unused. Exit destination
    maps belong to campaign assembly, not the geometry artifact for this map.
    """
    from catalog import PAYLOADS
    from map_source import parse,read_source
    manifest=tool.manifest(root);records={};seen=set()
    def payload(path):
        if path:records[path]=hashlib.sha256(tool.author_path(root,path).read_bytes()).hexdigest()
    def references(value):
        if isinstance(value,str) and value in manifest['assets']:visit(value)
        elif isinstance(value,dict):
            for key,child in value.items():
                if key!='exits':references(child)
        elif isinstance(value,list):
            for child in value:references(child)
    def visit(key):
        if key in seen:return
        seen.add(key);path=manifest['assets'][key];payload(path)
        obj=tool.read_json(tool.safe_path(root,path));kind=obj['format'].removeprefix('ssa.')
        for field in PAYLOADS.get(kind,[]):payload(obj[field])
        for field in ('mips','illustrations'):
            for path in obj.get(field,[]):payload(path)
        for panel in obj.get('panels',[]):payload(panel.get('image'))
        references(obj)
        if kind=='map' and obj.get('sourceMap'):
            payload(obj['sourceMap']);references(parse(read_source(tool.safe_path(root,obj['sourceMap']).read_bytes())))
    visit(identity)
    return records


def inventory(state):
    """Refresh directory metadata under the lock when another writer changed it.

    Publication is atomic, so cooperating writers change the directory stamp.
    Hits only touch record timestamps; an older eviction hint is harmless. Never
    use this inventory to admit an artifact: every read still validates its bytes.
    A new compilation always starts with a fresh enumeration.
    """
    root=state['root'];status=root.stat()
    stamp=(status.st_dev,status.st_ino,status.st_mtime_ns,status.st_ctime_ns)
    if state.get('inventory_stamp')==stamp:return
    entries={}
    # DirEntry supplies Windows enumeration metadata without per-file probes.
    with os.scandir(root) as listing:
        for entry in listing:
            if not re.fullmatch('[0-9a-f]{64}\\.bin',entry.name):continue
            status=entry.stat(follow_symlinks=False)
            require(not stat.S_ISLNK(status.st_mode) and not getattr(status,'st_file_attributes',0)&0x400,
                    'artifact cache links/reparse points are unsupported')
            if not stat.S_ISREG(status.st_mode):continue
            entries[entry.name]=(status.st_mtime,status.st_size)
    state['inventory']=entries;state['inventory_stamp']=stamp


def prune(state,keep,now=None):
    """Called after inventory/read/publication with the artifact lock held."""
    now=time.time() if now is None else now
    root=state['root'];entries=state['inventory']
    status=(root/keep).stat();entries[keep]=(status.st_mtime,status.st_size)
    total=sum(e[1] for e in entries.values());remaining=len(entries)
    for name,(touched,size) in sorted(entries.items(),key=lambda e:(e[1][0],e[0])):
        if name==keep:continue
        if now-touched<=MAX_AGE and total<=MAX_CACHE and remaining<=MAX_ENTRIES:continue
        path=root/name
        require(path.resolve().parent==root.resolve(),'artifact cleanup escaped owned directory')
        path.unlink(missing_ok=True);total-=size;remaining-=1;state['pruned']+=1
        del entries[name]
    status=root.stat()
    state['inventory_stamp']=(status.st_dev,status.st_ino,status.st_mtime_ns,status.st_ctime_ns)


def map_result(root,identity,campaign,tool,build):
    state=ACTIVE.get()
    if state is None:return build()
    key=hashlib.sha256(tool.dump({'compiler':state['compiler'],'kind':'map-v1','id':identity,
                                'campaign':campaign,'files':dependencies(root,identity,tool)})).hexdigest()
    return artifact(state,key,build,{'scene.bin','map.wod','preview.json'},'map')


@contextmanager
def cache_lock(state,path):
    if state.get('lock_depth',0):yield
    else:
        with state['lock'](path):
            state['lock_depth']=1
            try:yield
            finally:state['lock_depth']=0


def artifact(state,key,build,members,category,validate=None):
    tool=state['tool']
    directory=state['root']
    for parent in reversed([directory,*directory.parents]):plain(parent)
    directory.mkdir(parents=True,exist_ok=True)
    marker=directory/'owner';lockfile=directory/'cache.lock';output=directory/(key+'.bin')
    for path in (marker,lockfile,output):plain(path)
    with cache_lock(state,lockfile):
        if marker.exists():require(marker.read_bytes()==OWNER,'unrecognized artifact cache owner')
        else:
            require(all(p.name=='cache.lock' for p in directory.iterdir()),'refusing to adopt a nonempty artifact directory')
            tool.write_atomic(marker,OWNER)
        inventory(state)
        result=None
        try:
            with output.open('rb') as file:data=file.read(MAX_ARTIFACT+77)
            require(76<=len(data)<=MAX_ARTIFACT+76 and data[:8]==MAGIC and data[8:40]==bytes.fromhex(key)
                    and struct.unpack_from('<I',data,72)[0]==len(data)-76
                    and data[40:72]==hashlib.sha256(data[76:]).digest(),'invalid artifact cache record')
            with open_zip(data[76:],3,MAX_ARTIFACT) as archive:
                require(len(archive.infolist())==len(members) and set(archive.namelist())==members and
                        sum(i.file_size for i in archive.infolist())<=MAX_ARTIFACT,'invalid artifact members/size')
                result={name:archive.read(name) for name in archive.namelist()}
            if validate:validate(result)
        except (OSError,ValueError,TypeError,KeyError,RecursionError,struct.error,zipfile.BadZipFile):result=None
        if result is None:
            result=build()
            if validate:validate(result)
            # Legal large authoring inputs need not fit a disposable artifact.
            # Runtime map and asset size limits remain enforced by their compilers.
            state['misses']+=1;state[category+'Misses']+=1
            if sum(map(len,result.values()))>MAX_ARTIFACT:return result
            data=tool.zip_bytes(result)
            if len(data)>MAX_ARTIFACT:return result
            tool.write_atomic(output,MAGIC+bytes.fromhex(key)+hashlib.sha256(data).digest()+struct.pack('<I',len(data))+data)
        else:
            os.utime(output,None);state['hits']+=1;state[category+'Hits']+=1
        prune(state,output.name)
    return result


def material_result(material,palette,read,build):
    state=ACTIVE.get()
    if state is None:return build(read)
    paths={material['image']}
    files={path:read(path) for path in paths}
    # Large draft images remain valid authoring inputs; map admission stays strict.
    if any(len(data)<24 or struct.unpack_from('>I',data,16)[0]*struct.unpack_from('>I',data,20)[0]>MAX_ARTIFACT-4096 for data in files.values()):
        return build(files.__getitem__)
    shape={'image':material['image']}
    key=hashlib.sha256(state['tool'].dump({'compiler':state['compiler'],'kind':'material-v1','definition':shape,
        'palette':palette,'files':{p:hashlib.sha256(data).hexdigest() for p,data in sorted(files.items())}})).hexdigest()
    def compile_image():
        image=build(files.__getitem__)
        return {'image.json':state['tool'].dump({k:image[k] for k in ('width','height','masked')}),
                'palette.bin':image['palette'],'pixels.bin':image['pixels']}
    def check(result):
        info=json.loads(result['image.json'])
        from png_profile import palette_bytes
        require(isinstance(info,dict) and set(info)=={'width','height','masked'} and type(info['masked']) is bool and
                all(type(info[k]) is int and 1<=info[k]<=4096 for k in ('width','height')) and
                info['width']*info['height']==len(result['pixels.bin']) and result['palette.bin']==palette_bytes(palette),
                'invalid material artifact')
    result=artifact(state,key,compile_image,{'image.json','palette.bin','pixels.bin'},'material',check)
    return dict(json.loads(result['image.json']),pixels=result['pixels.bin'],palette=result['palette.bin'])
