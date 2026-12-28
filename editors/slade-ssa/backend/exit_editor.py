"""Single map exit bindings with atomic definition/source marker edits."""
import copy,json,re,struct
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import require
from sprite_editor import source_files,digest,bounded_updates
from audio_editor import boolean
import map_source,map_references,map_compiler,story_editor

MAGIC=b'SSAXED01';MAX_STATE=65536
FIELDS=['enabled','name','sector','target','mode']
TABLES={'exit':{'fields':(2,5)}}


def context(files,path,tool):
    root=FrozenPath(files);m=tool.manifest(root)
    require(not m['overrides'],'exit editing requires a resolved local project without replacement overrides')
    require(path in m['assets'].values(),'select a registered map definition')
    obj=tool.read_json(tool.safe_path(root,path));tool.validate_shape(obj,tool.schema('map'))
    require(m['assets'].get(obj['id'])==path and obj['sourceMap'],'select a registered authored map')
    require(not obj['netricsa'],'custom NETRICSA remains unsupported')
    source=map_source.parse(map_source.read_source(tool.author_path(root,obj['sourceMap']).read_bytes()))
    require(isinstance(obj['exits'],dict) and len(obj['exits'])<=1,'only one linear exit is supported')
    marked=[i for i,s in enumerate(source['sector']) if s.get('user_ssa_exit')]
    require(len(marked)<=1,'multiple exit sectors require repair in the map editor')
    return root,m,obj,source,marked


def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and state['kind'] in TABLES and isinstance(state['tables'],dict) and
            set(state['tables'])==set(TABLES[state['kind']]),'invalid exit editor tables')
    def text(value):
        require(isinstance(value,str) and (not value or value.isprintable()) and len(value.encode('utf-8'))<=1024,'invalid exit editor text')
        data=value.encode('utf-8');return struct.pack('<I',len(data))+data
    result=MAGIC+state['digest']+text(state['path'])+text(state['kind'])+struct.pack('<I',len(state['tables']))
    for name,(columns,limit) in TABLES[state['kind']].items():
        rows=state['tables'][name];require(isinstance(rows,list) and len(rows)<=limit,'exit table exceeds row limit')
        result+=text(name)+struct.pack('<II',columns,len(rows))
        for row in rows:
            require(isinstance(row,list) and len(row)==columns,'invalid exit row')
            for value in row:result+=text(value)
    require(len(result)<=MAX_STATE,'exit editor state exceeds 64 KiB');return result


def unpack(data):
    require(56<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid exit editor state');at=40
    def word():
        nonlocal at
        require(at+4<=len(data),'truncated exit editor state');n=struct.unpack_from('<I',data,at)[0];at+=4;return n
    def text():
        nonlocal at
        n=word();require(n<=1024 and at+n<=len(data),'invalid exit string');value=data[at:at+n].decode('utf-8');at+=n
        require(not value or value.isprintable(),'invalid exit editor text');return value
    state=dict(digest=data[8:40],path=text(),kind=text(),tables={});count=word()
    require(state['kind'] in TABLES and count==len(TABLES[state['kind']]),'invalid exit editor kind/count')
    for _ in range(count):
        name=text();columns=word();rows=word()
        require(name not in state['tables'] and name in TABLES[state['kind']] and columns==TABLES[state['kind']][name][0] and rows<=TABLES[state['kind']][name][1],'invalid exit table')
        state['tables'][name]=[[text() for _ in range(columns)] for _ in range(rows)]
    require(at==len(data),'trailing exit editor data');pack(state);return state


def inspect(source,path,output,tool):
    files=source_files(source);root,m,obj,geometry,marked=context(files,path,tool)
    name,target=next(iter(obj['exits'].items())) if obj['exits'] else ('leave','end')
    values=[str(bool(obj['exits'] or marked)).lower(),name,'id:'+geometry['sector'][marked[0]]['user_ssa_id'] if marked else '',target,obj.get('gameplay',{}).get('exit','sector')]
    state=dict(digest=digest(files),path=path,kind='exit',tables={'fields':[[key,value] for key,value in zip(FIELDS,values)]})
    choices={'sectors':['id:'+key for key in map_references.index(geometry['sector'])],'maps':['end']}
    for identity,rel in m['assets'].items():
        value=tool.read_json(tool.safe_path(root,rel))
        if isinstance(value,dict) and value.get('format')=='ssa.map' and identity!=obj['id']:choices['maps'].append(identity)
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'snapshot must be outside the mod')
    tool.write_zip(output,{'state.bin':pack(state),**{key+'.txt':'\n'.join(values).encode() for key,values in choices.items()}})
    return 'Loaded the single map exit. Sector marker and named target save together.'


