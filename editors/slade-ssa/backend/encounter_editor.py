"""Existing one-shot events and original actor activation conditions."""
import copy,struct,json
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import require
from sprite_editor import source_files,digest,bounded_updates
from audio_editor import integer
import audio_editor,control_editor,map_references,map_compiler

MAGIC=b'SSAEVED2';MAX_STATE=2*1024*1024
TABLES={'encounters':{'events':(11,64),'groups':(6,64),'actors':(9,64),'placements':(3,64),'boss':(2,1)}}
CONDITIONS=['activateSector','afterKills','delayTicks','afterSwitch','afterEvent']
EVENT_KEYS={'id','bounds','afterSwitches','afterEvents','anyEvents','delayTicks','movers'}
ACTOR_KEYS={'type','x','y','angle',*CONDITIONS}


def context(files,path,tool):
    root,m,obj,geometry=control_editor.context(files,path,tool);cfg=obj.get('gameplay',{})
    events=cfg.get('events',[]);groups=cfg.get('encounters',{});actors=cfg.get('actors',[])
    require(isinstance(events,list) and len(events)<=64 and all(isinstance(e,dict) and set(e)<=EVENT_KEYS for e in events),'unsupported event fields or count')
    require(isinstance(groups,dict) and len(groups)<=64 and all(isinstance(v,dict) and set(v)<=set(CONDITIONS) for v in groups.values()),'unsupported encounter fields or count')
    require(isinstance(actors,list) and len(actors)<=64 and all(isinstance(v,dict) and set(v)<=ACTOR_KEYS for v in actors),'unsupported actor fields or count')
    if 'bossPhases' in cfg:
        phases=cfg['bossPhases'];require(isinstance(phases,list) and len(phases)==2 and all(isinstance(n,str) and n for n in phases),'invalid boss phase groups')
    return root,m,obj,geometry


def name(value):
    require(isinstance(value,str) and 1<=len(value)<=64 and value.isprintable(),'names must be 1..64 printable characters');return value


def list_text(value):return json.dumps(value,ensure_ascii=False,separators=(',',':')) if value else ''


def conditions(obj):
    return [control_editor.display_ref(obj[k]) if k=='activateSector' and k in obj else str(obj.get(k,'')) for k in CONDITIONS]


def tables(obj,geometry):
    cfg=obj.get('gameplay',{});result={key:[] for key in TABLES['encounters']}
    for i,e in enumerate(cfg.get('events',[])):
        bounds=e.get('bounds',['']*4);require(isinstance(bounds,list) and len(bounds)==4,'region needs four bounds')
        result['events'].append([str(i),e.get('id',''),*map(str,bounds),*[list_text(e.get(k,[])) for k in ('afterSwitches','afterEvents','anyEvents')],str(e.get('delayTicks','')),list_text(e.get('movers',[]))])
    result['groups']=[[key,*conditions(value)] for key,value in cfg.get('encounters',{}).items()]
    result['actors']=[[str(i),str(a['type']),str(a['x']),str(a['y']),*conditions(a)] for i,a in enumerate(cfg.get('actors',[]))]
    result['placements']=[[t['user_ssa_id'],t['user_ssa_definition'],t.get('user_ssa_group','')] for t in geometry['thing'] if t.get('type') in (101,102)]
    result['boss']=[list(cfg.get('bossPhases',['','']))]
    return result


def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and state['kind'] in TABLES and isinstance(state['tables'],dict) and
            set(state['tables'])==set(TABLES[state['kind']]),'invalid encounter editor tables')
    def text(value):
        require(isinstance(value,str) and (not value or value.isprintable()) and len(value.encode('utf-8'))<=32768,'invalid encounter editor text')
        data=value.encode('utf-8');return struct.pack('<I',len(data))+data
    result=MAGIC+state['digest']+text(state['path'])+text(state['kind'])+struct.pack('<I',len(state['tables']))
    for name,(columns,limit) in TABLES[state['kind']].items():
        rows=state['tables'][name];require(isinstance(rows,list) and len(rows)<=limit,'encounter table exceeds row limit')
        result+=text(name)+struct.pack('<II',columns,len(rows))
        for row in rows:
            require(isinstance(row,list) and len(row)==columns,'invalid encounter row')
            for value in row:result+=text(value)
    require(len(result)<=MAX_STATE,'encounter editor state exceeds 2 MiB');return result


