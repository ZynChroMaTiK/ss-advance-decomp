"""Fixed-palette sky and existing map-entry loadout inspectors."""
import copy
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import require,decode,encode
from sprite_editor import source_files,digest,bounded_updates
from audio_editor import integer,boolean
from gameplay_compiler import compile_gameplay
import struct

MAGIC=b'SSAEED02';MAX_STATE=65536
FIELDS=['titleOverride','title','sky','loadout','selected','health','armor','family','spatialProfile','palette','sourceMap']
TABLES={'sky':{'fields':(2,1)},'map':{'fields':(2,11),'weapons':(3,10)}}


def context(files,path,tool):
    root=FrozenPath(files)
    try:m=tool.manifest(root)
    except ValueError:m=tool.manifest(root,graph=True)
    require(path in m['assets'].values(),'select a registered sky or map definition')
    obj=tool.read_json(tool.safe_path(root,path));require(isinstance(obj,dict),'definition must be an object')
    kind=obj.get('format','').removeprefix('ssa.')
    require(kind in TABLES and m['assets'].get(obj.get('id'))==path,'select a registered sky or map definition')
    tool.validate_shape(obj,tool.schema(kind))
    if kind=='sky':require(obj['angularCoverage']==360 and obj['verticalOffset']==0 and obj['scrollTicks']==0,'only stationary full panoramas are supported')
    else:
        require(not obj['netricsa'],'custom NETRICSA definitions remain unsupported')
        require(isinstance(obj.get('gameplay',{}),dict),'gameplay must be an object')
        load=obj.get('gameplay',{}).get('loadout',{})
        require(isinstance(load,dict) and set(load)<={'weapons','selected','health','armor','ammo'},'unsupported loadout fields')
        require(isinstance(load.get('weapons',[]),list) and all(type(w) is int and 1<=w<=10 for w in load.get('weapons',[])),'unsupported weapon list')
        require(isinstance(load.get('ammo',{}),dict) and set(load.get('ammo',{}))<={str(i) for i in range(3,11)},'unsupported ammunition fields')
    return root,m,obj,kind


def tables(obj,kind):
    if kind=='sky':return {'fields':[['image',obj['image']]]}
    cfg=obj.get('gameplay',{});load=cfg.get('loadout',{})
    values=[str('title' in cfg).lower(),cfg.get('title',''),obj['sky'],str(bool(load)).lower(),str(load.get('selected',1)),str(load.get('health',100)),str(load.get('armor',0)),obj['family'],obj.get('spatialProfile','bsp'),obj['palette'],obj['sourceMap']]
    return {'fields':[[key,value] for key,value in zip(FIELDS,values)],'weapons':[[str(i),str(i==1 or i in load.get('weapons',[])).lower(),str(load.get('ammo',{}).get(str(i),'')) if i>2 else 'unlimited'] for i in range(1,11)]}


def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and state['kind'] in TABLES and isinstance(state['tables'],dict) and
            set(state['tables'])==set(TABLES[state['kind']]),'invalid entry editor tables')
    def text(value):
        require(isinstance(value,str) and all(c=="\n" or c.isprintable() for c in value) and len(value.encode('utf-8'))<=1024,'invalid entry editor text')
        data=value.encode('utf-8');return struct.pack('<I',len(data))+data
    result=MAGIC+state['digest']+text(state['path'])+text(state['kind'])+struct.pack('<I',len(state['tables']))
    for name,(columns,limit) in TABLES[state['kind']].items():
        rows=state['tables'][name];require(isinstance(rows,list) and len(rows)<=limit,'entry table exceeds row limit')
        result+=text(name)+struct.pack('<II',columns,len(rows))
        for row in rows:
            require(isinstance(row,list) and len(row)==columns,'invalid entry row')
            for value in row:result+=text(value)
    require(len(result)<=MAX_STATE,'entry editor state exceeds 64 KiB');return result


