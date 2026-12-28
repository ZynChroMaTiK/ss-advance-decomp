"""Build an editable nine-map SSA adaptation from the pinned shareware WAD.

Requires Pillow and Shapely2.1+. Input assets remain outside the source tree.
"""
from pathlib import Path
import argparse,collections,json,math,struct,sys,tempfile
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[3]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'build/doom-shareware/python')]
from PIL import Image
from shapely.geometry import Polygon,Point
import ssa_tool as tool,map_source,campaign_compiler,runtime_mod
from catalog import definition
from png_profile import encode,palette_bytes
from wad import Wad,name,SHA256
from geometry import cells
from routes import ensure_exit
from music import convert as convert_music,attach as attach_music

ORDER=[1,2,3,9,4,5,6,7,8]
ENEMIES={3004:8,9:7,3001:5,3002:11,58:6,3003:16,3005:13}
ITEMS={2001:27,2002:28,2003:29,2004:35,2006:33,2005:26,
       2007:56,2048:56,2008:55,2049:55,2010:58,2046:58,2047:62,17:62,
       2011:39,2012:40,2014:39,2013:41,2018:37,2019:38,2015:36,
       8:46,5:46,6:46,13:46,2022:47,2023:41,2024:38,2025:46,2026:41,2045:46}
DECOR={2028:'COLUA0',48:'ELECA0',34:'CANDA0',35:'CBRAA0',46:'TREDA0',
       10:'PLAYW0',12:'PLAYW0',15:'PLAYN0',24:'POL5A0',2035:'BAR1A0'}
# Doom info.c MF_SOLID dimensions, scaled by the map's two world units/texel.
DECOR_SOLID={2028:(32,32),48:(32,32),35:(32,32),46:(32,32),2035:(20,84)}

