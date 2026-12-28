"""Structured audio inspectors, using existing source/native consumer contracts."""
import copy,math,struct
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import require
from sprite_editor import source_files,digest,bounded_updates
import sound_compiler,event_music,original_music
from xm_profile import validate as validate_xm

MAGIC=b'SSAAED01';MAX_STATE=65536
FIELDS={'music':['module','gain','loop'],'sound':['sample','gain','spatial','loop','priority','voiceLimit'],
        'emitter':['sound','radius','loop','activation'],'map':['level']}
TABLES={'music':{'fields':(2,3)},'sound':{'fields':(2,6)},'emitter':{'fields':(2,4)},
        'map':{'fields':(2,1),'musicEvents':(2,64),'soundEvents':(2,64),'ambientEmitters':(6,16)},
        'replacements':{'soundtrack':(2,24),'sounds':(2,110)}}


def context(files,path,tool):
    root=FrozenPath(files)
    try:m=tool.manifest(root)
    except ValueError:m=tool.manifest(root,graph=True)
    if path=='mod.json':return root,m,m,'replacements'
    require(path in m['assets'].values(),'select a registered music, sound, emitter or map definition (or mod.json)')
    obj=tool.read_json(tool.safe_path(root,path));require(isinstance(obj,dict),'definition must be an object')
    kind=obj.get('format','').removeprefix('ssa.')
    require(kind in FIELDS and obj.get('format')=='ssa.'+kind and type(obj.get('version')) is int and obj['version']==1 and
            m['assets'].get(obj.get('id'))==path,'select a supported audio or map definition')
    if kind=='music':require(obj.get('playbackProfile')=='ft2-v1' and not obj.get('cues'),'only ft2-v1 music without cues is supported')
    if kind=='map':require(isinstance(obj.get('music'),dict) and set(obj['music'])<={'level'},'map music supports only the level slot')
    return root,m,obj,kind


def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and state['kind'] in TABLES and isinstance(state['tables'],dict) and
            set(state['tables'])==set(TABLES[state['kind']]),'invalid audio editor tables')
    def text(value):
        require(isinstance(value,str) and (not value or value.isprintable()) and len(value.encode('utf-8'))<=1024,'invalid audio editor text')
        data=value.encode('utf-8');return struct.pack('<I',len(data))+data
    result=MAGIC+state['digest']+text(state['path'])+text(state['kind'])+struct.pack('<I',len(state['tables']))
    for name,(columns,limit) in TABLES[state['kind']].items():
        rows=state['tables'][name];require(isinstance(rows,list) and len(rows)<=limit,'audio table exceeds row limit')
        result+=text(name)+struct.pack('<II',columns,len(rows))
        for row in rows:
            require(isinstance(row,list) and len(row)==columns,'invalid audio row')
            for value in row:result+=text(value)
    require(len(result)<=MAX_STATE,'audio editor state exceeds 64 KiB');return result


