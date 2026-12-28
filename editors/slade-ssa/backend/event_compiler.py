"""Bounded one-shot region/event graph; no executable mod scripts."""
import struct
from png_profile import require

def compile_events(events,switch_names,movers,actor_events,bound):
    require(len(movers)<=25,'at most 25 movers');extended=len(movers)>16
    require(isinstance(events,list) and len(events)<=64,'at most 64 events')
    names=[e.get('id') for e in events if isinstance(e,dict)]
    require(len(names)==len(events) and all(isinstance(n,str) and n for n in names) and len(set(names))==len(names),'unique event IDs required')
    def mask(values,choices):
        require(isinstance(values,list) and all(isinstance(v,str) and v in choices for v in values) and len(set(values))==len(values),'invalid event dependencies')
        return sum(1<<choices.index(v) for v in values)
    records=[];dependencies=[];used_switches=0
    for e in events:
        require(not set(e)-{'id','bounds','afterSwitches','afterEvents','anyEvents','delayTicks','movers'},'unknown event field')
        bounds=e.get('bounds',[0,0,0,0]);region='bounds' in e
        require(isinstance(bounds,list) and len(bounds)==4 and all(type(v)is int and -bound<=v<=bound for v in bounds),'invalid event bounds')
        require(not region or (bounds[0]<bounds[2] and bounds[1]<bounds[3]),'empty event region')
        sm=mask(e.get('afterSwitches',[]),switch_names);used_switches|=sm
        allmask=mask(e.get('afterEvents',[]),names);anymask=mask(e.get('anyEvents',[]),names)
        targets=e.get('movers',[])
        require(isinstance(targets,list) and all(type(v)is int and 0<=v<len(movers) for v in targets) and len(set(targets))==len(targets),'invalid event mover')
        mm=sum(1<<v for v in targets);delay=e.get('delayTicks',0)
        require(type(delay)is int and 0<=delay<=36000,'invalid event delay')
        records.append(struct.pack('<4h2HI2H2Q',*bounds,region,sm,mm,delay,0,allmask,anymask) if extended else struct.pack('<4h4H2Q',*bounds,region,sm,mm,delay,allmask,anymask));dependencies.append((allmask,anymask))
    reached=0
    for _ in events:
        for i,(a,b) in enumerate(dependencies):
            if a&reached==a and (not b or b&reached):reached|=1<<i
    require(reached==(1<<len(events))-1,'cyclic/unreachable event dependencies')
    require(all(not n or n in names for n in actor_events),'unresolved actor event')
    actors=[names.index(n)+1 if n else 0 for n in actor_events]
    data=((b'SSAEVNT2' if extended else b'SSAEVNT1')+struct.pack('<2H',len(events),0)+b''.join(records)+struct.pack('<64H',*(actors+[0]*(64-len(actors))))) if events else b''
    return data,used_switches
