"""Rebuild The Asterion Signal from its original art. Requires Pillow.

The editable .gro remains the game/editor source of truth after installation.
Never overwrite an existing output or installed archive.
"""
import argparse
import importlib.util
import json
import math
from pathlib import Path
import struct
import sys
from PIL import Image, ImageOps

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[3]
sys.path.insert(0,str(ROOT/'editors/slade-ssa/backend'))
import ssa_tool as tool
import campaign_compiler, runtime_mod, base_textures
sys.path.insert(0,str(HERE))
from layouts import layout,design
from music import music,credits,SOURCE as MUSIC_SOURCE
import expansion,architecture
from png_profile import encode,palette_bytes
spec=importlib.util.spec_from_file_location('showcase',HERE.parent/'modding-showcase/create.py')
kit=importlib.util.module_from_spec(spec);spec.loader.exec_module(kit)
put,asset,save_map=kit.put,kit.asset,kit.save_map

INTRO="""


THE ASTERION SIGNAL

NETRICSA has intercepted a transmission older than the pyramids. Its source is an abandoned observatory buried beneath the desert.

The builders did not use the stars to tell the time. They used them to open a door.

Three chambers still feed the instrument: the Arrival Court, the Meridian Gallery and the Lens of Asterion. Follow the bronze star reliefs through the complex and reach its central lens before the signal completes another cycle.

Hostile life signs surround the instrument. Secure the courts and follow the relay into a second observatory in Rome.

This is a six-level combat campaign. Follow the bronze star reliefs to each exit. Collect the golden ankh after defeating the final defenders to end the signal."""
ENDING="""

SIGNAL LOST

As Sam crosses the final threshold, the last alignment breaks. The ancient signal collapses into silence. Above the observatory, the impossible light disappears and the first ordinary sunrise in centuries warms the stone.

NETRICSA archives the coordinates, then deletes the outgoing transmission. Some invitations are better left unanswered.

Sam looks at the broken instrument.

Next time, use a wristwatch.

THE ASTERION SIGNAL
An editable example campaign for Serious Sam Advance PC.

Maps, narrative, indexed textures, static props, XM music and story panels are included as editable sources. Open this .gro in SLADE SSA to make it your own.

Thanks for exploring."""

