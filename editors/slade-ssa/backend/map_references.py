"""Stable map identities, merge aliases and transactional editor save planning."""
import copy,struct
from png_profile import require

def aliases(obj):
    data=obj.get('user_ssa_aliases','').encode('utf-8');result=[]
    require(len(data)<=32768,'map identity aliases exceed 32 KiB')
    while data:
        end=data.find(b':');require(0<end<=3 and data[:end].isdigit(),'invalid map identity alias encoding')
        size=int(data[:end]);require(1<=size<=512 and str(size).encode()==data[:end] and end+1+size<=len(data),'invalid map identity alias length')
        try:value=data[end+1:end+1+size].decode('utf-8')
        except UnicodeError:raise ValueError('invalid map identity alias UTF-8')
        require(0<len(value)<=128 and value not in result,'invalid/duplicate map identity alias')
        result.append(value);require(len(result)<=64,'at most 64 merged identity aliases per element')
        data=data[end+1+size:]
    return result

def index(objects):
    result={}
    for i,obj in enumerate(objects):
        # Direct compiler callers retain numeric-only legacy tables without IDs.
        # Parsed UDMF still requires every primary identity in map_source.parse.
        for identity in ([obj['user_ssa_id']] if 'user_ssa_id' in obj else [])+aliases(obj):
            require(identity not in result,'ambiguous map identity: '+identity);result[identity]=i
    return result

def validate(source):
    seen=set()
    for kind in ('vertex','linedef','sidedef','sector','thing'):
        for obj in source[kind]:
            for identity in [obj['user_ssa_id'],*aliases(obj)]:
                require(identity not in seen,'ambiguous map identity: '+identity);seen.add(identity)

def bindings(obj):
    cfg=obj.get('gameplay',{});require(isinstance(cfg,dict),'gameplay must be an object')
    for field,key,kind in [('actors','activateSector','sector'),('movers','sector','sector'),('teleports','sector','sector'),('switches','line','linedef')]:
        values=cfg.get(field,[]);require(isinstance(values,list),'invalid gameplay reference table')
        for value in values:
            require(isinstance(value,dict),'invalid gameplay reference record')
            if key in value:yield value,key,kind
    encounters=cfg.get('encounters',{});require(isinstance(encounters,dict),'encounters must be an object')
    for value in encounters.values():
        require(isinstance(value,dict),'invalid encounter reference record')
        if 'activateSector' in value:yield value,'activateSector','sector'

def retarget(obj,before,after):
    """Keep authored names through merges, so undo can restore their old owners."""
    result=copy.deepcopy(obj);lookup={k:index(after[k]) for k in ('sector','linedef')}
    for record,key,kind in bindings(result):
        value=record[key]
        if type(value)is int:
            if key=='activateSector' and value==65535:continue
            require(0<=value<len(before[kind]),'old map reference index outside table')
            value=before[kind][value]['user_ssa_id'];record[key]=value
        require(isinstance(value,str) and value in lookup[kind],'map edit removed referenced '+kind+': '+str(value))
    # Multiple controls cannot silently collapse into one wall/moving sector.
    cfg=result.get('gameplay',{})
    for field,key,kind in [('movers','sector','sector'),('teleports','sector','sector'),('switches','line','linedef')]:
        targets=[lookup[kind][r[key]] for r in cfg.get(field,[])]
        require(len(targets)==len(set(targets)),'map merge combines conflicting '+field+' bindings')
    return result

def plan(entries,tool):
    """Private editor snapshot: before/<JSON and old map>, after.udmf, path.txt."""
    from map_source import parse,read_source
    path=entries['path.txt'].decode('utf-8')
    require(path and not path.startswith('/') and '\\' not in path and '..' not in path.split('/') and path.lower().endswith('.udmf'),'invalid edited map path')
    before=parse(read_source(entries['before/'+path]));after=parse(read_source(entries['after.udmf']))
    manifest=tool.parse_json(entries['before/mod.json'].decode('utf-8'));assets=manifest.get('assets',{})
    require(manifest.get('format')=='ssa.mod' and manifest.get('version')==1 and isinstance(assets,dict),'invalid map reference snapshot manifest')
    output={};matched=0
    for identity,rel in assets.items():
        require(isinstance(rel,str) and rel and not rel.startswith('/') and '\\' not in rel and '..' not in rel.split('/'),'invalid definition path')
        data=entries.get('before/'+rel);require(data is not None,'missing registered definition snapshot: '+rel)
        obj=tool.parse_json(data.decode('utf-8'))
        if obj.get('format')!='ssa.map' or obj.get('sourceMap')!=path:continue
        require(obj.get('id')==identity,'map definition identity mismatch');matched+=1
        edited=retarget(obj,before,after)
        if edited!=obj:output[rel]=tool.dump(edited)
    require(matched,'edited map is not registered in this mod')
    return output

def snapshot(source,output,tool):
    require(output is not None and source.resolve()!=output.resolve(),'retarget output must be separate from snapshot')
    require(source.stat().st_size<=269*1024*1024,'reference snapshot exceeds limit')
    data=source.read_bytes();require(len(data)>=12 and data[:8]==b'SSAREF01','invalid reference snapshot')
    count=struct.unpack_from('<I',data,8)[0];require(3<=count<=4098,'invalid reference snapshot count');at=12;total=0;entries={}
    for _ in range(count):
        require(at+8<=len(data),'truncated reference record');name_size,size=struct.unpack_from('<II',data,at);at+=8;total+=size
        require(0<name_size<=1024 and size<=32*1024*1024 and total<=264*1024*1024+1024 and at+name_size+size<=len(data),'invalid reference record size')
        name=data[at:at+name_size].decode('utf-8');at+=name_size
        require(name not in entries,'duplicate reference snapshot path');entries[name]=data[at:at+size];at+=size
    require(at==len(data),'trailing reference snapshot data')
    result=plan(entries,tool);tool.write_zip(output,result)
    return 'Retargeted '+str(len(result))+' map definitions.'