def marker_source(data,selected,name):
    """Edit only marker value tokens/insertion points; retain all other text."""
    text=map_source.read_source(data);before=map_source.parse(text)
    tokens=[m for m in map_source.TOKEN.finditer(text) if not m.group().isspace() and not m.group().startswith(('//','/*'))]
    at=4;sector=-1;edits=[]
    while at<len(tokens):
        kind=tokens[at].group();at+=2
        if kind=='sector':sector+=1
        has_marker=False
        while tokens[at].group()!='}':
            key=tokens[at].group();value=tokens[at+2]
            if kind=='sector' and key=='user_ssa_exit':
                has_marker=True;desired=name if sector==selected else ''
                if json.loads(value.group())!=desired:edits.append((value.start(),value.end(),json.dumps(desired)))
            at+=4
        if kind=='sector' and sector==selected and not has_marker:
            edits.append((tokens[at].start(),tokens[at].start(),' user_ssa_exit = '+json.dumps(name)+'; '))
        at+=1
    for start,end,value in sorted(edits,reverse=True):text=text[:start]+value+text[end:]
    after=map_source.parse(text)
    for source in (before,after):
        for obj in source['sector']:obj.pop('user_ssa_exit',None)
    require(before==after,'exit edit must preserve geometry and placements')
    if not edits:return data
    if data.startswith(b'PK'):
        from bounded_zip import open_zip
        with open_zip(data,3,32*1024*1024) as archive:marker=archive.infolist()[0].filename
        return map_source.make_zip(text,marker)
    return map_source.encode_source(text)


def plan(files,state,tool):
    require(digest(files)==state['digest'],'mod changed since exit settings opened; reopen it')
    root,m,original,geometry,_=context(files,state['path'],tool)
    require(state['kind']=='exit' and [row[0] for row in state['tables']['fields']]==FIELDS,'exit properties cannot be added, removed or renamed')
    values=dict(state['tables']['fields']);enabled=boolean(values['enabled']);obj=copy.deepcopy(original)
    assets={identity:tool.read_json(tool.safe_path(root,rel)) for identity,rel in m['assets'].items()}
    require(all(isinstance(v,dict) for v in assets.values()),'asset definition must be an object')
    require(values['mode'] in ('sector','ankh'),'exit mode must be sector or ankh')
    if values['mode']!=original.get('gameplay',{}).get('exit','sector'):obj.setdefault('gameplay',{})['exit']=values['mode']
    selected=None;name=''
    if enabled:
        name=values['name'];require(re.fullmatch('[a-z][a-z0-9_-]{0,63}',name),'exit name must be lowercase ASCII, 1..64 characters')
        ref=values['sector'];lookup=map_references.index(geometry['sector'])
        require(ref.startswith('id:') and ref[3:] in lookup,'select a stable exit sector ID');selected=lookup[ref[3:]]
        target=values['target'];require(target=='end' or target in assets and assets[target].get('format')=='ssa.map' and assets[target].get('id')==target and target!=obj['id'],'select another registered map or end')
        obj['exits']={name:target}
    else:obj['exits']={}
    consumers=[]
    for identity,value in assets.items():
        require(isinstance(value,dict),'asset definition must be an object')
        if value.get('format')!='ssa.campaign' or obj['id'] not in value.get('maps',[]):continue
        route=story_editor.campaign_shape(value,tool);i=route.index(obj['id']);expected=route[i+1] if i+1<len(route) else 'end'
        require(enabled and values['target']==expected,'exit conflicts with linear campaign '+identity+'; edit the campaign route first')
        consumers.append(identity)
    updates={} if obj==original else {state['path']:tool.dump(obj)}
    path=obj['sourceMap'];data=marker_source(files[path],selected,name)
    if data!=files[path]:
        require(not any(identity!=obj['id'] and value.get('format')=='ssa.map' and value.get('sourceMap')==path for identity,value in assets.items()),'source map is shared; duplicate it before moving or renaming its exit')
        updates[path]=data
    bounded_updates(files,updates,tool);changed=FrozenPath(dict(files,**updates))
    class LocalTool:
        def manifest(self,unused):return m
        def __getattr__(self,key):return getattr(tool,key)
    compiled=map_compiler._compile_map(changed,obj['id'],LocalTool(),campaign=True)
    if enabled:
        source=map_source.parse(map_source.read_source(data));_,cells=map_compiler.topology(source,obj.get('spatialProfile')=='sector-tree')
        starts=[t for t in source['thing'] if t.get('type',1)==1]
        require(len(starts)==1 and not map_compiler.inside(cells[selected][1],(starts[0]['x'],starts[0]['y'])),'exit sector cannot contain the player start')
        require([(i,s.get('user_ssa_exit')) for i,s in enumerate(source['sector']) if s.get('user_ssa_exit')]==[(selected,name)],'exit marker mismatch')
    return updates,compiled,f'Validated one-map exit settings and {len(consumers)} linear campaign route(s).\nCompile the full campaign for other maps, aggregate resources and native admission.'


def edit(source,request,tool,check=False):
    with Path(request).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    source=Path(source);before=source_files(source);updates,_,info=plan(before,state,tool)
    if check:return info
    require(source_files(source)==before,'mod changed during exit validation; retry')
    if updates:
        source=source.resolve()
        if source.is_dir():tool.commit_files(source,{tool.safe_path(source,k):v for k,v in updates.items()})
        else:tool.write_source_zip(source,dict(before,**updates))
    return 'Saved map exit binding.\n'+info
