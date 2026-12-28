"""Linear campaign routing and original-controller story panel inspectors."""
import copy,re,struct
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import decode,encode,require
from sprite_editor import source_files,digest,bounded_updates
import presentation_compiler,map_source,campaign_compiler

MAGIC=b'SSACED01';MAX_STATE=65536
LAYOUT={'campaign':((1,16),(3,17)),'cutscene':((3,4),)}


def context(files,path,tool):
    root=FrozenPath(files)
    try:m=tool.manifest(root)
    except ValueError:m=tool.manifest(root,graph=True)
    require(path in m['assets'].values(),'select a registered campaign or cutscene definition')
    obj=tool.read_json(tool.safe_path(root,path));require(isinstance(obj,dict),'definition must be an object')
    kind=obj.get('format');require(kind in ('ssa.campaign','ssa.cutscene'),'select a campaign or story cutscene')
    kind=kind[4:];tool.validate_shape(obj,tool.schema(kind));require(m['assets'].get(obj['id'])==path,'definition identity mismatch')
    if kind=='campaign':require(not any(obj[k] for k in ('variables','unlocks','loadout')),'only linear campaigns without variables, unlocks or campaign loadouts are supported')
    else:
        require(not obj['overlay'] and obj['skip']=='allowed' and obj['replay']=='normal-entry','only normal-entry, skippable story panels are supported')
        require(all(set(panel)<={'image','text','durationMs'} for panel in obj['panels']),'voice/subtitle panels are outside the supported story editor')
    return root,m,obj,kind


def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and state['kind'] in LAYOUT and type(state['carry']) is bool,'invalid campaign editor state')
    def text(value):
        require(isinstance(value,str) and all(c=='\n' or c.isprintable() for c in value) and len(value.encode('utf-8'))<=2047,'invalid campaign editor text')
        raw=value.encode('utf-8');return struct.pack('<I',len(raw))+raw
    data=MAGIC+state['digest']+text(state['path'])+text(state['kind'])+text(state['value'])+struct.pack('<I',state['carry'])
    require(isinstance(state['tables'],list) and len(state['tables'])==len(LAYOUT[state['kind']]),'invalid campaign editor tables')
    for rows,(cols,limit) in zip(state['tables'],LAYOUT[state['kind']]):
        require(isinstance(rows,list) and len(rows)<=limit,'campaign table exceeds row limit');data+=struct.pack('<I',len(rows))
        for row in rows:
            require(isinstance(row,list) and len(row)==cols,'invalid campaign table row')
            for value in row:data+=text(value)
    require(len(data)<=MAX_STATE,'campaign editor state exceeds 64 KiB');return data


def unpack(data):
    require(60<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid campaign editor header');at=40
    def word():
        nonlocal at
        require(at+4<=len(data),'truncated campaign editor state');n=struct.unpack_from('<I',data,at)[0];at+=4;return n
    def text():
        nonlocal at
        n=word();require(n<=2047 and at+n<=len(data),'invalid campaign editor string');s=data[at:at+n].decode('utf-8');at+=n;return s
    state=dict(digest=data[8:40],path=text(),kind=text(),value=text());flag=word()
    require(state['kind'] in LAYOUT and flag<=1,'invalid campaign editor kind/flag');state.update(carry=bool(flag),tables=[])
    for cols,limit in LAYOUT[state['kind']]:
        n=word();require(n<=limit,'campaign table exceeds row limit');state['tables'].append([[text() for _ in range(cols)] for _ in range(n)])
    require(at==len(data),'trailing campaign editor bytes');pack(state);return state


def inspect(source,path,output,tool):
    files=source_files(source);root,m,obj,kind=context(files,path,tool)
    if kind=='campaign':
        require(all(isinstance(row,dict) and set(row)==({'event','cutscene','afterMap'} if row.get('event')=='chapter-end' else {'event','cutscene'}) for row in obj['chapters']),'unsupported chapter fields')
        tables=[[[identity] for identity in obj['maps']],[[row['event'],row.get('afterMap',''),row['cutscene']] for row in obj['chapters']]]
    else:tables=[[[row.get('image',''),row.get('text',''),str(row['durationMs'])] for row in obj['panels']]]
    state=dict(digest=digest(files),path=path,kind=kind,value=obj['title'] if kind=='campaign' else obj['music'],carry=obj['inventoryCarry'] if kind=='campaign' else False,tables=tables)
    choices={'maps':[],'cutscenes':[],'images':sorted(name for name in files if name.endswith('.png') and not name.startswith('resources/') and name.isprintable())}
    for identity,rel in m['assets'].items():
        value=tool.read_json(tool.safe_path(root,rel))
        if isinstance(value,dict) and value.get('format') in ('ssa.map','ssa.cutscene'):choices['maps' if value['format']=='ssa.map' else 'cutscenes'].append(identity)
    palette=obj.get('palette') or m['editor']['palette']
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'editor snapshot must be outside the mod')
    tool.write_zip(output,{'state.bin':pack(state),'palette.txt':palette.encode(),**{name+'.txt':'\n'.join(values).encode() for name,values in choices.items()}})
    return 'Loaded '+kind+' editor. Only existing linear routing and original story-controller features are supported.'


def campaign_shape(obj,tool):
    tool.validate_shape(obj,tool.schema('campaign'));maps=obj['maps']
    require(1<=len(maps)<=16 and all(isinstance(v,str) for v in maps) and len(set(maps))==len(maps) and obj['entryMap']==maps[0],'campaign needs 1..16 unique maps with the first as entry')
    require(not any(obj[k] for k in ('variables','unlocks','loadout')),'campaign variables, unlocks and campaign loadouts are unsupported')
    campaign_compiler.string(obj['title']);return maps


