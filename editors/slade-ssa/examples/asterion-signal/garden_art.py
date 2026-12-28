"""Original-palette foliage and architecture art, plus explicit plane colors."""
import struct
from PIL import Image
from png_profile import encode,palette_bytes

def install(root,rom,here,put,asset,tool):
    plants=Image.open(here/'art-source/trees-atlas.png').convert('RGBA')
    columns=Image.open(here/'art-source/column-atlas.png').convert('RGB')
    ranges=((0,.331),(.331,.48),(.48,.73),(.73,1));names=('palm','cypress','papyrus','olive');raw=rom.read_bytes();tones=[]
    for episode in range(2):
        palette=list(struct.unpack_from('<256H',raw,0x454a5c+512*episode));prefix='rome-' if episode else ''
        pal=Image.new('P',(1,1));pal.putpalette(palette_bytes(palette))
        def pack(im,masked,buried_rows=0):
            data=bytearray(im.convert('RGB').quantize(palette=pal,dither=Image.Dither.NONE).tobytes())
            if masked:
                for i,a in enumerate(im.getchannel('A').tobytes()):
                    if a<128:data[i]=0
                    elif not data[i]:data[i]=1
                # Resampling/alpha thresholding can erase the last root row.
                # Register the final indexed silhouette, not its pre-resize box.
                last=max(i//im.width for i,v in enumerate(data) if v)
                # Exposed roots below the trunk's soil line belong inside the
                # geometric planter. Keep only its above-soil silhouette.
                ground=max(0,last-buried_rows)
                shift=(im.height-1-ground)*im.width
                data=bytearray(shift)+data[:(ground+1)*im.width]
            return encode(im.width,im.height,bytes(data),palette,masked)
        for name,(left,right) in zip(names,ranges):
            im=plants.crop((round(left*plants.width),0,round(right*plants.width),plants.height))
            box=im.getchannel('A').point(lambda a:255 if a>=128 else 0).getbbox();im=im.crop(box)
            size=(64,96) if name!='papyrus' else (64,64)
            # Aspect-preserving fit, bottom aligned to avoid floating bases.
            im.thumbnail(size,Image.Resampling.LANCZOS);canvas=Image.new('RGBA',size)
            canvas.paste(im,((size[0]-im.width)//2,size[1]-im.height))
            path='images/'+prefix+name+'.png';put(root,path,pack(canvas,True,{'palm':6,'cypress':5,'papyrus':5,'olive':6}[name]))
            sprite=asset(root,'sprite',prefix+name,image=path,frames=[dict(name='idle',rect=[0,0,*size],pivot=[size[0]//2,size[1]])],worldSize=[2*size[0],2*size[1]])
            asset(root,'object',prefix+name,sprite=sprite,collision=dict(shape='cylinder',radius=12,height=2*size[1]))
            path='definitions/sprite/'+prefix+name+'.sprite.json';o=tool.read_json(root/path);o['editor']['palette']='asterion:palette/'+('rome' if episode else 'main');put(root,path,o)
        fp='definitions/family/'+('rome' if episode else 'main')+'.family.json';family=tool.read_json(root/fp)
        for row,name in enumerate(('pillar','basalt')):
            im=columns.crop((episode*columns.width//2,row*columns.height//2,(episode+1)*columns.width//2,(row+1)*columns.height//2)).resize((128,128),Image.Resampling.LANCZOS)
            path='images/'+prefix+name+'.png';put(root,path,pack(im,False))
            material=asset(root,'material',prefix+name,image=path)
            p='definitions/material/'+prefix+name+'.material.json';o=tool.read_json(root/p);o['editor']['palette']='asterion:palette/'+('rome' if episode else 'main');put(root,p,o)
            family['materials'][name]=material;family['aliases'][name.upper()]=material
        put(root,fp,family)
        rgb=[((v&31)*255//31,((v>>5)&31)*255//31,(v>>10)*255//31) for v in palette];colors={};taken=set()
        for name,target in [('water',(35,90,145)),('lava',(235,75,15)),('border',(184,155,83)),('basalt',(42,35,30)),('ember',(105,42,22))]:
            index=min((i for i in range(1,255) if i!=35 and i not in taken),key=lambda i:sum((rgb[i][c]-target[c])**2 for c in range(3)))
            colors[name]=index;taken.add(index)
        tones.append(colors)
    return tones