def rgb555(rgb):return (rgb[0]>>3)|((rgb[1]>>3)<<5)|((rgb[2]>>3)<<10)
def rgb(c):return ((c&31)*255//31,((c>>5)&31)*255//31,(c>>10)*255//31)
def distance(a,b):return sum((x-y)**2 for x,y in zip(rgb(a),rgb(b)))

class Builder:
    def __init__(self,root,wad,rom):
        self.root=root;root.mkdir();self.wad=wad;self.textures=wad.textures();self.images={};self.aliases={};self.report=[];self.flat_colors={}
        self.manifest={'format':'ssa.mod','version':1,'id':'doom-shareware','title':'Doom: Knee-Deep in Serious Sam',
            'release':'0.1.0','dependencies':[],'requiredCapabilities':[],'assets':{},'overrides':{},
            'editor':{'variant':'slade-ssa-0.2','contract':'draft-2026-10-24','palette':'doom-shareware:palette/main'}}
        self.original=list(struct.unpack_from('<256H',rom,0x454a5c));self.palette=self.original.copy()
        self.doom_palette=[tuple(wad.lumps['PLAYPAL'][3*i:3*i+3]) for i in range(256)]
        spare=[i for i in range(1,255) if i!=35 and self.original[i] in self.original[1:i]]
        self.water=spare.pop(0);self.palette[self.water]=rgb555((16,72,8))
        counts=collections.Counter(c for _,_,p,_ in self.textures.values() for c in p)
        candidates={rgb555(self.doom_palette[i]):n for i,n in counts.items()}
        existing=set(self.original)|{self.palette[self.water]}
        for slot in spare:
            color=max(candidates,key=lambda c:min(distance(c,o) for o in existing)*math.sqrt(candidates[c]))
            self.palette[slot]=color;candidates.pop(color);existing.add(color)
        assert set(self.original)<=set(self.palette),'original RGB555 colors must be retained'
        self.lookup=bytes(self.nearest(rgb555(c)) for c in self.doom_palette)
        self.asset('palette','main',colors=self.palette)
        self.put('palettes/main.pal',palette_bytes(self.palette))
        self.asset('family','main')
        self.make_sky();self.props={}
        for t in sorted(set(ENEMIES.values())):self.asset('enemy',f'base-{t}',baseType=t,health=0)
        for t in sorted(set(ITEMS.values())|{48}):self.asset('pickup',f'base-{t}',baseType=t)
    def nearest(self,c,dry=False):
        return min((i for i in range(1,255) if i!=35 and (not dry or i!=self.water)),key=lambda i:distance(c,self.palette[i]))
    def put(self,path,data):tool.write_atomic(self.root/path,tool.dump(data) if isinstance(data,dict) else data)
    def asset(self,kind,n,**fields):
        obj=definition(kind,'doom-shareware',n);obj.update(fields);path=f'definitions/{kind}/{n}.{kind}.json'
        self.put(path,obj);self.manifest['assets'][obj['id']]=path;return obj['id']
    def make_sky(self):
        w,h,p,mask=self.textures['SKY1'];image=Image.frombytes('L',(w,h),p).resize((640,120),Image.Resampling.NEAREST)
        pixels=bytes(self.lookup[c] for c in image.tobytes());self.put('images/sky.png',encode(640,120,pixels,self.palette))
        self.sky=self.asset('sky','phobos',image='images/sky.png')
    def material(self,label,masked=False):
        if not label or label=='-' or label not in self.textures:label='STARTAN3'
        key=(label,masked)
        if key in self.images:return self.images[key]
        alias=f'T{len(self.images):03}';w,h,p,mask=self.textures[label]
        # SSA native wall sheets currently admit32/64/128 texels per side.
        width=min(128,max(32,2**math.ceil(math.log2(w))));height=min(128,max(32,2**math.ceil(math.log2(h))))
        p=Image.frombytes('L',(w,h),p).resize((width,height),Image.Resampling.NEAREST).tobytes()
        mask=Image.frombytes('L',(w,h),mask).resize((width,height),Image.Resampling.NEAREST).tobytes()
        pixels=bytes(self.lookup[c] if not masked or mask[i] else 0 for i,c in enumerate(p))
        path=f'images/walls/{label.lower()}'+('-masked' if masked else '')+'.png'
        self.put(path,encode(width,height,pixels,self.palette,masked))
        identity=self.asset('material',alias.lower(),image=path,opacity={'mode':'masked','transparentIndex':0} if masked else {'mode':'opaque'})
        self.aliases[alias]=identity;self.images[key]=alias;return alias
    def floor(self,label):
        if label.startswith('NUKAGE'):return self.water
        if label in self.flat_colors:return self.flat_colors[label]
        p=self.wad.lumps.get(label,bytes([0]));n=len(p)
        color=tuple(sum(self.doom_palette[v][c] for v in p)//n for c in range(3))
        self.flat_colors[label]=self.nearest(rgb555(color),True);return self.flat_colors[label]
    def decoration(self,kind):
        lump=DECOR[kind]
        if lump in self.props:return self.props[lump]
        w,h,left,top,p,mask=self.wad.patch(lump)
        # Retain Doom's patch pivot in a bottom-centred SSA frame, including
        # transparent ground clearance for the original floor offset.
        width=max(8,2*max(left,w-left));height=max(8,h,top)
        if width>128 or height>128:raise ValueError('Decoration exceeds sprite profile: '+lump)
        pixels=bytearray(width*height);ox=width//2-left;oy=height-max(h,top)
        for y in range(h):
            for x in range(w):
                if mask[y*w+x]:pixels[(y+oy)*width+x+ox]=self.lookup[p[y*w+x]]
        key=lump.lower();path=f'images/decor/{key}.png';self.put(path,encode(width,height,bytes(pixels),self.palette,True))
        sprite=self.asset('sprite',key,image=path,frames=[dict(name='idle',rect=[0,0,width,height],pivot=[width//2,height])],worldSize=[2*width,2*height])
        collision={'shape':'cylinder','radius':DECOR_SOLID[kind][0],'height':DECOR_SOLID[kind][1]} if kind in DECOR_SOLID else {'shape':'none'}
        identity=self.asset('object',key,sprite=sprite,collision=collision)
        self.props[lump]=(identity,2*height);return self.props[lump]
    def map(self,number,next_map):
        data=self.wad.map(number);label=data['label'].lower();parts=cells(data);v=data['vertexes'];old_sides=data['sidedefs'];old_lines=data['linedefs']
        if {old for old,poly in parts}!=set(range(len(data['sectors']))):raise ValueError(label+' lost an original sector during decomposition')
        xs=[x for _,p in parts for x,y in p];ys=[y for _,p in parts for x,y in p];origin=((min(xs)+max(xs))//2,(min(ys)+max(ys))//2)
        def transform(p):return (2*(p[0]-origin[0]),2*(p[1]-origin[1]))
        original_points=set(v[i] for line in old_lines for i in line[:2]);points=original_points|{p for _,poly in parts for p in poly}
        # Preserve every wall endpoint/texture boundary and split T-junctions.
        shaped=[]
        for sector,poly in parts:
            expanded=[]
            for a,b in zip(poly,poly[1:]+poly[:1]):
                dx,dy=b[0]-a[0],b[1]-a[1];length=dx*dx+dy*dy
                on=[p for p in points if dx*(p[1]-a[1])==dy*(p[0]-a[0]) and 0<=dx*(p[0]-a[0])+dy*(p[1]-a[1])<length]
                expanded+=sorted(on,key=lambda p:dx*(p[0]-a[0])+dy*(p[1]-a[1]))
            shaped.append((sector,expanded))
        points=sorted({p for _,poly in shaped for p in poly});indices={p:i for i,p in enumerate(points)}
        source={k:[] for k in map_source.KINDS}
        source['vertex']=[{'x':transform(p)[0],'y':transform(p)[1],'user_ssa_id':f'v-{i}'} for i,p in enumerate(points)]
        lowered=set()
        for old,sec in enumerate(data['sectors']):
            actions={l[3] for l in old_lines if sec[6] and l[4]==sec[6]}
            if sec[0]==sec[1] and (actions & {19,23,36,37,38,70,71,82,83,84,98} or number==8 and sec[6]==666):lowered.add(old)
        for i,(old,poly) in enumerate(shaped):
            floor,ceiling,flat,roof,light,special,tag=data['sectors'][old]
            if old in lowered:
                neighbors=[]
                for l in old_lines:
                    if l[5]==65535 or l[6]==65535:continue
                    a,b=old_sides[l[5]][-1],old_sides[l[6]][-1]
                    if a==old and b!=old:neighbors.append(data['sectors'][b][0])
                    if b==old and a!=old:neighbors.append(data['sectors'][a][0])
                floor=min([floor]+neighbors)
            source['sector'].append(dict(heightfloor=floor*2,heightceiling=max(ceiling*2,floor*2+224),texturefloor=f'SSA{self.floor(name(flat)):03}',
                textureceiling='SSA000' if name(roof)=='F_SKY1' else f'SSA{self.floor(name(roof)):03}',lightlevel=255,user_ssa_id=f'sector-{i}',
                user_ssa_surface='water' if name(flat).startswith('NUKAGE') else 'solid'))
        edges={};edge_records=[]
        for si,(old,poly) in enumerate(shaped):
            for a,b in zip(poly,poly[1:]+poly[:1]):
                key=tuple(sorted((a,b)));side=None;original=None
                for li,line in enumerate(old_lines):
                    p,q=v[line[0]],v[line[1]];dx,dy=q[0]-p[0],q[1]-p[1]
                    if any(dx*(r[1]-p[1])!=dy*(r[0]-p[0]) or not(min(p[0],q[0])<=r[0]<=max(p[0],q[0]) and min(p[1],q[1])<=r[1]<=max(p[1],q[1])) for r in (a,b)):continue
                    for sd in (line[5],line[6]):
                        if sd!=65535 and old_sides[sd][-1]==old:side=old_sides[sd];original=li;break
                    if side:break
                record={'sector':si,'offsetx':0,'offsety':0,'texturetop':'-','texturemiddle':'-','texturebottom':'-',
                        'user_ssa_id':f'side-{len(source["sidedef"])}'}
                if side:
                    line=old_lines[original];base=v[line[0] if old_sides[line[5]][-1]==old else line[1]]
                    record['offsetx']=side[0]*2+round(math.hypot(a[0]-base[0],a[1]-base[1])*2);record['offsety']=side[1]*2
                sd=len(source['sidedef']);source['sidedef'].append(record)
                if key in edges:
                    line=source['linedef'][edges[key]];line['sideback']=sd;line['twosided']=True;line['blocking']=False
                else:
                    edges[key]=len(source['linedef']);source['linedef'].append(dict(v1=indices[a],v2=indices[b],sidefront=sd,sideback=-1,twosided=False,blocking=True,user_ssa_id=f'line-{len(edges)-1}'))
                edge_records.append((sd,side,original))
        originals={sd:(old,li) for sd,old,li in edge_records};movers=[];controls=[];teleports=[];fences=0
        for line in source['linedef']:
            two=line['sideback']>=0
            for sd in (line['sidefront'],line['sideback']):
                if sd<0:continue
                side=source['sidedef'][sd];old,li=originals[sd]
                if not two:side['texturemiddle']=self.material(next((name(old[k]) for k in (4,2,3) if name(old[k])!='-'),'STARTAN3') if old else 'STARTAN3')
                else:
                    side['texturetop']=self.material(name(old[2]) if old else 'STARTAN3')
                    side['texturebottom']=self.material(name(old[3]) if old else 'STARTAN3')
            if two:
                candidates=[originals[sd] for sd in (line['sidefront'],line['sideback'])]
                middle=next((name(old[4]) for old,li in candidates if old and name(old[4]) in self.textures),None)
                if middle and any(li is not None and old_lines[li][2]&1 for old,li in candidates):
                    alias=self.material(middle,True);fences+=1
                    for sd in (line['sidefront'],line['sideback']):source['sidedef'][sd].update(texturemiddle=alias,offsety=0)
                    line['blocking']=any(li is not None and old_lines[li][2]&1 for old,li in candidates)
        # Doors retain original locations; the original SSA adapter opens them by proximity.
        door_candidates=[]
        for i,(old,poly) in enumerate(shaped):
            f,c,*_=data['sectors'][old]
            if f==c and old not in lowered and source['sector'][i]['user_ssa_surface']=='solid':
                polygon=Polygon([transform(p) for p in poly]);door_candidates.append((polygon.area,i,old))
        for _,i,old in sorted(door_candidates)[:12]:
            floor=source['sector'][i]['heightfloor'];source['sector'][i]['heightceiling']=floor+224
            movers.append(dict(sector=i,kind='door',lower=floor,upper=floor+224,speed=2,waitTicks=180,radius=256))
        # Original tagged lifts retain their low/high stops, with SSA automatic cycling.
        lift_tags={l[4] for l in old_lines if l[3] in (10,21,62,88) and l[4]}
        for i,(old,poly) in enumerate(shaped):
            if len(movers)>=16:break
            if data['sectors'][old][6] not in lift_tags or source['sector'][i]['user_ssa_surface']!='solid':continue
            neighbors=[]
            for l in old_lines:
                if l[5]==65535 or l[6]==65535:continue
                a,b=old_sides[l[5]][-1],old_sides[l[6]][-1]
                if a==old:neighbors.append(data['sectors'][b][0]*2)
                if b==old:neighbors.append(data['sectors'][a][0]*2)
            if not neighbors:continue
            lower=min(neighbors+[source['sector'][i]['heightfloor']]);upper=max(neighbors+[source['sector'][i]['heightfloor']])
            if lower>=upper or lower< -1024 or upper>2048:continue
            source['sector'][i].update(heightfloor=lower,heightceiling=max(source['sector'][i]['heightceiling'],upper+224))
            movers.append(dict(sector=i,kind='lift',lower=lower,upper=upper,speed=2,waitTicks=180,radius=256))
        # Link supported switch panels to their tagged movers. Other Doom actions stay static.
        for line in source['linedef']:
            if len(controls)>=8:break
            if line['sideback']>=0:continue
            old,li=originals[line['sidefront']]
            if old is None or li is None:continue
            tag=old_lines[li][4];panel=name(old[4]);on='SW2'+panel[3:]
            targets=[j for j,m in enumerate(movers) if tag and data['sectors'][shaped[m['sector']][0]][6]==tag]
            if targets and panel.startswith('SW1') and on in self.textures and old[-1] not in {shaped[m['sector']][0] for m in movers}:
                controls.append(dict(id=f'switch-{len(controls)}',line=line['user_ssa_id'],onTexture=self.material(on),movers=targets))
        polygons=[Polygon([transform(p) for p in poly]) for _,poly in shaped]
        def placement(p,margin=1):
            point=Point(transform(p))
            for i,polygon in enumerate(polygons):
                if polygon.contains(point) and polygon.boundary.distance(point)>=margin:return i,(round(point.x),round(point.y))
            for i,polygon in enumerate(polygons):
                if polygon.covers(point):
                    center=polygon.representative_point();dx,dy=center.x-point.x,center.y-point.y;length=math.hypot(dx,dy)
                    if length:
                        candidate=Point(round(point.x+dx/length*(margin+2)),round(point.y+dy/length*(margin+2)))
                        if polygon.contains(candidate):return i,(round(candidate.x),round(candidate.y))
            return None
        # A Doom teleport pad becomes a bounded SSA sector-entry transport.
        for line in source['linedef']:
            old,li=originals[line['sidefront']]
            if li is None or old_lines[li][3] not in (39,97,125,126):continue
            tag=old_lines[li][4]
            for t in data['things']:
                if t[3]!=14:continue
                pos=placement(t[:2],1)
                if not pos or data['sectors'][shaped[pos[0]][0]][6]!=tag:continue
                source_sector=source['sidedef'][line['sidefront']]['sector']
                if source_sector==pos[0] or any(t['sector']==source_sector for t in teleports):continue
                if len(teleports)>=16:raise ValueError('too many teleport pads')
                teleports.append(dict(sector=source_sector,x=pos[1][0],y=pos[1][1],angle=t[2]%360));break
        start=next(t for t in data['things'] if t[3]==1);placed=placement(start[:2],49)
        if not placed:
            p=Point(transform(start[:2]));i=min(range(len(polygons)),key=lambda i:polygons[i].distance(p));c=polygons[i].buffer(-50).representative_point()
            if c.is_empty:raise ValueError(label+' has no valid start clearance')
            placed=i,(round(c.x),round(c.y))
        start_sector,start_position=placed
        source['thing'].append(dict(x=start_position[0],y=start_position[1],angle=start[2]%360,type=1,user_ssa_id='start'))
        candidates=[]
        for ti,t in enumerate(data['things']):
            if not t[4]&2 or t[4]&16 or t[3] not in ENEMIES|ITEMS:continue
            pos=placement(t[:2])
            if not pos or pos[0] in {m['sector'] for m in movers}:continue
            kind=101 if t[3] in ENEMIES else 102;base=(ENEMIES if kind==101 else ITEMS)[t[3]]
            candidates.append((ti,t,kind,base,pos))
        # Fixed original pool: distribute a bounded set across the complete layout.
        enemies=[c for c in candidates if c[2]==101];pickups=[c for c in candidates if c[2]==102]
        def spread(items,limit):
            if len(items)<=limit:return items
            chosen=[items[0]];remaining=items[1:]
            while len(chosen)<limit:
                best=max(remaining,key=lambda c:min((c[4][1][0]-s[4][1][0])**2+(c[4][1][1]-s[4][1][1])**2 for s in chosen))
                chosen.append(best);remaining.remove(best)
            return chosen
        chosen_enemies=spread(enemies,40)
        essentials=[c for c in pickups if 26<=c[3]<=35 or c[1][3] in (2013,2018,2019,8,5,6,13)]
        chosen_pickups=spread(essentials,10);rest=[c for c in pickups if c not in chosen_pickups]
        chosen_pickups+=spread(rest,63-len(chosen_enemies)-len(chosen_pickups))
        for ti,t,kind,base,(sector,(x,y)) in chosen_enemies+chosen_pickups:
            source['thing'].append(dict(x=x,y=y,angle=(90-t[2])%360,type=kind,user_ssa_id=f'thing-{ti}',user_ssa_definition=f'doom-shareware:{"enemy" if kind==101 else "pickup"}/base-{base}'))
        exit_lines=[l for l in old_lines if l[3] in (11,51)]
        if exit_lines:
            l=next((l for l in exit_lines if l[3]==11),exit_lines[0]);a,b=v[l[0]],v[l[1]];old=old_sides[l[5]][-1]
            target=Point(transform(((a[0]+b[0])/2,(a[1]+b[1])/2)))
            options=[i for i,(s,_) in enumerate(shaped) if s==old]
            exit_sector=max(options,key=lambda i:(polygons[i].buffer(-40).area,-polygons[i].distance(target),polygons[i].area))
        else:
            # Phobos Anomaly's finale becomes the original SSA kill-gated ankh.
            target=Point(transform((data['things'][-1][0],data['things'][-1][1])))
            options=[i for i,(s,_) in enumerate(shaped) if data['sectors'][s][5]==11]
            exit_sector=(options or [max(range(len(polygons)),key=lambda i:polygons[i].distance(Point(start_position)))])[0]
        route_cfg={'movers':movers,'switches':controls,'teleports':teleports}
        route_changes,reachable=ensure_exit(source,polygons,shaped,route_cfg,start_sector,exit_sector)
        moving={m['sector'] for m in movers}
        decorations=[]
        for ti,t in enumerate(data['things']):
            if not t[4]&2 or t[4]&16 or t[3] not in DECOR or DECOR[t[3]] not in self.wad.lumps:continue
            pos=placement(t[:2])
            if not pos:continue
            mover=next((m for m in movers if m['sector']==pos[0]),None)
            if mover and mover['kind']=='door':continue
            identity,height=self.decoration(t[3]);sec=source['sector'][pos[0]]
            if sec['heightceiling']-(mover['upper'] if mover else sec['heightfloor'])<height:continue
            decorations.append((ti,t,100,identity,pos))
        selected_decor=decorations
        if len(selected_decor)>64:raise ValueError(label+' exceeds the64 static-prop budget')
        for ti,t,kind,identity,(sector,(x,y)) in selected_decor:
            source['thing'].append(dict(x=x,y=y,angle=t[2]%360,type=100,user_ssa_id=f'decor-{ti}',user_ssa_definition=identity))
        # Original pool slots must not start on mover sectors; relocate supplies/enemies
        # to the closest clear point in an adjacent stationary cell.
        occupied=[Point(t['x'],t['y']) for t in source['thing']]
        for t in source['thing'][1:]:
            point=Point(t['x'],t['y']);sector=next(i for i,p in enumerate(polygons) if p.contains(point))
            if sector not in moving or t['type']==100:continue
            options=[]
            for i,p in enumerate(polygons):
                if i in moving or i not in reachable:continue
                inset=p.buffer(-40)
                if inset.is_empty:continue
                q=inset.representative_point()
                if all(q.distance(o)>=72 for o in occupied):options.append((q.distance(point),round(q.x),round(q.y)))
            if not options:raise ValueError('No safe placement beside adapted lift')
            _,t['x'],t['y']=min(options);occupied.append(Point(t['x'],t['y']))
        exit_area=polygons[exit_sector].buffer(-36)
        exit_point=(exit_area if not exit_area.is_empty else polygons[exit_sector]).representative_point();ex,ey=round(exit_point.x),round(exit_point.y)
        source['sector'][exit_sector]['user_ssa_exit']='leave'
        source['thing'].append(dict(x=ex,y=ey,angle=0,type=102,user_ssa_id='exit-ankh',user_ssa_definition='doom-shareware:pickup/base-48',
            **({'user_ssa_group':'finale'} if number==8 else {})))
        cfg=dict(title=data['title'],exit='ankh',movers=movers,switches=controls,teleports=teleports,loadout={'weapons':[1,2],'selected':2,'health':100,'armor':0,'ammo':{}})
        if number==8:cfg['encounters']={'finale':{'afterKills':len(chosen_enemies)}}
        tactical='Reach the golden ankh at the original exit. Doors use SSA proximity controls. Green pools are safe water.'
        net=self.asset('netricsa',label,title=data['title'],tactical=tactical,strategic='Doom shareware map '+data['label']+' adapted for Serious Sam Advance. Military Base follows Toxin Refinery in this linear campaign.')
        text='namespace = "SSA";\n'
        for kind in map_source.KINDS:
            for record in source[kind]:text+=kind+'\n{\n'+''.join(f'  {k} = {json.dumps(value)};\n' for k,value in record.items())+'}\n'
        self.put(f'maps/{label}.udmf',text.encode())
        self.asset('map',label,sourceMap=f'maps/{label}.udmf',palette='doom-shareware:palette/main',family='doom-shareware:family/main',
            sky=self.sky,netricsa=net,spatialProfile='sector-tree',exits={'leave':f'doom-shareware:map/e1m{next_map}' if next_map else 'end'},gameplay=cfg)
        self.report.append(dict(map=data['label'],title=data['title'],original_sectors=len(data['sectors']),convex_cells=len(shaped),lines=len(source['linedef']),
            vertices=len(points),route_adaptations=route_changes,exit_reachable=True,enemies=len(chosen_enemies),original_medium_enemies=len(enemies),pickups=len(chosen_pickups),doors=sum(m['kind']=='door' for m in movers),lifts=sum(m['kind']=='lift' for m in movers),switches=len(controls),teleports=len(teleports),fences=fences,
            original_door_cells=len(door_candidates),decorations=len(selected_decor),original_decorations=sum(t[3] in DECOR and t[4]&2 and not t[4]&16 for t in data['things']),
            solid_decorations=sum(t[3] in DECOR_SOLID for _,t,_,_,_ in selected_decor),decor_types=dict(collections.Counter(t[3] for _,t,_,_,_ in selected_decor)),
            original_sector_ids=[old for old,_ in shaped],sky_cells=[i for i,s in enumerate(source['sector']) if s['textureceiling']=='SSA000'],exit_sector=exit_sector,origin=origin))
        print(self.report[-1],flush=True)
    def finish(self):
        self.asset('family','main',materials={k.lower():v for k,v in self.aliases.items()},aliases=self.aliases)
        self.asset('campaign','main',title='Doom: Knee-Deep in Serious Sam',maps=[f'doom-shareware:map/e1m{i}' for i in ORDER],entryMap='doom-shareware:map/e1m1')
        tool.save_manifest(self.root,self.manifest);tool.refresh_resources(self.root)
        self.put('PORT-REPORT.json',{'source_sha256':SHA256,'maps':self.report,'scale':2,'original_palette_colors_preserved':len(set(self.original)),
            'palette_entries':256,'water_index':self.water,'campaign_order':ORDER})
        self.put('README.md',(HERE/'README.md').read_bytes())

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--wad',type=Path,required=True);parser.add_argument('--rom',type=Path,default=ROOT/'orig/SSA.gba')
    parser.add_argument('--output',type=Path,required=True);parser.add_argument('--compile',action='store_true');parser.add_argument('--runtime-output',type=Path)
    parser.add_argument('--soundfont',type=Path,default=ROOT/'soundfonts/SC-55.sf2')
    parser.add_argument('--music-renderer',type=Path,default=ROOT/'build/native-windows/Release/ssa_doom_music_render.exe');args=parser.parse_args()
    if args.output.exists():raise ValueError('Output already exists; preserve edits by choosing a new .gro path')
    with tempfile.TemporaryDirectory(prefix='doom-source-',dir=ROOT/'build') as temp:
        b=Builder(Path(temp)/'mod',Wad(args.wad),args.rom.read_bytes())
        for i,n in enumerate(ORDER):b.map(n,ORDER[i+1] if i+1<len(ORDER) else None)
        b.finish()
        tracks=ROOT/'build/doom-shareware/music';convert_music(b.wad,args.soundfont,args.music_renderer,tracks);attach_music(b.root,tracks,tool)
        manifest=tool.manifest(b.root);manifest['release']='0.3.0';tool.save_manifest(b.root,manifest)
        report=tool.validate(b.root);assert not report['errors'],report['errors']
        if args.compile:
            entries=campaign_compiler.compile_campaign(b.root,'doom-shareware:campaign/main',tool)
            runtime_path=args.runtime_output or ROOT/'build/doom-shareware'/f'{args.output.stem}.runtime.zip'
            runtime_path.parent.mkdir(parents=True,exist_ok=True)
            tool.write_zip(runtime_path,runtime_mod.package(entries,'campaign','doom-shareware',tool.manifest(b.root)['release'],'Doom: Knee-Deep in Serious Sam',tool))
        tool.pack(b.root,args.output)
    print(args.output,flush=True)

if __name__=='__main__':main()