def unpack(data):
    require(56<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid encounter editor state');at=40
    def word():
        nonlocal at
        require(at+4<=len(data),'truncated encounter editor state');n=struct.unpack_from('<I',data,at)[0];at+=4;return n
    def text():
        nonlocal at
        n=word();require(n<=32768 and at+n<=len(data),'invalid encounter string');value=data[at:at+n].decode('utf-8');at+=n
        require(not value or value.isprintable(),'invalid encounter editor text');return value
    state=dict(digest=data[8:40],path=text(),kind=text(),tables={});count=word()
    require(state['kind'] in TABLES and count==len(TABLES[state['kind']]),'invalid encounter editor kind/count')
    for _ in range(count):
        name=text();columns=word();rows=word()
        require(name not in state['tables'] and name in TABLES[state['kind']] and columns==TABLES[state['kind']][name][0] and rows<=TABLES[state['kind']][name][1],'invalid encounter table')
        state['tables'][name]=[[text() for _ in range(columns)] for _ in range(rows)]
    require(at==len(data),'trailing encounter editor data');pack(state);return state


def inspect(source,path,output,tool):
    files=source_files(source);_,_,obj,geometry=context(files,path,tool);cfg=obj.get('gameplay',{})
    choices={'sectors':['id:'+key for key in map_references.index(geometry['sector'])],'switches':[s['id'] for s in cfg.get('switches',[])],'events':[e['id'] for e in cfg.get('events',[])],'groups':list(cfg.get('encounters',{}))}
    state=dict(digest=digest(files),path=path,kind='encounters',tables=tables(obj,geometry))
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'snapshot must be outside the mod')
    tool.write_zip(output,{'state.bin':pack(state),**{key+'.txt':'\n'.join(values).encode() for key,values in choices.items()}})
    return 'Loaded existing event/encounter settings. Placements and actor order are read-only.'


def parse_list(value,numeric=False):
    try:items=json.loads(value) if value else []
    except (ValueError,RecursionError):raise ValueError('enter a JSON list, for example ["gate"] or [0]') from None
    require(isinstance(items,list) and len(items)<=64,'at most 64 list entries')
    if numeric:require(all(type(v) is int and 0<=v<25 for v in items),'mover targets must be integers 0..24')
    else:
        for item in items:name(item)
    require(len(set(items))==len(items),'duplicate list entry');return items


