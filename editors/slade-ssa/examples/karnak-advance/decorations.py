"""Original mesh views with stable world scale and sampled original palm sway."""
import math,struct
import numpy as np
from PIL import Image
from model_sprite import render,animations
from png_profile import encode


def sprite_bank(builder,name,model,texture,animated=False,stretch=(1,1,1),directions=8,padding=2,radius=None,height_limit=None,pose_floor=False):
    data=builder.resources.bytes(model)
    def chunk(tag):
        at=data.index(tag);n=struct.unpack_from('<I',data,at+4)[0];return data[at+8:at+8+n]
    count=struct.unpack('<I',chunk(b'IVTX'))[0]
    nframes=struct.unpack('<I',chunk(b'IFRM'))[0]
    at=data.index(b'STXH')+16
    base=np.asarray(struct.unpack_from('<3f',data,at));center=np.asarray(struct.unpack_from('<3f',data,at+12))
    tag=b'AV17' if b'AV17' in data[:64] else b'AFVX'
    vertices=np.frombuffer(chunk(tag),dtype='<i2' if tag==b'AV17' else 'i1').reshape(nframes,count,4)[:,:,:3]
    vertices=(vertices*base+center)*np.asarray(stretch)
    sequence=animations(data)[0] if animated else dict(frames=[0],seconds=1)
    vertices=vertices[sequence['frames']]
    if height_limit is not None:
        scale=min(1,(height_limit//2)/(np.ptp(vertices[:,:,1])*20))
        stretch=(stretch[0],stretch[1]*scale,stretch[2]);vertices[:,:,1]*=scale
    # Eight full views, no mirrored asymmetry and no per-view auto-fit.
    width=max(8,2*math.ceil((np.hypot(vertices[:,:,0],vertices[:,:,2]).max()*40+padding)/2))
    height=max(8,math.ceil(np.ptp(vertices[:,:,1])*20-1e-6)+padding)
    assert width<=512 and height<=512,(model,width,height)
    temporal=8 if animated else 1
    assert width*directions<=4096 and height*temporal<=4096
    atlas=Image.new('RGBA',(width*directions,height*temporal));records=[]
    for direction in range(directions):
        for step in range(temporal):
            phase=step/(temporal-1) if animated else 0;f=0
            im,info=render(builder.resources,model,texture,angle=direction*45,size=(width,height),model_stretch=stretch,
                frame=sequence['frames'][f],next_frame=sequence['frames'][(f+1)%len(sequence['frames'])],blend=phase,world_scale=20,pose_floor=pose_floor)
            # TFE X/Y/Z -> SSA X/Z/Y changes handedness. SSA's screen-right
            # axis is the negative of this offline camera's screen-right axis.
            im=im.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            atlas.paste(im,(direction*width,step*height))
            records.append(dict(name=f'd{direction}-f{step}',rect=[direction*width,step*height,width,height],pivot=[width//2,height]))
    if pose_floor:
        assert not animated
        # Some holder meshes include transparent geometry below the visible
        # base. Shift the whole bank by one common amount, preserving relative
        # view alignment and scale while grounding the visible model.
        bottom=atlas.getchannel('A').getbbox()[3]
        if bottom<height:
            grounded=Image.new('RGBA',atlas.size)
            grounded.paste(atlas.crop((0,0,atlas.width,bottom)),(0,height-bottom))
            atlas=grounded
    path=f'images/decor/{name}.png';mask=atlas.getchannel('A').tobytes();pix=builder.indexed(atlas)
    builder.put(path,encode(atlas.width,atlas.height,bytes(c if mask[i]>=128 else 0 for i,c in enumerate(pix)),builder.palette,True))
    sprite=builder.asset('sprite',name,image=path,frames=records,directions=directions,worldSize=[2*width,2*height])
    anim=''
    if animated:
        order=list(range(temporal))+list(range(temporal-2,0,-1))
        ticks=360 # Six-second wind cycle; reuse the reverse poses in memory.
        steps=[dict(frame=f'd0-f{frame}',ticks=round((i+1)*ticks/len(order))-round(i*ticks/len(order))) for i,frame in enumerate(order)]
        anim=builder.asset('animation',name,sprite=sprite,sequences={'idle':{'frames':steps,'loop':True}},events=[])
    obj=builder.asset('object',name,sprite=sprite,animation=anim,collision={'shape':'cylinder','radius':radius if radius is not None else 24 if animated else 32,'height':2*height})
    return obj,dict(model=model,texture=texture,directions=directions,frames=temporal,width=width,height=height,source_animation=sequence,cycle_ticks=360 if animated else 0,world_scale=40)

def install_sphinxes(builder):
    from shapely.geometry import Point
    records=[];banks={};total=sum(t['type']==100 for t in builder.source['thing'])
    # Unique statues precede repeated sphinxes within the same 64-prop budget.
    entities=sorted(builder.world['entities'],key=lambda e:('Sphinx03' in e.get('model',''),e['id']))
    for e in entities:
        model=e.get('model','')
        kind='sphinx' if 'Sphinx03' in model else 'monkey' if 'TothMonkey' in model else 'amon' if '/Amon/' in model.replace('\\','/') else ''
        shrine=e['id'] in (1395,1545)
        if not kind or (not shrine and not -2<=e['placement'][1]<=4) or total>=64:continue
        x,y,z=e['placement'][:3]
        if not builder.floor.covers(Point(x,z)):continue
        md=e['model_data'];stretch=tuple(round(s,3) for s in md['stretch']);key=(model,md['textures'][0],stretch)
        if key not in banks:
            banks[key]=sprite_bank(builder,f'{kind}-{len(banks)}',e['model'],md['textures'][0],stretch=stretch)
        obj,info=banks[key];sector,pos=builder.locate((x,z),32);sec=builder.source['sector'][sector]
        if sec['heightceiling']-sec['heightfloor']<info['height']*2:continue
        if builder.add_thing(100,(x,z),f'{kind}-{e["id"]}',angle=round(270-e['placement'][3])%360,clearance=32,user_ssa_definition=obj):
            total+=1;records.append(dict(entity=e['id'],kind=kind,**info))
    return records
