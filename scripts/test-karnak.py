"""Local source/campaign integration checks for Karnak Advance."""
from pathlib import Path
import argparse,collections,hashlib,json,struct,subprocess,sys,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'build/doom-shareware/python')]
import map_source,map_compiler
import ssa_tool as tool
from event_compiler import compile_events
from shapely.geometry import Polygon,Point,box
from shapely.ops import unary_union
from PIL import Image
from io import BytesIO

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--pack',type=Path,default=ROOT/'mods/karnak-advance.gro');ap.add_argument('--runtime',type=Path,default=ROOT/'build/karnak-advance/runtime.zip');args=ap.parse_args()
    with zipfile.ZipFile(args.pack) as z:
        assert not any(n.endswith(('.zip','.gro','.wld','.gba')) for n in z.namelist())
        report=json.loads(z.read('PORT-REPORT.json'));palette=json.loads(z.read('definitions/palette/main.palette.json'))['colors']
        source=map_source.parse(z.read('maps/karnak.udmf').decode());cfg=json.loads(z.read('definitions/map/karnak.map.json'))['gameplay']
        manifest=json.loads(z.read('mod.json'));radii={}
        if report.get('rear_entrance'):
            assert report['rear_entrance']['ids']==[139,352] and report['rear_entrance']['openable']
            assert len(cfg['movers'])==len(report['door_frames'])+1 and sum(m['kind']=='door' for m in cfg['movers'])==len(report['door_frames'])
            gate=next(d for d in report['door_frames'] if d['ids']==[139,352])
            assert gate['opening']==[806.2,2044.25,807.8,2051.75]
            # Keep the optional supplies on the exterior side of the entrance.
            for identity in ('supply-3','supply-11','supply-12','supply-13','supply-22'):
                t=next(t for t in source['thing'] if t['user_ssa_id']==identity)
                assert t['x']>22680
        if report.get('switch_blocks'):
            blocks=report['switch_blocks'];shrines=report.get('shrine_switches',[])
            assert len(blocks)+len(shrines)==len(cfg['switches'])
            assert len({v['sector'] for v in blocks})==len(blocks)
            if shrines:assert {v['entity'] for v in shrines}=={1602,1603} and not {1602,1603}&{v['entity'] for v in blocks}
            for block in blocks:
                poly=Polygon(block['polygon']);sec=source['sector'][block['sector']]
                assert poly.area==4096 and sec['heightfloor']==block['floor']+64
                sw=next(s for s in cfg['switches'] if s['id']==f'switch-{block["entity"]}')
                line=next(l for l in source['linedef'] if l['user_ssa_id']==sw['line'])
                side=source['sidedef'][line['sidefront']];back=source['sidedef'][line['sideback']]
                assert back['sector']==block['sector'] and side['texturebottom']=='KSWOFF'
                assert side['texturemiddle']==side['texturetop']=='-' and side['offsetx']==side['offsety']==0
                assert source['sector'][side['sector']]['heightceiling']==sec['heightceiling']
                assert block['sector'] not in report['wall_mapping']['column_sector_ids']
            for name in ('kswoff','kswon'):
                im=Image.open(BytesIO(z.read(f'images/walls/{name}.png')))
                assert im.size==(32,32)
            for i,height in report['sky_normalization'].get('protected_heights',{}).items():
                assert source['sector'][int(i)]['heightceiling']==height
            assert sum(t['type']==100 for t in source['thing'])==report['palms']+len(report['extra_models'])+len(report['light_sprites'])
            for group in report['sky_normalization']['groups']:
                assert all(source['sector'][i]['textureceiling']=='SSA000' and source['sector'][i]['heightceiling']==group['height'] for i in group['sectors'])
        if report.get('material_cleanup'):
            family=json.loads(z.read('definitions/family/main.family.json'))
            used={side[k] for side in source['sidedef'] for k in ('texturetop','texturemiddle','texturebottom') if side[k]!='-'}
            used.update(v['onTexture'] for v in cfg['switches'])
            assert set(family['aliases'])==used
            assert set(family['materials'].values())==set(family['aliases'].values())
            material_ids={i for i,p in manifest['assets'].items() if p.startswith('definitions/material/')}
            assert material_ids==set(family['aliases'].values())
            images={json.loads(z.read(manifest['assets'][i]))['image'] for i in material_ids}
            assert {p for p in z.namelist() if p.startswith('images/walls/')}==images
            assert {p for p in z.namelist() if p.startswith('resources/textures/')}=={f'resources/textures/{a}.png' for a in used}
            for alias,info in report['wall_mapping']['texture_mapping'].items():
                mat=json.loads(z.read(manifest['assets'][family['aliases'][alias]]))
                im=Image.open(BytesIO(z.read(mat['image'])));w,h=info['repeat']
                assert im.size==tuple(info['sheet']) and im.width%w==0 and im.height%h==0
                sw,sh=info['source_pixels'][::-1] if info['transposed'] else info['source_pixels']
                assert w*sh==h*sw,('Texture artwork aspect changed',alias,info)
                if report.get('switch_blocks'):assert w<=sw and h<=sh,('Enlarged source artwork',alias,info)
                if w<im.width or h<im.height:
                    # Short trims must repeat exact pixels, not an enlarged crop.
                    tile=im.crop((0,0,w,h)).tobytes()
                    assert all(im.crop((x,y,x+w,y+h)).tobytes()==tile for y in range(0,im.height,h) for x in range(0,im.width,w))
        if report.get('light_sprites'):
            assert not report['lamp_fences']
            assert not any('klamp' in n.lower() for n in z.namelist())
            assert {1771,1790,1807,1809,1847,1848}<=set(p['entity'] for p in report['light_sprites'])
            for light in report['light_sprites']:
                t=next(t for t in source['thing'] if t['user_ssa_id']==f'light-{light["entity"]}')
                obj=json.loads(z.read(manifest['assets'][t['user_ssa_definition']]))
                sprite=json.loads(z.read(manifest['assets'][obj['sprite']]))
                assert sprite['directions']==8 and obj['collision']['radius']==8
                atlas=Image.open(BytesIO(z.read(sprite['image']))).convert('RGBA')
                for frame in sprite['frames']:
                    x,y,w,h=frame['rect'];alpha=atlas.crop((x,y,x+w,y+h)).getchannel('A')
                    assert alpha.getbbox()[3]==h,'Every light view must touch its floor pivot'
                assert [t['x'],t['y']]==light['position']
                assert all(f['pivot']==[light['width']//2,light['height']] for f in sprite['frames'])
            assert report['wall_mapping']['door_recess_sides']
            for side_id in report['wall_mapping']['door_recess_sides']:
                side=source['sidedef'][side_id]
                assert all(side[k] in ('-','KFRAME') for k in ('texturetop','texturemiddle','texturebottom'))
                line=next(l for l in source['linedef'] if side_id in (l['sidefront'],l['sideback']))
                origin=source['sector'][side['sector']]['heightceiling']
                if side['texturemiddle']=='-' and side['texturetop']=='-':
                    other=line['sideback'] if side_id==line['sidefront'] else line['sidefront']
                    if other>=0:origin=source['sector'][source['sidedef'][other]['sector']]['heightfloor']
                assert (origin+side['offsety'])%256==0,'Masonry course must retain world phase'
        if report.get('wall_mapping',{}).get('sloped_faces_ignored'):
            campaign=json.loads(z.read('definitions/campaign/main.campaign.json'))
            assert not campaign['chapters']
            assert not any(n.startswith('definitions/cutscene/') or n=='images/story.png' for n in z.namelist())
            assert report['wall_mapping']['arched_door_surfaces_replaced']>0
            assert not any('doors' in n.lower() for n in report['wall_mapping']['source_materials'])
        for t in source['thing']:
            if t['type']==100:
                obj=json.loads(z.read(manifest['assets'][t['user_ssa_definition']]));radii[t['user_ssa_definition']]=obj['collision'].get('radius',0)
        if manifest['release']=='0.7.2':
            assert report['columns']==31 and not report.get('column_sprites')
            assert not any(t.get('user_ssa_id','').startswith('column-') for t in source['thing'])
            assert sum(t['type']==100 for t in source['thing'])==64
        if report.get('column_sprites'):
            assert len(report['column_sprites'])>=50 and report['column_support_brushes_omitted']
            assert 64<sum(t['type']==100 for t in source['thing'])<=256
            for column in report['column_sprites']:
                t=next(t for t in source['thing'] if t['user_ssa_id']==f'column-{column["entity"]}')
                obj=json.loads(z.read(manifest['assets'][t['user_ssa_definition']]))
                sprite=json.loads(z.read(manifest['assets'][obj['sprite']]))
                assert t['height']==column['base'] and t['user_ssa_elevation']=='absolute'
                assert sprite['directions']==1 and obj['collision']['radius']==column['radius']
                assert obj['collision']['height']==2*column['height']
        assert len(z.read('music/karnak.xm'))<8*1024*1024
    rom=(ROOT/'orig/SSA.gba').read_bytes();assert tuple(palette)==struct.unpack_from('<256H',rom,0x454a5c)
    points,cells=map_compiler.topology(source,True);cell_shapes={i:Polygon(poly) for i,poly in cells};floor=unary_union(list(cell_shapes.values()))
    if report.get('shrine_switches'):
        assert len(source['linedef'])>4096 and len(source['linedef'])<=5120
        # Exact flat source soffits: first Ra room16m, corridor20m at40 units/m.
        for x,z,ceiling in ((616,1794,640),(616,1770,800),(616,1750,800)):
            point=Point((x-240)*40,(z-2230)*40)
            owners=[i for i,poly in cell_shapes.items() if poly.contains(point)]
            assert len(owners)==1
            sec=source['sector'][owners[0]]
            assert sec['heightfloor']==160 and sec['heightceiling']==ceiling and sec['textureceiling']!='SSA000'
    # Continuous player-radius clearance, including the solid palm cylinders.
    solid_ids=set(report.get('wall_mapping',{}).get('column_sector_ids',[]))
    solid_ids.update(v['sector'] for v in report.get('wall_caps',[]))
    solid_ids.update(v['sector'] for v in report.get('exterior_sand',{}).get('sectors',[]))
    if report.get('exterior_sand'):
        sand=report['exterior_sand'];sand_ids={v['sector'] for v in sand['sectors']}
        sand_shape=unary_union([cell_shapes[i] for i in sand_ids])
        original_shape=unary_union([poly for i,poly in cell_shapes.items() if i not in sand_ids])
        assert abs(sand_shape.area-sand['area'])<1 and sand_shape.intersection(original_shape).area<.01
        assert sand['height']==320 and sand['source_entities']==[1,99]
        assert sand['coordinate_clip']==[-31968,-24576,31968,24576]
        common=report['sky_normalization']['shared_exterior_height']
        assert common>=2176
        for row in sand['sectors']:
            sec=source['sector'][row['sector']]
            assert sec['heightfloor']==320 and sec['textureceiling']=='SSA000'
            assert sec['heightceiling']==(row['sky_height'] if row['outer_rim'] else common)
        for group in report['sky_normalization']['groups']:assert group['height']==common
        assert not any(sand_shape.contains(Point(t['x'],t['y'])) for t in source['thing'])
        # Real source sand must not open an interior wall above its shelf.
        for line in source['linedef']:
            if line['sideback']<0:
                si=source['sidedef'][line['sidefront']]['sector']
                if si in sand_ids:assert next(v for v in sand['sectors'] if v['sector']==si)['outer_rim']
                continue
            a,b=[source['sidedef'][line[k]]['sector'] for k in ('sidefront','sideback')]
            for i,j in ((a,b),(b,a)):
                if i in sand_ids and j not in sand_ids:
                    sec=source['sector'][j]
                    assert sec['textureceiling']=='SSA000' or sec['heightceiling']<=320
    for cap in report.get('wall_caps',[]):
        sec=source['sector'][cap['sector']]
        assert sec['heightfloor']==cap['height'] and sec['textureceiling']=='SSA000'
        assert sec['heightceiling']>=cap['height']+128
        assert cell_shapes[cap['sector']].equals(Polygon(cap['polygon']))
    if report.get('door_roofs'):
        for repair in report['wall_mapping']['door_roof_repairs']:
            assert repair['facade'] or repair['area']<=16*40*40
            assert source['sector'][repair['sector']]['heightceiling']==repair['ceiling']
        coverage=unary_union([box((r['bounds'][0]-240)*40,(r['bounds'][1]-2230)*40,(r['bounds'][2]-240)*40,(r['bounds'][3]-2230)*40) for r in report['door_roofs']])
        roofed=0
        for i,p in cell_shapes.items():
            if i in solid_ids or p.intersection(coverage).area<1:continue
            assert source['sector'][i]['textureceiling']!='SSA000',('Sky strip inside door surround',i)
            roofed+=1
        assert roofed>=30
    solid_floor=unary_union([Polygon(p) for i,p in cells if i in solid_ids])
    walkable=floor.difference(solid_floor).buffer(-32,quad_segs=8)
    palms=[Point(t['x'],t['y']).buffer(32+radii[t['user_ssa_definition']],quad_segs=8) for t in source['thing'] if t['type']==100 and radii[t['user_ssa_definition']]]
    walkable=walkable.difference(unary_union(palms))
    start=next(t for t in source['thing'] if t['type']==1)
    assert (start['x'],start['y'],start['angle'])==(21980,-7240,180)
    start=Point(start['x'],start['y'])
    shells=report.get('wall_mapping',{}).get('exterior_shell_sector_ids',[])
    if shells:
        shell_set=set(shells)
        assert len(shells)==report['wall_mapping']['exterior_shell_cells']
        if not report['wall_mapping'].get('sector_only_sky'):
            assert any(r['footprint']==[684,2004,772,2092] and r['height']>=1680 for r in report['wall_mapping']['exterior_shells'])
        shell_floor=unary_union([Polygon(p) for i,p in cells if i in shell_set])
        original_floor=unary_union([Polygon(p) for i,p in cells if i not in shell_set])
        assert shell_floor.intersection(original_floor).area<.01
        assert shell_floor.buffer(-32).is_empty,'Exterior shells must not create playable rooms'
        for l in source['linedef']:
            side=source['sidedef'][l['sidefront']]
            if l['sideback']<0 and side['sector'] in shell_set:
                assert 'user_ssa_wallheight' not in l
        for t in source['thing']:
            assert not shell_floor.covers(Point(t['x'],t['y'])),'Actor placed in exterior facade'
    start_sector=next(i for i,p in cells if Polygon(p).contains(start))
    rebuilt=report.get('sector_geometry',False)
    assert source['sector'][start_sector]['heightfloor']==(80 if rebuilt else 64)
    graph=[set() for _ in cells]
    for line in source['linedef']:
        if line.get('sideback',-1)<0:continue
        a,b=(source['sidedef'][line[k]]['sector'] for k in ('sidefront','sideback'))
        if abs(source['sector'][a]['heightfloor']-source['sector'][b]['heightfloor'])<=(48 if rebuilt else 16):
            graph[a].add(b);graph[b].add(a)
    reached={start_sector};todo=[start_sector]
    while todo:
        for n in graph[todo.pop()]-reached:reached.add(n);todo.append(n)
    for thing in source['thing']:
        if thing['type'] in (101,102):
            assert any(i in reached and Polygon(p).contains(Point(thing['x'],thing['y'])) for i,p in cells),('Unreachable height transition',thing)
    components=list(walkable.geoms) if walkable.geom_type=='MultiPolygon' else [walkable]
    reachable=next(p for p in components if p.covers(start))
    blocked=[]
    for t in source['thing']:
        if t['type'] not in (101,102):continue
        # Reach interaction distance; pickup/enemy centres need not admit a second body.
        if reachable.distance(Point(t['x'],t['y']))>64:blocked.append(t['user_ssa_id'])
    assert not blocked,('Unreachable actors',blocked)
    groups=collections.Counter(t.get('user_ssa_group','initial') for t in source['thing'] if t['type']==101)
    available=groups.pop('initial',0)
    while groups:
        ready=[k for k in groups if cfg['encounters'][k].get('afterKills',0)<=available]
        assert ready,'Kill gate deadlock'
        for k in ready:available+=groups.pop(k)
    assert available==cfg['encounters']['victory']['afterKills']==report['enemies']
    assert report['original_advance_sky']
    if report.get('door_frames'):
        def projected(bounds):return box((bounds[0]-240)*40,(bounds[1]-2230)*40,(bounds[2]-240)*40,(bounds[3]-2230)*40)
        for frame in report['door_frames']:
            opening=projected(frame['opening']);closure=projected(frame['closure']);x,y,X,Y=opening.bounds
            aperture=box(x,closure.bounds[1],X,closure.bounds[3]) if X-x>Y-y else box(closure.bounds[0],y,closure.bounds[2],Y)
            assert floor.difference(solid_floor).intersection(closure.difference(aperture).buffer(-1)).area<1,'Hole beside a door frame'
            if rebuilt:
                assert 128<=frame['panel_width']<=1024 and 128<=frame['panel_height']<=1024
            else:
                assert frame['panel_width'] in (128,256,512,1024) and frame['panel_height'] in (256,512,1024)
        assert report['ground_colors']>=5 and len(report['extra_models'])>=12
        assert len(report['sky_ceiling_heights'])>=3
        assert not report['sky_wall_heights']
    if rebuilt:
        assert report['palm']['directions']==8 and report['palm']['frames']>1
        assert all(p['directions']==8 for p in report['extra_models'])
        assert all(type(s[k]) is int for s in source['sector'] for k in ('heightfloor','heightceiling'))
        assert 'brush-surfaces-v1' not in manifest.get('requiredCapabilities',[])
        if report.get('door_approach_rooms') or manifest['release']=='0.6.0':
            assert {'amon','monkey','sphinx'}<=set(p['kind'] for p in report['extra_models'])
            assert report['palm']['cycle_ticks']==360
            for frame in report['door_frames']:
                shape=box(*(round(v) for v in projected(frame['opening']).bounds))
                assert min(shape.bounds[2]-shape.bounds[0],shape.bounds[3]-shape.bounds[1])>=63.9
                matching=[i for i,p in cells if Polygon(p).equals(shape)]
                assert len(matching)==1,('Door must be one rectangular sector',frame['ids'])
                sector=matching[0]
                for line in source['linedef']:
                    if line.get('sideback',-1)<0:continue
                    owners=[source['sidedef'][line[k]]['sector'] for k in ('sidefront','sideback')]
                    if sector not in owners:continue
                    if report.get('light_sprites'):
                        neighbour=source['sector'][owners[1] if owners[0]==sector else owners[0]]
                        door=source['sector'][sector]
                        if (owners[1] if owners[0]==sector else owners[0]) in {v['sector'] for v in report.get('wall_caps',[])}:
                            assert neighbour['heightfloor']>=door['heightceiling'],'Door side must be sealed by its solid wall-top sector'
                            continue
                        assert neighbour['heightfloor']==door['heightfloor'],'Door threshold must meet both approach floors'
                        assert neighbour['heightceiling']>=door['heightceiling']+32,'Fixed lintel must clear the moving leaf'
                    a,z=[source['vertex'][line[k]] for k in ('v1','v2')]
                    assert (a['x']==z['x']) if shape.bounds[2]-shape.bounds[0]<shape.bounds[3]-shape.bounds[1] else (a['y']==z['y']), 'Side opening beside door'

    if solid_ids:
        volumes=report['wall_mapping']['column_volumes']
        assert len(volumes)>=50 and len(solid_ids)>=50
        for v in volumes:
            q=projected(v['bounds']).centroid
            assert any(i in solid_ids and cell_shapes[i].covers(q) and source['sector'][i]['heightfloor']==v['top'] for i,poly in cells)
        assert not any('user_ssa_wallheight' in l for l in source['linedef'])
        assert not any(r['footprint']==[581,1800,651,1848] for r in report['wall_mapping']['exterior_shells'])
        # Straight sight lines across the open Ra colonnade, between pillars.
        for x,z in [(580.5,1807),(580.5,1822),(580.5,1837),(651.5,1807),(651.5,1822),(651.5,1837)]:
            q=Point(round((x-240)*40),round((z-2230)*40))
            owners=[i for i,p in cells if cell_shapes[i].covers(q)]
            assert owners and any(source['sector'][i]['heightfloor']<=320<source['sector'][i]['heightceiling'] for i in owners), ('Blocked colonnade',x,z)
    assert cfg['events'] and cfg['switches'] and report['events']['region_events']>0
    if report.get('switch_shrines'):
        assert len(report['switch_shrines'])==2
        assert {1395,1545}<=set(m['entity'] for m in report['extra_models'])
        for shrine in report['switch_shrines']:
            assert shrine['roof']==560 and shrine['windows']==11
            pedestal=box(*(round(v) for v in projected(shrine['pedestal']).bounds))
            matching=[i for i,p in cells if Polygon(p).equals(pedestal)]
            assert len(matching)==1 and source['sector'][matching[0]]['heightfloor']==210
            for opening in shrine['openings']:
                shape=box(*(round(v) for v in projected(opening['bounds']).bounds));q=shape.centroid
                owners=[i for i,p in cells if cell_shapes[i].covers(q)]
                assert owners and all(source['sector'][i]['heightfloor']==opening['floor'] and source['sector'][i]['heightceiling']==opening['ceiling'] for i in owners)
                if solid_ids:
                    x,z,X,Z=opening['bounds'];cx=(x+X)/2;cz=(z+Z)/2
                    axis=0 if X-x<Z-z else 1
                    sign=(-1 if cx<(675 if shrine['entity']==3893 else 557) else 1) if axis==0 else (-1 if cz<1912 else 1)
                    for step in range(-4,17):
                        px=cx+(sign*step*.25 if axis==0 else 0);pz=cz+(sign*step*.25 if axis==1 else 0)
                        q=Point(round((px-240)*40),round((pz-2230)*40));hit=[i for i,p in cells if cell_shapes[i].covers(q)]
                        assert hit and any(source['sector'][i]['heightfloor']<=280<source['sector'][i]['heightceiling'] for i in hit), ('Window exterior blocked',shrine['entity'],opening,step)

                for l in source['linedef']:
                    if l['sideback']>=0:continue
                    a,b=[source['vertex'][l[k]] for k in ('v1','v2')]
                    from shapely.geometry import LineString
                    assert not LineString([(a['x'],a['y']),(b['x'],b['y'])]).intersects(shape.buffer(-1)), 'Solid wall through a window'
        for identity,cx in (('switch-1602',674),('switch-1603',558)):
            sw=next(s for s in cfg['switches'] if s['id']==identity)
            line=next(l for l in source['linedef'] if l['user_ssa_id']==sw['line'])
            assert line['sideback']>=0
            side=source['sidedef'][line['sidefront']];back=source['sidedef'][line['sideback']]
            assert side['texturebottom']==('KSHOFF' if report.get('shrine_switches') else 'KSWOFF' if report['wall_mapping'].get('sloped_faces_ignored') else 'KRAOFF') and side['texturemiddle']=='-'
            assert source['sector'][side['sector']]['heightfloor']==120
            assert source['sector'][back['sector']]['heightfloor']==(184 if report.get('switch_blocks') and not report.get('shrine_switches') else 210)
            offset=(-80 if identity=='switch-1602' else 80) if report.get('switch_blocks') and not report.get('shrine_switches') else 0
            assert all(source['vertex'][line[k]]['x']==(cx-240)*40+offset for k in ('v1','v2'))
        if report['wall_mapping'].get('sloped_faces_ignored'):
            for mirror in (False,True):
                for step in range(4):
                    x=657+(step+.5)*1.5
                    if mirror:x=1232-x
                    q=Point(round((x-240)*40),(1912-2230)*40)
                    owners=[i for i,p in cells if cell_shapes[i].covers(q)]
                    assert owners and all(source['sector'][i]['heightfloor']==30*(step+1) for i in owners)
                apron=projected((569,1906,575,1918) if mirror else (657,1906,663,1918)).buffer(-1)
                for l in source['linedef']:
                    if l['sideback']>=0:continue
                    a,b=[source['vertex'][l[k]] for k in ('v1','v2')]
                    assert not LineString([(a['x'],a['y']),(b['x'],b['y'])]).intersects(apron), 'Spurious tall wall through the removed shrine slope'
    assert any(len(e.get('afterEvents',[]))==4 and e.get('movers') for e in cfg['events'])
    assert not any(n in cfg['encounters'] for n in ('east','west','north'))
    work=ROOT/'build/karnak-advance/admission-fixtures';work.mkdir(exist_ok=True)
    with zipfile.ZipFile(args.runtime) as z:runtime={n:z.read(n) for n in z.namelist()}
    assert json.loads(runtime['mod.json'])['release']==manifest['release'], 'Prepare the matching runtime package before testing'
    prefix='content/maps/000/';base={n[len(prefix):]:d for n,d in runtime.items() if n.startswith(prefix)}
    wod=base['map.wod']
    assert struct.unpack_from('<H',wod,10)[0]==len(source['sector']) and struct.unpack_from('<H',wod,20)[0]==len(source['linedef']), 'Prepared runtime geometry differs from source'
    sector_at=struct.unpack_from('<I',wod,36)[0]
    for i,sec in enumerate(source['sector']):assert struct.unpack_from('<hh',wod,sector_at+i*20)==(sec['heightfloor'],sec['heightceiling'])

    bad=[]
    # The new wide line budget remains bounded in both consumers. Ordinary
    # profiles retain their separate limits; no file-layout size is relaxed.
    oversized=dict(source)
    oversized['linedef']=(source['linedef']*2)[:5121]
    try:map_compiler.topology(oversized,True,True)
    except ValueError:pass
    else:raise AssertionError('Wide source line overflow accepted')
    entries=dict(base);edited=bytearray(wod);struct.pack_into('<H',edited,20,5121)
    entries['map.wod']=bytes(edited);scene=bytearray(base['scene.bin']);scene[8:40]=hashlib.sha256(edited).digest();entries['scene.bin']=bytes(scene)
    out=work/'wide-lines-overflow.zip';tool.write_zip(out,entries);bad.append(str(out))
    entries=dict(base);edited=bytearray(wod);struct.pack_into('<H',edited,16,9217)
    entries['map.wod']=bytes(edited);scene=bytearray(base['scene.bin']);scene[8:40]=hashlib.sha256(edited).digest();entries['scene.bin']=bytes(scene)
    out=work/'wide-segments-overflow.zip';tool.write_zip(out,entries);bad.append(str(out))
    if report.get('column_sprites'):
        scene=base['scene.bin'];deco=scene.index(b'SSADECO1');at=deco+12
        banks=struct.unpack_from('<H',scene,deco+10)[0]
        for _ in range(banks):
            w,h,dirs,frames,steps,loop=struct.unpack_from('<6H',scene,at)
            at+=12+steps*4+w*h*dirs*frames
        for label,offset,value in [('wide-prop-count-overflow',deco+8,257),('wide-prop-radius-overflow',at+6,129)]:
            entries=dict(base);edited=bytearray(scene);struct.pack_into('<H',edited,offset,value);entries['scene.bin']=bytes(edited)
            out=work/(label+'.zip');tool.write_zip(out,entries);bad.append(str(out))
    if report.get('switch_shrines'):
        # Raised switches are admitted only on solid, stationary lower walls;
        # neither arbitrary portals nor masked middles gain switch admission.
        extended=b'SSAMOVE2' in base['scene.bin'];switch_stride=12 if extended else 8
        controls=base['scene.bin'].index(b'SSASWCH2' if extended else b'SSASWCH1');count=struct.unpack_from('<H',base['scene.bin'],controls+8)[0]
        wod=base['map.wod'];lines_at=struct.unpack_from('<I',wod,56)[0];sides_at=struct.unpack_from('<I',wod,52)[0]
        plinths=[struct.unpack_from('<H',base['scene.bin'],controls+12+switch_stride*i)[0] for i in range(count)]
        line=next(i for i in plinths if struct.unpack_from('<H',wod,lines_at+40*i+26)[0]==4)
        front=struct.unpack_from('<H',wod,lines_at+40*line+8)[0]
        for label,offset,value in (('plinth-opaque-middle',sides_at+12*front+6,0),('plinth-masked-flag',lines_at+40*line+26,20)):
            entries=dict(base);edited=bytearray(wod);struct.pack_into('<H',edited,offset,value);entries['map.wod']=bytes(edited)
            scene=bytearray(base['scene.bin']);scene[8:40]=hashlib.sha256(edited).digest();entries['scene.bin']=bytes(scene)
            out=work/(label+'.zip');tool.write_zip(out,entries);bad.append(str(out))
    # Karnak must use the existing sector renderer. The abandoned brush-mesh
    # scene bit and capability must remain unsupported, not silently admitted.
    entries=dict(base);scene=bytearray(entries['scene.bin'])
    struct.pack_into('<H',scene,50,struct.unpack_from('<H',scene,50)[0]|4096)
    entries['scene.bin']=bytes(scene)
    out=work/'unsupported-mesh-scene.zip';tool.write_zip(out,entries);bad.append(str(out))
    entries=dict(runtime);manifest=json.loads(entries['mod.json'])
    manifest['requiredCapabilities'].append('brush-surfaces-v1');entries['mod.json']=tool.dump(manifest)
    out=work/'unsupported-mesh-capability.zip';tool.write_zip(out,entries);bad.append(str(out))
    for label,bit in [('missing-wide',256),('wide-without-tree',8192),('wide-without-architecture',32)]:
        entries=dict(base);scene=bytearray(entries['scene.bin']);flags=struct.unpack_from('<H',scene,50)[0]
        assert flags&256;struct.pack_into('<H',scene,50,flags&~bit);entries['scene.bin']=bytes(scene)
        out=work/(label+'.zip');tool.write_zip(out,entries);bad.append(str(out))
    entries=dict(base);wod=bytearray(entries['map.wod']);vertices=struct.unpack_from('<I',wod,60)[0]
    struct.pack_into('<h',wod,vertices,32001);entries['map.wod']=bytes(wod)
    scene=bytearray(entries['scene.bin']);scene[8:40]=hashlib.sha256(wod).digest();entries['scene.bin']=bytes(scene)
    out=work/'coordinate-outside-profile.zip';tool.write_zip(out,entries);bad.append(str(out))
    entries=dict(runtime);manifest=json.loads(entries['mod.json']);manifest['requiredCapabilities'].remove('wide-coordinates-v1');entries['mod.json']=tool.dump(manifest)
    out=work/'missing-capability.zip';tool.write_zip(out,entries);bad.append(str(out))
    entries=dict(runtime);manifest=json.loads(entries['mod.json']);manifest['requiredCapabilities'].remove('region-events-v1');entries['mod.json']=tool.dump(manifest)
    out=work/'missing-event-capability.zip';tool.write_zip(out,entries);bad.append(str(out))
    extended=b'SSAMOVE2' in base['scene.bin'];event_stride=36 if extended else 32
    event_at=base['scene.bin'].index(b'SSAEVNT2' if extended else b'SSAEVNT1');event_count=struct.unpack_from('<H',base['scene.bin'],event_at+8)[0]
    for label,offset,fmt,value in [
        ('event-cycle',event_at+12+(20 if extended else 16),'<Q',1),
        ('event-invalid-region',event_at+12+8,'<H',2),
        ('event-delay-overflow',event_at+12+(16 if extended else 14),'<H',36001),
        ('event-invalid-actor-binding',event_at+12+event_stride*event_count,'<H',event_count+1),
        ('missing-event-scene-flag',50,'<H',struct.unpack_from('<H',base['scene.bin'],50)[0]&~512)]:
        entries=dict(base);scene=bytearray(entries['scene.bin']);struct.pack_into(fmt,scene,offset,value);entries['scene.bin']=bytes(scene)
        out=work/(label+'.zip');tool.write_zip(out,entries);bad.append(str(out))
    entries=dict(base);wod=bytearray(entries['map.wod']);assert wod[:4]==b'WOD1';struct.pack_into('<H',wod,4,1)
    entries['map.wod']=bytes(wod);scene=bytearray(entries['scene.bin']);scene[8:40]=hashlib.sha256(wod).digest();entries['scene.bin']=bytes(scene)
    out=work/'invalid-wod1-length.zip';tool.write_zip(out,entries);bad.append(str(out))
    if struct.unpack_from('<H',base['map.wod'],24)[0]==0:
        entries=dict(base);wod=bytearray(entries['map.wod']);struct.pack_into('<I',wod,64,len(wod)-4)
        entries['map.wod']=bytes(wod);scene=bytearray(entries['scene.bin']);scene[8:40]=hashlib.sha256(wod).digest();entries['scene.bin']=bytes(scene)
        out=work/'truncated-derived-reject.zip';tool.write_zip(out,entries);bad.append(str(out))

    for events in ([{'id':'a','afterEvents':['a']}],[{'id':'a','bounds':[0,0,0,1]}],[{'id':'a','movers':[1]}],[{'id':'a','afterSwitches':['missing']}]):
        try:compile_events(events,[],[],[],32000)
        except ValueError:pass
        else:raise AssertionError(('Accepted malformed source events',events))
    # Removed render-only wall heights are rejected by source and native readers.
    try:map_source.parse('namespace = "SSA"; linedef { user_ssa_id="bad"; user_ssa_wallheight=200; }')
    except ValueError:pass
    else:raise AssertionError('Removed wall-height source property accepted')
    entries=dict(base);scene=bytearray(entries['scene.bin']);struct.pack_into('<H',scene,50,struct.unpack_from('<H',scene,50)[0]|1024);entries['scene.bin']=bytes(scene)
    out=work/'removed-wall-height-flag.zip';tool.write_zip(out,entries);bad.append(str(out))
    entries=dict(runtime);meta=json.loads(entries['mod.json']);meta['requiredCapabilities'].append('sky-wall-heights-v1');entries['mod.json']=tool.dump(meta)
    out=work/'removed-wall-height-capability.zip';tool.write_zip(out,entries);bad.append(str(out))
    extra=[]
    if extended:
        scene=base['scene.bin'];motion=scene.index(b'SSAMOVE2');controls=scene.index(b'SSASWCH2')
        for label,offset,fmt,value in [
            ('mover-count-overflow',motion+8,'<H',26),
            ('mover-mixed-version',motion+7,'<B',ord('1')),
            ('switch-mixed-version',controls+7,'<B',ord('1')),
            ('event-mixed-version',event_at+7,'<B',ord('1')),
            ('switch-reserved',controls+18,'<H',1),
            ('event-reserved',event_at+30,'<H',1),
            ('switch-high-invalid-mask',controls+20,'<I',1<<25),
            ('event-high-invalid-mask',event_at+24,'<I',1<<25)]:
            entries=dict(base);edited=bytearray(scene);struct.pack_into(fmt,edited,offset,value);entries['scene.bin']=bytes(edited)
            out=work/(label+'.zip');tool.write_zip(out,entries);bad.append(str(out))
        # Valid high-bit targets must reach native runtime control, not merely
        # survive source compilation. Keep source art and geometry unchanged.
        entries=dict(base);edited=bytearray(scene)
        struct.pack_into('<I',edited,controls+20,1<<16)
        struct.pack_into('<4h2HI2H2Q',edited,event_at+12,0,0,0,0,0,0,1<<16,0,0,0,0)
        entries['scene.bin']=bytes(edited);out=work/'extended-mover-controls.zip';tool.write_zip(out,entries);extra=[str(out)]
    logs={}
    for target in ('ssa_convex_cells_check','ssa_karnak_check'):
        r=subprocess.run([str(ROOT/'build/native-windows/Release'/f'{target}.exe'),str(ROOT/'orig/SSA.gba'),str(args.runtime)]+(bad if target=='ssa_convex_cells_check' else extra),cwd=ROOT,capture_output=True,text=True,timeout=300)
        logs[target]=r.stdout+r.stderr
        (ROOT/'build/karnak-advance'/f'{target}.log').write_text(logs[target])
        assert r.returncode==0,logs[target]
        print(logs[target])
    evidence=dict(result='pass',pack=str(args.pack),sha256=hashlib.sha256(args.pack.read_bytes()).hexdigest(),**report,
                  source_palette_unchanged=True,nested_archives=0,player_radius_route_checks=True,height_route_checks=True,door_roof_checked_cells=roofed if report.get('door_roofs') else 0,malformed_cases=len(bad),kill_gates_reachable=True,native=logs,full_manual_playthrough=False)
    (ROOT/'analysis/karnak-advance-validation.json').write_text(json.dumps(evidence,indent=2)+'\n')
    print('PASS editable layout, full-radius connectivity, encounter ordering, native runtime and all three renderers')

if __name__=='__main__':main()
