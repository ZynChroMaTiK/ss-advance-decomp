"""Build Karnak Advance from the user's local Classic TFE KarnakDemo world.

Offline adaptation, not a general Serious Engine world converter. Never replaces
an existing editable pack. Requires Pillow and Shapely 2.1.
"""
from pathlib import Path
import argparse,hashlib,io,json,math,struct,sys,tempfile,zipfile
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[3]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'build/doom-shareware/python'),str(ROOT/'build/karnak-advance/python'),str(HERE.parent/'doom-shareware')]
import shapely
from shapely.geometry import Polygon,Point,LineString,box
from shapely.ops import unary_union
from shapely.geometry.polygon import orient
from PIL import Image,ImageDraw
from geometry import convex_parts
from wld import load
import ssa_tool as tool,map_source,campaign_compiler,runtime_mod
from catalog import definition
from png_profile import encode,palette_bytes

PIN='bafcd338f11e783b1d792748ffee547f8e28a7f00d9b0b98904c0e63591da7ee'
ID='karnak-advance';SCALE=40
def parts(g):
    return [g] if g.geom_type=='Polygon' else [p for p in getattr(g,'geoms',[]) if p.geom_type=='Polygon']
def rgb(c):return tuple(((c>>s)&31)*255//31 for s in (0,5,10))
def project(x,z):return (round((x-240)*SCALE),round((z-2230)*SCALE))
def footprint(p):
    return unary_union([Polygon([(round(v[0],3),round(v[2],3)) for v in t]) for t in p['triangles']]).buffer(0)

class Resources:
    def __init__(self,directory):
        self.directory=directory;self.archives=[];self.entries={}
        for path in sorted(directory.glob('*.gro')):
            z=zipfile.ZipFile(path);self.archives.append(z)
            for n in z.namelist():self.entries[n.replace('\\','/').lower()]=(z,n)
    def image(self,name,mode='RGB'):
        data=self.bytes(name)
        if data[:8]!=b'TVER\x04\0\0\0' or data[8:12]!=b'TDAT':raise ValueError('Unsupported TFE texture '+name)
        flags,w,h,mips,first,frames=struct.unpack_from('<6I',data,12);w>>=first;h>>=first
        if data[36:40]!=b'FRMS' or not 1<=w<=4096 or not 1<=h<=4096:raise ValueError('Invalid raw TFE texture '+name)
        channels=4 if flags&1 else 3
        return Image.frombytes('RGBA' if channels==4 else 'RGB',(w,h),data[40:40+w*h*channels]).convert(mode)
    def bytes(self,name):
        path=self.directory/name.replace('\\','/')
        if path.is_file():data=path.read_bytes()
        else:
            z,n=self.entries[name.replace('\\','/').lower()];data=z.read(n)
        return data
    def close(self):
        for z in self.archives:z.close()

class Builder:
    def __init__(self,root,world,resources,rom):
        self.root=root;root.mkdir();self.world=world;self.resources=resources;self.aliases={};self.images={}
        self.palette=list(struct.unpack_from('<256H',rom,0x454a5c))
        self.manifest=dict(format='ssa.mod',version=1,id=ID,title='Karnak Advance',release='0.7.10',dependencies=[],requiredCapabilities=[],assets={},overrides={},editor={'palette':ID+':palette/main'})
        starts=[e for e in world['entities'] if 'PlayerMarker' in e['kind'] and e.get('properties',{}).get(103429)=='']
        assert len(starts)==1,'Expected one default single-player marker'
        self.start=starts[0]
        self.asset('palette','main',colors=self.palette);self.put('palettes/main.pal',palette_bytes(self.palette))
        self.asset('family','main')
        self.pal_image=Image.new('P',(1,1));self.pal_image.putpalette(sum((list(rgb(c)) for c in self.palette),[]))
        self.sky='' # Use Advance's original Egyptian sky, including its native extension.
    def put(self,path,data):tool.write_atomic(self.root/path,tool.dump(data) if isinstance(data,dict) else data)
    def asset(self,kind,name,**fields):
        d=definition(kind,ID,name);d.update(fields);p=f'definitions/{kind}/{name}.{kind}.json';self.put(p,d);self.manifest['assets'][d['id']]=p;return d['id']
    def indexed(self,im):
        pixels=im.convert('RGB').quantize(palette=self.pal_image,dither=Image.Dither.NONE).tobytes()
        # Palette index zero is sky/transparent; duplicate opaque black remains available.
        replacement=min(range(1,255),key=lambda i:sum((a-b)**2 for a,b in zip(rgb(self.palette[0]),rgb(self.palette[i]))))
        return bytes(replacement if c==0 else c for c in pixels)
    def material(self,name):
        if name in self.images:return self.images[name]
        alias=f'K{len(self.images):03}';im=self.resources.image(name)
        scale=min(1,256/min(im.size),512/max(im.size))
        w=round(im.width*scale);h=round(im.height*scale)
        # Preserve rectangular murals and friezes. Narrow source strips repeat
        # in their short axis, never stretch to a square.
        if min(w,h)<32:
            small=im.resize((w,h),Image.Resampling.LANCZOS)
            tiled=Image.new('RGB',(max(w,32),max(h,32)))
            for ty in range(0,tiled.height,h):
                for tx in range(0,tiled.width,w):tiled.paste(small,(tx,ty))
            im=tiled;w,h=im.size
        assert w in (32,64,128,256,512) and h in (32,64,128,256,512),(name,w,h)
        im=im.resize((w,h),Image.Resampling.LANCZOS);path=f'images/walls/{alias.lower()}.png'
        self.put(path,encode(w,h,self.indexed(im),self.palette))
        self.aliases[alias]=self.asset('material',alias.lower(),image=path)
        self.images[name]=alias;return alias
    def geometry(self):
        from brush_cells import rebuild
        rebuild(self)
    def map(self):
        from sector_map import build
        ground_colors=build(self);source=self.source
        self.occupied=[]
        sx,_,sz,heading,*_=self.start['placement']
        self.add_thing(1,(sx,sz),'start',angle=round(270-heading)%360,clearance=50)
        assert (source['thing'][-1]['x'],source['thing'][-1]['y'])==project(sx,sz),('Original start must not move',source['thing'][-1],project(sx,sz))
        self.make_switches()
        from source_events import install
        enemies=install(self)
        # Supplies remain in recognizable TFE pickup areas; equivalents use SSA rules.
        pickups=[(27,(616,1935)),(28,(575,2048)),(29,(320,2070)),(35,(904,2048)),(33,(-80,2048)),
                 (55,(600,1950)),(55,(545,2014)),(56,(565,2080)),(56,(470,2048)),(58,(320,2128)),
                 (58,(320,2200)),(56,(870,2072)),(62,(948,2048)),(62,(845,2020)),(55,(184,2048)),
                 (56,(-60,2090)),(58,(245,2490)),(62,(395,2490)),(40,(590,1980)),(40,(470,2070)),
                 (40,(180,2065)),(40,(320,2430)),(38,(920,2048)),(38,(320,2568)),(41,(-95,2048))]
        count=0
        for n,(base,pos) in enumerate(pickups):count+=bool(self.add_actor(102,base,pos,f'supply-{n}'))
        self.encounters['victory']={'afterKills':enemies}
        exit_pos=(320,2640);exit_sector,_=self.locate(exit_pos)
        assert self.add_actor(102,48,exit_pos,'exit-ankh','victory'),'Ankh placement failed'
        source['sector'][exit_sector]['user_ssa_exit']='leave'
        from decorations import sprite_bank
        prop,self.palm_report=sprite_bank(self,'palm','Models/Plants/Palm10/Palm.mdl','Models/Plants/Palm10/Palm.tex',animated=True)
        size=self.palm_report['height']
        palms=0
        for e in self.world['entities']:
            if 'Palm10' not in e.get('model','') or abs(e['placement'][1])>4 or palms>=40:continue
            x,_,z=e['placement'][:3]
            if not self.floor.buffer(-5).contains(Point(x,z)):continue
            sector,_=self.locate((x,z),20)
            if source['sector'][sector]['heightceiling']-source['sector'][sector]['heightfloor']<2*size:continue
            if self.add_thing(100,(x,z),f'palm-{e["id"]}',clearance=20,angle=round(270-e['placement'][3])%360,user_ssa_definition=prop):palms+=1
        from decorations import install_sphinxes
        self.extra_props=install_sphinxes(self)
        from light_sprites import install as install_lights
        self.light_props,self.light_skipped=install_lights(self)
        self.music=self.make_music()
        net=self.asset('netricsa','karnak',title='KARNAK ADVANCE',tactical='Clear the temple and its side wings. Eliminate all defenders to reveal the golden ankh in the northern sanctuary. Use E on red switch panels. Four Amon switches release its gate. The entrance pair operates the lift. Pools are shallow.',strategic='The Karnak Demo temple reconstructed from its original world geometry. Explore the west and east wings for stronger weapons before entering the great pool court. Source touch fields and switch relays schedule condensed enemy encounters.')
        assert len(source['linedef'])<=5120,'Karnak exceeds the bounded wide-map line budget'
        text='namespace = "SSA";\n'
        for kind in map_source.KINDS:
            for rec in source[kind]:text+=kind+'\n{\n'+''.join(f'  {k} = {json.dumps(v)};\n' for k,v in rec.items())+'}\n'
        self.put('maps/karnak.udmf',text.encode())
        self.asset('map','karnak',sourceMap='maps/karnak.udmf',palette=ID+':palette/main',family=ID+':family/main',sky=self.sky,netricsa=net,spatialProfile='sector-tree',exits={'leave':'end'},music={'level':self.music},
            gameplay=dict(title='Karnak Advance',exit='ankh',movers=self.movers,switches=self.switches,events=self.events,encounters=self.encounters,loadout={'weapons':[1,2],'selected':2,'health':100,'armor':0,'ammo':{}}))
        self.report=dict(source_sha256=self.world['sha256'],scale=SCALE,cells=len(self.cells),lines=len(source['linedef']),vertices=len(source['vertex']),enemies=enemies,pickups=count+1,doors=len(self.movers),textures=len(self.aliases),columns=len(self.columns),palms=palms,source_sectors=551,source_entities=4389,
            adaptations=['Transformed source ground and static brush footprints, including column cross-sections; inaccessible outer landscape omitted.','Overlapping floors and swimming tunnels flattened; pools shallow.','Ten SSA units per source metre; vertical spaces enlarged for SSA actors.','Original waves condensed to bounded SSA enemy encounters.','Source region triggers, counted switch puzzles and condensed spawner representatives; death relays, key logic and stacked secrets remain adapted.','SSA weapons, pickups and enemy AI; no TFE gameplay code.','Karnak Enter Complex Medium soundtrack converted to sampled stereo XM; no dynamic music transitions.','Source column footprints form solid raised-floor sectors; palms and statues use source-derived directional sprites.'])
        self.report['shrine_landing_sector_ids']=self.shrine_landing_sector_ids
        self.report['switch_blocks']=self.switch_blocks
        self.report['shrine_switches']=self.shrine_switches
        self.report['exterior_sand']=self.exterior_sand_report
        self.report['wall_caps']=self.wall_caps
        self.report['wall_cap_omitted']=self.wall_cap_omitted
        self.report['sky_normalization']=self.sky_normalization
        self.report['rear_entrance']=dict(ids=[139,352],openable=True,source_bounds=list(next(d['shape'].bounds for d in self.source_doors if d.get('rear_entrance'))))
        self.report['door_roofs']=[dict(bounds=list(r['shape'].bounds),ceiling=r['ceiling'],ids=r['ids']) for r in self.door_roofs]
        self.report.update(door_frames=[dict(ids=d['ids'],opening=list(d['shape'].bounds),closure=d['closure_bounds'],panel_width=d['panel_width'],panel_height=d['panel_height']) for d in self.door_frames])
        self.report.update(extra_models=self.extra_props,wall_mapping=self.wall_report,sector_geometry=True,light_sprites=self.light_props,lights_omitted=self.light_skipped,lamp_fences=[])
        self.report.update(start_entity=self.start['id'],start_placement=self.start['placement'],palm=self.palm_report)
        self.report.update(events=self.event_report,original_advance_sky=True,ceiling_source='actual downward brush faces',door_source='transformed original paired wing slabs')
        self.report.update(ground_textures=sorted(set(self.cell_ground)),ground_colors=len(set(ground_colors.values())),sky_wall_heights=sum('user_ssa_wallheight' in l for l in source['linedef']),sky_ceiling_heights=sorted({s['heightceiling'] for s in source['sector'] if s['textureceiling']=='SSA000'}))
        self.report.update(floor_heights=sorted({s['heightfloor'] for s in source['sector']}),entrance_terrace=True)
        self.report['adaptations'][2]='Forty SSA units per source metre (4x previous XY scale); bounded wide-coordinate engine profile.'
        self.report['adaptations'] += [
            'Source slopes become horizontal stairs; small height details use 16-unit bands, XY boundaries share a two-unit grid. No world meshes.',
            'Source UV axes/phase use ordinary sidedefs; uncommon mapping variants and layered wall bands are approximated within 64 textures.']
        self.report.update(door_volume_depth=64,door_approach_rooms=True,sky_ceiling_above_floor=1024,model_screen_handedness='SSA screen X = negative TFE raster X')
        self.report['switch_shrines']=[dict(entity=r['entity'],statue=r['statue'],roof=r['top'],windows=len(r['windows']),pedestal=list(r['pedestal'].bounds),
            openings=[dict(bounds=list(w['shape'].bounds),floor=w['floor'],ceiling=w['ceiling']) for w in r['windows']]) for r in self.shrines]
        self.report['adaptations'].append('Palm wind uses source poses over six seconds. All 40 palms and existing statues coexist in the bounded scenery pool; columns retain solid sector geometry.')
        self.draw_plan()
    def frame_material(self):
        if 'rectangular-frame' in self.images:return self.images['rectangular-frame']
        # Jambs use masonry, not stretched door ornaments or synthetic grain.
        im=self.resources.image('Textures/Levels/KarnakAproaching/BaseWall01_256.tex').resize((128,128),Image.Resampling.LANCZOS)
        path='images/walls/frame.png';self.put(path,encode(128,128,self.indexed(im),self.palette))
        self.aliases['KFRAME']=self.asset('material','frame',image=path)
        self.images['rectangular-frame']='KFRAME';return 'KFRAME'
    def door_material(self,index,door,lower,upper):
        key=f'door-{door["panel_width"]}-{upper-lower}'
        if key in self.images:return self.images[key]
        x,y,X,Y=door['shape'].bounds
        width=max(1,round(max(X-x,Y-y)*SCALE/2));height=max(1,(upper-lower)//2)
        w=next(v for v in (32,64,128,256,512) if v>=width)
        h=next(v for v in (32,64,128,256,512) if v>=height)
        # One original TFE stone block, fitted to the rectangular opening.
        # Preserve the source border thickness with a nine-slice conversion.
        original=self.resources.image('Textures/Levels/Oasis/Block01.tex')
        im=Image.new('RGB',(w,h));border=min(16,width//4,height//4)
        xs=(0,16,original.width-16,original.width);ys=(0,16,original.height-16,original.height)
        dx=(0,border,width-border,width);dy=(h-height,h-height+border,h-border,h)
        for row in range(3):
            for col in range(3):
                piece=original.crop((xs[col],ys[row],xs[col+1],ys[row+1]))
                # Repeat the stone fill/edge strips at their original density.
                # Only corner thickness may adapt for an unusually small door.
                pw=border if col!=1 else piece.width;ph=border if row!=1 else piece.height
                piece=piece.resize((pw,ph),Image.Resampling.LANCZOS)
                region=Image.new('RGB',(dx[col+1]-dx[col],dy[row+1]-dy[row]))
                for ty in range(0,region.height,ph):
                    for tx in range(0,region.width,pw):region.paste(piece,(tx,ty))
                im.paste(region,(dx[col],dy[row]))
        alias=f'KD{index:02}';path=f'images/walls/{alias.lower()}.png'
        self.put(path,encode(w,h,self.indexed(im),self.palette));self.aliases[alias]=self.asset('material',alias.lower(),image=path)
        self.images[key]=alias;return alias
    def make_switches(self):
        from PIL import ImageEnhance
        stone=self.resources.image('Textures/Levels/Oasis/Block01.tex').resize((32,32),Image.Resampling.LANCZOS)
        original=self.resources.image('Textures/Test/BetterQuality/ButtonSpinx01.tex')
        # Preserve the original 2:1 relief, framed in a small square stone block.
        art=original.resize((28,14),Image.Resampling.LANCZOS)
        for active,alias in ((False,'KSWOFF'),(True,'KSWON')):
            im=stone.copy();d=ImageDraw.Draw(im)
            light,dark=(171,144,93),(58,48,31)
            d.rectangle((1,7,30,24),fill=dark)
            im.paste(ImageEnhance.Brightness(art).enhance(.72) if active else art,(2,10 if active else 8))
            d.line((1,7,30,7),fill=dark if active else light)
            d.line((1,24,30,24),fill=light if active else dark)
            d.rectangle((14,27,17,29),fill=(68,125,41) if active else (129,46,28))
            path=f'images/walls/{alias.lower()}.png'
            self.put(path,encode(32,32,self.indexed(im),self.palette))
            self.aliases[alias]=self.asset('material',alias.lower(),image=path)
            # The original sphinx plinth is90 units high. Center the same64-unit
            # panel on its face, with stone above/below and no vertical stretch.
            plinth=Image.new('RGB',(32,64))
            for y in (0,32):plinth.paste(stone,(0,y))
            plinth.paste(im,(0,6));shrine_alias='KSHON' if active else 'KSHOFF'
            shrine_path=f'images/walls/{shrine_alias.lower()}.png'
            self.put(shrine_path,encode(32,64,self.indexed(plinth),self.palette))
            self.aliases[shrine_alias]=self.asset('material',shrine_alias.lower(),image=shrine_path)
    def locate(self,pos,clearance=1):
        q=Point(project(*pos));moving={m['sector'] for m in self.movers}|{v['sector'] for v in self.switch_blocks+self.wall_caps+self.exterior_sand}
        cache=getattr(self,'_placement_cache',None)
        if cache is None:self._placement_cache={};cache=self._placement_cache
        if clearance not in cache:
            cache[clearance]=[(i,p.buffer(-clearance)) for i,p in enumerate(self.polygons) if i not in moving and i not in self.column_sector_ids]
            cache[clearance]=[(i,p) for i,p in cache[clearance] if not p.is_empty]
        options=cache[clearance]
        for i,p in options:
            if p.covers(q):return i,(round(q.x),round(q.y))
        from shapely.ops import nearest_points
        distance,i,p=min((p.distance(q),i,p) for i,p in options)
        r=nearest_points(p,q)[0]
        return i,(round(r.x),round(r.y))
    def add_thing(self,kind,pos,name,angle=0,clearance=24,**extra):
        sector,p=self.locate(pos,clearance)
        if kind!=1 and math.dist(p,project(*pos))>180:return False
        if kind!=1 and any(math.dist(p,o)<60 for o in self.occupied):return False
        self.source['thing'].append(dict(x=p[0],y=p[1],angle=angle,type=kind,user_ssa_id=name,**extra));self.occupied.append(p);return True
    def add_actor(self,kind,base,pos,name,group=None):
        typ='enemy' if kind==101 else 'pickup';identity=ID+f':{typ}/base-{base}'
        if identity not in self.manifest['assets']:self.asset(typ,f'base-{base}',baseType=base,**({'health':0} if kind==101 else {}))
        return self.add_thing(kind,pos,name,user_ssa_definition=identity,**({'user_ssa_group':group} if group else {}))
    def make_music(self):
        import numpy as np
        import soundfile as sf
        from music import xm_phrases
        from xm_profile import validate
        source='Music/KarnakEnterComplex/Medium.ogg';raw=self.resources.bytes(source)
        pcm,rate=sf.read(io.BytesIO(raw),dtype='float32',always_2d=True)
        target=16726;t=np.arange(round(len(pcm)*target/rate))*rate/target
        converted=np.stack([np.interp(t,np.arange(len(pcm)),pcm[:,c]) for c in range(2)],axis=1).astype(np.float32)
        data,stats=xm_phrases(converted,target,61,'Karnak Advance');validate(data)
        self.put('music/karnak.xm',data);self.put('music/source.json',dict(source=source,sha256=hashlib.sha256(raw).hexdigest(),**stats))
        return self.asset('music','karnak',module='music/karnak.xm',gain=1,loop='repeat')
    def draw_plan(self):
        im=Image.new('RGB',(1560,900),'#151916');d=ImageDraw.Draw(im)
        def tr(p):return (int((p[0]/4+8000)/10.4),int((4500-p[1]/4)/10.4))
        for i,(kind,poly) in enumerate(self.cells):d.polygon([tr(p) for p in poly],fill={'inside':'#8d8068','outside':'#c3b78b','water':'#377e91'}[kind],outline='#554f40')
        for t in self.source['thing']:
            x,y=tr((t['x'],t['y']));d.ellipse((x-3,y-3,x+3,y+3),fill={1:'white',100:'green',101:'red',102:'yellow'}[t['type']])
        im.save(ROOT/'build/karnak-advance/layout.png')
    def finish(self):
        from material_cleanup import prune
        self.report['material_cleanup']=prune(self)
        self.report['textures']=len(self.aliases)
        self.asset('family','main',materials={k.lower():v for k,v in self.aliases.items()},aliases=self.aliases)
        self.asset('campaign','main',title='Karnak Advance',maps=[ID+':map/karnak'],entryMap=ID+':map/karnak',chapters=[])
        tool.save_manifest(self.root,self.manifest);tool.refresh_resources(self.root)
        self.put('PORT-REPORT.json',self.report);self.put('README.md',(HERE/'README.md').read_bytes())

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--source-output',type=Path);ap.add_argument('--world',type=Path,required=True);ap.add_argument('--output',type=Path,required=True);ap.add_argument('--rom',type=Path,default=ROOT/'orig/SSA.gba');args=ap.parse_args()
    if args.output.exists():raise ValueError('Choose a new output; existing edited mods are never overwritten')
    world=load(args.world)
    if world['sha256']!=PIN:raise ValueError('This builder targets the supplied KarnakDemo.wld revision')
    resources=Resources(args.world.parent.parent)
    try:
        with tempfile.TemporaryDirectory(prefix='karnak-',dir=ROOT/'build') as tmp:
            b=Builder(args.source_output or Path(tmp)/'mod',world,resources,args.rom.read_bytes());b.map();b.finish()
            report=tool.validate(b.root);assert not report['errors'],report['errors']
            entries=campaign_compiler.compile_campaign(b.root,ID+':campaign/main',tool)
            tool.write_zip(ROOT/'build/karnak-advance/runtime.zip',runtime_mod.package(entries,'campaign',ID,b.manifest['release'],'Karnak Advance',tool))
            tool.pack(b.root,args.output);print(json.dumps(b.report,indent=2));print(args.output)
    finally:resources.close()

if __name__=='__main__':
    sys.modules['create']=sys.modules[__name__]
    main()
