"""Hand-authored courts, galleries and rotundas, within the static map profile."""
def rect(x0,y0,x1,y1):return [(x0,y0),(x0,y1),(x1,y1),(x1,y0)]
def octagon(x0,y0,x1,y1,c):
    return [(x0,y0+c),(x0,y1-c),(x0+c,y1),(x1-c,y1),(x1,y1-c),(x1,y0+c),(x1-c,y0),(x0+c,y0)]
def room(name,poly,floor=0,ceiling=256,wall='SAND',tone='sand'):
    return dict(name=name,poly=poly,floor=floor,ceiling=ceiling,wall=wall,tone=tone)

def original_design(stage):
    if stage==0:
        rooms=[room('Arrival passage',rect(0,-96,256,96),ceiling=192),
            room('Entrance arch',rect(256,-128,448,128),ceiling=224),
            room('Eight-sided court',octagon(448,-320,1088,320,96),ceiling=320),
            room('North colonnade',rect(544,320,992,480),8,256),
            room('Sealed reliquary',rect(576,-512,736,-320),ceiling=256,wall='TEAL',tone='slate'),
            room('East arch',rect(1088,-96,1280,96),ceiling=192),
            room('Hall of instruments',rect(1280,-256,1664,256),8,288),
            room('Rising gallery',rect(1440,256,1664,448),16,256),
            room('Screened overlook',rect(1280,256,1440,448),16,256,wall='TEAL'),
            room('Meridian approach',rect(1440,448,1792,704),24,288,wall='TEAL',tone='slate'),
            room('Bronze-star threshold',rect(1792,512,1984,640),24,224,wall='STARS')]
        fences={(2,4),(6,8)}
        props=[('column',568,-168),('column',568,168),('column',968,-168),('column',968,168),
               ('astrolabe',832,80),('crystal',656,-416),('urn',640,400),('urn',896,400),
               ('astrolabe',1512,-144),('column',1360,-144),('crystal',1360,352),('urn',1728,624)]
    elif stage==1:
        rooms=[room('Western entry',rect(0,0,256,192),ceiling=224),
            room('Transept',rect(256,-128,640,320),ceiling=288),
            room('Barred instrument store',rect(320,-352,576,-128),wall='MACHINE',tone='slate'),
            room('First stair',rect(384,320,512,448),8,224),room('Second stair',rect(384,448,512,576),16,224),
            room('Meridian terrace',octagon(256,576,1024,1088,128),24,352,wall='TEAL',tone='slate'),
            room('Screened causeway',rect(1024,768,1408,896),24,256),
            room('Eastern balcony',rect(1408,640,1664,1024),32,288,wall='TEAL',tone='slate'),
            room('North gallery',rect(640,1088,896,1280),24,256),
            room('Astrolabe vault',rect(896,1088,1152,1280),24,288,wall='MACHINE',tone='slate'),
            room('Upper passage',rect(1152,1088,1536,1280),32,256),
            room('Return stair',rect(1536,1024,1664,1280),32,256),
            room('Bronze-star threshold',rect(1664,768,1920,896),32,224,wall='STARS')]
        fences={(1,2),(6,7)}
        props=[('urn',352,32),('urn',544,240),('astrolabe',448,-240),
               ('column',416,704),('column',864,704),('column',416,960),('column',864,960),
               ('astrolabe',640,832),('crystal',1024,1184),('urn',704,1200),('column',1536,720),('urn',1536,944)]
    else:
        rooms=[room('Lens approach',rect(0,-96,256,96),ceiling=192),room('Antechamber',rect(256,-192,576,192),ceiling=256),
            room('Lower stair',rect(576,-96,704,96),8,224),room('Upper stair',rect(704,-96,832,96),16,224),
            room('Great rotunda',octagon(832,-320,1472,320,96),24,384,wall='TEAL',tone='slate'),
            room('Northern ambulatory',rect(960,320,1344,512),24,256),
            room('Corner gallery',rect(1344,320,1600,512),24,256),
            room('Locked direct passage',rect(1472,-96,1728,96),24,256),
            room('Instrument chamber',rect(1728,-224,1984,224),32,320,wall='MACHINE',tone='slate'),
            room('Eastern ambulatory',rect(1600,224,1984,512),32,256),
            room('Crystal reliquary',rect(1024,-512,1280,-320),24,256,wall='MACHINE',tone='slate'),
            room('Final star threshold',rect(1984,-96,2176,96),32,224,wall='STARS')]
        fences={(4,7),(4,10)}
        props=[('urn',352,-96),('urn',352,96),('column',960,-160),('column',960,160),
               ('column',1344,-160),('column',1344,160),('astrolabe',1152,0),('crystal',1152,-416),
               ('urn',1040,432),('urn',1264,432),('crystal',1856,-128),('column',1856,128),('urn',1840,416)]
    return rooms,fences,props

