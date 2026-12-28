"""Architectural atlas import: exact original palette, small detail materials."""
import struct
from PIL import Image
from png_profile import encode,palette_bytes

DETAILS=('trim','step','jamb','frieze')

def install(root,rom,here,put,asset,tool):
    atlas=Image.open(here/'art-source/architectural-atlas.png').convert('RGB')
    switches=Image.open(here/'art-source/switch-panels.png').convert('RGB')
    gallery=Image.open(here/'art-source/gallery-atlas.png').convert('RGB')
    fence=Image.open(here/'art-source/short-railing.png').convert('RGBA')
    box=fence.getchannel('A').point(lambda a:255 if a>=128 else 0).getbbox()
    fence=fence.crop(box).resize((128,32),Image.Resampling.LANCZOS)
    w,h=atlas.size;raw=rom.read_bytes()
    for episode in range(2):
        palette=list(struct.unpack_from('<256H',raw,0x454a5c+episode*512))
        pal=Image.new('P',(1,1));pal.putpalette(palette_bytes(palette))
        prefix='rome-' if episode else ''
        family_path='definitions/family/'+('rome' if episode else 'main')+'.family.json'
        family=tool.read_json(root/family_path)
        images={}
        for row,names,size in ((episode,('sandstone','teal','machine','stars'),64),(2+episode,DETAILS,32)):
            for col,name in enumerate(names):
                images[name]=atlas.crop((col*w//4,row*h//4,(col+1)*w//4,(row+1)*h//4)).resize((size,size),Image.Resampling.LANCZOS)
        images['lowfence']=fence
        for col,name in enumerate(('mural1','mural2','trimwall')):
            images[name]=gallery.crop((col*gallery.width//3,episode*gallery.height//2,(col+1)*gallery.width//3,(episode+1)*gallery.height//2)).resize((128,128),Image.Resampling.LANCZOS)
        for state in range(2):
            col=episode*2+state
            images['swon' if state else 'swoff']=switches.crop((col*switches.width//4,0,(col+1)*switches.width//4,switches.height)).resize((64,128),Image.Resampling.LANCZOS)
        for name,im in images.items():
            masked=name=='lowfence';pixels=bytearray(im.convert('RGB').quantize(palette=pal,dither=Image.Dither.NONE).tobytes())
            if masked:
                for i,a in enumerate(im.getchannel('A').tobytes()):
                    if a<128:pixels[i]=0
                    elif pixels[i]==0:pixels[i]=1
            filename='images/'+prefix+name+'.png';put(root,filename,encode(im.width,im.height,bytes(pixels),palette,masked))
            identity=asset(root,'material',prefix+name,image=filename,opacity={'mode':'masked','transparentIndex':0} if masked else {'mode':'opaque'})
            path='definitions/material/'+prefix+name+'.material.json';obj=tool.read_json(root/path)
            obj['editor']['palette']='asterion:palette/'+('rome' if episode else 'main');put(root,path,obj)
            family['materials'][name]=identity;family['aliases']['SAND' if name=='sandstone' else name.upper()]=identity
        put(root,family_path,family)
    put(root,'images/wall.png',(root/'images/sandstone.png').read_bytes())
