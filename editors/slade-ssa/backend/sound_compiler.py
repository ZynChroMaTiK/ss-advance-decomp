"""Bounded PCM effects and fixed-position ambience; no sound zones or scripts."""
import struct
from png_profile import require
RATES={8000,11025,16000,22050,24000,32000,44100,48000}
MAX_BANK=32*1024*1024

def wave(data):
    from asset_cache import wave_result
    return wave_result(data,lambda:_wave(data))

def _wave(data):
    require(44<=len(data)<=2*1024*1024+4096 and data[:4]==b'RIFF' and data[8:12]==b'WAVE' and struct.unpack_from('<I',data,4)[0]==len(data)-8,'invalid bounded RIFF WAVE')
    at=12;fmt=None;pcm=None
    while at<len(data):
        require(at+8<=len(data),'truncated WAV chunk');tag=data[at:at+4];n=struct.unpack_from('<I',data,at+4)[0];at+=8
        require(n<=len(data)-at and at+n+(n&1)<=len(data),'truncated WAV data/padding')
        if tag==b'fmt ':
            require(fmt is None and n==16,'WAV requires one PCM fmt chunk of 16 bytes');fmt=struct.unpack_from('<HHIIHH',data,at)
        elif tag==b'data':require(pcm is None,'duplicate WAV data');pcm=data[at:at+n]
        else:require(tag in (b'JUNK',b'LIST') and n<=2048,'unsupported WAV chunk')
        if n&1:require(data[at+n]==0,'nonzero WAV padding')
        at+=n+(n&1)
    require(fmt is not None and pcm is not None,'missing WAV fmt/data')
    codec,channels,rate,byte_rate,align,bits=fmt
    require(codec==1 and channels in (1,2) and bits==16 and rate in RATES and align==channels*2 and byte_rate==rate*align,'WAV must be supported signed 16-bit PCM')
    require(0<len(pcm)<=2*1024*1024 and len(pcm)%align==0 and len(pcm)//align<=rate*10,'WAV must contain at most 10 seconds / 2 MiB')
    return pcm,rate,channels

def validate_mapping(m):
    sounds=m.get('sounds',{})
    require(isinstance(sounds,dict) and len(sounds)<=110,'sounds must be an original sound target mapping')
    for key,value in sounds.items():
        require(key in {f'sound/{i:03}' for i in range(110)} and isinstance(value,str) and value in m.get('assets',{}),'invalid original sound target/reference')

def sample(root,obj,tool,original=False):
    tool.validate_shape(obj,tool.schema('sound'));require(obj['format']=='ssa.sound','select a sound definition')
    require(obj['sample'].lower().endswith('.wav'),'sound payload must use .wav')
    tool.check_payload_paths(root,obj);pcm,rate,channels=wave(tool.safe_path(root,obj['sample']).read_bytes())
    require(0<=obj['gain']<=4 and 0<=obj['priority']<=255 and 1<=obj['voiceLimit']<=32,'sound gain/priority/voice limit out of range')
    require(channels==1 or obj['spatial']=='none','positioned sounds must be mono')
    require(not original or (channels==1 and obj['spatial']=='mono' and not obj['loop']),'original replacements require mono nonlooping definitions; original source commands control loops')
    flags=(channels==2) | (int(obj['loop'])<<1) | (int(obj['spatial']=='none')<<2)
    return pcm,rate,len(pcm)//(channels*2),round(obj['gain']*65536),flags,obj['priority'],obj['voiceLimit']

def bank(records):
    require(records and len(records)<=110,'empty/oversized sound bank')
    blob=bytearray(b'SSASFX01'+struct.pack('<II',len(records),0)+bytes(32*len(records)))
    for i,(key,s) in enumerate(sorted(records.items())):
        pcm,rate,frames,gain,flags,priority,voices=s
        require(len(blob)+len(pcm)<=MAX_BANK,'sound bank exceeds 32 MiB')
        struct.pack_into('<7I2H',blob,16+32*i,key,len(blob),len(pcm),rate,frames,gain,flags,priority,voices);blob+=pcm
    return bytes(blob)

def original(root,tool):
    from loading_progress import report as loading_status
    loading_status('Preparing sounds')
    m=tool.manifest(root);validate_mapping(m)
    records={};sounds=m.get('sounds',{})
    for number,(key,value) in enumerate(sounds.items()):
        loading_status('Preparing sounds',number,len(sounds))
        records[int(key[6:])]=sample(root,tool.read_json(tool.safe_path(root,m['assets'][value])),tool,True)
    loading_status('Preparing sounds',len(sounds),len(sounds))
    return bank(records)

def campaign(root,maps,asset,tool):
    ids=[];records={};cues=[];emitters=[]
    def sound(identity):
        if identity not in ids:
            require(len(ids)<64,'at most 64 custom sounds per campaign');records[len(ids)]=sample(root,asset(identity),tool);ids.append(identity)
        return ids.index(identity)
    for index,identity in enumerate(maps):
        obj=asset(identity);events=[e['id'] for e in obj.get('gameplay',{}).get('events',[])]
        for name,value in obj.get('soundEvents',{}).items():
            require(name in events,'unknown sound event');slot=sound(value);require(not records[slot][4]&2,'event sound must be a one-shot')
            cues.append((index,events.index(name),slot))
        items=obj.get('ambientEmitters',[]);require(len(items)<=16,'at most 16 ambient emitters per map')
        if items:
            from map_source import parse,read_source
            from map_compiler import topology,inside
            source=parse(read_source(tool.safe_path(root,obj['sourceMap']).read_bytes()));_,cells=topology(source,obj.get('spatialProfile')=='sector-tree')
        for item in items:
            require(isinstance(item,dict) and set(item)<={'emitter','x','y','z','afterEvent','stopEvent'} and {'emitter','x','y','z'}<=set(item),'invalid ambient placement')
            emitter=asset(item['emitter']);tool.validate_shape(emitter,tool.schema('emitter'))
            require(emitter['format']=='ssa.emitter' and emitter['activation'] in ('level-start','event'),'unsupported emitter activation')
            slot=sound(emitter['sound']);require(not records[slot][4]&5 and emitter['loop']==bool(records[slot][4]&2),'emitters need mono positional sound with matching loop policy')
            xyz=[item[k] for k in ('x','y','z')];radius=emitter['radius']
            require(all(type(v)is int and -32000<=v<=32000 for v in xyz) and type(radius)is int and 1<=radius<=32000,'invalid emitter coordinates/radius')
            matches=[sector for sector,points in cells if inside(points,xyz[:2],True)]
            require(len(matches)==1,'emitter must be strictly inside one map cell');sector=source['sector'][matches[0]]
            require(sector.get('heightfloor',0)<=xyz[2]<sector.get('heightceiling',128),'emitter height must be inside the cell')
            start=item.get('afterEvent');stop=item.get('stopEvent')
            require((start is None if emitter['activation']=='level-start' else start in events) and (stop is None or stop in events),'invalid emitter event binding')
            emitters.append((index,slot,*xyz,radius,65535 if start is None else events.index(start),65535 if stop is None else events.index(stop),int(emitter['loop'])))
    if not records:return None
    blob=bytearray(b'SSASND01'+struct.pack('<4H',len(maps),len(cues),len(emitters),0))
    for record in sorted(cues):blob+=struct.pack('<4H',*record,0)
    for record in emitters:blob+=struct.pack('<2H3h5HI',*record,0,0)
    return bytes(blob)+bank(records)
