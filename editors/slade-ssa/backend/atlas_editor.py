"""Fixed-palette scenery atlas bindings; never change frames or actor schedules."""
import copy,struct
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import require,decode,encode
from sprite_editor import source_files,digest,bounded_updates
import map_source,map_compiler

MAGIC=b'SSATED01';MAX_STATE=65536
TABLES={'sprite':{'fields':(2,1)}}


def context(files,path,tool):
    root=FrozenPath(files);m=tool.manifest(root)
    require(not m['overrides'],'resolve replacement overrides before atlas editing')
    require(path in m['assets'].values(),'select a registered scenery sprite definition')
    assets={identity:tool.read_json(tool.safe_path(root,rel)) for identity,rel in m['assets'].items()}
    require(all(isinstance(v,dict) for v in assets.values()),'asset definitions must be objects')
    obj=tool.read_json(tool.safe_path(root,path));tool.validate_shape(obj,tool.schema('sprite'))
    require(m['assets'].get(obj['id'])==path,'sprite identity mismatch')
    objects=[];animations=[]
    for identity,value in assets.items():
        if value.get('sprite')!=obj['id']:continue
        require(value.get('format') in ('ssa.object','ssa.animation'),'sprite is shared with a gameplay actor; duplicate it for scenery editing')
        require(value.get('id')==identity,'asset identity mismatch')
        kind=value['format'][4:];tool.validate_shape(value,tool.schema(kind))
        if kind=='object':
            from actor_editor import passive
            passive(value,kind);objects.append(identity)
        else:
            require(not value['events'] and set(value['sequences'])=={'idle'},'only event-free scenery idle animations are supported')
            animations.append(identity)
    for value in assets.values():
        if value.get('animation') in animations:
            require(value.get('format')=='ssa.object' and value.get('sprite')==obj['id'],'animation is shared with another sprite or gameplay actor')
    consumers=[]
    for identity,value in assets.items():
        if value.get('format')!='ssa.map':continue
        require(not any(p.get('definition') in objects for p in value.get('placements',[]) if isinstance(p,dict)),'move companion scenery placements into the map before editing its atlas')
        if value.get('sourceMap') and objects:
            source=map_source.parse(map_source.read_source(tool.author_path(root,value['sourceMap']).read_bytes()))
            if any(t.get('user_ssa_definition') in objects for t in source['thing']):consumers.append(identity)
    return root,m,assets,obj,objects,animations,consumers


def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and state['kind'] in TABLES and isinstance(state['tables'],dict) and
            set(state['tables'])==set(TABLES[state['kind']]),'invalid atlas editor tables')
    def text(value):
        require(isinstance(value,str) and all(c=="\n" or c.isprintable() for c in value) and len(value.encode('utf-8'))<=1024,'invalid atlas editor text')
        data=value.encode('utf-8');return struct.pack('<I',len(data))+data
    result=MAGIC+state['digest']+text(state['path'])+text(state['kind'])+struct.pack('<I',len(state['tables']))
    for name,(columns,limit) in TABLES[state['kind']].items():
        rows=state['tables'][name];require(isinstance(rows,list) and len(rows)<=limit,'atlas table exceeds row limit')
        result+=text(name)+struct.pack('<II',columns,len(rows))
        for row in rows:
            require(isinstance(row,list) and len(row)==columns,'invalid atlas row')
            for value in row:result+=text(value)
    require(len(result)<=MAX_STATE,'atlas editor state exceeds 64 KiB');return result