def plan(files,state,tool):
    require(digest(files)==state['digest'],'mod changed since the encounter editor opened; reopen it')
    root,m,original,geometry=context(files,state['path'],tool);require(state['kind']=='encounters','encounter editor kind changed')
    obj=copy.deepcopy(original);cfg=obj.setdefault('gameplay',{});old=tables(original,geometry);new=state['tables']
    require(new['placements']==old['placements'],'placement/group assignments must be edited in the map editor')
    require(len(new['actors'])==len(old['actors']) and all(row[:4]==old['actors'][i][:4] for i,row in enumerate(new['actors'])),'legacy actor order/type/position are read-only')
    sector_ids=map_references.index(geometry['sector'])
    def condition(row):
        result={}
        for key,value in zip(CONDITIONS,row):
            if value=='':continue
            if key=='activateSector':
                if value.startswith('id:'):
                    value=value[3:];require(value in sector_ids,'unknown activation sector')
                else:
                    require(value.startswith('index:'),'activation sector needs id: or index:');value=integer(value[6:],0,65535)
                    require(value==65535 or value<len(geometry['sector']),'activation sector outside map')
            elif key in ('afterKills','delayTicks'):value=integer(value,0,64 if key=='afterKills' else 36000)
            else:name(value)
            result[key]=value
        return result
    events=[]
    for i,row in enumerate(new['events']):
        require(row[0]==str(i),'event rows cannot be reordered or removed from the middle');name(row[1])
        if i<len(old['events']) and row==old['events'][i]:events.append(copy.deepcopy(cfg['events'][i]));continue
        value={'id':row[1]};bounds=row[2:6]
        require(all(v=='' for v in bounds) or all(v!='' for v in bounds),'enter all four region bounds or leave all blank')
        if bounds[0]!='':value['bounds']=[integer(v,-32000,32000) for v in bounds]
        for key,text in zip(('afterSwitches','afterEvents','anyEvents','delayTicks','movers'),row[6:]):
            if text!='':value[key]=integer(text,0,36000) if key=='delayTicks' else parse_list(text,key=='movers')
        events.append(value)
    require(len({e['id'] for e in events})==len(events),'duplicate event ID')
    groups={}
    for row in new['groups']:
        identity=name(row[0]);require(identity not in groups,'duplicate encounter name')
        value=condition(row[1:]);prior=cfg.get('encounters',{}).get(identity)
        groups[identity]=copy.deepcopy(prior) if prior is not None and row[1:]==conditions(prior) else value
    actors=copy.deepcopy(cfg.get('actors',[]))
    for i,row in enumerate(new['actors']):
        parsed=condition(row[4:])
        if row!=old['actors'][i]:
            for key in CONDITIONS:actors[i].pop(key,None)
            actors[i].update(parsed)
    for key,value,table in [('events',events,'events'),('encounters',groups,'groups'),('actors',actors,'actors')]:
        if new[table]!=old[table]:
            if value:cfg[key]=value
            else:cfg.pop(key,None)
    require(len(new['boss'])==1,'boss phase settings need exactly one row')
    phases=new['boss'][0];require(all(phases) or not any(phases),'select both boss phase groups or leave both blank')
    if phases!=old['boss'][0]:
        if any(phases):
            for value in phases:name(value)
            cfg['bossPhases']=list(phases)
        else:cfg.pop('bossPhases',None)
    names={e['id'] for e in events};switches={s['id'] for s in cfg.get('switches',[])}
    for value in [*groups.values(),*actors]:
        condition(conditions(value))
        require(not value.get('afterEvent') or value['afterEvent'] in names,'unresolved encounter/actor event')
        require(not value.get('afterSwitch') or value['afterSwitch'] in switches,'unresolved encounter/actor switch')
    if not cfg and 'gameplay' not in original:obj.pop('gameplay')
    updates={} if obj==original else {state['path']:tool.dump(obj)};bounded_updates(files,updates,tool);changed=dict(files,**updates)
    require(not m['overrides'],'maps with replacement overrides require a resolved local project before encounter editing')
    class LocalTool:
        def manifest(self,unused):return m
        def __getattr__(self,key):return getattr(tool,key)
    compiled=map_compiler._compile_map(FrozenPath(changed),obj['id'],LocalTool(),campaign=True)
    # Map compilation alone does not consume campaign music/sound bindings.
    audio_editor.validate(changed,m,obj,'map',tool)
    return updates,compiled,'Validated existing event graph, encounters, actor conditions and audio bindings.\nCompile the campaign/linked build for aggregate resources and native admission.'


def edit(source,request,tool,check=False):
    with Path(request).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    source=Path(source);before=source_files(source);updates,_,info=plan(before,state,tool)
    if check:return info
    require(source_files(source)==before,'mod changed during encounter validation; retry')
    if updates:
        source=source.resolve()
        if source.is_dir():tool.commit_files(source,{tool.safe_path(source,k):v for k,v in updates.items()})
        else:tool.write_source_zip(source,dict(before,**updates))
    return 'Saved event and encounter settings.\n'+info


