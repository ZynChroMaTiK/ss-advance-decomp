"""Music bindings to existing bounded map events; no additional gameplay actions."""
import struct
from png_profile import require
from xm_profile import validate as validate_xm

def compile_bank(root,maps,asset,tool):
    tracks=[];ids=[];initial=[];bindings=[]
    def track(identity):
        if not identity:return 65535
        if identity in ids:return ids.index(identity)
        require(len(ids)<64,'event music supports at most 64 unique campaign tracks')
        obj=asset(identity)
        require(obj['format']=='ssa.music' and obj['playbackProfile']=='ft2-v1' and not obj['cues'],'event music needs ft2-v1 music without cues')
        data=tool.safe_path(root,obj['module']).read_bytes();validate_xm(data)
        require(len(data)<=8*1024*1024 and 0<=obj['gain']<=4,'event XM size/gain exceeds limit')
        ids.append(identity);tracks.append((data,round(obj['gain']*65536),int(obj['loop']=='repeat')));return len(ids)-1
    for index,identity in enumerate(maps):
        obj=asset(identity);initial.append(track(obj['music'].get('level','')))
        events=obj.get('gameplay',{}).get('events',[]);names=[e['id'] for e in events]
        cues=obj.get('musicEvents',{})
        require(isinstance(cues,dict) and len(cues)<=64 and all(name in names for name in cues),'musicEvents must name existing gameplay events')
        for event,name in enumerate(names):
            if name in cues:bindings.append((index,event,track(cues[name])))
    require(bindings,'event music needs at least one binding')
    header=16+4*len(maps)+8*len(bindings)+16*len(tracks)
    require(header+sum(len(t[0]) for t in tracks)<=64*1024*1024,'event music exceeds 64 MiB')
    blob=bytearray(b'SSAXM002'+struct.pack('<4H',len(maps),len(tracks),len(bindings),0))
    for slot in initial:blob+=struct.pack('<HH',slot,0)
    for map_index,event,slot in bindings:blob+=struct.pack('<4H',map_index,event,slot,0)
    at=len(blob);blob+=bytes(16*len(tracks))
    for i,(data,gain,repeat) in enumerate(tracks):
        struct.pack_into('<IIII',blob,at+16*i,len(blob),len(data),gain,repeat);blob+=data
    return bytes(blob)
