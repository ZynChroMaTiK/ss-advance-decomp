"""Bounded original-gameplay adapter for authored campaigns (SSAGAME1)."""
import struct
from png_profile import require, decode

# Original WOD definition slots. No executable code or ROM addresses in mods.
ENEMIES=set(range(5,17))
PICKUPS=set(range(26,45))-{30} | {46,47,48} | set(range(54,63))

def resolve_placements(obj,things,asset):
    """Keep actor positions in the editable map, encounter conditions in JSON."""
    import copy
    obj=copy.deepcopy(obj);cfg=obj.setdefault('gameplay',{})
    groups=cfg.pop('encounters',{})
    require(isinstance(groups,dict),'encounters must be a named object')
    for group,condition in groups.items():
        require(isinstance(group,str) and group and isinstance(condition,dict) and not set(condition)-{'activateSector','afterKills','delayTicks','afterSwitch','afterEvent'},'invalid encounter conditions')
    phases=cfg.get('bossPhases');members=[0,0]
    if phases is not None:
        require(isinstance(phases,list) and len(phases)==2 and all(isinstance(n,str) and 1<=len(n)<=64 and n in groups for n in phases) and phases[0]!=phases[1],
                'bossPhases needs two distinct existing encounter group names')
    for t in things:
        if t.get('type') not in (101,102):continue
        definition=asset(t['user_ssa_definition']);kind='enemy' if t['type']==101 else 'pickup'
        require(definition['format']=='ssa.'+kind,'placement definition kind mismatch')
        base=definition.get('baseType',0);require(base in (ENEMIES if kind=='enemy' else PICKUPS),'original actor binding required')
        fields=('sprite','animation','movement','behavior','attacks','rewards','dossier') if kind=='enemy' else ('sprite','inventoryEffect','eligibility','sound','message','events')
        require(not any(definition[k] for k in fields),'original actor adapters do not silently override custom behavior/art/effects')
        if kind=='enemy':require(definition['collision']=={'shape':'cylinder','radius':16,'height':48},'original enemies use their recovered body sizes')
        else:require(definition['amount']==1,'original pickups use their recovered amounts')
        require(t.get('height',0)==0 and t.get('user_ssa_elevation','floor_relative')=='floor_relative','gameplay actors are floor-relative')
        a=dict(type=base,x=t['x'],y=t['y'],angle=t.get('angle',0))
        if kind=='enemy':require(definition['health']==0,'original enemies use native health')
        group=t.get('user_ssa_group','')
        if group:
            require(group in groups,'unresolved encounter group');a.update(groups[group])
        if phases and group in phases:
            require(kind=='enemy' and base not in (14,15),'boss reinforcement groups contain only non-boss enemies')
            members[phases.index(group)]|=1<<len(cfg.get('actors',[]))
        cfg.setdefault('actors',[]).append(a)
    if phases is not None:
        actors=cfg.get('actors',[])
        require(isinstance(actors,list) and all(isinstance(a,dict) for a in actors),'actors must be objects')
        bosses=[i for i,a in enumerate(actors) if a.get('type') in (14,15)]
        require(len(bosses)==1 and all(members),'bossPhases needs one boss and two nonempty map-placed enemy groups')
        cfg['bossPhases']={'actor':bosses[0]+1,'members':members}
    return obj

