"""Build Copper Tide for SLADE SSA, the Windows launcher and multiplayer."""
import argparse
import shutil
import sys
from pathlib import Path

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[3]
sys.path[:0]=[str(HERE),str(HERE.parents[1]/'backend'),str(HERE.parents[1]/'tests')]
from PIL import Image, ImageDraw
import arena_editor, base_textures, campaign_compiler, coop_compiler, map_source, original_maps
import runtime_mod, ssa_tool as tool
from map_fixtures import text
from png_profile import palette_bytes
from art import Studio
from levels import make, NAMES, TITLES
from score import xm, effect, SONGS

ID='coppertide'
CAMPAIGN=ID+':campaign/main'
RING='drydock:map/drydock'
ROM=ROOT/'orig/SSA.gba'
STORY=[
    ('intro','LOW WATER','The Nile has stopped. Down at the quay the ferrymen are dragging their boats over the mud. Somewhere upriver, a bronze pump is beating like a second heart.\n\nNETRICSA has found a way into the old locks. Sam has found a much bigger gun.'),
    ('chapter-end','THE NIGHT SHIFT','One turn of the valve and the lock fills. A boat lifts off the sand. Then the water starts to boil.\n\nBeyond the spillway, someone has turned the river into a cooling pipe for a furnace. The next bell means the pressure is rising.'),
    ('ending','HIGH WATER','The kiln goes dark. For a moment the whole river holds its breath. Then the ferry comes round the bend on a wave the height of a house.\n\nSam checks his pockets.\n\nGreat. Now I need a ticket.'),
]
NOTES=[
    ('Cross the bridge between the reed beds. Look for the gold sun beyond the second court.','The bronze screens by the water stop movement. The curtain inside the gate lets you pass. Flank the guards from the dry paths.'),
    ('Turn north after the gate. The bright floor beside the pool takes you to the far bank. Head south from the far end of the spillway.','Use the lift for a view of the spillway. Keep to the stone around the hot channels. The exit is at the top of two shallow steps.'),
    ('The kiln guard is straight ahead. Recover the golden Ankh beyond it.','Strafe around the masonry. Save rockets for the long sight line. The side alcoves hold medical supplies. Watch the two summoning bays.'),
]


class Project:
    def __init__(self,path,namespace,title,art):
        self.root=path
        self.id=namespace
        self.art=art
        tool.init(path,namespace)
        self.update(title=title,release='1.0.0')
        self.put('palettes/main.pal',palette_bytes(art.palette))
        self.asset('palette','main',colors=art.palette,names=art.floor)
        self.put('README.md',(HERE/'README.md').read_bytes())

    def update(self,**fields):
        manifest=tool.manifest(self.root)
        manifest.update(fields)
        tool.save_manifest(self.root,manifest)

    def put(self,path,value):
        tool.write_atomic(self.root/path,tool.dump(value) if isinstance(value,dict) else value)
        return path

    def asset(self,kind,name,**fields):
        obj=tool.definition(kind,self.id,name)
        obj.update(fields)
        path=self.put(f'definitions/{kind}/{name}.{kind}.json',obj)
        m=tool.manifest(self.root)
        m['assets'][obj['id']]=path
        tool.save_manifest(self.root,m)
        return obj['id']

    def image(self,name,im,masked=False):
        return self.put('images/'+name+'.png',self.art.export(im,masked))

    def visuals(self):
        art=self.art
        crest=Image.new('P',(56,56))
        art.emblem(ImageDraw.Draw(crest),28,28,27,True)
        materials={}
        for name in ('wall','blue','closed','open','gate','pump','fence','exit'):
            masked=name=='fence'
            tile=art.tile(name,0)
            if name=='pump':tile.paste(crest,(36,36),crest.point(lambda i:255 if i else 0,'L'))
            fields=dict(image=self.image(name,tile,masked))
            if masked:fields['opacity']=dict(mode='masked',transparentIndex=0)
            materials[name]=self.asset('material',name,**fields)
        self.asset('family','main',materials=materials,aliases={k.upper():v for k,v in materials.items()})
        for name,size,count,views in (('brazier',96,4,8),('reeds',48,1,1)):
            frames=[dict(name=f'd{d}f{t}',rect=[t*48,d*size,48,size],pivot=[24,size])
                    for d in range(views) for t in range(count)]
            sprite=self.asset('sprite',name,image=self.image(name,art.prop(name),True),frames=frames,
                              directions=views,worldSize=[96,2*size])
            if count>1:
                steps=[dict(frame=f'd0f{i}',ticks=t) for i,t in enumerate((5,4,7,4))]
                anim=self.asset('animation',name,sprite=sprite,sequences={'idle':dict(frames=steps,loop=True)})
                self.asset('object',name,sprite=sprite,animation=anim,collision=dict(shape='cylinder',radius=26,height=150))
            else:self.asset('object',name,sprite=sprite)
        for name,kind in [('gun',28),('health',39),('shells',36)]:
            self.asset('pickup',name,baseType=kind)

    def audio(self):
        self.tracks={}
        for name in SONGS:
            module=self.put(f'music/{name}.xm',xm(name))
            self.tracks[name]=self.asset('music',name,module=module,gain=.82)
        for name in ('water','chime','strike'):
            sample=self.put(f'sounds/{name}.wav',effect(name))
            self.asset('sound',name,sample=sample,loop=name=='water',gain=.45 if name=='water' else .8,voiceLimit=4)
        self.asset('emitter','canal',sound=ID+':sound/water',radius=1280,activation='event')
        self.update(sounds={'sound/007':ID+':sound/strike'},
                    soundtrack={'music/111':self.tracks['harbour'],'music/131':self.tracks['breach']})

    def level(self,i):
        name=NAMES[i]
        src=tool.new_map(self.root,name)
        data,game,starts=make(i,self.art.floor,self.id)
        self.put(src,map_source.encode_source(text(data)))
        sky=self.asset('sky',name,image=self.image('sky-'+name,self.art.landscape(i%3)))
        path=f'definitions/map/{name}.map.json'
        obj=tool.read_json(self.root/path)
        obj.update(gameplay=game,spatialProfile='sector-tree',sky=sky)
        obj['editor']['title']=TITLES[i]
        if i<3:
            intro='Use E at the red sun on the north wall of the starting room. Take the east gate. '
            info=self.asset('netricsa',name,title=TITLES[i],tactical=intro+NOTES[i][0],strategic=NOTES[i][1])
            base=self.tracks[list(SONGS)[i]]
            x,y,_,_=game['events'][1]['bounds']
            obj.update(netricsa=info,exits={'leave':ID+':map/'+NAMES[i+1] if i<2 else 'end'},
                       music={'level':base},musicEvents={'rush':self.tracks['breach'],'ebb':base},
                       soundEvents={'open':ID+':sound/chime'},
                       ambientEmitters=[dict(emitter=ID+':emitter/canal',x=x+248,y=y+248,z=96,afterEvent='open')])
        self.put(path,obj)
        return starts

    def check(self):
        tool.refresh_resources(self.root)
        errors=tool.validate(self.root)['errors']
        if errors:raise ValueError('\n'.join(errors))