def base_design(stage):
    if stage<3:
        rooms,fences,props=original_design(stage)
        for i in ({2,9} if stage==0 else {5,7} if stage==1 else {4,8}):rooms[i]['sky']=True
        return rooms,fences,props
    if stage==3:
        rooms=[room('Roman landing',rect(0,-128,256,128),ceiling=224),
            room('Portico',rect(256,-192,512,192),ceiling=256),
            room('Forum of echoes',octagon(512,-384,1280,384,128),ceiling=512),
            room('Northern arcade',rect(640,384,1152,576),8,288,wall='TEAL'),
            room('Eastern stair',rect(1280,-128,1472,128),8,224),
            room('Instrument hall',rect(1472,-384,1920,384),16,320,wall='MACHINE'),
            room('South cloister',rect(640,-576,1152,-384),8,256),
            room('North crossing',rect(1152,384,1664,576),16,288),
            room('Upper landing',rect(1664,384,1920,576),16,288),
            room('Star gate',rect(1920,-128,2176,128),16,256,wall='STARS')]
        fences={(2,6)}
        props=[('column',704,-224),('column',704,224),('column',1088,-224),('column',1088,224),
            ('crystal',896,-480),('astrolabe',1760,64),('urn',800,480),('urn',1760,-272)]
        for i in (2,8):rooms[i]['sky']=True
    elif stage==4:
        rooms=[room('Aqueduct approach',rect(0,-96,320,96),ceiling=224),
            room('Western cistern',rect(320,-320,768,320),ceiling=352,wall='TEAL'),
            room('North stair',rect(448,320,640,512),8,256),
            room('Sun terrace',rect(320,512,1024,896),16,512),
            room('Arcade bridge',rect(1024,640,1408,832),24,256),
            room('East reservoir',octagon(1408,448,2048,1088,96),32,384,wall='TEAL'),
            room('Southern passage',rect(1600,192,1856,448),24,256),
            room('Lower nave',rect(1024,-128,1856,192),16,288,wall='MACHINE'),
            room('Short passage',rect(768,-96,1024,96),8,224),
            room('Archive gallery',rect(1856,-128,2176,192),16,288),
            room('Exit stair',rect(2176,-32,2368,160),24,224,wall='STARS')]
        fences={(1,8)}
        props=[('column',416,-208),('column',672,-208),('urn',416,176),('astrolabe',896,720),
            ('column',1536,640),('column',1920,640),('crystal',1664,960),('urn',1280,64),('urn',2048,96)]
        for i in (3,5):rooms[i]['sky']=True
    else:
        rooms=[room('Citadel threshold',rect(0,-128,320,128),ceiling=224),
            room('Processional hall',rect(320,-192,704,192),ceiling=288),
            room('Western stair',rect(704,-128,896,128),8,224),
            room('Celestial court',octagon(896,-448,1792,448,128),16,512,wall='TEAL'),
            room('South gallery',rect(1024,-640,1664,-448),16,288),
            room('North ascent',rect(1088,448,1280,640),24,256),
            room('Upper observatory',rect(1088,640,1792,960),32,352,wall='MACHINE'),
            room('Eastern bridge',rect(1792,704,2112,896),32,256),
            room('Lens chamber',rect(2112,384,2560,1024),32,448,wall='STARS'),
            room('Lower approach',rect(1792,-128,2112,128),24,256),
            room('South stair',rect(2112,-128,2368,384),32,288),
            room('Ankh sanctuary',rect(2560,512,2816,768),32,320,wall='STARS')]
        fences={(3,9)}
        props=[('column',448,-96),('column',576,96),('column',1088,-256),('column',1600,-256),
            ('column',1088,256),('column',1600,256),('astrolabe',1344,0),('crystal',1568,-544),
            ('urn',1216,848),('column',2208,512),('column',2464,512),('astrolabe',2336,864)]
        for i in (3,8):rooms[i]['sky']=True
    return rooms,fences,props