def unpack(data):
    require(56<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid atlas editor state');at=40
    def word():
        nonlocal at
        require(at+4<=len(data),'truncated atlas editor state');n=struct.unpack_from('<I',data,at)[0];at+=4;return n
    def text():
        nonlocal at
        n=word();require(n<=1024 and at+n<=len(data),'invalid atlas string');value=data[at:at+n].decode('utf-8');at+=n
        require(all(c=='\n' or c.isprintable() for c in value),'invalid atlas editor text');return value
    state=dict(digest=data[8:40],path=text(),kind=text(),tables={});count=word()
    require(state['kind'] in TABLES and count==len(TABLES[state['kind']]),'invalid atlas editor kind/count')
    for _ in range(count):
        name=text();columns=word();rows=word()
        require(name not in state['tables'] and name in TABLES[state['kind']] and columns==TABLES[state['kind']][name][0] and rows<=TABLES[state['kind']][name][1],'invalid atlas table')
        state['tables'][name]=[[text() for _ in range(columns)] for _ in range(rows)]
    require(at==len(data),'trailing atlas editor data');pack(state);return state


def inspect(source,path,output,tool):
    files=source_files(source);_,_,_,obj,_,_,_=context(files,path,tool)
    state=dict(digest=digest(files),path=path,kind='sprite',tables={'fields':[['image',obj['image']]]})
    choices=sorted(n for n in files if n.endswith('.png') and not n.startswith('resources/') and n.isprintable())
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'snapshot must be outside the mod')
    tool.write_zip(output,{'state.bin':pack(state),'images.txt':'\n'.join(choices).encode()})
    return 'Loaded scenery atlas binding. Frame rectangles, pivots and timelines remain unchanged.'


def mentions(value,path):
    if isinstance(value,dict):return any(mentions(v,path) for k,v in value.items() if k!='editor')
    if isinstance(value,list):return any(mentions(v,path) for v in value)
    return value==path


