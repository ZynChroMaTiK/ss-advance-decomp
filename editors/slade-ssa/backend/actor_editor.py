"""Passive scenery and original enemy/pickup definition inspectors."""
import copy,struct
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import require,decode,encode
from sprite_editor import source_files,digest,bounded_updates
from audio_editor import integer
from gameplay_compiler import ENEMIES,PICKUPS,resolve_placements,compile_gameplay
import map_source,map_compiler

MAGIC=b'SSAOED01';MAX_STATE=65536
FIELDS={'object':['sprite','animation','shape','radius','height'],'enemy':['baseType'],'pickup':['baseType']}
TABLES={kind:{'fields':(2,len(fields))} for kind,fields in FIELDS.items()}


def context(files,path,tool):
    root=FrozenPath(files)
    try:m=tool.manifest(root)
    except ValueError:m=tool.manifest(root,graph=True)
    require(path in m['assets'].values(),'select a registered scenery, enemy or pickup definition')
    obj=tool.read_json(tool.safe_path(root,path));require(isinstance(obj,dict),'definition must be an object')
    kind=obj.get('format','').removeprefix('ssa.')
    require(kind in FIELDS and m['assets'].get(obj.get('id'))==path,'select a registered scenery, enemy or pickup definition')
    tool.validate_shape(obj,tool.schema(kind));passive(obj,kind)
    return root,m,obj,kind


def passive(obj,kind):
    excluded={'object':('interaction','health','drops','effects'),'enemy':('health','sprite','animation','movement','behavior','attacks','rewards','dossier'),
              'pickup':('sprite','inventoryEffect','eligibility','sound','message','events')}[kind]
    require(not any(obj[k] for k in excluded),'only passive scenery and original actor bindings are supported')
    if kind=='object':
        collision=obj['collision'];require(isinstance(collision,dict) and (collision=={'shape':'none'} or set(collision)=={'shape','radius','height'} and collision['shape']=='cylinder'),'scenery collision must be none or cylinder')
    elif kind=='enemy':require(obj['collision']=={'shape':'cylinder','radius':16,'height':48},'original enemy collision metadata must retain the recovered profile')
    else:require(obj['amount']==1,'original pickups retain recovered amounts')


def tables(obj,kind):
    if kind=='object':
        c=obj['collision'];values=[obj['sprite'],obj['animation'],c['shape'],str(c.get('radius',16)),str(c.get('height',64))]
    else:values=[str(obj.get(key,0)) for key in FIELDS[kind]]
    return {'fields':[[key,value] for key,value in zip(FIELDS[kind],values)]}


def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and state['kind'] in TABLES and isinstance(state['tables'],dict) and
            set(state['tables'])==set(TABLES[state['kind']]),'invalid actor editor tables')
    def text(value):
        require(isinstance(value,str) and all(c=="\n" or c.isprintable() for c in value) and len(value.encode('utf-8'))<=1024,'invalid actor editor text')
        data=value.encode('utf-8');return struct.pack('<I',len(data))+data
    result=MAGIC+state['digest']+text(state['path'])+text(state['kind'])+struct.pack('<I',len(state['tables']))
    for name,(columns,limit) in TABLES[state['kind']].items():
        rows=state['tables'][name];require(isinstance(rows,list) and len(rows)<=limit,'actor table exceeds row limit')
        result+=text(name)+struct.pack('<II',columns,len(rows))
        for row in rows:
            require(isinstance(row,list) and len(row)==columns,'invalid actor row')
            for value in row:result+=text(value)
    require(len(result)<=MAX_STATE,'actor editor state exceeds 64 KiB');return result


def unpack(data):
    require(56<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid actor editor state');at=40
    def word():
        nonlocal at
        require(at+4<=len(data),'truncated actor editor state');n=struct.unpack_from('<I',data,at)[0];at+=4;return n
    def text():
        nonlocal at
        n=word();require(n<=1024 and at+n<=len(data),'invalid actor string');value=data[at:at+n].decode('utf-8');at+=n
        require(all(c=='\n' or c.isprintable() for c in value),'invalid actor editor text');return value
    state=dict(digest=data[8:40],path=text(),kind=text(),tables={});count=word()
    require(state['kind'] in TABLES and count==len(TABLES[state['kind']]),'invalid actor editor kind/count')
    for _ in range(count):
        name=text();columns=word();rows=word()
        require(name not in state['tables'] and name in TABLES[state['kind']] and columns==TABLES[state['kind']][name][0] and rows<=TABLES[state['kind']][name][1],'invalid actor table')
        state['tables'][name]=[[text() for _ in range(columns)] for _ in range(rows)]
    require(at==len(data),'trailing actor editor data');pack(state);return state


def inspect(source,path,output,tool):
    files=source_files(source);root,m,obj,kind=context(files,path,tool)
    choices={'sprites':[],'animations':[]}
    for identity,rel in m['assets'].items():
        value=tool.read_json(tool.safe_path(root,rel))
        if isinstance(value,dict) and value.get('format') in ('ssa.sprite','ssa.animation'):choices['sprites' if value['format']=='ssa.sprite' else 'animations'].append(identity)
    state=dict(digest=digest(files),path=path,kind=kind,tables=tables(obj,kind))
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'editor snapshot must be outside the mod')
    tool.write_zip(output,{'state.bin':pack(state),**{key+'.txt':'\n'.join(sorted(values)).encode() for key,values in choices.items()}})
    return 'Loaded passive scenery/original actor settings.'