def mover_sectors(stage):return (5 if stage==0 else 1,(7,4,3,4,2,2)[stage])

def gallery_bay(rooms,stage):
    """A real 64-unit-deep recess, fitted into a free exterior wall stretch."""
    def cross(a,b,p):return (b[0]-a[0])*(p[1]-a[1])-(b[1]-a[1])*(p[0]-a[0])
    def overlaps(a,b):
        for p,q in ((a,b),(b,a)):
            for i,v in enumerate(p):
                if all(cross(v,p[(i+1)%len(p)],w)>=0 for w in q):return False
        return True
    order=sorted(range(2,len(rooms)-1),key=lambda i:(len(rooms[i]['poly'])!=8,i))
    for owner in order:
        r=rooms[owner]
        if 'door' in r['name'].lower() or 'lift' in r['name'].lower() or r.get('display'):continue
        for i,a in enumerate(r['poly']):
            b=r['poly'][(i+1)%len(r['poly'])];dx,dy=b[0]-a[0],b[1]-a[1]
            if dx and dy:continue
            length=abs(dx)+abs(dy)
            if length<384:continue
            ux,uy=dx//length,dy//length;nx,ny=-uy,ux
            for offset in range(64,length-256,64):
                p=(a[0]+ux*offset,a[1]+uy*offset);q=(p[0]+ux*256,p[1]+uy*256)
                back1=(p[0]+nx*64,p[1]+ny*64);back2=(q[0]+nx*64,q[1]+ny*64)
                poly=[q,p,back1,back2]
                if any(overlaps(poly,x['poly']) for x in rooms):continue
                # Keep the same bounded map extent as the existing preview profile.
                all_points=poly+[p for x in rooms for p in x['poly']]
                if any(max(p[k] for p in all_points)-min(p[k] for p in all_points)>8192 for k in (0,1)):continue
                bay=room('Recessed painted gallery',poly,r['floor']+32,r['floor']+288,wall='JAMB',tone='slate')
                bay.update(gallery=True,painting='MURAL'+str(stage%2+1),painting_edge=[back1,back2],owner=owner)
                columns=[('column',p[0]-ux*48-nx*48,p[1]-uy*48-ny*48),
                         ('column',q[0]+ux*48-nx*48,q[1]+uy*48-ny*48)]
                if all(all(cross(v,r['poly'][(j+1)%len(r['poly'])],(x,y))<0 and
                           cross(v,r['poly'][(j+1)%len(r['poly'])],(x,y))**2>=32**2*sum((r['poly'][(j+1)%len(r['poly'])][axis]-v[axis])**2 for axis in (0,1))
                           for j,v in enumerate(r['poly'])) for _,x,y in columns):return bay,columns
    raise ValueError('No clear gallery wall')