def compile_gameplay(root,obj,asset,palette,cells,sectors,tool,lines=(),sides=(),textures=(),wide=False):
    from map_compiler import inside
    bound=32000 if wide else 8192
    cfg=obj.get('gameplay',{})
    require(isinstance(cfg,dict) and not set(cfg)-{'actors','loadout','exit','title','movers','switches','teleports','events','bossPhases'},'unknown gameplay field')
    # Definitions retain stable source IDs; only the private compiled copy uses
    # sector indices. Encounter placement expansion has already run here.
    import copy
    from map_references import index as identity_index
    cfg=copy.deepcopy(cfg)
    sector_ids=identity_index(sectors)
    for field,key in (('actors','activateSector'),('movers','sector'),('teleports','sector')):
        records=cfg.get(field,[])
        require(isinstance(records,list),'gameplay '+field+' must be an array')
        for record in records:
            require(isinstance(record,dict),'gameplay '+field+' needs object records')
            value=record.get(key)
            if isinstance(value,str):
                require(value and value in sector_ids,'unresolved/ambiguous sector reference: '+value)
                record[key]=sector_ids[value]
    if not cfg and not obj['sky'] and not obj['netricsa']:return b''
    def integer(value,lo,hi):
        require(type(value) is int and lo<=value<=hi,'gameplay integer outside bounds')
        return value
    def text(value,size):
        if size==2048 and isinstance(value,str):
            import textwrap
            value='\n'.join('\n'.join(textwrap.wrap(line,28,break_long_words=True,break_on_hyphens=False)) for line in value.split('\n'))
        require(isinstance(value,str) and len(value)<size and all(c=='\n' or 32<=ord(c)<=126 for c in value),'gameplay text must be bounded ASCII')
        return value.encode().ljust(size,b'\0')
    actors=cfg.get('actors',[])
    require(isinstance(actors,list) and len(actors)<=64,'at most 64 gameplay actors')
    switches=cfg.get('switches',[]);require(isinstance(switches,list) and len(switches)<=(16 if wide else 8),'too many switches')
    switch_names=[s.get('id') for s in switches if isinstance(s,dict)]
    require(len(switch_names)==len(switches) and all(isinstance(n,str) and n for n in switch_names) and len(set(switch_names))==len(switch_names),'unique named switches required')
    records=[];actor_switch=[];actor_events=[]
    for a in actors:
        require(isinstance(a,dict) and not set(a)-{'type','x','y','angle','activateSector','afterKills','delayTicks','health','afterSwitch','afterEvent'},'unknown actor/script field')
        actor_events.append(a.get('afterEvent',''))
        trigger_switch=a.get('afterSwitch','');require(isinstance(trigger_switch,str) and (not trigger_switch or trigger_switch in switch_names),'unresolved actor switch')
        actor_switch.append(switch_names.index(trigger_switch)+1 if trigger_switch else 0)
        kind=integer(a['type'],0,63);require(kind in ENEMIES|PICKUPS,'unsupported original actor type')
        x,y=integer(a['x'],-bound,bound),integer(a['y'],-bound,bound)
        matches=[i for i,p in cells if inside(p,(x,y),True)]
        require(len(matches)==1,'gameplay actor must be strictly inside one sector')
        heights={5:140,6:66,7:138,8:152,9:120,10:210,11:140,12:180,13:170,14:186,15:186,16:138}
        require(sectors[matches[0]].get('heightceiling',128)-sectors[matches[0]].get('heightfloor',0)>=heights.get(kind,64),'actor exceeds ceiling')
        trigger=integer(a.get('activateSector',65535),0,65535)
        require(trigger==65535 or trigger<len(sectors),'activation sector outside map')
        kills=integer(a.get('afterKills',0),0,64);delay=integer(a.get('delayTicks',0),0,36000)
        require(type(a.get('health',0)) is int and a.get('health',0)==0,'enemy health uses original stats; migrate this map')
        records.append(struct.pack('<hh6H',x,y,kind,round(integer(a.get('angle',0),0,359)*65536/360)&65535,trigger,kills,delay,0))
    load=cfg.get('loadout',{})
    require(isinstance(load,dict) and not set(load)-{'weapons','selected','health','armor','ammo'},'unknown loadout field')
    weapons=1;ammo=[1,1]+[0]*8;selected=1;health=100;armor=0
    if load:
        require(isinstance(load.get('weapons'),list),'loadout weapons must be a list')
        for w in load['weapons']:weapons|=1<<(integer(w,1,10)-1)
        selected=integer(load.get('selected',1),1,10);health=integer(load.get('health',100),1,200);armor=integer(load.get('armor',0),0,100)
        values=load.get('ammo',{})
        require(isinstance(values,dict),'loadout ammo must be a weapon-number object')
        for k,v in values.items():
            require(k in [str(i) for i in range(3,11)],'only finite-ammo weapons need ammo entries')
            ammo[int(k)-1]=integer(v,0,(1,1,100,300,300,25,10,3,10,10)[int(k)-1])
        require(weapons&(1<<(selected-1)) and ammo[selected-1]>0,'selected starting weapon must be owned and usable')
    exit_kind=cfg.get('exit','sector');require(exit_kind in ('sector','ankh'),'unknown exit mode')
    require(exit_kind!='ankh' or sum(a['type']==48 for a in actors)==1,'ankh exit requires exactly one ankh')
    net=asset(obj['netricsa']) if obj['netricsa'] else {}
    if net:require(not any(net[k] for k in ('illustrations','objectives','statistics')),'NETRICSA supports tactical/strategic text, not draft extra fields')
    title=cfg.get('title',net.get('title',obj.get('editor',{}).get('title','Custom level')))
    sky=b''
    if obj['sky']:
        s=asset(obj['sky']);require(s['angularCoverage']==360 and not s['verticalOffset'] and not s['scrollTicks'],'sky requires a stationary full panorama')
        im=decode(tool.safe_path(root,s['image']).read_bytes(),palette)
        require((im['width'],im['height'])==(640,120) and not im['masked'],'sky must be opaque 640x120 indexed PNG')
        sky=bytes(im['pixels'])
    movers=cfg.get('movers',[]);require(isinstance(movers,list) and len(movers)<=(25 if wide else 16 if obj.get('spatialProfile')=='sector-tree' else 8),'too many movers')
    extended_movers=len(movers)>16
    motion=bytearray();seen=set()
    for mover in movers:
        require(isinstance(mover,dict) and not set(mover)-{'sector','kind','lower','upper','speed','waitTicks','radius'},'unknown mover field')
        sector=integer(mover['sector'],0,len(sectors)-1);require(sector not in seen,'duplicate mover sector');seen.add(sector)
        kind=mover['kind'];require(kind in ('door','lift'),'unknown mover kind')
        floor=sectors[sector].get('heightfloor',0);ceiling=sectors[sector].get('heightceiling',128)
        lower=integer(mover.get('lower',floor),-1024,1024);upper=integer(mover.get('upper',floor+224),-1024,2048)
        require(lower==floor and lower<upper and (kind!='door' or (upper>=floor+224 if wide else upper==floor+224)),'invalid mover limits')
        require(kind!='door' or upper<=ceiling,'door upper stop exceeds ceiling')
        require(ceiling-floor>=224 if kind=='door' else ceiling-upper>=192,'mover lacks headroom')
        poly=next(p for i,p in cells if i==sector);x=sum(p[0] for p in poly)//len(poly);y=sum(p[1] for p in poly)//len(poly)
        require(not any(inside(poly,(a['x'],a['y']),True) for a in actors),'actors must start outside movers')
        motion+=struct.pack('<5H4hH',sector,kind=='lift',integer(mover.get('speed',2),1,4),integer(mover.get('waitTicks',180),30,1800),integer(mover.get('radius',512),128,2048),lower,upper,x,y,0)
    from event_compiler import compile_events
    event_data,event_switches=compile_events(cfg.get('events',[]),switch_names,movers,actor_events,bound)
    controls=bytearray();switch_lines=set()
    for s in switches:
        require(not set(s)-{'id','line','onTexture','movers'},'unknown switch field')
        line=s.get('line');line_ids=identity_index(lines)
        matches=[line_ids[line]] if isinstance(line,str) and line in line_ids else [] if isinstance(line,str) else [integer(line,0,len(lines)-1)]
        require(len(matches)==1,'switch line must resolve exactly once');line=matches[0];l=lines[line]
        require(line not in switch_lines,'switches need unique walls');switch_lines.add(line)
        side=sides[l['sidefront']];sector=side['sector'];slot='texturemiddle'
        if l.get('sideback',-1)>=0:
            back=sides[l['sideback']]['sector']
            require(wide and not l.get('blocking',False) and not l.get('dontpegbottom',False) and
                    side.get('texturemiddle','-')=='-' and side.get('texturetop','-')=='-' and
                    sectors[back]['heightfloor']-sectors[sector]['heightfloor']>=64 and
                    sectors[back]['heightceiling']==sectors[sector]['heightceiling'] and back not in seen,
                    'raised switches need a stationary solid lower wall')
            slot='texturebottom'
        off=side.get(slot,'-').upper();on=s.get('onTexture','').upper()
        require(on in textures and off in textures and on!=off,'switch requires distinct loaded off/on textures')
        require(sector not in seen,'switch cannot be mounted in a moving sector')
        targets=s.get('movers',[]);require(isinstance(targets,list) and all(type(t) is int for t in targets) and len(set(targets))==len(targets),'unique mover targets required')
        mask=0
        for target in targets:mask|=1<<integer(target,0,len(movers)-1)
        require(mask or switch_names.index(s['id'])+1 in actor_switch or event_switches&(1<<switch_names.index(s['id'])),'switch must trigger a mover or encounter')
        controls+=struct.pack('<4HI',line,textures.index(off),textures.index(on),0,mask) if extended_movers else struct.pack('<4H',line,textures.index(off),textures.index(on),mask)
    if switches:controls=(b'SSASWCH2' if extended_movers else b'SSASWCH1')+struct.pack('<HH',len(switches),0)+controls+struct.pack('<64H',*(actor_switch+[0]*(64-len(actors))))
    teleports=cfg.get('teleports',[]);require(isinstance(teleports,list) and len(teleports)<=16,'at most 16 teleports')
    transport=bytearray();origins=set()
    for t in teleports:
        require(isinstance(t,dict) and set(t)=={'sector','x','y','angle'},'invalid teleport fields')
        sector=integer(t['sector'],0,len(sectors)-1);require(sector not in origins,'duplicate teleport source');origins.add(sector)
        x,y=integer(t['x'],-bound,bound),integer(t['y'],-bound,bound)
        matches=[i for i,p in cells if inside(p,(x,y),True)]
        require(len(matches)==1 and matches[0]!=sector and matches[0] not in seen,'teleport destination must be inside a different stationary sector')
        dest=sectors[matches[0]];require(dest.get('heightceiling',128)-dest.get('heightfloor',0)>=192 and dest.get('user_ssa_surface','solid')=='solid','teleport destination needs dry headroom')
        transport+=struct.pack('<HhhH',sector,x,y,round((90-integer(t['angle'],0,359))*65536/360)&65535)
    if teleports:transport=b'SSATELE1'+struct.pack('<HH',len(teleports),0)+transport
    boss=b''
    if 'bossPhases' in cfg:
        binding=cfg['bossPhases'];require(isinstance(binding,dict) and set(binding)=={'actor','members'},'unresolved boss phase binding')
        index=integer(binding['actor'],1,len(actors));members=binding['members']
        require(isinstance(members,list) and len(members)==2 and all(type(v) is int and 0<v<(1<<len(actors)) for v in members) and not members[0]&members[1],'invalid boss phase membership')
        require(actors[index-1]['type'] in (14,15) and sum(a['type'] in (14,15) for a in actors)==1,'boss phase binding needs exactly one boss')
        require(all(a['type'] in ENEMIES-{14,15} for i,a in enumerate(actors) if (members[0]|members[1])&(1<<i)),'boss phase members must be non-boss enemies')
        boss=b'SSABOSS1'+struct.pack('<HHQQ',index,0,*members)
    flags=bool(sky)|bool(load)<<1|(exit_kind=='ankh')<<2|bool(movers)<<3|bool(switches)<<4|bool(teleports)<<5|bool(event_data)<<6|bool(boss)<<7
    if movers:motion=(b'SSAMOVE2' if extended_movers else b'SSAMOVE1')+struct.pack('<HH',len(movers),0)+motion
    return (b'SSAGAME1'+struct.pack('<8H',len(actors),flags,weapons,selected,health,armor,0,0)+struct.pack('<10H',*ammo)
            +text(title,64)+text(net.get('tactical',''),2048)+text(net.get('strategic',''),2048)+b''.join(records)+sky+motion+controls+transport+event_data+boss)
