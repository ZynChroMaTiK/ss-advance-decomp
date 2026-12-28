"""Single-palette texture-family bindings and owned editor texture previews."""
import copy,re,struct
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import decode,encode,require
from sprite_editor import source_files,digest,bounded_updates
import material_image,map_source

MAGIC=b'SSAFED01';MAX_STATE=1024*1024;MAX_ROWS=4096


def context(files,path,tool):
    root=FrozenPath(files)
    try:m=tool.manifest(root)
    except ValueError:m=tool.manifest(root,graph=True)
    require(path in m['assets'].values(),'select a registered texture family definition')
    obj=tool.read_json(tool.safe_path(root,path))
    require(isinstance(obj,dict) and obj.get('format')=='ssa.family' and type(obj.get('version')) is int and obj['version']==1 and m['assets'].get(obj.get('id'))==path,'select an SSA texture family')
    palette_id=obj.get('editor',{}).get('palette',m['editor']['palette'])
    require(palette_id in m['assets'],'missing family palette')
    palette=tool.read_json(tool.safe_path(root,m['assets'][palette_id]));tool.validate_shape(palette,tool.schema('palette'))
    require(palette['id']==palette_id,'palette identity mismatch')
    return root,m,obj,palette_id,palette['colors']


def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32,'invalid family source digest')
    def text(value):
        require(isinstance(value,str) and (not value or value.isprintable()) and len(value.encode('utf-8'))<=1024,'invalid family editor text')
        data=value.encode('utf-8');return struct.pack('<I',len(data))+data
    data=MAGIC+state['digest']+text(state['path'])
    for name in ('materials','aliases'):
        rows=state[name];require(isinstance(rows,list) and len(rows)<=MAX_ROWS,'family table exceeds 4096 rows')
        data+=struct.pack('<I',len(rows))
        for row in rows:
            require(isinstance(row,list) and len(row)==2,'invalid family binding row');data+=text(row[0])+text(row[1])
    require(len(data)<=MAX_STATE,'family editor state exceeds 1 MiB');return data


def unpack(data):
    require(52<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid family editor state');at=40
    def word():
        nonlocal at
        require(at+4<=len(data),'truncated family state');value=struct.unpack_from('<I',data,at)[0];at+=4;return value
    def text():
        nonlocal at
        size=word();require(size<=1024 and at+size<=len(data),'invalid family string');value=data[at:at+size].decode('utf-8');at+=size;return value
    state=dict(digest=data[8:40],path=text())
    for name in ('materials','aliases'):
        size=word();require(size<=MAX_ROWS,'family table exceeds 4096 rows');state[name]=[[text(),text()] for _ in range(size)]
    require(at==len(data),'trailing family editor bytes');pack(state);return state


def inspect(source,path,output,tool):
    files=source_files(source);root,m,obj,palette_id,_=context(files,path,tool)
    state=dict(digest=digest(files),path=path)
    for name in ('materials','aliases'):
        require(isinstance(obj.get(name),dict),'family bindings must be objects');state[name]=[[k,v] for k,v in obj[name].items()]
    choices=[]
    for identity,rel in m['assets'].items():
        value=tool.read_json(tool.safe_path(root,rel))
        if isinstance(value,dict) and value.get('format')=='ssa.material':choices.append(identity)
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'snapshot output must be outside the mod')
    active=m['editor'].get('family',m['id']+':family/main')==obj['id']
    tool.write_zip(output,{'state.bin':pack(state),'materials.txt':'\n'.join(sorted(choices)).encode(),
                          'palette.txt':palette_id.encode(),'active.txt':b'1' if active else b'0'})
    return 'Loaded texture family. Palette is fixed; edit indexed artwork with the existing palette tools.'


def mapping(rows,aliases=False):
    result={};seen=set()
    for key,value in rows:
        require(key and value,'family names and material references cannot be empty')
        require(not aliases or re.fullmatch('[A-Za-z0-9_]{1,8}',key),'aliases must use 1..8 ASCII letters, digits or underscores')
        folded=key.upper() if aliases else key
        require(folded not in seen,'duplicate family name/alias: '+key);seen.add(folded);result[key]=value
    return result