def unpack(data):
    require(56<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid audio editor state');at=40
    def word():
        nonlocal at
        require(at+4<=len(data),'truncated audio editor state');n=struct.unpack_from('<I',data,at)[0];at+=4;return n
    def text():
        nonlocal at
        n=word();require(n<=1024 and at+n<=len(data),'invalid audio string');value=data[at:at+n].decode('utf-8');at+=n
        require(not value or value.isprintable(),'invalid audio editor text');return value
    state=dict(digest=data[8:40],path=text(),kind=text(),tables={});count=word()
    require(state['kind'] in TABLES and count==len(TABLES[state['kind']]),'invalid audio editor kind/count')
    for _ in range(count):
        name=text();columns=word();rows=word()
        require(name not in state['tables'] and name in TABLES[state['kind']] and columns==TABLES[state['kind']][name][0] and rows<=TABLES[state['kind']][name][1],'invalid audio table')
        state['tables'][name]=[[text() for _ in range(columns)] for _ in range(rows)]
    require(at==len(data),'trailing audio editor data');pack(state);return state


def events(obj):
    cfg=obj.get('gameplay',{});require(isinstance(cfg,dict),'invalid gameplay settings')
    rows=cfg.get('events',[]);require(isinstance(rows,list) and len(rows)<=64,'audio bindings require at most 64 existing events')
    require(all(isinstance(e,dict) and isinstance(e.get('id'),str) and 0<len(e['id'])<=64 and e['id'].isprintable() for e in rows),'invalid existing event IDs')
    names=[e['id'] for e in rows];require(len(names)==len(set(names)),'duplicate existing event IDs');return names


def inspect(source,path,output,tool):
    files=source_files(source);root,m,obj,kind=context(files,path,tool)
    def string(value):return str(value).lower() if isinstance(value,bool) else str(value)
    tables={}
    if kind in FIELDS:tables['fields']=[[key,string(obj['music'].get('level','') if kind=='map' else obj[key])] for key in FIELDS[kind]]
    if kind=='map':
        for name in ('musicEvents','soundEvents'):tables[name]=[[key,value] for key,value in obj.get(name,{}).items()]
        rows=obj.get('ambientEmitters',[])
        require(isinstance(rows,list) and all(isinstance(r,dict) and {'emitter','x','y','z'}<=set(r) and set(r)<={'emitter','x','y','z','afterEvent','stopEvent'} for r in rows),'unsupported ambient placement fields')
        tables['ambientEmitters']=[[string(r.get(key,'')) for key in ('emitter','x','y','z','afterEvent','stopEvent')] for r in rows]
    if kind=='replacements':
        for name in ('soundtrack','sounds'):tables[name]=[[key,value] for key,value in sorted(obj.get(name,{}).items())]
    state=dict(digest=digest(files),path=path,kind=kind,tables=tables)
    options={'xm':[],'wav':[],'music':[],'sound':[],'emitter':[],'event':events(obj) if kind=='map' else []}
    for name in files:
        if name.isprintable() and not name.startswith('resources/') and name.lower().endswith(('.xm','.wav')):options['xm' if name.lower().endswith('.xm') else 'wav'].append(name)
    for identity,rel in m['assets'].items():
        value=tool.read_json(tool.safe_path(root,rel));require(isinstance(value,dict),'asset definition must be an object')
        asset_kind=value.get('format','').removeprefix('ssa.')
        if asset_kind in ('music','sound','emitter'):options[asset_kind].append(identity)
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'editor snapshot must be outside the mod')
    tool.write_zip(output,{'state.bin':pack(state),**{key+'.txt':'\n'.join(sorted(values)).encode('utf-8') for key,values in options.items()}})
    return 'Loaded '+kind+' audio settings.'


def integer(text,low,high):
    require(isinstance(text,str) and text and (text.isascii() and text.lstrip('-').isdigit()),'enter an integer')
    value=int(text);require(low<=value<=high,f'integer must be {low}..{high}');return value


def boolean(text):
    require(text in ('true','false'),'boolean must be true or false');return text=='true'


def mapping(rows,blank=False):
    result={}
    for key,value in rows:
        require(key and key not in result and (blank or value),'missing or duplicate audio binding')
        result[key]=value
    return result


def music(root,obj,tool):
    tool.validate_shape(obj,tool.schema('music'))
    require(obj['format']=='ssa.music' and obj['playbackProfile']=='ft2-v1' and not obj['cues'] and obj['loop'] in ('repeat','finish') and
            math.isfinite(obj['gain']) and 0<=obj['gain']<=4 and obj['module'].lower().endswith('.xm'),'invalid XM definition')
    tool.check_payload_paths(root,obj);path=tool.author_path(root,obj['module'])
    require(path.is_file(),'missing XM payload: '+obj['module']);data=path.read_bytes();validate_xm(data)
    require(len(data)<=8*1024*1024,'XM exceeds 8 MiB');return len(data)


