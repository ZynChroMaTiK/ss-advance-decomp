"""Translate Karnak's touch fields, switch relays and spawn locations.

The original encounter population is condensed to SSA's bounded actor budget;
source entity IDs and omitted counts are recorded, never presented as a full VM.
"""
import math,collections
from shapely.geometry import Point
from source_geometry import prop,brush_shape

ENEMIES={'Headman':8,'Eyeman':5,'Boneman':6,'Gnaar':7,'Scorpman':12,'Walker':13,'Werebull':11,'Woman':10,'Fish':5}
def kind(e):return e['kind'].replace('\\','/').split('/')[-1].split('.')[0]
def links(e):
    k=kind(e)
    if k=='Trigger':return [(prop(e,205,i,-1),prop(e,205,j,2)) for i,j in zip((3,4,5,6,7,20,21,22,23,24),(8,9,10,11,12,50,51,52,53,54))]
    if k=='DoorController':return [(prop(e,221,i,-1),2) for i in (3,4)]
    if k=='Switch':return [(prop(e,209,10,-1),prop(e,209,11,0))]
    if k=='TouchField':return [(prop(e,206,2,-1),prop(e,206,3,2))]
    return []

def install(b):
    es={e['id']:e for e in b.world['entities']};roots={};switches=[]
    source=b.source
    def reachable(e):
        x,y,z=e['placement'][:3]
        return -2<=y<=12 and b.floor.buffer(20 if kind(e)=='Switch' else 1).covers(Point(x,z))
    def mount(e):
        block=next(v for v in b.switch_blocks+b.shrine_switches if v['entity']==e['id'])
        target={tuple(p) for p in block['front']}
        for i,l in enumerate(source['linedef']):
            if l['sideback']<0:continue
            endpoints={tuple(source['vertex'][l[k]][c] for c in ('x','y')) for k in ('v1','v2')}
            if endpoints!=target:continue
            front,back=(source['sidedef'][l[k]]['sector'] for k in ('sidefront','sideback'))
            if block['sector'] not in (front,back):continue
            if front==block['sector']:
                l['v1'],l['v2']=l['v2'],l['v1'];l['sidefront'],l['sideback']=l['sideback'],l['sidefront']
            return i
        raise ValueError(f'Missing independent switch face {e["id"]}')
    switch_entities=[e for e in es.values() if kind(e)=='Switch' and reachable(e)]
    for e in sorted(switch_entities,key=lambda e:e['id']):
        line=mount(e)
        if line is None:continue
        name=f'switch-{e["id"]}'
        prefix='KSH' if e['id'] in (1602,1603) else 'KSW'
        switches.append(dict(id=name,line=source['linedef'][line]['user_ssa_id'],onTexture=prefix+'ON',movers=[]))
        side=source['sidedef'][source['linedef'][line]['sidefront']]
        sector=source['sector'][side['sector']]
        l=source['linedef'][line]
        side.update(texturebottom=prefix+'OFF',texturetop='-',texturemiddle='-',offsetx=0,offsety=0)
        roots[e['id']]=dict(id=f'event-{e["id"]}',afterSwitches=[name])
    assert len(switches)<=16
    from source_geometry import project
    for e in es.values():
        if kind(e)!='TouchField' or not reachable(e) or prop(e,206,2,-1)<0:continue
        g=brush_shape(b.world,e).intersection(b.floor)
        if g.is_empty or g.area<.1:continue
        x,y,X,Y=g.bounds;a,c=project(x,y),project(X,Y)
        roots[e['id']]=dict(id=f'event-{e["id"]}',bounds=[*a,*c])
    incoming=collections.defaultdict(set);counters=collections.defaultdict(set);outputs=collections.defaultdict(list)
    def trace(root,targets,delay=0):
        todo=[(id,event,delay) for id,event in targets];seen=set()
        while todo:
            id,event,wait=todo.pop()
            if id not in es or (id,event) in seen or event in (1,3,5,7,9,12):continue
            seen.add((id,event));e=es[id];k=kind(e)
            if k=='TouchField':
                if id in roots and event==4:incoming[id].add(root)
                continue
            if k=='Trigger':
                if prop(e,205,33,0) and prop(e,205,32,1)>1:
                    counters[id].add(root);continue
                wait+=max(0,round(prop(e,205,30,0)*60))
                todo.extend((a,c,wait) for a,c in links(e));continue
            if k=='DoorController':
                todo.extend((a,c,wait) for a,c in links(e));continue
            if k in ENEMIES or k in ('EnemySpawner','MovingBrush'):outputs[root].append((id,wait))
    for id in list(roots):trace(id,links(es[id]))
    # Counted relay switches require every distinct source input. Death counters
    # that have no imported input are not silently changed to global kill gates.
    done=set()
    for _ in range(8):
        changed=False
        for id,inputs in list(counters.items()):
            if id in done or len(inputs)<prop(es[id],205,32,1):continue
            roots[id]=dict(id=f'event-{id}',afterEvents=[f'event-{v}' for v in sorted(inputs)])
            done.add(id);trace(id,links(es[id]),round(max(0,prop(es[id],205,30,0))*60));changed=True
        if not changed:break
    # A field initially inactive can only arm after its original activation relay.
    removed=set()
    for id in list(roots):
        if kind(es[id])=='TouchField' and not prop(es[id],206,4,1):
            if incoming[id]:roots[id]['anyEvents']=[f'event-{v}' for v in sorted(incoming[id])]
            else:removed.add(id)
    for id in removed:roots.pop(id,None)
    valid={e['id'] for e in roots.values()}
    for e in roots.values():
        for k in ('afterEvents','anyEvents'):
            if k in e:e[k]=[n for n in e[k] if n in valid]
    # Drop inactive source subgraphs whose only activation is a non-imported
    # death/secret relay; never auto-start them by deleting their prerequisite.
    reached=set()
    for _ in roots:
        for id,e in roots.items():
            if set(e.get('afterEvents',[]))<=reached and (not e.get('anyEvents') or set(e['anyEvents'])&reached):reached.add(e['id'])
    for id in list(roots):
        if roots[id]['id'] not in reached:removed.add(id);del roots[id]
    for e in roots.values():
        if 'anyEvents' in e:e['anyEvents']=[n for n in e['anyEvents'] if n in reached]
    door_ids={id:indices for gi,indices in b.door_movers.items() for id in b.source_doors[gi]['ids']}
    candidates=[]
    for root,records in outputs.items():
        if root not in roots:continue
        for id,delay in records:
            e=es[id];k=kind(e)
            if k=='MovingBrush':
                # Preserve automatic gates. Only manual/counting relays lock a
                # gate until the puzzle is completed; trap-close relays do not
                # become accidental open actions.
                if id in door_ids and ('afterSwitches' in roots[root] or 'afterEvents' in roots[root]):
                    roots[root].setdefault('movers',[]).extend(door_ids[id])
                continue
            template=es.get(prop(e,304,1,-1)) if k=='EnemySpawner' else e
            if not template or kind(template) not in ENEMIES or not reachable(e):continue
            x,y,z=e['placement'][:3]
            sector,pos=b.locate((x,z),32)
            if math.dist(pos,project(x,z))>180:continue
            candidates.append(dict(source=id,root=root,base=ENEMIES[kind(template)],pos=(x,z),
                                   delay=min(36000,delay+round(max(0,prop(e,304,9,0))*60)),
                                   count=max(1,prop(e,304,8,1)) if k=='EnemySpawner' else 1))
    # Keep coverage of each authored trigger before adding a second representative.
    selected=[];used=set();represented=set()
    while candidates and len(selected)<34:
        best=max(candidates,key=lambda c:((c['root'] not in represented),min([math.dist(c['pos'],v['pos']) for v in selected] or [1])))
        candidates.remove(best)
        if best['source'] in used:continue
        used.add(best['source']);represented.add(best['root']);selected.append(best)
    b.encounters={};enemies=0;placed=[]
    for c in selected:
        name=f'spawn-{c["source"]}'
        b.encounters[name]=dict(afterEvent=f'event-{c["root"]}',delayTicks=c['delay'])
        if b.add_actor(101,c['base'],c['pos'],name,name):enemies+=1;placed.append(c)
    # Fill remaining slots with genuinely placed non-template ground enemies.
    for e in es.values():
        if enemies>=34:break
        if kind(e) not in ENEMIES or not reachable(e) or prop(e,310,86,0) or e['id'] in used:continue
        if b.add_actor(101,ENEMIES[kind(e)],(e['placement'][0],e['placement'][2]),f'enemy-{e["id"]}'):enemies+=1
    for e in roots.values():
        if 'movers' in e:e['movers']=sorted(set(e['movers']))
    b.events=list(roots.values());b.switches=switches
    b.event_report=dict(switch_entities=[int(s['id'].split('-')[1]) for s in switches],region_events=sum('bounds' in e for e in b.events),
                        counted_relays=sorted(done),spawn_representatives=placed,unmapped_fields=sorted(removed),
                        note='One representative per selected source spawner; full TFE counts, death relays and stacked secrets are not imported.')
    return enemies
