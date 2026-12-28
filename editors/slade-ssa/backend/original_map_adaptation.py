"""Original-map conversion into the existing convex gameplay preview profile."""
import hashlib,json,math,struct,zlib
from pathlib import Path
from png_profile import require
from map_compiler import cross,inside,topology
from map_source import KINDS,parse
from gameplay_compiler import ENEMIES,PICKUPS


def partition(raw,rows,index):
    data=(Path(__file__).parent/'original-map-cells.bin.z').read_bytes()
    require(len(data)<=65536,'original cell recipe exceeds compressed bound')
    decoder=zlib.decompressobj();plain=decoder.decompress(data,262145)
    require(len(plain)<=262144 and decoder.eof and not decoder.unused_data and not decoder.unconsumed_tail,'invalid original cell recipe stream')
    recipe=json.loads(plain)
    require(recipe['format']=='ssa.original-map-cells' and recipe['version']==1 and len(recipe['maps'])==16,'invalid original cell recipe')
    record=recipe['maps'][index]
    require(record['decodedSha256']==hashlib.sha256(raw).hexdigest(),'cell recipe does not match original map')
    points=[struct.unpack('<hh',v) for v in rows['vertices']];parts=record['cells']
    require(1<=len(parts)<=512,'original decomposition exceeds cell limit')
    result=[]
    for sector,vertices in parts:
        require(type(sector) is int and 0<=sector<len(rows['sectors']) and 3<=len(vertices)<=256,'invalid original cell')
        require(all(type(v) is int and 0<=v<len(points) for v in vertices),'invalid original cell vertex')
        poly=[points[v] for v in vertices]
        require(len(set(poly))==len(poly) and all(cross(a,poly[(j+1)%len(poly)],p)<=0 for j,a in enumerate(poly) for p in poly),'invalid original convex cell')
        result.append((sector,poly))
    require(not record['unboundedSectors'],'original cell recipe loses a source sector')
    repairs=record.get('sideSectorRepairs',[])
    require(isinstance(repairs,list) and len(repairs)<=1,'too many original topology repairs')
    for repair in repairs:
        require(index==1 and repair['line']==560 and repair['fromSector']==84 and repair['toSector']==85 and
            repair['side']==struct.unpack_from('<H',rows['lines'][560],8)[0] and
            struct.unpack_from('<H',rows['sides'][repair['side']],10)[0]==84,'invalid original topology repair')
    return result,repairs