def validate(files,m,obj,kind,tool):
    root=FrozenPath(files);assets={key:tool.read_json(tool.safe_path(root,rel)) for key,rel in m['assets'].items()}
    def asset(identity,expected=None):
        require(isinstance(identity,str) and identity in assets,'unresolved audio asset: '+str(identity));value=assets[identity]
        require(isinstance(value,dict) and value.get('id')==identity and (expected is None or value.get('format')=='ssa.'+expected),'wrong audio asset type: '+identity);return value
    def emitter(value):
        tool.validate_shape(value,tool.schema('emitter'));require(value['format']=='ssa.emitter','select an emitter')
        sample=sound_compiler.sample(root,asset(value['sound'],'sound'),tool)
        require(not sample[4]&5 and value['loop']==bool(sample[4]&2),'emitters need positional mono sound with matching loop policy')
    info=[]
    if kind=='music':info.append('XM validated: '+str(music(root,obj,tool))+' bytes.')
    if kind=='sound':
        sample=sound_compiler.sample(root,obj,tool);info.append(f'PCM validated: {sample[1]} Hz, {2 if sample[4]&1 else 1} channel(s), {sample[2]/sample[1]:.3f} seconds.')
    if kind=='emitter':emitter(obj);info.append('Emitter sound, radius and activation validated.')
    affected=[]
    for identity,value in assets.items():
        require(isinstance(value,dict),'asset definition must be an object')
        if value.get('format')!='ssa.map':continue
        match=kind=='map' and identity==obj['id']
        if kind=='music':match=obj['id'] in [*value.get('music',{}).values(),*value.get('musicEvents',{}).values()]
        if kind=='sound':match=obj['id'] in value.get('soundEvents',{}).values()
        if kind in ('emitter','sound'):
            for placement in value.get('ambientEmitters',[]):
                target=asset(placement['emitter'],'emitter')
                match|=(target['id']==obj['id'] if kind=='emitter' else target['sound']==obj['id'])
        if match:affected.append(identity)
    for identity in affected:
        value=asset(identity,'map');names=events(value)
        require(isinstance(value['music'],dict) and set(value['music'])<={'level'},'map music supports the level slot only')
        bindings=value.get('musicEvents',{});sounds=value.get('soundEvents',{})
        require(isinstance(bindings,dict) and len(bindings)<=64 and all(key in names for key in bindings),'music bindings must name existing events')
        require(isinstance(sounds,dict) and len(sounds)<=64 and all(key in names for key in sounds),'sound bindings must name existing events')
        for ref in [*value['music'].values(),*bindings.values()]:
            if ref:music(root,asset(ref,'music'),tool)
        if bindings:event_music.compile_bank(root,[identity],asset,tool)
        sound_compiler.campaign(root,[identity],asset,tool)
    # Shared asset edits must also retain original replacement restrictions and
    # aggregate bank limits. Never introduce a new target vocabulary here.
    if m.get('soundtrack') and (kind=='replacements' or kind=='music' and obj['id'] in m['soundtrack'].values()):
        for identity in set(m['soundtrack'].values()):music(root,asset(identity,'music'),tool)
        original_music.compile_bank(root,tool)
    if m.get('sounds') and (kind=='replacements' or kind=='sound' and obj['id'] in m['sounds'].values()):sound_compiler.original(root,tool)
    if affected:info.append(f'Validated audio bindings/positions in {len(affected)} affected map(s).')
    if kind=='replacements':info.append('Original soundtrack and SFX mappings validated.')
    info.append('Compile affected campaigns to check aggregate resources and native admission.')
    return '\n'.join(info)


def plan(files,state,tool):
    require(state['digest']==digest(files),'mod changed since the audio editor opened; reopen it')
    _,m,original,kind=context(files,state['path'],tool);require(state['kind']==kind,'audio editor kind changed')
    obj=copy.deepcopy(original);tables=state['tables']
    if kind in FIELDS:
        require([row[0] for row in tables['fields']]==FIELDS[kind],'audio properties cannot be added, removed or renamed')
        values=dict(tables['fields'])
        for key,value in values.items():
            if key=='gain':
                try:value=float(value)
                except ValueError:raise ValueError('gain must be a number in 0..4') from None
                require(math.isfinite(value) and 0<=value<=4,'gain must be 0..4')
            elif key in ('priority','voiceLimit','radius'):value=integer(value,0 if key=='priority' else 1,{'priority':255,'voiceLimit':32,'radius':32000}[key])
            elif key=='loop' and kind!='music':value=boolean(value)
            if kind=='map':obj['music']={'level':value} if value else {}
            else:obj[key]=value
    if kind=='map':
        for name in ('musicEvents','soundEvents'):
            value=mapping(tables[name],blank=name=='musicEvents');obj.pop(name,None)
            if value:obj[name]=value
        obj.pop('ambientEmitters',None)
        for row in tables['ambientEmitters']:
            ref,x,y,z,start,stop=row;require(ref,'select an emitter')
            value=dict(emitter=ref,x=integer(x,-32000,32000),y=integer(y,-32000,32000),z=integer(z,-32000,32000))
            if start:value['afterEvent']=start
            if stop:value['stopEvent']=stop
            obj.setdefault('ambientEmitters',[]).append(value)
    if kind=='replacements':
        for name in ('soundtrack','sounds'):
            value=mapping(tables[name]);obj.pop(name,None)
            if value:obj[name]=value
        m=obj;original_music.validate_mapping(m);sound_compiler.validate_mapping(m)
    updates={} if obj==original else {state['path']:tool.dump(obj)}
    bounded_updates(files,updates,tool);changed=dict(files,**updates)
    info=validate(changed,m,obj,kind,tool)
    return updates,info


def edit(source,request,tool,check=False):
    with Path(request).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    source=Path(source);before=source_files(source);updates,info=plan(before,state,tool)
    if check:return info
    require(source_files(source)==before,'mod changed during audio validation; retry')
    source=source.resolve()
    if updates:
        if source.is_dir():tool.commit_files(source,{tool.safe_path(source,name):data for name,data in updates.items()})
        else:tool.write_source_zip(source,dict(before,**updates))
    return 'Saved '+state['kind']+' audio settings.\n'+info