def design(stage):
    rooms,fences,props=base_design(stage)
    door,lift=mover_sectors(stage)
    # Shared 64-world-unit masonry grid (32 texels). Identical source vertices
    # snap identically, preserving portal seams without stretching materials.
    def grid(n):return ((n*2+32)//64)*64
    for r in rooms:
        r['poly']=[(grid(x),grid(y)) for x,y in r['poly']]
        r['ceiling']=r['floor']+max(256,((r['ceiling']-r['floor']+64)//128)*128)
    raised=({8,9,10},set(range(5,13)),set(range(4,12)),{5,7,8,9},set(range(3,8))|{9,10},set(range(3,12)))[stage]
    for i in raised:rooms[i]['floor']+=128;rooms[i]['ceiling']+=128
    rooms[door]['ceiling']=rooms[door]['floor']+224
    rooms[lift]['floor']=(8,8,8,0,0,0)[stage]
    rooms[lift]['ceiling']=max(rooms[lift]['ceiling'],rooms[lift]['floor']+512)
    rooms[lift]['name']='Counterweight lift'
    rooms[door]['name']='Sliding stone door'
    # Deliberate landmarks: paired entry/exit urns, court colonnade, central
    # instrument and a raised display alcove behind a low railing.
    display=(4,2,10,6,8,9)[stage]
    rooms[display]['floor']+=32;rooms[display]['ceiling']+=32
    rooms[display]['display']=True;rooms[display]['wall']='FRIEZE';rooms[door]['wall']='MACHINE'
    rooms[0]['ceiling']=rooms[0]['floor']+256
    # Three real walking treads before the exit, with 16-unit risers. The first
    # transition is at most16 above its approach; no jump or lift is needed.
    exit_room=rooms[-1];x0=min(x for x,y in exit_room['poly']);x1=max(x for x,y in exit_room['poly'])
    y0=min(y for x,y in exit_room['poly']);y1=max(y for x,y in exit_room['poly']);floor=exit_room['floor']
    bay,bay_columns=gallery_bay(rooms,stage)
    steps=[];cuts=(x0,x0+64,x0+128,x1)
    for n in range(3):
        step_floor=floor+8+16*n
        step=room('Exit staircase '+str(n+1),rect(cuts[n],y0,cuts[n+1],y1),step_floor,step_floor+256,wall='TRIMWALL')
        step['stair']=True;steps.append(step)
    rooms[-1:]=[bay]+steps
    for r in rooms:
        if r['wall']=='SAND' and r['ceiling']-r['floor']==256:r['wall']='TRIMWALL'
    props=[]
    def bounds(r):
        return min(x for x,y in r['poly']),min(y for x,y in r['poly']),max(x for x,y in r['poly']),max(y for x,y in r['poly'])
    for index in (0,len(rooms)-1):
        x0,y0,x1,y1=bounds(rooms[index]);x=x1-64 if index==0 else (x0+x1)//2
        props.extend([('urn',x,y0+48),('urn',x,y1-48)])
    court=next(r for r in rooms if len(r['poly'])==8)
    x0,y0,x1,y1=bounds(court);cx,cy=(x0+x1)//2,(y0+y1)//2
    for x in (x0+160,x1-160):
        for y in (y0+144,y1-144):props.append(('column',x,y))
    props.append(('astrolabe',cx,cy))
    x0,y0,x1,y1=bounds(rooms[display]);props.append(('crystal',(x0+x1)//2,(y0+y1)//2))
    props.extend(bay_columns)
    x0,y0,x1,y1=bounds(steps[0]);decoration='column' if y1-y0>=192 else 'urn'
    props.extend([(decoration,x0+32,y0+32),(decoration,x0+32,y1-32)])
    from landscape import enrich
    rooms,props=enrich(rooms,props,stage)
    return rooms,fences,props

def layout(stage,tones):
    rooms,fences,props=design(stage)
    door,lift=mover_sectors(stage);display=next(i for i,r in enumerate(rooms) if r.get('display'))
    data={k:[] for k in ('vertex','linedef','sidedef','sector','thing')};vertices={};edges={}
    # Split collinear boundaries at ALL authored endpoints, including corridor mouths.
    points=set(p for room in rooms for p in room['poly'])
    for n,room in enumerate(rooms):
        poly=room['poly'];split=[]
        for i,a in enumerate(poly):
            b=poly[(i+1)%len(poly)];dx,dy=b[0]-a[0],b[1]-a[1]
            on=[p for p in points if (p[0]-a[0])*dy==(p[1]-a[1])*dx and
                0<=(p[0]-a[0])*dx+(p[1]-a[1])*dy<dx*dx+dy*dy]
            split+=sorted(on,key=lambda p:(p[0]-a[0])*dx+(p[1]-a[1])*dy)
        sector=dict(heightfloor=room['floor'],heightceiling=room['ceiling'],texturefloor=f"SSA{tones[room['tone']]:03}",
            textureceiling=f"SSA{0 if room.get('sky') else tones[room.get('ceiling_tone','ceiling')]:03}",lightlevel=255,user_ssa_id='s'+str(n))
        if room.get('surface'):sector['user_ssa_surface']=room['surface']
        if n==len(rooms)-1:sector['user_ssa_exit']='leave'
        data['sector'].append(sector)
        for i,p in enumerate(split):
            q=split[(i+1)%len(split)]
            for v in (p,q):
                if v not in vertices:vertices[v]=len(vertices);data['vertex'].append(dict(x=v[0],y=v[1]))
            a,b=vertices[p],vertices[q];side=len(data['sidedef']);wall=room['wall']
            if room.get('gallery') and [p,q]==room['painting_edge']:wall=room['painting']
            if wall=='SAND' and abs(p[0]-q[0])+abs(p[1]-q[1])<=176:wall='JAMB'
            data['sidedef'].append(dict(sector=n,texturemiddle=wall,texturetop='-',texturebottom='-'))
            if (b,a) in edges:
                line=data['linedef'][edges[b,a]];line.update(sideback=side,twosided=True,blocking=False)
                other=data['sidedef'][line['sidefront']]['sector'];pair=(rooms[n].get('origin',n),rooms[other].get('origin',other));fenced=tuple(sorted(pair)) in fences
                if fenced:
                    line['blocking']=True
                for k in (side,line['sidefront']):
                    data['sidedef'][k].update(texturemiddle='FENCE' if fenced else '-',
                        texturetop='MACHINE' if door in (n,other) else 'TRIM',texturebottom='STEP')
            else:
                edges[a,b]=len(data['linedef']);data['linedef'].append(dict(v1=a,v2=b,sidefront=side,blocking=True))
    # One whole 64x128 switch panel in the entrance, accessible before the door.
    # Split only this wall, keeping the convex sectors and the bounded line count.
    candidates=[]
    for i,l in enumerate(data['linedef']):
        if l.get('sideback',-1)>=0 or data['sidedef'][l['sidefront']]['sector']!=0:continue
        a,b=(data['vertex'][l[k]] for k in ('v1','v2'))
        if a['y']==b['y'] and abs(b['x']-a['x'])>=256:candidates.append((a['y'],i))
    assert candidates,'entry needs a long side wall for switch'
    _,li=min(candidates);line=data['linedef'][li];a,b=(data['vertex'][line[k]] for k in ('v1','v2'))
    sign=1 if b['x']>a['x'] else -1;length=abs(b['x']-a['x']);lead=((length-128)//128)*64
    assert lead>=64 and length-lead-128>=64
    ids=[line['v1']]
    for distance in (lead,lead+128):
        ids.append(len(data['vertex']));data['vertex'].append(dict(x=a['x']+sign*distance,y=a['y']))
    ids.append(line['v2']);original=dict(data['sidedef'][line['sidefront']])
    for part in range(3):
        side=line['sidefront'] if part==0 else len(data['sidedef'])
        if part:data['sidedef'].append(dict(original))
        section=dict(v1=ids[part],v2=ids[part+1],sidefront=side,blocking=True)
        if part==1:section['user_ssa_id']='gate-switch';data['sidedef'][side]['texturemiddle']='SWOFF'
        if part==0:data['linedef'][li]=section
        else:data['linedef'].append(section)
    # Continuous world-texel phase along split cardinal walls. Offset units are
    # world units, and UV sampling uses two world units per original texel.
    for l in data['linedef']:
        for front,back in (('sidefront',False),('sideback',True)):
            if front not in l:continue
            a,b=(data['vertex'][l[k]] for k in (('v2','v1') if back else ('v1','v2')))
            side=data['sidedef'][l[front]]
            if side['texturemiddle']=='SWOFF' or side['texturemiddle'].startswith('MURAL'):side['offsetx']=side['offsety']=0;continue
            if side['texturemiddle']=='TRIMWALL':side['offsety']=0
            elif not l.get('twosided'):side['offsety']=(-rooms[side['sector']]['ceiling'])%128
            if a['x']==b['x']:side['offsetx']=(a['y']*(1 if b['y']>a['y'] else -1))%256
            elif a['y']==b['y']:side['offsetx']=(a['x']*(1 if b['x']>a['x'] else -1))%256
            else:side['offsetx']=0
    data['thing'].append(dict(type=1,x=144,y=144 if stage==1 else 0,angle=0,user_ssa_id='start'))
    for i,(name,x,y) in enumerate(props):
        data['thing'].append(dict(type=100,x=x,y=y,angle=0,height=0,user_ssa_definition='asterion:object/'+name,user_ssa_id='prop'+str(i)))
    reached={0}
    while True:
        before=len(reached)
        for line in data['linedef']:
            if line.get('twosided') and not line['blocking']:
                pair={data['sidedef'][line[k]]['sector'] for k in ('sidefront','sideback')}
                if pair&reached:reached|=pair
        if len(reached)==before:break
    assert len(rooms)-1 in reached,'The exit must be reachable around the fences'
    for kind,items in data.items():
        for i,item in enumerate(items):item.setdefault('user_ssa_id',kind+str(i))
    return data
