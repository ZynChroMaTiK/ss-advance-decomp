"""Scenery-only timeline editor and offline pivot normalization.

Private bounded IPC; no runtime format, actor schedule or collision changes.
"""
import copy,hashlib,struct
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import decode,encode,require

MAGIC=b'SSASPR01'
MAX_STATE=65536


def source_files(source):
    from source_mod import snapshot
    source=Path(source)
    require(not source.is_symlink() and not getattr(source.lstat(),'st_file_attributes',0)&0x400,'source links are unsupported')
    require(source.is_dir() or source.suffix.lower() in ('.gro','.ssm'),'select a mod folder or GRO archive')
    return snapshot(source,FrozenPath({}),materialize=False)[1]


def digest(files):
    result=hashlib.sha256()
    for name,data in sorted(files.items()):
        result.update(name.encode('utf-8')+b'\0');result.update(hashlib.sha256(data).digest())
    return result.digest()


def context(files,path,tool):
    root=FrozenPath(files);manifest=tool.manifest(root)
    require(path in manifest['assets'].values(),'select a registered scenery object definition')
    assets={key:tool.read_json(tool.safe_path(root,rel)) for key,rel in manifest['assets'].items()}
    require(all(isinstance(value,dict) for value in assets.values()),'asset definitions must be objects')
    obj=tool.read_json(tool.safe_path(root,path))
    require(obj.get('format')=='ssa.object' and assets.get(obj.get('id'))==obj,'select an SSA scenery object definition')
    require(not any(obj.get(k) for k in ('interaction','health','drops','effects')),'only passive scenery is supported')
    sprite=assets.get(obj.get('sprite'),{})
    require(sprite.get('format')=='ssa.sprite' and sprite.get('id')==obj['sprite'],'object needs a registered scenery sprite')
    require(isinstance(sprite.get('editor',{}),dict),'sprite editor metadata must be an object')
    animation=assets.get(obj.get('animation')) if obj.get('animation') else None
    if animation is not None:
        require(animation.get('format')=='ssa.animation' and animation.get('id')==obj['animation'] and animation.get('sprite')==sprite['id'] and
                not animation.get('events') and set(animation.get('sequences',{}))=={'idle'},'only event-free scenery idle animations are supported')
    else:require(not obj.get('animation'),'missing scenery animation')
    for value in assets.values():
        if animation and value.get('animation')==animation['id']:
            require(value['format']=='ssa.object' and value.get('sprite')==sprite['id'],'animation is shared with another sprite or gameplay actor')
        if value.get('sprite')==sprite['id']:
            require(value['format'] in ('ssa.object','ssa.animation'),'sprite is shared with a gameplay actor; duplicate it for scenery editing')
            if value['format']=='ssa.object':require(value.get('animation','')==obj.get('animation',''),'shared scenery uses different animations; duplicate its sprite first')
            else:require(animation is not None and value['id']==animation['id'],'sprite has another animation; duplicate its sprite first')
    image=decode(files[sprite['image']]);require(image['masked'],'scenery needs a masked indexed PNG')
    return manifest,assets,obj,sprite,animation,image


def pack_state(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and type(state['directions']) is int and
            state['directions'] in (1,8) and isinstance(state['frames'],list) and 1<=len(state['frames'])<=256 and
            isinstance(state['steps'],list) and 1<=len(state['steps'])<=64 and type(state['loop']) is bool,'invalid sprite editor state')
    def text(value):
        require(isinstance(value,str),'invalid editor text')
        data=value.encode('utf-8');require(0<len(data)<=1024 and '\0' not in value,'invalid editor text')
        return struct.pack('<I',len(data))+data
    result=MAGIC+state['digest']+text(state['path'])+struct.pack('<4I',state['directions'],len(state['frames']),len(state['steps']),int(state['loop']))
    for frame in state['frames']:
        require(isinstance(frame,dict) and set(frame)=={'name','rect','pivot'} and isinstance(frame['rect'],list) and len(frame['rect'])==4 and
                isinstance(frame['pivot'],list) and len(frame['pivot'])==2 and all(type(n) is int and -2147483648<=n<=2147483647 for n in frame['rect']+frame['pivot']),'invalid sprite frame')
        result+=text(frame['name'])+struct.pack('<6i',*frame['rect'],*frame['pivot'])
    require(all(isinstance(step,(list,tuple)) and len(step)==2 and all(type(n) is int and 0<=n<=0xffffffff for n in step) for step in state['steps']),'invalid sprite step')
    result+=b''.join(struct.pack('<2I',*step) for step in state['steps'])
    require(len(result)<=MAX_STATE,'sprite editor state exceeds limit');return result


