"""Bounded sector architecture: true pillar voids, liquid courts and inlaid planes."""
from copy import deepcopy

def clip(poly,axis,value,positive):
    out=[]
    for i,p in enumerate(poly):
        q=poly[(i+1)%len(poly)];a=(p[axis]-value)*(1 if positive else -1);b=(q[axis]-value)*(1 if positive else -1)
        if a>=0:out.append(p)
        if a*b<0:
            t=a/(a-b);v=tuple(round(p[k]+(q[k]-p[k])*t) for k in (0,1));out.append(v)
    clean=[]
    for p in out:
        if not clean or clean[-1]!=p:clean.append(p)
    if len(clean)>1 and clean[0]==clean[-1]:clean.pop()
    if len(clean)<3:return []
    area=sum(p[0]*clean[(i+1)%len(clean)][1]-clean[(i+1)%len(clean)][0]*p[1] for i,p in enumerate(clean))
    return clean if area<0 else []

def cut(poly,x0,y0,x1,y1):
    for axis,v,pos in ((0,x0,True),(0,x1,False),(1,y0,True),(1,y1,False)):
        poly=clip(poly,axis,v,pos)
        if not poly:break
    return poly

def bounds(r):
    return min(x for x,y in r['poly']),min(y for x,y in r['poly']),max(x for x,y in r['poly']),max(y for x,y in r['poly'])

