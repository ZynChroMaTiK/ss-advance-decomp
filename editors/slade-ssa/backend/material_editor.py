"""Bounded static material authoring through the existing compiler."""
import copy,struct
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import decode,encode,require
from sprite_editor import source_files,digest,bounded_updates
import material_image

MAGIC=b'SSAMED02';MAX_STATE=65536


def context(files,path,tool):
    root=FrozenPath(files)
    try:m=tool.manifest(root)
    except ValueError:m=tool.manifest(root,graph=True) # Local assets in a declared linked package.
    require(path in m['assets'].values(),'select a registered material definition')
    obj=tool.read_json(tool.safe_path(root,path))
    require(isinstance(obj,dict) and obj.get('format')=='ssa.material' and type(obj.get('version')) is int and obj['version']==1 and m['assets'].get(obj.get('id'))==path,'select a supported SSA material definition')
    require(obj.get('worldUnitsPerTexel')==2 and obj.get('wrapU')==obj.get('wrapV')=='repeat' and not obj.get('mips'),'editor supports repeating materials at 2 units/texel without authored mips')
    # A material already bound to the selected family uses that scene palette,
    # including when repairing a missing/wrong base-image reference.
    selected=m['editor'].get('family',m['id']+':family/main');family={}
    if selected in m['assets']:family=tool.read_json(tool.safe_path(root,m['assets'][selected]))
    bound=obj['id'] in family.get('aliases',{}).values() or obj['id'] in family.get('materials',{}).values()
    image=None
    if obj.get('image') and not bound:
        try:image=decode(tool.author_path(root,obj['image']).read_bytes())
        except (ValueError,OSError):pass # Draft reference repair uses the shared mod palette.
    if image:
        p=image['palette']
        palette=[(p[i]>>3)|((p[i+1]>>3)<<5)|((p[i+2]>>3)<<10) for i in range(0,768,3)]
    else:
        palette_id=family.get('editor',{}).get('palette',m['editor']['palette']) if bound else m['editor']['palette']
        palette=tool.read_json(tool.safe_path(root,m['assets'][palette_id]))['colors']
    return root,m,obj,palette


def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and type(state['masked']) is bool and set(state)=={'path','image','masked','digest'},'invalid material editor state')
    def text(value):
        require(isinstance(value,str) and (not value or value.isprintable()) and len(value.encode('utf-8'))<=1024,'invalid material editor path')
        data=value.encode('utf-8');return struct.pack('<I',len(data))+data
    result=MAGIC+state['digest']+text(state['path'])+text(state['image'])+struct.pack('<I',state['masked'])
    require(len(result)<=MAX_STATE,'material editor state exceeds 64 KiB');return result


def unpack(data):
    require(52<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid material editor state');at=40
    def words(n,kind='I'):
        nonlocal at
        require(at+4*n<=len(data),'truncated material editor state');values=struct.unpack_from('<'+kind*n,data,at);at+=4*n;return values
    def text():
        nonlocal at
        n=words(1)[0];require(n<=1024 and at+n<=len(data),'invalid material editor path');value=data[at:at+n].decode('utf-8');at+=n
        require(not value or value.isprintable(),'invalid material editor path');return value
    state=dict(digest=data[8:40],path=text(),image=text())
    mask=words(1)[0];require(mask<=1,'invalid material mask')
    state.update(masked=bool(mask))
    require(at==len(data),'trailing material editor bytes');pack(state);return state


def plan(files,state,tool):
    pack(state)
    require(digest(files)==state['digest'],'mod changed since the material editor opened; reopen it')
    root,m,obj,palette=context(files,state['path'],tool);obj=copy.deepcopy(obj)
    obj.update(image=state['image'],opacity={'mode':'masked','transparentIndex':0} if state['masked'] else {'mode':'opaque'})
    base=material_image.load(root,obj,palette,tool);w,h=base['width'],base['height']
    require(w in (32,64,128,256,512) and h in (32,64,128,256,512),'material dimensions must be powers of two from 32 to 512')
    require(base['masked']==state['masked'],'select a PNG whose transparency matches the material opacity')
    previews={'00.png':encode(w,h,base['pixels'],palette,state['masked'])}
    updates={state['path']:tool.dump(obj)}
    selected=m['editor'].get('family',m['id']+':family/main')
    if selected in m['assets']:
        family=tool.read_json(tool.safe_path(root,m['assets'][selected]))
        aliases=family.get('aliases',{});matched=[alias for alias,value in aliases.items() if value==obj['id']]
        if matched:
            family_palette=tool.read_json(tool.safe_path(root,m['assets'][family.get('editor',{}).get('palette',m['editor']['palette'])]))['colors']
            # Resource previews must use the same selected family palette.
            decode(previews['00.png'],family_palette)
            import re
            require(all(re.fullmatch('[A-Za-z0-9_]{1,8}',alias) for alias in matched),'invalid material alias')
            for alias in matched:updates['resources/textures/'+alias.upper()+'.png']=previews['00.png']
    bounded_updates(files,updates,tool)
    from editor_maps import validate_arenas
    validate_arenas(dict(files,**updates),[obj['id']],tool)
    return updates,previews


def inspect(source,path,output,tool):
    files=source_files(source);_,_,obj,_=context(files,path,tool)
    require(obj['opacity'] in ({'mode':'opaque'},{'mode':'masked','transparentIndex':0}),'unsupported material opacity')
    require('layers' not in obj and 'animation' not in obj,'migrate legacy material first')
    state=dict(digest=digest(files),path=path,image=obj['image'],masked=obj['opacity']['mode']=='masked')
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'snapshot output must be outside the mod')
    choices='\n'.join(sorted(name for name in files if name.endswith('.png') and not name.startswith('resources/') and name.isprintable()))
    tool.write_zip(output,{'state.bin':pack(state),'images.txt':choices.encode('utf-8')})
    return 'Loaded material definition.'


def edit(source,state_path,tool,output=None):
    with Path(state_path).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    source=Path(source);before=source_files(source);updates,previews=plan(before,state,tool)
    if output is not None:
        require(not Path(output).resolve().is_relative_to(source.resolve()),'preview output must be outside the mod')
        tool.write_zip(output,previews);return 'Compiled material preview.'
    require(source_files(source)==before,'mod changed during material validation; retry')
    source=source.resolve()
    if source.is_dir():tool.commit_files(source,{tool.safe_path(source,name):data for name,data in updates.items()})
    else:tool.write_source_zip(source,dict(before,**updates))
    return 'Saved material and refreshed its selected-family previews. Compile affected maps to check placement and profile limits.'