def adapt(text,report,raw,rows,colors):
    old=parse(text);index=report['mapIndex'];parts,repairs=partition(raw,rows,index)
    for repair in repairs:old['sidedef'][repair['side']]['sector']=repair['toSector']
    changes=[]
    original_points={(v['x'],v['y']) for v in old['vertex']}
    all_points=original_points|{p for _,poly in parts for p in poly}
    shaped=[]
    for sector,poly in parts:
        expanded=[]
        for a,b in zip(poly,poly[1:]+poly[:1]):
            dx,dy=b[0]-a[0],b[1]-a[1];length=dx*dx+dy*dy
            on=[p for p in all_points if cross(a,b,p)==0 and 0<=dx*(p[0]-a[0])+dy*(p[1]-a[1])<length]
            expanded.extend(sorted(on,key=lambda p:dx*(p[0]-a[0])+dy*(p[1]-a[1])))
        shaped.append((sector,expanded))
    points=sorted({p for _,poly in shaped for p in poly});indices={p:i for i,p in enumerate(points)}
    source={k:[] for k in KINDS}
    def add(kind,record):
        record['user_ssa_id']=f'rom{index:02}-{kind}-{len(source[kind])}'
        source[kind].append(record);return len(source[kind])-1
    for x,y in points:add('vertex',dict(x=x,y=y))
    def color_distance(a,b):return sum(((a>>shift&31)-(b>>shift&31))**2 for shift in (0,5,10))
    for i,(sector,poly) in enumerate(shaped):
        s={k:v for k,v in old['sector'][sector].items() if k!='user_ssa_id'}
        original_floor,original_ceiling=struct.unpack_from('<hh',rows['sectors'][sector])
        s['heightceiling']=max(s['heightceiling'],s['heightfloor']+128)
        color=int(s['texturefloor'][3:])
        if color in (0,35,255):
            new=min((c for c in range(256) if c not in (0,35,255)),key=lambda c:(color_distance(colors[color],colors[c]),c))
            s['texturefloor']=f'SSA{new:03}'
            if not any(c.get('kind')=='floor-selector' and c['sector']==sector for c in changes):
                changes.append(dict(kind='floor-selector',sector=sector,original=color,adapted=new,exactColor=colors[color]==colors[new],reason='Static preview does not import original hazard/sky floor behavior.'))
        if original_ceiling-original_floor<128 and not any(c.get('kind')=='clearance' and c['sector']==sector for c in changes):
            changes.append(dict(kind='clearance',sector=sector,originalCeiling=original_ceiling,adaptedCeiling=s['heightceiling']))
        add('sector',s)
    old_points=[(v['x'],v['y']) for v in old['vertex']]
    old_edges=[]
    for i,line in enumerate(old['linedef']):
        a,b=old_points[line['v1']],old_points[line['v2']]
        old_edges.append((a,b,line,i))
    edges={};origins={};fallback=report['wallTextures'][0]['alias']
    for cell,(sector,poly) in enumerate(shaped):
        for a,b in zip(poly,poly[1:]+poly[:1]):
            selected=None;original=None
            for p,q,line,i in old_edges:
                if any(cross(p,q,v)!=0 or not(min(p[0],q[0])<=v[0]<=max(p[0],q[0]) and min(p[1],q[1])<=v[1]<=max(p[1],q[1])) for v in (a,b)):continue
                forward=(q[0]-p[0])*(b[0]-a[0])+(q[1]-p[1])*(b[1]-a[1])>0
                sd=line['sidefront'] if forward else line.get('sideback',-1)
                if sd>=0 and old['sidedef'][sd]['sector']==sector:
                    selected=old['sidedef'][sd];original=i;base=p if forward else q;break
            side=dict(sector=cell,offsetx=0,offsety=0,texturetop='-',texturemiddle='-',texturebottom='-')
            if selected:
                side.update({k:v for k,v in selected.items() if k not in ('sector','user_ssa_id')})
                side['offsetx']=((selected.get('offsetx',0)+round(math.hypot(a[0]-base[0],a[1]-base[1]))+32768)%65536)-32768
            sd=add('sidedef',side);origins[sd]=original
            key=tuple(sorted((a,b)))
            if key in edges:
                line=source['linedef'][edges[key]];require(line['sideback']==-1,'more than two original cell edge owners')
                line.update(sideback=sd,twosided=True,blocking=False)
            else:edges[key]=add('linedef',dict(v1=indices[a],v2=indices[b],sidefront=sd,sideback=-1,twosided=False,blocking=True))
    for li,line in enumerate(source['linedef']):
        front=line['sidefront'];back=line['sideback']
        for sd,other in ((front,back),(back,front)):
            if sd<0:continue
            side=source['sidedef'][sd]
            if other<0:
                if side['texturemiddle']=='-':
                    replacement=next((side[k] for k in ('texturetop','texturebottom') if side[k]!='-'),fallback)
                    changes.append(dict(kind='boundary-material',line=li,originalLine=origins[sd],alias=replacement));side['texturemiddle']=replacement
                side['texturetop']=side['texturebottom']='-'
            else:
                if side['texturemiddle']!='-':changes.append(dict(kind='omitted-portal-middle',line=li,originalLine=origins[sd],alias=side['texturemiddle']))
                side['texturemiddle']='-'
                here=source['sector'][side['sector']];there=source['sector'][source['sidedef'][other]['sector']]
                for field,needed in (('texturetop',here['heightceiling']>there['heightceiling']),('texturebottom',here['heightfloor']<there['heightfloor'])):
                    if needed and side[field]=='-':
                        candidate=source['sidedef'][other]
                        side[field]=next((candidate[k] for k in (field,'texturemiddle','texturetop','texturebottom') if candidate[k]!='-'),fallback)
                        changes.append(dict(kind='exposed-step-material',line=li,originalLine=origins[sd],field=field,alias=side[field]))
    for i,l in enumerate(old['linedef']):
        if l.get('dontpegtop') or l.get('dontpegbottom') or l.get('sideback',-1)>=0 and l.get('blocking'):
            changes.append(dict(kind='unsupported-line-policy',originalLine=i,dontpegtop=l.get('dontpegtop',False),dontpegbottom=l.get('dontpegbottom',False),blocking=l.get('blocking',False)))
    _,cells=topology(source,True)
    start=dict(old['thing'][0]);position=(start['x'],start['y'])
    def clear(poly,p,radius=48):
        return inside(poly,p,True) and all(cross(a,poly[(j+1)%len(poly)],p)**2>=radius**2*((poly[(j+1)%len(poly)][0]-a[0])**2+(poly[(j+1)%len(poly)][1]-a[1])**2) for j,a in enumerate(poly))
    if not any(clear(poly,position) for _,poly in cells):
        original_sectors={shaped[i][0] for i,poly in cells if inside(poly,position)}
        candidates=[]
        for i,poly in cells:
            if shaped[i][0] not in original_sectors:continue
            for x in range(max(min(p[0] for p in poly),position[0]-256),min(max(p[0] for p in poly),position[0]+256)+1,8):
                for y in range(max(min(p[1] for p in poly),position[1]-256),min(max(p[1] for p in poly),position[1]+256)+1,8):
                    if clear(poly,(x,y)):candidates.append(((x-position[0])**2+(y-position[1])**2,x,y))
        require(candidates,'no safe original-start adaptation within 256 units')
        _,start['x'],start['y']=min(candidates);changes.append(dict(kind='start-clearance',original=list(position),adapted=[start['x'],start['y']]))
    add('thing',{k:v for k,v in start.items() if k!='user_ssa_id'})
    actors=[];omitted=[];actor_things=[]
    for thing in report['originalThings']:
        if thing['index']==report['selectedStart']:continue
        reason=None;kind=thing['type'];p=(thing['x'],thing['y']);matches=[i for i,poly in cells if inside(poly,p,True)]
        if kind not in ENEMIES|PICKUPS:reason='unsupported original actor/marker type'
        elif thing['parameter']:reason='original trigger binding requires manual adaptation'
        elif len(matches)!=1:reason='placement on a cell boundary or outside admitted geometry'
        elif len(actors)>=64:reason='custom actor budget exceeded'
        else:
            heights={5:140,6:66,7:138,8:152,9:120,10:210,11:140,12:180,13:170,14:186,15:186,16:138}
            s=source['sector'][matches[0]]
            if s['heightceiling']-s['heightfloor']<heights.get(kind,64):reason='actor exceeds cell headroom'
        if reason:omitted.append(dict(thing=thing['index'],reason=reason))
        else:
            actors.append(dict(type=kind,x=thing['x'],y=thing['y'],angle=round(thing['heading']*360/65536)%360))
            actor_things.append(thing['index'])
    output='namespace = "SSA";\n'+''.join(kind+'\n{\n'+''.join('    '+k+' = '+json.dumps(v)+';\n' for k,v in obj.items())+'}\n' for kind in KINDS for obj in source[kind])
    parse(output)
    original_vertex_lookup={}
    for i,row in enumerate(rows['vertices']):original_vertex_lookup.setdefault(struct.unpack('<hh',row),i)
    report['draftVertexSourceIndices']=report['vertexSourceIndices']
    report['vertexSourceIndices']=[original_vertex_lookup[p] for p in points]
    report['draftOmittedThings']=report['omittedThings']
    report['omittedThings']=[report['originalThings'][item['thing']] for item in omitted]
    report['draftLimitations']=report['limitations']
    report.update(scope='convex-map-adaptation',adaptedCells=len(cells),cellOriginalSectors=[s for s,p in shaped],unboundedSectors=[],topologyRepairs=repairs,
        conversionChanges=changes,importedActors=len(actors),importedActorThings=actor_things,omittedActors=omitted,
        conversionLimits=['Existing custom map limits apply. No geometry limit or runtime protocol was extended.',
            'Supported untriggered original enemies/pickups transfer; script spawns and trigger bindings do not.',
            'Closed sectors remain statically open. Movers, switches, teleports, exits and original scripts require authoring.',
            'Original hazard floor selectors are adapted to permitted fixed-palette colors; original hazards are not inferred.',
            'Portal middles and unsupported pegging/blocking policies are recorded and omitted. Exposed surfaces use reported existing wall artwork.',
            'The imported map can be previewed; a campaign, exit and any desired gameplay adaptation must be authored separately.'])
    report['limitations']=list(report['conversionLimits'])
    return output,{'title':f'Original map {index:02} adaptation','actors':actors}