def plan(files,state,tool):
    require(digest(files)==state['digest'],'mod changed since atlas settings opened; reopen it')
    root,m,assets,original,objects,animations,consumers=context(files,state['path'],tool)
    require(state['kind']=='sprite' and [r[0] for r in state['tables']['fields']]==['image'],'atlas properties cannot be added, removed or renamed')
    selected=state['tables']['fields'][0][1];source=tool.author_path(root,selected)
    require(Path(selected).suffix.lower()=='.png','atlas must use indexed PNG')
    def asset(identity):
        require(isinstance(identity,str) and identity in assets,'select a registered local asset: '+str(identity))
        value=assets[identity];require(value.get('id')==identity,'asset identity mismatch');return value
    def palette(identity):
        value=asset(identity);tool.validate_shape(value,tool.schema('palette'));return value['colors']
    if consumers:
        colors=palette(asset(consumers[0])['palette'])
        require(all(palette(asset(i)['palette'])==colors for i in consumers),'referencing maps must use the same fixed palette')
    else:
        colors=palette(m['editor']['palette'])
        if original['image']:
            try:
                old=decode(tool.author_path(root,original['image']).read_bytes())['palette']
                colors=[(old[i]>>3)|((old[i+1]>>3)<<5)|((old[i+2]>>3)<<10) for i in range(0,768,3)]
            except (ValueError,FileNotFoundError,KeyError):pass # Invalid/empty drafts use the shared palette.
    image=decode(source.read_bytes(),colors)
    require(image['masked'] and image['width']*image['height']<=6*1024*1024,'atlas must be masked indexed PNG within 4096x4096 and 6 MiB decoded pixels')
    obj=copy.deepcopy(original);frames=obj['frames']
    require(type(obj['directions']) is int and obj['directions'] in (1,8) and isinstance(frames,list) and 1<=len(frames)<=256 and
            len(frames)%obj['directions']==0 and len(frames)//obj['directions']<=32,'invalid scenery frame/direction count')
    for frame in frames:
        require(isinstance(frame,dict) and set(frame)=={'name','rect','pivot'} and isinstance(frame['name'],str) and
                0<len(frame['name'].encode())<=128 and all(ord(c)>=32 for c in frame['name']) and
                isinstance(frame['rect'],list) and len(frame['rect'])==4 and isinstance(frame['pivot'],list) and len(frame['pivot'])==2 and
                all(type(n) is int for n in frame['rect']+frame['pivot']),'invalid scenery frame')
    require(len({f['name'] for f in frames})==len(frames),'frame names must be unique')
    # World dimensions are derived by the existing two-unit scenery contract.
    # This initializes the empty sprite template without editing its frame layout.
    obj['worldSize']=[2*frames[0]['rect'][2],2*frames[0]['rect'][3]]
    target='images/scenery/'+obj['id'].split(':',1)[1].split('/',1)[1]+'.png'
    metadata=obj.get('editor',{});owned=metadata.get('sceneryCanvas')==target and original['image']==target
    require(not metadata.get('sceneryCanvas') or owned,'inconsistent generated canvas ownership; repair its binding first')
    for identity,value in assets.items():
        if identity!=obj['id'] and value.get('format')=='ssa.sprite':
            require(not (value.get('editor',{}).get('sceneryCanvas')==selected and value.get('image')==selected),'selected atlas is another sprite\'s owned canvas')
    updates={}
    if owned and selected!=target:
        require(not mentions(m.get('graphics',{}),target) and not any(mentions(v,target) for k,v in assets.items() if k!=obj['id']),
                'owned canvas is shared by another asset; duplicate the scenery before replacing it')
        require(target in files,'owned canvas is missing')
        if files[target]!=files[selected]:updates[target]=files[selected]
        obj['editor']['scenerySourceImage']=selected
    else:obj['image']=selected
    if obj!=original:updates[state['path']]=tool.dump(obj)
    bounded_updates(files,updates,tool);changed=FrozenPath(dict(files,**updates));assets[obj['id']]=obj
    # Validate every idle consumer, including unplaced animations. Synthetic
    # probes use wide maxima; real maps below enforce their narrower limits.
    from catalog import definition
    probes=[asset(i) for i in objects]
    probe_name='atlas-probe';suffix=0
    while m['id']+':object/'+probe_name in assets:
        suffix+=1;probe_name='atlas-probe-'+str(suffix)
    for animation in animations or ['']:
        probe=definition('object',m['id'],probe_name);probe.update(sprite=obj['id'],animation=animation);probes.append(probe)
    cell=[(-2048,-2048),(-2048,2048),(2048,2048),(2048,-2048)]
    for probe in probes:
        def probe_asset(identity):return probe if identity==probe['id'] else asset(identity)
        thing=dict(type=100,x=0,y=0,height=0,angle=0,user_ssa_definition=probe['id'])
        if probe['animation'] or obj['directions']!=1:
            from decorative_sprites import compile_decorations
            compile_decorations(changed,[thing],probe_asset,colors,[(0,cell)],[dict(heightfloor=0,heightceiling=2048)],(-1000,0),tool,True)
        else:
            from static_objects import compile_objects
            compile_objects(changed,[thing],probe_asset,colors,[(0,cell)],[dict(heightfloor=0,heightceiling=2048)],(-1000,0),tool,indexed=True,wide=True)
    class LocalTool:
        def manifest(self,unused):return m
        def __getattr__(self,key):return getattr(tool,key)
    for identity in consumers:
        require(not asset(identity)['netricsa'],'custom NETRICSA remains unsupported')
        from editor_maps import compile_map
        compile_map(changed,identity,LocalTool())
    x,y,w,h=frames[0]['rect'];pixels=b''.join(image['pixels'][(y+r)*image['width']+x:(y+r)*image['width']+x+w] for r in range(h))
    preview=encode(w,h,pixels,colors,True)
    return updates,preview,f'Validated all scenery/idle consumers and {len(consumers)} referencing map(s). World size uses 2 units per texel.\nCompile affected maps/arenas or campaigns for native admission; unplaced sprites must still satisfy their eventual map profile.'


def edit(source,request,tool,check=False,output=None):
    with Path(request).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    source=Path(source);before=source_files(source);updates,preview,info=plan(before,state,tool)
    if output is not None:
        require(not Path(output).resolve().is_relative_to(source.resolve()),'preview output must be outside the mod')
        tool.write_zip(output,{'preview.png':preview});return info
    if check:return info
    require(source_files(source)==before,'mod changed during atlas validation; retry')
    if updates:
        source=source.resolve()
        if source.is_dir():tool.commit_files(source,{tool.safe_path(source,k):v for k,v in updates.items()})
        else:tool.write_source_zip(source,dict(before,**updates))
    return 'Saved scenery atlas binding.\n'+info