def plan(files,state,tool):
    require(digest(files)==state['digest'],'mod changed since the actor editor opened; reopen it')
    root,m,original,kind=context(files,state['path'],tool);require(state['kind']==kind,'actor editor kind changed')
    rows=state['tables']['fields'];require([r[0] for r in rows]==FIELDS[kind],'actor properties cannot be added, removed or renamed')
    values=dict(rows);obj=copy.deepcopy(original)
    if kind=='object':
        obj.update(sprite=values['sprite'],animation=values['animation']);require(values['shape'] in ('none','cylinder'),'scenery collision must be none or cylinder')
        radius=integer(values['radius'],1,128);height=integer(values['height'],1,1024)
        obj['collision']={'shape':'none'} if values['shape']=='none' else dict(shape='cylinder',radius=radius,height=height)
    else:
        obj['baseType']=integer(values['baseType'],0,63)
        require(obj['baseType'] in (ENEMIES if kind=='enemy' else PICKUPS),'select a supported original '+kind+' slot')
    updates={} if obj==original else {state['path']:tool.dump(obj)};bounded_updates(files,updates,tool)
    changed=dict(files,**updates);root=FrozenPath(changed)
    assets={identity:tool.read_json(tool.safe_path(root,rel)) for identity,rel in m['assets'].items()}
    def asset(identity,expected=None):
        require(isinstance(identity,str) and identity in assets,'select a registered local asset: '+str(identity));value=assets[identity]
        require(isinstance(value,dict) and value.get('id')==identity,'asset identity mismatch')
        if expected:tool.validate_shape(value,tool.schema(expected))
        return value
    consumers=[]
    for identity,value in assets.items():
        if not isinstance(value,dict) or value.get('format')!='ssa.map':continue
        # Placements belong to UDMF. Unsupported companion placements must not
        # become an unchecked way to use a changed definition.
        require(not any(p.get('definition')==obj['id'] for p in value.get('placements',[]) if isinstance(p,dict)),'move companion placements into the authored map before editing this definition')
        if not value.get('sourceMap'):continue
        source=map_source.parse(map_source.read_source(tool.safe_path(root,value['sourceMap']).read_bytes()))
        if any(t.get('user_ssa_definition')==obj['id'] for t in source['thing']):consumers.append(identity)
    preview=None
    if kind=='object':
        sprite=asset(obj['sprite'],'sprite')
        if obj['animation']:asset(obj['animation'],'animation')
        palette_id=asset(consumers[0],'map')['palette'] if consumers else m['editor']['palette']
        palette=asset(palette_id,'palette')['colors'];im=decode(tool.safe_path(root,sprite['image']).read_bytes(),palette)
        cell=[(-2048,-2048),(-2048,2048),(2048,2048),(2048,-2048)];sectors=[dict(heightfloor=0,heightceiling=2048)]
        thing=dict(type=100,x=0,y=0,height=0,angle=0,user_ssa_definition=obj['id'])
        if obj['animation'] or sprite['directions']!=1:
            from decorative_sprites import compile_decorations
            compile_decorations(root,[thing],asset,palette,[(0,cell)],sectors,(-1000,0),tool,True)
        else:
            from static_objects import compile_objects
            compile_objects(root,[thing],asset,palette,[(0,cell)],sectors,(-1000,0),tool,indexed=True,wide=True)
        x,y,w,h=sprite['frames'][0]['rect'];pixels=b''.join(im['pixels'][(y+r)*im['width']+x:(y+r)*im['width']+x+w] for r in range(h))
        preview=encode(w,h,pixels,palette,True)
    else:
        probe=dict(gameplay={},sky='',netricsa='')
        probe=resolve_placements(probe,[dict(type=101 if kind=='enemy' else 102,x=0,y=0,user_ssa_definition=obj['id'])],asset)
        compile_gameplay(root,probe,asset,[],[(0,[(-1024,-1024),(-1024,1024),(1024,1024),(1024,-1024)])],[dict(heightfloor=0,heightceiling=2048)],tool)
    class LocalTool:
        def manifest(self,unused):return m
        def __getattr__(self,name):return getattr(tool,name)
    for identity in consumers:
        require(not m['overrides'],'affected maps with replacement overrides require a resolved local project before actor editing')
        value=asset(identity,'map');require(not value['netricsa'],'custom NETRICSA remains unsupported')
        # Full map compilation keeps clearance, shared uses, actor height, ankh
        # counts, mover restrictions and static/sector-tree profile boundaries intact.
        from editor_maps import compile_map
        compile_map(root,identity,LocalTool())
    info=f'Validated {len(consumers)} affected local map(s) with the existing map compiler.'
    if not consumers:info+=' Unplaced scenery uses wide-profile maxima; placement must satisfy its map profile.'
    info+='\nCompile the selected map/arena or campaign build for aggregate resources and native admission.'
    return updates,preview,info


def edit(source,request,tool,check=False,output=None):
    with Path(request).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    source=Path(source);before=source_files(source);updates,preview,info=plan(before,state,tool)
    if output is not None:
        require(not Path(output).resolve().is_relative_to(source.resolve()),'preview output must be outside the mod')
        require(preview is not None,'scenery preview is available for passive objects only')
        tool.write_zip(output,{'preview.png':preview});return info
    if check:return info
    require(source_files(source)==before,'mod changed during actor validation; retry')
    if updates:
        source=source.resolve()
        if source.is_dir():tool.commit_files(source,{tool.safe_path(source,k):v for k,v in updates.items()})
        else:tool.write_source_zip(source,dict(before,**updates))
    return 'Saved '+state['kind']+' settings.\n'+info