def plan(files,state,tool):
    require(digest(files)==state['digest'],'mod changed since the campaign editor opened; reopen it')
    root,m,original,kind=context(files,state['path'],tool);require(state['kind']==kind,'editor kind changed');obj=copy.deepcopy(original)
    assets={identity:tool.read_json(tool.safe_path(root,rel)) for identity,rel in m['assets'].items()};updates={};map_changes=[]
    def asset(identity,expected=None):
        require(isinstance(identity,str) and identity in assets,'select a registered local asset: '+str(identity));value=assets[identity]
        require(isinstance(value,dict) and value.get('id')==identity,'asset identity mismatch')
        if expected:tool.validate_shape(value,tool.schema(expected))
        return value
    if kind=='campaign':
        obj.update(title=state['value'],inventoryCarry=state['carry'],maps=[row[0] for row in state['tables'][0]])
        obj['entryMap']=obj['maps'][0] if obj['maps'] else '';obj['chapters']=[]
        for event,after,cutscene in state['tables'][1]:
            require(event=='chapter-end' or not after,'only chapter-end stories use afterMap')
            row=dict(event=event,cutscene=cutscene)
            if event=='chapter-end':row['afterMap']=after
            obj['chapters'].append(row)
        maps=campaign_shape(obj,tool)
        for i,identity in enumerate(maps):
            value=copy.deepcopy(asset(identity,'map'));exits=value['exits']
            require(isinstance(exits,dict) and len(exits)==1,'each map needs one existing named exit before campaign ordering')
            name=next(iter(exits));require(re.fullmatch('[a-z][a-z0-9_-]{0,63}',name),'invalid existing exit name')
            source=map_source.parse(map_source.read_source(tool.author_path(root,value['sourceMap']).read_bytes()))
            marked=[s['user_ssa_exit'] for s in source['sector'] if s.get('user_ssa_exit')]
            require(marked==[name],'map must have exactly one matching authored exit sector: '+identity)
            target=maps[i+1] if i+1<len(maps) else 'end'
            if exits[name]!=target:
                value['exits']={name:target};updates[m['assets'][identity]]=tool.dump(value);assets[identity]=value;map_changes.append(identity)
        for identity,value in assets.items():
            if identity==obj['id'] or not isinstance(value,dict) or value.get('format')!='ssa.campaign':continue
            route=value.get('maps',[])
            if not set(map_changes).intersection(route):continue
            for i,ref in enumerate(route):
                if ref in map_changes:
                    expected=route[i+1] if i+1<len(route) else 'end'
                    require(list(asset(ref,'map')['exits'].values())==[expected],'exit retargeting would break shared campaign '+identity)
    else:
        require(not state['carry'],'cutscene has no inventory carry setting')
        obj.update(music=state['value'],palette=obj['palette'] or m['editor']['palette'],panels=[])
        for image,text,duration in state['tables'][0]:
            require(duration.isascii() and duration.isdigit(),'panel hold must be integer milliseconds')
            obj['panels'].append(dict(image=image,text=text,durationMs=int(duration)))
        tool.validate_shape(obj,tool.schema('cutscene'))
    assets[obj['id']]=obj
    if obj!=original:updates[state['path']]=tool.dump(obj)
    # Existing presentation compiler sees the same validated local manifest; a
    # linked build must still resolve dependencies before runtime compilation.
    class LocalTool:
        def manifest(self,unused):return m
        def __getattr__(self,name):return getattr(tool,name)
    local=LocalTool();consumers=[]
    if kind=='campaign':consumers=[obj]
    else:consumers=[value for value in assets.values() if isinstance(value,dict) and value.get('format')=='ssa.campaign' and any(isinstance(row,dict) and row.get('cutscene')==obj['id'] for row in value.get('chapters',[]))]
    for campaign in consumers:
        maps=campaign_shape(campaign,tool)
        for identity in maps:asset(identity,'map')
        for row in campaign['chapters']:
            cut=asset(row.get('cutscene'),'cutscene');palette=asset(cut['palette'],'palette');require(len(palette['colors'])==256,'story needs a 256-entry palette')
        presentation_compiler.compile_presentation(root,campaign,maps,asset,local)
    previews={}
    if kind=='cutscene':
        palette=asset(obj['palette'],'palette')['colors']
        standalone=dict(format='ssa.campaign',title='Story preview',chapters=[dict(event='intro',cutscene=obj['id'])])
        presentation_compiler.compile_presentation(root,standalone,['preview:map/first'],asset,local)
        for i,panel in enumerate(obj['panels']):
            im=decode(tool.author_path(root,panel['image']).read_bytes(),palette)
            previews[f'{i}.png']=encode(128,128,im['pixels'],palette)
    bounded_updates(files,updates,tool)
    info=f'Validated {len(consumers)} campaign presentation binding(s).'
    if map_changes:info+='\nRetarget existing exits in: '+', '.join(map_changes)+'.'
    info+='\nCompile the campaign to check geometry, starts, wrapped text and native resource limits.'
    return updates,previews,info


def edit(source,request,tool,check=False,output=None,index=0):
    with Path(request).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    source=Path(source);before=source_files(source);updates,previews,info=plan(before,state,tool)
    if output is not None:
        require(not Path(output).resolve().is_relative_to(source.resolve()),'preview output must be outside the mod')
        require(str(index)+'.png' in previews,'select an existing story panel')
        tool.write_zip(output,{'preview.png':previews[str(index)+'.png']});return info
    if check:return info
    require(source_files(source)==before,'mod changed during campaign validation; retry')
    if updates:
        source=source.resolve()
        if source.is_dir():tool.commit_files(source,{tool.safe_path(source,k):v for k,v in updates.items()})
        else:tool.write_source_zip(source,dict(before,**updates))
    return 'Saved '+state['kind']+' settings.\n'+info
