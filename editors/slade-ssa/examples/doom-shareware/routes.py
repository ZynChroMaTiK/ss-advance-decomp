"""Conservative sector-graph traversal and explicit SSA lift adaptations.

This proves connectivity/step clearance, not collision-free playthroughs.
"""
import heapq
from shapely.geometry import Point

def reachable(source,polygons,cfg,start):
    sectors=source['sector'];sides=source['sidedef'];movers=cfg['movers']
    by_sector={m['sector']:(j,m) for j,m in enumerate(movers)}
    controlled={j for c in cfg['switches'] for j in c['movers']};unlocked=set();seen={start}
    def passage(a,b):
        low=[];high=[];roofs=[]
        for i in (a,b):
            f=sectors[i]['heightfloor'];roof=sectors[i]['heightceiling'];lo=hi=f
            if i in by_sector:
                j,m=by_sector[i];enabled=j not in controlled or j in unlocked
                if m['kind']=='door':roof=m['upper'] if enabled else m['lower']
                else:lo=m['lower'];hi=m['upper'] if enabled else lo
            low.append(lo);high.append(hi);roofs.append(roof)
        return low[1]-high[0]<=48 and min(roofs)-max(low)>=100
    while True:
        before=(len(seen),len(unlocked))
        for c in cfg['switches']:
            l=next(l for l in source['linedef'] if l['user_ssa_id']==c['line'])
            if sides[l['sidefront']]['sector'] in seen:unlocked.update(c['movers'])
        for l in source['linedef']:
            if l['sideback']<0 or l['blocking']:continue
            a,b=[sides[l[k]]['sector'] for k in ('sidefront','sideback')]
            if a in seen and passage(a,b):seen.add(b)
            if b in seen and passage(b,a):seen.add(a)
        for t in cfg['teleports']:
            if t['sector'] in seen:seen.add(next(i for i,p in enumerate(polygons) if p.contains(Point(t['x'],t['y']))))
        if before==(len(seen),len(unlocked)):return seen

def ensure_exit(source,polygons,parts,cfg,start,exit_sector):
    """Replace a missing Doom floor action with an automatic original SSA lift.

    Prioritize the exit route over optional proximity doors. Preserve wall XY,
    upper floor stops and textures. Every adaptation is recorded in the pack.
    """
    changes=[];sectors=source['sector'];sides=source['sidedef'];movers=cfg['movers']
    for attempt in range(24):
        seen=reachable(source,polygons,cfg,start)
        if exit_sector in seen:return changes,seen
        queue=[(0,i,[]) for i in seen];heapq.heapify(queue);done=set();route=None
        while queue:
            cost,a,path=heapq.heappop(queue)
            if a in done:continue
            done.add(a)
            if a==exit_sector:route=path;break
            for l in source['linedef']:
                if l['sideback']<0 or l['blocking']:continue
                u,v=[sides[l[k]]['sector'] for k in ('sidefront','sideback')]
                if a not in (u,v):continue
                b=v if a==u else u;fa=sectors[a]['heightfloor'];fb=sectors[b]['heightfloor']
                bad=fb-fa>48 or min(sectors[a]['heightceiling'],sectors[b]['heightceiling'])-max(fa,fb)<100
                heapq.heappush(queue,(cost+int(bad),b,path+([(a,b)] if bad else [])))
            for t in cfg['teleports']:
                if t['sector']==a:
                    b=next(i for i,p in enumerate(polygons) if p.contains(Point(t['x'],t['y'])))
                    heapq.heappush(queue,(cost,b,path))
        if not route:raise ValueError('No supported exit route after Doom conversion')
        a,b=route[0];lower=sectors[a]['heightfloor'];upper=sectors[b]['heightfloor']
        if lower>=upper:raise ValueError('Exit route requires an unsupported ceiling action')
        targets=[i for i,(old,_) in enumerate(parts) if old==parts[b][0]]
        if any(sectors[i]['user_ssa_surface']!='solid' for i in targets):raise ValueError('Cannot make a water sector a lift')
        existing={m['sector'] for m in movers};targets=[i for i in targets if i not in existing]
        if not targets:raise ValueError('Existing mover does not provide an exit route')
        while len(movers)+len(targets)>16:
            controlled={j for c in cfg['switches'] for j in c['movers']}
            choices=[j for j,m in enumerate(movers) if m['kind']=='door' and j not in controlled]
            if not choices:raise ValueError('Exit route exceeds supported mover budget')
            removed=choices[-1];movers.pop(removed)
            for c in cfg['switches']:c['movers']=[j-(j>removed) for j in c['movers']]
        for i in targets:
            sectors[i]['heightfloor']=lower;sectors[i]['heightceiling']=max(sectors[i]['heightceiling'],upper+224)
            movers.append(dict(sector=i,kind='lift',lower=lower,upper=upper,speed=2,waitTicks=180,radius=256))
        changes.append(dict(original_sector=parts[b][0],cells=targets,lower=lower,upper=upper,adaptation='automatic lift'))
    raise ValueError('Exit route repair did not converge')
