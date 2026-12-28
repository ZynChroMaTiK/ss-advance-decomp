"""Source-derived single-volume switch shrines, with real window portals.

The surrounding ground brush overlaps their solid shells. Replace that overlap
explicitly instead of treating every downward face as an enormous indoor room.
No meshes, slopes, stacked rooms or new rendering path are used.
"""
import numpy as np
import shapely
from shapely.geometry import box
from source_geometry import transformed


def prepare(b, floor):
    from create import footprint
    b.shrines=[];b.shrine_rooms=[]
    for entity_id,statue_id,cx in ((3893,1545,675),(3931,1395,557)):
        e=next(e for e in b.world['entities'] if e['id']==entity_id)
        faces=list(transformed(b.world,e));rooms=[]
        rotation=np.asarray(e['rotation']).reshape(3,3);origin=np.asarray(e['placement'][:3])
        for p in faces:p['triangles']=[(np.asarray(t)@rotation.T+origin).tolist() for t in p['triangles']]
        # Source interior and sill/entrance floors have matching flat soffits.
        for p in faces:
            vs=np.asarray(p['vertices'])
            if p['plane'][1]<.99 or np.ptp(vs[:,1])>.01:continue
            h=float(vs[:,1].mean())
            if not 2.99<=h<=4.01:continue
            g=footprint(p)
            if g.area<.1:continue
            if h<3.01 and g.area>100:
                # The original shrine is open over its central statue; only
                # its perimeter has a roof. Keep that sky opening intact.
                rooms.append(dict(shape=shapely.set_precision(g,.05),floor=120,ceiling=0,kind='room'))
                for roof in faces:
                    rv=np.asarray(roof['vertices']);top=float(rv[:,1].mean())
                    if roof['flags']&(1<<22) or roof['plane'][1]>-.99 or not 10.9<=top<=11.1:continue
                    ring=g.intersection(footprint(roof))
                    if ring.area>.1:rooms.append(dict(shape=shapely.set_precision(ring,.05),floor=120,ceiling=440,kind='roof-ring'))
                continue
            ceilings=[]
            for roof in faces:
                rv=np.asarray(roof['vertices'])
                if roof['plane'][1]>-.99 or np.ptp(rv[:,1])>.01:continue
                top=float(rv[:,1].mean())
                if 8.9<=top<=11.1 and g.difference(footprint(roof).buffer(.005)).area<.01:ceilings.append(top)
            if ceilings:rooms.append(dict(shape=shapely.set_precision(g,.05),floor=round(h*40),ceiling=round(min(ceilings)*40),kind='room'))
        interior=max(rooms,key=lambda r:r['shape'].area)['shape']
        shell=interior.buffer(1,join_style=2)
        openings=shapely.union_all([r['shape'] for r in rooms],grid_size=.05)
        solid=shell.difference(openings)
        floor=shapely.union_all([floor.difference(solid),openings],grid_size=.05)
        # Source central masonry, including the upper sphinx support. It is a
        # raised floor sector, leaving the statue on top and the switch in front.
        pedestal=box(cx-1,1910.65,cx+1,1913.15)
        rooms.append(dict(shape=pedestal,floor=210,ceiling=0,kind='pedestal'))
        # Ignore the original sloping ramp and its tapered side cheeks. Four
        # broad flat treads retain a walkable route to the three-metre terrace.
        apron=box(657,1906,663,1918) if entity_id==3893 else box(569,1906,575,1918)
        rooms.append(dict(shape=apron,floor=0,ceiling=0,kind='entry-apron'))
        for step in range(4):
            near=657+step*1.5;far=near+1.5
            x,X=(near,far) if entity_id==3893 else (1232-far,1232-near)
            rooms.append(dict(shape=box(x,1908,X,1916),floor=(step+1)*30,ceiling=0,kind='entry-step'))
        allvs=np.asarray([v for p in faces for v in p['vertices']])
        region=box(allvs[:,0].min(),allvs[:,2].min(),allvs[:,0].max(),allvs[:,2].max())
        # Removing the sloped plinth also removed its ground footprint. Fill
        # that exterior band with flat ground so no void-boundary wall seals
        # the real windows from the outside. Entry stairs still override it.
        rooms.insert(0,dict(shape=region.difference(shell),floor=0,ceiling=0,kind='flat-exterior-apron'))
        b.shrines.append(dict(entity=entity_id,statue=statue_id,region=region,shell=shell,solid=solid,top=560,pedestal=pedestal,windows=[r for r in rooms if r['floor']==160]))
        b.shrine_rooms.extend(rooms)
    # Ra's side/front openings sit on five-metre sills. The generic ground
    # importer stops at4.1m and previously omitted them, leaving sealed gaps.
    # Extend the source sill strips across the simplified exterior plinth.
    b.ra_openings=[dict(shape=box(*bounds),floor=200,ceiling=720,kind='ra-window')
                   for bounds in ((578,1800,582,1847),(650,1800,654,1847),
                                  (578,1847,608,1850),(624,1847,654,1850))]
    b.shrine_rooms.extend(b.ra_openings)
    return shapely.union_all([floor]+[r['shape'] for r in b.shrine_rooms],grid_size=.05)


def room_at(b,q):
    # The pedestal takes precedence over the room floor under it.
    return next((r for r in reversed(b.shrine_rooms) if r['shape'].covers(q)),None)


def sky_height(b,q,default):
    if box(544,1790,688,1888).covers(q):return 1120
    return next((r['top'] for r in b.shrines if r['region'].buffer(.1).covers(q)),default)