def build(out,rom,study=True):
    if out.exists():raise ValueError('Choose a new output folder to protect any existing edits.')
    art=Studio(base_textures.read_rom(rom))
    project=Project(out/'campaign',ID,'Copper Tide',art)
    project.visuals()
    project.audio()
    for name,kind in [('sentry',7),('runner',9),('brute',12),('warden',15)]:
        project.asset('enemy',name,baseType=kind,health=0)
    project.asset('pickup','key',baseType=48)
    starts={ID+':map/'+NAMES[i]:project.level(i) for i in range(3)}
    chapters=[]
    for i,(event,title,story) in enumerate(STORY):
        card=project.image('panel-'+str(i),art.landscape(i,True))
        scene=project.asset('cutscene',event,palette=ID+':palette/main',music='base:music/unused-'+('72','80','79')[i],
                            panels=[dict(image=card,text='\n\n'+title+'\n\n'+story,durationMs=2200)])
        chapters.append(dict(event=event,cutscene=scene))
        if i==1:chapters[-1]['afterMap']=ID+':map/quay'
    project.asset('campaign','main',title='Copper Tide',entryMap=ID+':map/quay',maps=list(starts),chapters=chapters)
    project.check()
    exports=out/'exports'
    exports.mkdir()
    preview=campaign_compiler.compile_campaign(project.root,CAMPAIGN,tool)
    tool.write_zip(exports/'campaign.zip',preview)
    print('Campaign compiled',flush=True)
    for n in (2,4,16):
        plan=dict(format='ssa.coop-spawns',version=1,campaign=CAMPAIGN,players=n,maps={k:v[:n] for k,v in starts.items()})
        path=out/f'starts-{n}.json'
        path.write_bytes(tool.dump(plan))
        coop_compiler.export(project.root,CAMPAIGN,path,exports/f'copper-tide-{n}p.zip',tool)
    print('Co-op ZIPs compiled',flush=True)
    # The co-op source has the same mod ID. Keep it outside the install set.
    tool.pack(project.root,out/'coop-source.gro')
    project.update(graphics={'wall/egypt/000/0':'images/exit.png'})
    project.check()
    tool.pack(project.root,exports/'copper-tide.gro')
    runtime_mod.export(project.root,exports/'copper-tide.ssamod',tool,CAMPAIGN,rom)
    runtime_mod.export(project.root,exports/'copper-tide-originals.ssamod',tool,rom=rom)
    print('Combined mod and original arena pack compiled',flush=True)
    arena=Project(out/'arena','drydock','Dry Dock',art)
    arena.visuals()
    arena.level(3)
    arena.check()
    tool.pack(arena.root,exports/'dry-dock.gro')
    arena_editor.export(arena.root,RING,exports/'dry-dock.ssamod',tool,runtime=True)
    print('Arena compiled',flush=True)
    if study:print(original_maps.create(out/'import-study','tidearchive',rom,0,tool,'adapted'))
    shutil.copyfile(HERE/'README.md',out/'README.md')
    print(out)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output',type=Path,default=ROOT/'build/copper-tide')
    p.add_argument('--rom',type=Path,default=ROM)
    p.add_argument('--skip-study',action='store_true')
    args=p.parse_args()
    build(args.output.resolve(),args.rom.resolve(),not args.skip_study)