def enrich(rooms,oldprops,stage):
    for i,r in enumerate(rooms):r['origin']=i
    extra=[];original_count=len(rooms);court=next(i for i,r in enumerate(rooms) if len(r['poly'])==8)
    from layouts import mover_sectors
    door,lift=mover_sectors(stage)
    rooms[lift]['lift_target']=min(rooms[n]['floor'] for n in range(lift+1,len(rooms)) if rooms[n]['floor']>=128)
    def install(index,parts):
        assert parts
        rooms[index]=parts[0];extra.extend(parts[1:])
    def piece(r,poly,name,**kw):
        q=deepcopy(r);q.update(poly=poly,name=name,**kw);return q
    # A bordered pool dominates the main court. Two masonry columns occupy
    # actual holes in the walkable sector mesh, not billboard collision proxies.
    r=rooms[court];x0,y0,x1,y1=bounds(r);mx=min(256,(x1-x0-128)//2);my=min(256,(y1-y0-128)//2)
    xs=(x0,x0+mx,x1-mx,x1);ys=(y0,y0+my,y1-my,y1);parts=[]
    plant_positions=[((x0+x1)//2,y0+my//2),((x0+x1)//2,y1-my//2)]
    for j in range(3):
        for i in range(3):
            poly=cut(r['poly'],xs[i],ys[j],xs[i+1],ys[j+1])
            if not poly:continue
            if i==j==1:
                parts.append(piece(r,poly,'Reflecting pool',floor=r['floor']-8,tone='water',surface='water',detail=True));continue
            q=piece(r,poly,'Pool promenade',tone='border' if i==1 or j==1 else 'sand',ceiling_tone='border',detail=False)
            if (i,j) in ((0,0),(2,2)):
                # Leave at least80-unit walkways around the64-unit column.
                cx=(xs[i]+xs[i+1])//2;cy=(ys[j]+ys[j+1])//2
                gx=(xs[i],cx-32,cx+32,xs[i+1]);gy=(ys[j],cy-32,cy+32,ys[j+1])
                for v in range(3):
                    for u in range(3):
                        p=cut(poly,gx[u],gy[v],gx[u+1],gy[v+1])
                        if p and (u,v)!=(1,1):parts.append(piece(q,p,'Column arcade',wall='PILLAR',detail=True))
            else:
                parts.append(q)
                if i!=1 and j!=1:plant_positions.append(((xs[i]+xs[i+1])//2,(ys[j]+ys[j+1])//2))
    install(court,parts)
    # Choose a spacious secondary hall, keeping movers and the painted alcove.
    candidates=[]
    for i,r in enumerate(rooms[:original_count-3]):
        if i in (0,court,door,lift) or r.get('gallery') or r.get('display'):continue
        x0,y0,x1,y1=bounds(r)
        if len(r['poly'])==4 and x1-x0>=384 and y1-y0>=256:candidates.append(((x1-x0)*(y1-y0),i))
    assert candidates,'a separate lava hall is required'
    _,index=max(candidates);r=rooms[index];x0,y0,x1,y1=bounds(r)
    mx=min(192,((x1-x0-128)//64)*32);my=min(192,((y1-y0-128)//64)*32)
    xs=(x0,x0+mx,x1-mx,x1);ys=(y0,y0+my,y1-my,y1);parts=[]
    for j in range(3):
        for i in range(3):
            poly=cut(r['poly'],xs[i],ys[j],xs[i+1],ys[j+1])
            if i==j==1:
                parts.append(piece(r,poly,'Lava crucible',floor=r['floor']-32,tone='lava',surface='lava',detail=True,wall='BASALT',ceiling_tone='ember',sky=False))
            else:
                parts.append(piece(r,poly,'Crucible rim',tone='basalt' if i!=1 and j!=1 else 'border',wall='BASALT',ceiling_tone='ember' if i==1 or j==1 else 'ceiling',detail=False,sky=False))
    install(index,parts)
    # Raised original display sectors now carry substantial plants or a bronze
    # instrument with a grounded base, replacing floating crystals and urns.
    props=[];plant='palm' if stage<3 else 'cypress'
    entry=rooms[0];x0,y0,x1,y1=bounds(entry)
    props.extend([(plant,x1-64,y0+48),(plant,x1-64,y1-48)])
    props.extend((plant,x,y) for x,y in plant_positions)
    display=next(r for r in rooms if r.get('display'));x0,y0,x1,y1=bounds(display)
    props.append(('papyrus' if stage%2==0 else 'olive',(x0+x1)//2,(y0+y1)//2))
    # Gallery flanks become full-height wall pilasters. Subtract square prisms
    # touching their outer wall, leaving only exposed solid faces in the WOD.
    bay=next(r for r in rooms if r.get('gallery'));a,b=bay['painting_edge'];dx=b[0]-a[0];dy=b[1]-a[1]
    length=abs(dx)+abs(dy);ux,uy=dx//length,dy//length
    # Rear painting goes clockwise; inward normal points back into its owner.
    nx,ny=dy//length,-dx//length
    pa=(a[0]+nx*64,a[1]+ny*64);pb=(b[0]+nx*64,b[1]+ny*64)
    boxes=[]
    for p,sign in ((pa,-1),(pb,1)):
        cx=p[0]+ux*sign*48+nx*32;cy=p[1]+uy*sign*48+ny*32
        boxes.append((cx-32,cy-32,cx+32,cy+32))
    originals=rooms[:-3];stairs=rooms[-3:];allrooms=originals+extra
    for box in boxes:
        updated=[]
        for r in allrooms:
            intersection=cut(r['poly'],*box)
            if not intersection or r.get('gallery') or 'door' in r['name'].lower() or 'lift' in r['name'].lower():updated.append(r);continue
            # Sequential half-plane subtraction partitions the outside without
            # imposing unrelated grid cuts across the whole room.
            remain=r['poly'];pieces=[]
            for axis,v,inside in ((0,box[0],True),(0,box[2],False),(1,box[1],True),(1,box[3],False)):
                outside=clip(remain,axis,v,not inside)
                if outside:pieces.append(piece(r,outside,'Pilaster surround',wall='PILLAR'))
                remain=clip(remain,axis,v,inside)
                if not remain:break
            assert pieces,'pilaster cannot consume a whole sector'
            # Preserve original sector indices by retaining their first piece.
            r.clear();r.update(pieces[0]);updated.append(r)
            updated.extend(pieces[1:])
        # The input original slots must not shift: rebuild using original refs.
        original_ids={id(r) for r in originals};allrooms=originals+[r for r in updated if id(r) not in original_ids]
    rooms[:]=allrooms+stairs
    assert len(rooms)<=128,len(rooms)
    # Snap plants away from chamfers, pilaster edges and decorative sector seams.
    # Their full cylinder, not only the sprite pivot, must fit its support floor.
    from map_compiler import inside,cross
    placed=[]
    offsets=sorted(((x,y) for x in range(-96,97,16) for y in range(-96,97,16)),key=lambda p:p[0]**2+p[1]**2)
    for name,x,y in props:
        for dx,dy in offsets:
            p=(x+dx,y+dy)
            if any((p[0]-a)**2+(p[1]-b)**2<80**2 for _,a,b in placed):continue
            candidates=[r for r in rooms if inside(r['poly'],p,True) and not r.get('surface') and not r.get('stair') and not r.get('gallery') and r.get('origin') not in (door,lift)]
            if len(candidates)!=1:continue
            r=candidates[0]
            if any(cross(a,r['poly'][(i+1)%len(r['poly'])],p)**2<32**2*sum((r['poly'][(i+1)%len(r['poly'])][k]-a[k])**2 for k in (0,1)) for i,a in enumerate(r['poly'])):continue
            placed.append((name,*p));break
        else:raise ValueError('No safe plant support near '+str((stage,name,x,y)))
    props=placed
    # Each tree sits in an actual raised64x64 stone planter. The tree PNG
    # contains only trunk/foliage; the square soil top and side walls are WOD
    # sectors, with normal collision, perspective, occlusion and reflections.
    for name,x,y in props:
        index=next(i for i,r in enumerate(rooms) if inside(r['poly'],(x,y),True))
        r=rooms[index];box=(x-32,y-32,x+32,y+32);remaining=r['poly'];pieces=[]
        for axis,v,positive in ((0,box[0],True),(0,box[2],False),(1,box[1],True),(1,box[3],False)):
            outside=clip(remaining,axis,v,not positive)
            if outside:pieces.append(piece(r,outside,'Planter surround'))
            remaining=clip(remaining,axis,v,positive)
        assert remaining
        planted=piece(r,remaining,'Stone planter',floor=r['floor']+32,tone='basalt',wall='JAMB',planter=True,detail=True)
        if pieces:
            rooms[index]=pieces[0];rooms[-3:-3]=pieces[1:]+[planted]
        else:rooms[index]=planted
    assert len(rooms)<=128,len(rooms)
    return rooms,props