def unpack(data):
    require(56<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid entry editor state');at=40
    def word():
        nonlocal at
        require(at+4<=len(data),'truncated entry editor state');n=struct.unpack_from('<I',data,at)[0];at+=4;return n
    def text():
        nonlocal at
        n=word();require(n<=1024 and at+n<=len(data),'invalid entry string');value=data[at:at+n].decode('utf-8');at+=n
        require(all(c=='\n' or c.isprintable() for c in value),'invalid entry editor text');return value
    state=dict(digest=data[8:40],path=text(),kind=text(),tables={});count=word()
    require(state['kind'] in TABLES and count==len(TABLES[state['kind']]),'invalid entry editor kind/count')
    for _ in range(count):
        name=text();columns=word();rows=word()
        require(name not in state['tables'] and name in TABLES[state['kind']] and columns==TABLES[state['kind']][name][0] and rows<=TABLES[state['kind']][name][1],'invalid entry table')
        state['tables'][name]=[[text() for _ in range(columns)] for _ in range(rows)]
    require(at==len(data),'trailing entry editor data');pack(state);return state


def inspect(source,path,output,tool):
    files=source_files(source);root,m,obj,kind=context(files,path,tool)
    state=dict(digest=digest(files),path=path,kind=kind,tables=tables(obj,kind))
    choices={'images':sorted(n for n in files if n.endswith('.png') and not n.startswith('resources/') and n.isprintable()),'skies':[],'families':[]}
    for identity,rel in m['assets'].items():
        value=tool.read_json(tool.safe_path(root,rel))
        if isinstance(value,dict) and value.get('format')=='ssa.sky':choices['skies'].append(identity)
        if isinstance(value,dict) and value.get('format')=='ssa.family':choices['families'].append(identity)
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'editor snapshot must be outside the mod')
    tool.write_zip(output,{'state.bin':pack(state),**{key+'.txt':'\n'.join(values).encode() for key,values in choices.items()}})
    return 'Loaded sky/map-entry settings. Map palettes and geometry remain unchanged.'