def plan(files,state,tool):
    require(digest(files)==state['digest'],'mod changed since the family editor opened; reopen it')
    root,m,original,palette_id,palette=context(files,state['path'],tool);obj=copy.deepcopy(original)
    obj.update(materials=mapping(state['materials']),aliases=mapping(state['aliases'],True));tool.validate_shape(obj,tool.schema('family'))
    def asset(identity,kind):
        require(identity in m['assets'],'family editor needs a registered local '+kind+': '+identity)
        value=tool.read_json(tool.safe_path(root,m['assets'][identity]));tool.validate_shape(value,tool.schema(kind))
        require(value['id']==identity,'asset identity mismatch');return value
    previews={};images={};decoded_bytes=0;encoded_bytes=0
    for identity in dict.fromkeys([*obj['materials'].values(),*obj['aliases'].values()]):
        value=asset(identity,'material')
        require(value['worldUnitsPerTexel']==2 and value['wrapU']==value['wrapV']=='repeat' and not value['mips'],'family materials need repeating 2-unit texels and generated mips')
        require(value['opacity'] in ({'mode':'opaque'},{'mode':'masked','transparentIndex':0}),'only opaque or binary index-zero materials are supported')
        im=material_image.load(root,value,palette,tool);w,h=im['width'],im['height']
        require(w in (32,64,128,256,512) and h in (32,64,128,256,512),'material dimensions must be powers of two from 32 to 512')
        require(im['masked']==(value['opacity']['mode']=='masked'),'material image/opacity mismatch')
        decoded_bytes+=w*h;require(decoded_bytes<=64*1024*1024,'family editor decoded imagery exceeds 64 MiB')
        images[identity]=im;previews[identity]=encode(w,h,im['pixels'],palette,im['masked'])
        encoded_bytes+=len(previews[identity]);require(encoded_bytes<=tool.MAX_PROJECT,'family preview resources exceed source limit')
    aliases={key.upper():value for key,value in obj['aliases'].items()};affected=0
    for key in aliases:tool.safe_path(root,'resources/textures/'+key+'.png')
    for identity,rel in m['assets'].items():
        value=tool.read_json(tool.safe_path(root,rel))
        if not isinstance(value,dict) or value.get('format')!='ssa.map' or value.get('family')!=obj['id']:continue
        affected+=1
        colors=asset(value['palette'],'palette')['colors'];require(colors==palette,'map '+identity+' does not use the family palette')
        if not value.get('sourceMap'):continue # Empty drafts have no wall references yet.
        source=map_source.parse(map_source.read_source(tool.author_path(root,value['sourceMap']).read_bytes()))
        used={side.get(key,'-').upper() for side in source['sidedef'] for key in ('texturetop','texturemiddle','texturebottom')}-{'-'}
        switches=value.get('gameplay',{}).get('switches',[])
        require(isinstance(switches,list) and all(isinstance(s,dict) and isinstance(s.get('onTexture'),str) for s in switches),'invalid existing switch textures')
        used.update(s['onTexture'].upper() for s in switches)
        require(used<=aliases.keys(),'family edit removes a texture alias used by '+identity+': '+', '.join(sorted(used-aliases.keys())))
        wide=value.get('spatialProfile')=='sector-tree' and any(abs(v[d])>8192 for v in source['vertex'] for d in ('x','y'))
        require(all(images[aliases[key]]['width']<= (512 if wide else 128) and images[aliases[key]]['height']<= (512 if wide else 128) for key in used),'family material exceeds a referencing map profile')
    updates={} if obj==original else {state['path']:tool.dump(obj)}
    active=m['editor'].get('family',m['id']+':family/main')==obj['id']
    if active:
        old={key.upper():value for key,value in mapping([[k,v] for k,v in original['aliases'].items()],True).items()}
        desired={'resources/textures/'+key+'.png':previews[ref] for key,ref in aliases.items()}
        old_paths={'resources/textures/'+key+'.png':ref for key,ref in old.items()}
        for path in set(desired)|set(old_paths):
            new=desired.get(path);current=files.get(path)
            if new==current:continue
            if current is not None:
                require(path in old_paths,'new alias conflicts with an existing resource: '+path)
                previous=asset(old_paths[path],'material');old_image=material_image.load(root,previous,palette,tool)
                require(decode(current,palette)==old_image,'generated texture was independently edited: '+path)
            if new is not None or current is not None:updates[path]=new
    # Deletions are only previews proven to belong to removed aliases above.
    folded={name.casefold():name for name in files}
    for name in updates:require(name.casefold() not in folded or folded[name.casefold()]==name,'resource filename case conflict: '+name)
    after=dict(files)
    for name,data in updates.items():
        if data is None:after.pop(name,None)
        else:after[name]=data
    bounded_updates(after,{},tool)
    from editor_maps import validate_arenas
    arenas=validate_arenas(after,[obj['id']],tool)
    info=f'Validated {len(previews)} material(s), {len(aliases)} alias(es) and references/palettes in {affected} map(s).\n'
    info+=('Active-family texture previews will be refreshed.' if active else 'Inactive family: active editor resources stay unchanged.')
    info+='\nCompile affected maps/arenas or campaigns to check placement, geometry and aggregate native limits.'
    if arenas:info+=f'\nCompiled {len(arenas)} affected arena map(s) with arena restrictions.'
    return updates,previews,info


def edit(source,request,tool,check=False,output=None,material=None):
    with Path(request).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    source=Path(source);before=source_files(source);updates,previews,info=plan(before,state,tool)
    if output is not None:
        require(material in previews,'select a material binding to preview')
        require(not Path(output).resolve().is_relative_to(source.resolve()),'preview output must be outside the mod')
        tool.write_zip(output,{'preview.png':previews[material]});return info
    if check:return info
    require(source_files(source)==before,'mod changed during family validation; retry')
    if updates:
        source=source.resolve()
        if source.is_dir():tool.commit_files(source,{tool.safe_path(source,k):v for k,v in updates.items()})
        else:
            after=dict(before)
            for key,value in updates.items():
                if value is None:after.pop(key,None)
                else:after[key]=value
            tool.write_source_zip(source,after)
    return 'Saved family bindings.\n'+info