def graphics(root,rom):
    art=HERE/'art-source';images={}
    for name in ('intro','ending'):
        images[name]=ImageOps.fit(Image.open(art/(name+'.png')).convert('RGB'),(128,128),method=Image.Resampling.LANCZOS,centering=(.5,.36))
    atlas=Image.open(art/'textures.png').convert('RGB');w,h=atlas.size
    for name,(x,y) in zip(('sandstone','teal','machine','stars'),((0,0),(1,0),(0,1),(1,1))):
        images[name]=atlas.crop((x*w//2,y*h//2,(x+1)*w//2,(y+1)*h//2)).resize((64,64),Image.Resampling.LANCZOS)
    props=Image.open(art/'props.png').convert('RGBA');w,h=props.size
    for i,name in enumerate(('column','astrolabe','crystal','urn')):
        p=props.crop((i*w//4,0,(i+1)*w//4,h));box=p.getchannel('A').point(lambda a:255 if a>=128 else 0).getbbox()
        if box:p=p.crop(box)
        width,height={'column':(32,112),'astrolabe':(64,64),'crystal':(40,64),'urn':(32,40)}[name]
        p.thumbnail((width,height),Image.Resampling.LANCZOS)
        # The renderer uses palette index zero as a hard mask. Ground the last
        # visible texel, not faint discarded alpha fringes in the source art.
        box=p.getchannel('A').point(lambda a:255 if a>=128 else 0).getbbox()
        if box:p=p.crop((0,0,p.width,box[3]))
        canvas=Image.new('RGBA',(width,height));canvas.alpha_composite(p,((width-p.width)//2,height-p.height));images[name]=canvas
    images['fence']=Image.open(art/'fence.png').convert('RGBA').resize((128,128),Image.Resampling.LANCZOS)
    # Preserve every original Egypt index: weapons, enemies and player sprites
    # share this table. New art is mapped INTO it, never the other way around.
    data=base_textures.read_rom(rom)
    palette=list(struct.unpack_from('<256H',data,0x454a5c))
    rgb=[((v&31)*255//31,((v>>5)&31)*255//31,(v>>10)*255//31) for v in palette]
    def nearest(color,skip=(0,35,255)):
        return min((i for i in range(256) if i not in skip),key=lambda i:sum((rgb[i][c]-color[c])**2 for c in range(3)))
    tones={name:nearest(color) for name,color in {'sand':(119,98,67),'slate':(55,64,66),'ceiling':(38,35,29)}.items()}
    pal=Image.new('P',(1,1));pal.putpalette(palette_bytes(palette))
    def indexed(im,masked=False):
        pixels=bytearray(im.convert('RGB').quantize(palette=pal,dither=Image.Dither.NONE).tobytes())
        if masked:
            alpha=im.getchannel('A').tobytes()
            for i,a in enumerate(alpha):
                if a<128:pixels[i]=0
                elif not pixels[i]:pixels[i]=nearest(im.convert('RGB').getpixel((i%im.width,i//im.width)),skip=(0,))
        return bytes(pixels)
    obj=tool.read_json(root/'definitions/palette/main.palette.json');obj['colors']=palette;obj['names']=tones;obj['editor']['basePalette']='original-egypt-256-unchanged';put(root,'definitions/palette/main.palette.json',obj)
    for name,im in images.items():put(root,'images/'+name+'.png',encode(*im.size,indexed(im,im.mode=='RGBA'),palette,im.mode=='RGBA'))
    put(root,'images/wall.png',(root/'images/sandstone.png').read_bytes())
    family=tool.read_json(root/'definitions/family/main.family.json');family['materials']={};family['aliases']={}
    for name in ('sandstone','teal','machine','stars','fence'):
        material=asset(root,'material',name,image='images/'+name+'.png',opacity={'mode':'masked','transparentIndex':0} if name=='fence' else {'mode':'opaque'})
        family['materials'][name]=material;family['aliases']['SAND' if name=='sandstone' else name.upper()]=material
    # Replace the starter material too, leaving no obsolete graphic in the mod.
    starter=tool.read_json(root/'definitions/material/wall.material.json');starter['image']='images/sandstone.png';put(root,'definitions/material/wall.material.json',starter)
    put(root,'definitions/family/main.family.json',family)
    for name in ('column','astrolabe','crystal','urn'):
        width,height=images[name].size
        sprite=asset(root,'sprite',name,image='images/'+name+'.png',frames=[{'name':'idle','rect':[0,0,width,height],'pivot':[width//2,height]}],worldSize=[2*width,2*height])
        asset(root,'object',name,sprite=sprite,collision={'shape':'cylinder','radius':20,'height':2*height} if name in ('column','astrolabe') else {'shape':'none'})

    return tones

def build(output,install,rom):
    if output.exists() or (install and install.exists()):raise ValueError('Choose new output paths; existing editable mods are never overwritten')
    root=output/'source';tool.init(root,'asterion');tones=graphics(root,rom)
    rome_tones=expansion.artwork(root,rom,HERE,put,asset,tool)
    architecture.install(root,rom,HERE,put,asset,tool)
    import garden_art
    garden_tones=garden_art.install(root,rom,HERE,put,asset,tool)
    tones.update(garden_tones[0]);rome_tones.update(garden_tones[1])
    names=expansion.NAMES;titles=expansion.TITLES
    for i,(name,title) in enumerate(zip(names,titles)):
        tool.new_map(root,name);data=layout(i,tones if i<3 else rome_tones)
        if i>=3:
            for t in data['thing']:
                if t.get('user_ssa_definition'):t['user_ssa_definition']=t['user_ssa_definition'].replace('object/','object/rome-')
        config=expansion.gameplay(i,data);config['encounters']={}
        for index,actor in enumerate(config.pop('actors')):
            kind='enemy' if actor['type']<=16 else 'pickup';label='original-'+str(actor['type'])
            definition='asterion:'+kind+'/'+label
            if definition not in tool.manifest(root)['assets']:
                asset(root,kind,label,baseType=actor['type'],**({'health':0} if kind=='enemy' else {}))
            thing=dict(type=101 if kind=='enemy' else 102,x=actor['x'],y=actor['y'],angle=actor.get('angle',0),user_ssa_definition=definition,user_ssa_id='actor'+str(index))
            conditions={k:actor[k] for k in ('activateSector','afterKills','delayTicks','afterSwitch') if k in actor}
            if conditions:
                group='encounter'+str(index);config['encounters'][group]=conditions;thing['user_ssa_group']=group
            data['thing'].append(thing)
        save_map(root,name,data)
        put(root,'music/'+name+'.xm',music(i));tune=asset(root,'music',name,module='music/'+name+'.xm',gain=1.0)

        path=f'definitions/map/{name}.map.json';obj=tool.read_json(root/path);obj.update(music={'level':tune},exits={'leave':'asterion:map/'+names[i+1] if i<5 else 'end'});obj['editor']['title']=title
        dossier=asset(root,'netricsa',name,title=title,tactical='Use E on the red bronze wall switch in the entrance to unlock the stone gate. It also activates a defender. '+expansion.DIRECTIONS[i],strategic=('Episode '+str(i//3+1)+' - '+title+'\n\n'+('Silence the desert relay and trace its signal to Rome.' if i<3 else 'Destroy the Roman relay. The golden ankh will appear once its defenders are defeated.')))
        obj.update(netricsa=dossier,sky='asterion:sky/'+('egypt' if i<3 else 'rome'),gameplay=config)
        if i>=3:obj.update(palette='asterion:palette/rome',family='asterion:family/rome')
        put(root,path,obj)
    intro=asset(root,'cutscene','intro',palette='asterion:palette/main',music='base:music/unused-72',panels=[{'image':'images/intro.png','text':INTRO,'durationMs':2000}])
    chapter=asset(root,'cutscene','chapter-end',palette='asterion:palette/main',music='base:music/unused-80',panels=[{'image':'images/intro.png','text':'\n\nTHE MERIDIAN ALIGNS\n\nThe last gallery falls silent behind Sam. The instruments point inward, toward the lens at the heart of the observatory.\n\nThe desert relay falls silent, but a second signal answers from Rome. Cross the Forum of Echoes, follow the aqueduct through the Sunken Archive, and reach the Celestial Citadel.','durationMs':2000}])
    end=asset(root,'cutscene' ,'ending',palette='asterion:palette/main',music='base:music/unused-79',panels=[{'image':'images/ending.png','text':ENDING,'durationMs':2000}])
    campaign=asset(root,'campaign',title='The Asterion Signal',maps=['asterion:map/'+n for n in names],entryMap='asterion:map/'+names[0],chapters=[{'event':'intro','cutscene':intro},{'event':'chapter-end','afterMap':'asterion:map/lens-of-asterion','cutscene':chapter},{'event':'ending','cutscene':end}])
    put(root,'music/README.txt',credits(names).encode())
    put(root,'music/CC-BY-4.0.txt',(MUSIC_SOURCE/'CC-BY-4.0.txt').read_bytes())
    put(root,'music/sources.json',(MUSIC_SOURCE/'sources.json').read_bytes())
    rom_bytes=rom.read_bytes();text_table=struct.unpack_from('<I',rom_bytes,0x44cf34)[0]-0x8000000
    actor_catalog=[]
    for kind_id in range(5,17):
        entity=struct.unpack_from('<H',rom_bytes,0x44a3d4+8*kind_id)[0]
        address=struct.unpack_from('<I',rom_bytes,text_table+4*(102+entity-0xcd))[0]-0x8000000
        title=rom_bytes[address:rom_bytes.index(b'\0',address)].decode('ascii',errors='replace')
        actor_catalog.append(dict(baseType=kind_id,title=title))
    put(root,'BASE-ACTORS.json',{'enemies':actor_catalog,'weapons':{'26':'Colts','27':'Shotgun','28':'Tommygun','29':'Rocket launcher','31':'Minigun','32':'Cannon','33':'UMT','34':'Time Strike','35':'Prion gun'},'ankh':48})
    put(root,'LEVEL-DESIGN.json',{'levels':[{'id':name,'rooms':[dict(r,poly=r['poly']) for r in design(i)[0]],
        'fences':sorted(design(i)[1]),'props':design(i)[2]} for i,name in enumerate(names)]})
    manifest=tool.manifest(root);manifest['title']='The Asterion Signal';manifest['release']='0.8.0';manifest['requiredCapabilities']=[];tool.save_manifest(root,manifest)
    put(root,'SKY-PROMPTS.json',(HERE/'art-source/sky-prompts.json').read_bytes())
    put(root,'ARCHITECTURE-PROMPTS.json',(HERE/'art-source/architecture-prompts.json').read_bytes())
    put(root,'SWITCH-PROMPTS.json',(HERE/'art-source/switch-prompts.json').read_bytes())
    put(root,'GARDEN-PROMPTS.json',(HERE/'art-source/garden-prompts.json').read_bytes())
    put(root,'GALLERY-PROMPTS.json',(HERE/'art-source/gallery-prompts.json').read_bytes())
    put(root,'EPISODE-ART-PROMPT.txt',(HERE/'art-source/episode-prompt.txt').read_bytes());put(root,'README.md',(HERE/'README.md').read_bytes());put(root,'ART-PROMPTS.json',(HERE/'art-source/prompts.json').read_bytes());put(root,'FENCE-PROMPT.txt',(HERE/'art-source/fence-prompt.txt').read_bytes());tool.refresh_resources(root)
    entries=campaign_compiler.compile_campaign(root,campaign,tool);tool.write_zip(output/'campaign-preview.zip',entries)
    runtime_mod.export(root,output/'runtime.ssamod',tool,campaign_id=campaign)
    tool.pack(root,output/'asterion-signal.gro')
    if install:tool.write_atomic(install,(output/'asterion-signal.gro').read_bytes())
    print('Created '+str(output/'asterion-signal.gro'))
    if install:print('Installed '+str(install))

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,default=ROOT/'build/asterion-signal');p.add_argument('--install',type=Path);p.add_argument('--rom',type=Path,default=ROOT/'orig/SSA.gba');a=p.parse_args();build(a.output,a.install,a.rom)