def plan(files,state,tool):
    require(state['digest']==digest(files),'mod changed since the entry editor opened; reopen it')
    root,m,original,kind=context(files,state['path'],tool);require(state['kind']==kind,'entry editor kind changed')
    obj=copy.deepcopy(original);rows=state['tables'];old=tables(original,kind)
    require([r[0] for r in rows['fields']]==(['image'] if kind=='sky' else FIELDS),'entry properties cannot be added, removed or renamed')
    values=dict(rows['fields'])
    if kind=='sky':obj['image']=values['image']
    else:
        require(values['palette']==original['palette'] and values['sourceMap']==original['sourceMap'],'map palette and sourceMap are read-only')
        require(values['spatialProfile'] in ('bsp','sector-tree'),'select bsp or sector-tree spatial profile')
        obj['family']=values['family']
        if values['spatialProfile']!=original.get('spatialProfile','bsp'):obj['spatialProfile']=values['spatialProfile']
        obj['sky']=values['sky'];cfg=obj.setdefault('gameplay',{})
        if boolean(values['titleOverride']):cfg['title']=values['title']
        else:cfg.pop('title',None)
        require(len(rows['weapons'])==10 and [r[0] for r in rows['weapons']]==[str(i) for i in range(1,11)],'weapon rows cannot be added, removed or reordered')
        require(rows['weapons'][0][1]=='true' and all(r[2]=='unlimited' for r in rows['weapons'][:2]),'knife ownership and unlimited ammunition are fixed')
        weapons=[];ammo={}
        for identity,owned,amount in rows['weapons']:
            if boolean(owned):weapons.append(int(identity))
            if int(identity)>2 and amount:ammo[identity]=integer(amount,0,300)
        # Parse hidden controls as well, but only publish a loadout when enabled.
        load=dict(weapons=weapons,selected=integer(values['selected'],1,10),health=integer(values['health'],1,200),armor=integer(values['armor'],0,100),ammo=ammo)
        if boolean(values['loadout']):
            if rows['weapons']!=old['weapons'] or rows['fields'][3:7]!=old['fields'][3:7]:cfg['loadout']=load
        elif bool(cfg.get('loadout')):cfg.pop('loadout')
        if not cfg and 'gameplay' not in original:obj.pop('gameplay')
    assets={identity:tool.read_json(tool.safe_path(root,rel)) for identity,rel in m['assets'].items()};assets[obj['id']]=obj
    def asset(identity,expected=None):
        require(isinstance(identity,str) and identity in assets,'select a registered local asset: '+str(identity));value=assets[identity]
        require(isinstance(value,dict) and value.get('id')==identity,'asset identity mismatch')
        if expected:tool.validate_shape(value,tool.schema(expected))
        return value
    consumers=[obj] if kind=='map' else [v for v in assets.values() if isinstance(v,dict) and v.get('format')=='ssa.map' and v.get('sky')==obj['id']]
    preview=None
    def sky_image(identity,palette):
        sky=asset(identity,'sky')
        require(sky['angularCoverage']==360 and sky['verticalOffset']==0 and sky['scrollTicks']==0,'only stationary full panoramas are supported')
        im=decode(tool.author_path(root,sky['image']).read_bytes(),palette)
        require((im['width'],im['height'])==(640,120) and not im['masked'],'sky must be opaque 640x120 indexed PNG')
        return encode(640,120,im['pixels'],palette)
    for value in consumers:
        tool.validate_shape(value,tool.schema('map'));palette=asset(value['palette'],'palette')['colors']
        if value['sky']:preview=sky_image(value['sky'],palette)
        if kind=='map':
            cfg=value.get('gameplay',{})
            # Reuse the runtime compiler's exact title/loadout/sky rules without
            # changing geometry, events, actors or the original exit policy.
            probe=dict(value,gameplay={k:v for k,v in cfg.items() if k in ('loadout','title')},netricsa='')
            compile_gameplay(root,probe,asset,palette,[],[],tool)
    if kind=='sky' and not consumers:
        preview=sky_image(obj['id'],asset(m['editor']['palette'],'palette')['colors'])
    updates={} if obj==original else {state['path']:tool.dump(obj)}
    bounded_updates(files,updates,tool)
    binding_changed=kind=='map' and (obj['family']!=original['family'] or obj.get('spatialProfile','bsp')!=original.get('spatialProfile','bsp'))
    info=f'Validated entry settings and sky palette use in {len(consumers)} map(s).'
    if binding_changed:
        # This explicit conversion must pass the complete selected-map compiler.
        # Unchanged bindings retain the existing inspector's draft/link workflow.
        require(not m['dependencies'] and not m['overrides'] and not m['requiredCapabilities'],'resolve linked dependencies/overrides before changing map family or profile')
        family=asset(obj['family'],'family');palette=asset(obj['palette'],'palette')['colors']
        family_palette=asset(family.get('editor',{}).get('palette',m['editor']['palette']),'palette')['colors']
        require(palette==family_palette,'family palette must match the fixed map palette; no remapping')
        from family_editor import mapping
        for name in ('materials','aliases'):
            refs=mapping([[k,v] for k,v in family[name].items()],name=='aliases')
            for identity in refs.values():asset(identity,'material')
        from editor_maps import compile_map
        class LocalTool:
            def manifest(self,unused):return m
            def __getattr__(self,key):return getattr(tool,key)
        compile_map(FrozenPath(dict(files,**updates)),obj['id'],LocalTool())
        info+='\nCompiled the selected map with the chosen family/profile. Editor preview resources are separate: use Choose Map Texture Resources to select the matching family.'
    from editor_maps import validate_arenas
    arenas=validate_arenas(dict(files,**updates),[obj['id']],tool)
    if arenas:info+=f'\nCompiled {len(arenas)} affected arena map(s) with arena restrictions.'
    return updates,preview,info+('\nCompile/launch affected arenas for native admission.' if arenas else '\nCompile affected campaigns for geometry, inventory carry/reset and native admission.')


def edit(source,request,tool,check=False,output=None):
    with Path(request).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    source=Path(source);before=source_files(source);updates,preview,info=plan(before,state,tool)
    if output is not None:
        require(not Path(output).resolve().is_relative_to(source.resolve()),'preview output must be outside the mod')
        require(preview is not None,'select an authored sky to preview; a blank sky uses the original fallback')
        tool.write_zip(output,{'preview.png':preview});return info
    if check:return info
    require(source_files(source)==before,'mod changed during entry validation; retry')
    if updates:
        source=source.resolve()
        if source.is_dir():tool.commit_files(source,{tool.safe_path(source,k):v for k,v in updates.items()})
        else:tool.write_source_zip(source,dict(before,**updates))
    return 'Saved '+state['kind']+' entry settings.\n'+info