def unpack_state(data):
    require(40<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid sprite editor state');at=40
    def words(count,code='I'):
        nonlocal at
        require(at+count*4<=len(data),'truncated sprite editor state')
        values=struct.unpack_from('<'+code*count,data,at);at+=4*count;return values
    def text():
        nonlocal at
        size=words(1)[0];require(0<size<=1024 and at+size<=len(data),'invalid sprite editor string')
        value=data[at:at+size].decode('utf-8');at+=size;require('\0' not in value,'invalid sprite editor text');return value
    state={'digest':data[8:40],'path':text()}
    directions,count,steps,loop=words(4)
    require(directions in (1,8) and 1<=count<=256 and count%directions==0 and count//directions<=32 and 1<=steps<=64 and loop in (0,1),'invalid scenery timeline counts')
    state.update(directions=directions,frames=[],steps=[],loop=bool(loop))
    for _ in range(count):
        name=text();values=words(6,'i');state['frames'].append(dict(name=name,rect=list(values[:4]),pivot=list(values[4:])))
    state['steps']=[list(words(2)) for _ in range(steps)]
    require(at==len(data),'trailing sprite editor data');return state


def inspect(source,path,output,tool):
    files=source_files(source);_,_,obj,sprite,animation,image=context(files,path,tool)
    require(isinstance(sprite.get('frames'),list) and 1<=len(sprite['frames'])<=256,'scenery editor needs 1..256 frames')
    names=[frame['name'] for frame in sprite['frames']]
    seq=animation['sequences']['idle'] if animation else {'frames':[{'frame':names[0],'ticks':6}],'loop':True}
    require(isinstance(seq,dict) and set(seq)=={'frames','loop'} and isinstance(seq['frames'],list) and 1<=len(seq['frames'])<=64,'scenery timeline needs 1..64 steps')
    state=dict(digest=digest(files),path=path,directions=sprite['directions'],frames=sprite['frames'],
               steps=[[names.index(step['frame']),step['ticks']] for step in seq['frames']],loop=seq['loop'])
    data=pack_state(state);unpack_state(data)
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'editor output must be outside the mod')
    tool.write_zip(output,{'state.bin':data,'atlas.png':files[sprite['image']]})
    return 'Loaded scenery sprite and idle timeline.'


def normalize(image,state):
    frames=state['frames'];names=[f['name'] for f in frames];directions=state['directions'];count=len(frames)//directions
    require(len(set(names))==len(names) and all(0<len(n.encode('utf-8'))<=128 and all(ord(c)>=32 for c in n) for n in names),'frame names must be unique printable text (128 UTF-8 bytes max)')
    for index,ticks in state['steps']:
        require(0<=index<count and 1<=ticks<=3600,'timeline uses first-direction frames and 1..3600 ticks')
    width=8;height=8
    for frame in frames:
        x,y,w,h=frame['rect'];px,py=frame['pivot']
        require(1<=w<=512 and 1<=h<=512 and 0<=x<=image['width']-w and 0<=y<=image['height']-h,'frame crop is outside the atlas or exceeds 512 pixels')
        require(0<=px<=512 and 0<=py<=512,'pivot coordinates must be 0..512')
        width=max(width,2*max(px,w-px));height=max(height,py)
        require(any(v for j in range(h) for v in image['pixels'][(y+j)*image['width']+x:(y+j)*image['width']+x+w]),'scenery frame cannot be empty')
        require(all(v==0 for j in range(min(py,h),h) for v in image['pixels'][(y+j)*image['width']+x:(y+j)*image['width']+x+w]),'visible pixels below the pivot are unsupported; place the pivot at or below the feet')
    require(width<=512 and height<=512,'normalized canvas exceeds 512 pixels')
    aw,ah=width*directions,height*count
    require(aw<=4096 and ah<=4096 and aw*ah<=6*1024*1024,'normalized atlas exceeds scenery limits')
    pixels=bytearray(aw*ah);result=[]
    for i,frame in enumerate(frames):
        x,y,w,h=frame['rect'];px,py=frame['pivot'];left=(i//count)*width;top=(i%count)*height
        for row in range(min(h,py)):
            target=(top+height-py+row)*aw+left+width//2-px
            pixels[target:target+w]=image['pixels'][(y+row)*image['width']+x:(y+row)*image['width']+x+w]
        result.append(dict(name=frame['name'],rect=[left,top,width,height],pivot=[width//2,height]))
    palette=[(image['palette'][i]>>3)|((image['palette'][i+1]>>3)<<5)|((image['palette'][i+2]>>3)<<10) for i in range(0,768,3)]
    return result,encode(aw,ah,bytes(pixels),palette,True),[2*width,2*height]


def plan(files,state,tool):
    require(state['digest']==digest(files),'mod changed since the editor opened; close and reopen the timeline')
    manifest,assets,obj,sprite,animation,image=context(files,state['path'],tool)
    frames,png,world=normalize(image,state)
    target='images/scenery/'+sprite['id'].split(':',1)[1].split('/',1)[1]+'.png'
    owned=sprite.get('editor',{}).get('sceneryCanvas')==target and sprite['image']==target
    require(target not in files or owned,'generated scenery image path already exists')
    require(not any(v.get('image')==target and v.get('id')!=sprite['id'] for v in assets.values()),'generated image is shared by another asset')
    sprite=copy.deepcopy(sprite);metadata=sprite.setdefault('editor',{})
    if not owned:metadata['scenerySourceImage']=sprite['image']
    metadata['sceneryCanvas']=target
    sprite.update(image=target,frames=frames,worldSize=world,directions=state['directions'])
    updates={target:png,manifest['assets'][sprite['id']]:tool.dump(sprite)}
    def checked():
        bounded_updates(files,updates,tool)
        from editor_maps import validate_arenas
        validate_arenas(dict(files,**updates),[sprite['id']],tool)
        return updates
    # Pivot/crop edits alone must not promote an ordinary static BSP object to
    # the animated sector-tree gameplay profile.
    if animation is None and state['directions']==1 and len(frames)==1 and state['steps']==[[0,6]] and state['loop']:
        return checked()
    if animation is None:
        from catalog import definition
        namespace=manifest['id'];name=obj['id'].split('/',1)[1]
        animation=definition('animation',namespace,name)
        key=animation['id'];rel='definitions/animation/'+name+'.animation.json'
        require(key not in assets and rel not in files,'animation name already exists; use a separate scenery definition')
        manifest['assets'][key]=rel;updates['mod.json']=tool.dump(manifest)
        for value in assets.values():
            if value.get('format')=='ssa.object' and value.get('sprite')==sprite['id']:
                value=copy.deepcopy(value);value['animation']=key;updates[manifest['assets'][value['id']]]=tool.dump(value)
    else:animation=copy.deepcopy(animation)
    animation.update(sprite=sprite['id'],events=[],sequences={'idle':{'frames':[{'frame':frames[i]['name'],'ticks':ticks} for i,ticks in state['steps']],'loop':state['loop']}})
    updates[manifest['assets'][animation['id']]]=tool.dump(animation)
    # Never modify the original source atlas, collision, placements or actors.
    return checked()


def bounded_updates(files,updates,tool):
    names={name.casefold():name for name in files}
    for name in updates:require(name.casefold() not in names or names[name.casefold()]==name,'generated path conflicts with existing filename case: '+name)
    result=dict(files,**updates)
    require(len(result)<=4096 and all(len(v)<=tool.MAX_FILE for v in result.values()) and sum(map(len,result.values()))<=tool.MAX_PROJECT,'edited source exceeds limits')
    return updates


def apply(source,state_path,tool):
    source=Path(source);state_path=Path(state_path)
    with state_path.open('rb') as stream:state=unpack_state(stream.read(MAX_STATE+1))
    before=source_files(source);source=source.resolve();updates=plan(before,state,tool)
    require(source_files(source)==before,'mod changed during sprite validation; retry')
    if source.is_dir():tool.commit_files(source,{tool.safe_path(source,name):data for name,data in updates.items()})
    else:tool.write_source_zip(source,dict(before,**updates))
    return 'Saved scenery frames, normalized pivots and idle timeline. Compile affected maps to check placement clearance.'
