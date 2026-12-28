"""Offline conversion of Doom's MUS scores into self-contained FT2 music."""
import hashlib
import struct
from pathlib import Path
import json
import math
import subprocess
import tempfile

CONTROLLERS=(0,32,1,7,10,11,91,93,64,67,120,123,126,127,121)


def mus_events(data):
    """Return timestamped MIDI-equivalent events at the original 140 Hz clock.

    Format reference: Chocolate Doom src/mus2mid.c. No source score is executed.
    """
    if len(data)<16 or data[:4]!=b'MUS\x1a':raise ValueError('Expected MUS score')
    length,start,primary,secondary,count,reserved=struct.unpack_from('<6H',data,4)
    if primary>15 or secondary>15 or reserved or start<16+2*count or start+length>len(data):raise ValueError('Invalid MUS header')
    at=start;end=start+length;tick=0;velocity=[127]*16;events=[]
    def byte():
        nonlocal at
        if at>=end:raise ValueError('Truncated MUS event')
        value=data[at];at+=1;return value
    while at<end:
        descriptor=byte();channel=descriptor&15;kind=(descriptor>>4)&7
        if kind==6:return events,tick
        if kind==0:events.append((tick,0,channel,byte()&127,0))
        elif kind==1:
            key=byte()
            if key&128:velocity[channel]=min(127,byte())
            events.append((tick,1,channel,key&127,velocity[channel]))
        elif kind==2:events.append((tick,2,channel,byte()*64,0))
        elif kind in (3,4):
            controller=byte()
            if controller>=len(CONTROLLERS) or kind==3 and controller<10:raise ValueError('Invalid MUS controller')
            value=min(127,byte()) if kind==4 else (primary+1 if controller==12 else 0)
            events.append((tick,3 if controller else 4,channel,CONTROLLERS[controller],value))
        else:raise ValueError('Unsupported MUS event')
        if descriptor&128:
            delta=0
            for i in range(5):
                value=byte();delta=delta*128+(value&127)
                if not value&128:break
            else:raise ValueError('Unbounded MUS time')
            tick+=delta
            if tick>140*900:raise ValueError('MUS exceeds fifteen minutes')
    raise ValueError('Missing MUS score end')


def xm_phrases(pcm,rate,note,title):
    """Stereo phrases retain the score's controllers and polyphony exactly.

    Standard XM has mono samples: left/right occupy separate hard-panned voices.
    Eight-bit delta PCM keeps the complete episode within native package limits.
    Instrument phrase boundaries carry lookahead samples for interpolation.
    """
    import numpy as np
    frames=len(pcm);rows=math.ceil(frames/rate*50);patterns=math.ceil(rows/256)
    if not 1<=patterns<=128:raise ValueError('Score exceeds phrase instrument limit')
    peak=float(np.max(np.abs(pcm)));rms=float(np.sqrt(np.mean(pcm.astype(np.float64)**2)))
    if not peak:raise ValueError('Silent synthesized score')
    gain=min(.85/peak,.18/max(rms,1e-9))
    rng=np.random.default_rng(0x535341)
    scaled=pcm.astype(np.float64)*gain*127
    noise=(rng.random(pcm.shape)-rng.random(pcm.shape))*.5
    quantized=np.clip(np.rint(scaled+np.where(np.abs(scaled)>.25,noise,0)),-127,127).astype(np.int8)
    out=bytearray(336);out[:17]=b'Extended Module: ';out[17:37]=title.encode('ascii')[:20].ljust(20,b' ')
    out[37]=26;out[38:58]=b'SSA MUS phrases'.ljust(20,b' ')
    struct.pack_into('<HI8H',out,58,0x104,276,patterns,0,2,patterns,patterns,1,1,125)
    out[80:80+patterns]=bytes(range(patterns))
    for i in range(patterns):
        count=min(256,rows-i*256);cells=bytearray()
        for row in range(count):
            for channel in range(2):
                if row==0:cells+=bytes((0x83,note+12*channel,i+1))
                else:cells.append(0x80)
        out+=struct.pack('<IBHH',9,0,count,len(cells))+cells
    for i in range(patterns):
        start=round(i*256*rate/50);end=min(frames,round(min(rows,(i+1)*256)*rate/50)+32)
        part=quantized[start:end]
        # Last phrase is padded to the exact final XM row, avoiding stale voices.
        expected=round((min(rows,(i+1)*256)-i*256)*rate/50)
        if len(part)<expected:part=np.pad(part,((0,expected-len(part)),(0,0)))
        h=bytearray(263);struct.pack_into('<I',h,0,263);h[4:26]=f'Phrase {i+1:02} stereo'.encode().ljust(22,b' ')
        struct.pack_into('<HI',h,27,2,40);h[33+note+12-1]=1
        out+=h
        for channel in range(2):
            sample=bytearray(40);struct.pack_into('<III',sample,0,len(part),0,0)
            sample[12]=64;sample[15]=255*channel;struct.pack_into('<b',sample,16,-12*channel)
            sample[18:40]=(b'Right' if channel else b'Left').ljust(22,b' ');out+=sample
        for channel in range(2):
            values=part[:,channel].astype(np.int16)
            out+=np.diff(values,prepend=0).astype(np.int8).tobytes()
    if len(out)>8*1024*1024:raise ValueError('XM exceeds native 8 MiB limit')
    return bytes(out),dict(rate=rate,bits=8,channels=2,phrases=patterns,seconds=frames/rate,
                          xm_seconds=rows/50,render_peak=peak,render_rms=rms,normalization=gain)


def convert(wad,soundfont,renderer,output):
    """Build/cache only local offline assets; playback has no synthesizer dependency."""
    import numpy as np
    from xm_profile import validate
    soundfont=Path(soundfont);renderer=Path(renderer);output=Path(output);output.mkdir(parents=True,exist_ok=True)
    bank_hash=hashlib.sha256(soundfont.read_bytes()).hexdigest()
    tool_hash=hashlib.sha256(renderer.read_bytes()+Path(__file__).read_bytes()).hexdigest()
    records=[]
    for number in range(1,10):
        lump=f'D_E1M{number}';score=wad.lumps[lump];events,ticks=mus_events(score)
        # C5=16726 Hz; G4=12530 Hz for the 4:32 E1M3 score's 8MiB ceiling.
        rate,note=(16726,61) if ticks/140*33452+100000<8*1024*1024 else (12530,56)
        identity=hashlib.sha256(score+bank_hash.encode()+tool_hash.encode()).hexdigest()
        path=output/f'e1m{number}.xm';receipt=output/f'e1m{number}.json'
        cached=json.loads(receipt.read_text()) if receipt.exists() else {}
        if cached.get('identity')==identity and path.exists() and hashlib.sha256(path.read_bytes()).hexdigest()==cached.get('sha256'):
            records.append(cached);continue
        with tempfile.TemporaryDirectory(prefix='render-',dir=output) as temp:
            temp=Path(temp);event_path=temp/'events.bin';raw=temp/'audio.f32'
            event_path.write_bytes(b'SSAMUS01'+struct.pack('<III',rate,ticks,len(events))+b''.join(struct.pack('<I4H',*e) for e in events))
            result=subprocess.run([str(renderer),str(soundfont),str(event_path),str(raw)],capture_output=True,text=True,timeout=120)
            if result.returncode:raise ValueError(result.stdout+result.stderr)
            pcm=np.fromfile(raw,dtype='<f4').reshape(-1,2)
            data,stats=xm_phrases(pcm,rate,note,f'Doom E1M{number}')
        validate(data);path.write_bytes(data)
        record=dict(map=f'E1M{number}',lump=lump,mus_sha256=hashlib.sha256(score).hexdigest(),
                    sha256=hashlib.sha256(data).hexdigest(),identity=identity,soundfont_sha256=bank_hash,
                    events=len(events),notes=sum(e[1]==1 for e in events),mus_ticks=ticks,bytes=len(data),**stats)
        receipt.write_text(json.dumps(record,indent=2)+'\n');records.append(record)
        print(f'Music {lump}: {ticks/140:.2f}s, {len(data)} bytes',flush=True)
    (output/'sources.json').write_text(json.dumps(records,indent=2)+'\n')
    return records


def attach(root,tracks,tool):
    """Update only music bindings/credits in an existing editable mod folder."""
    from catalog import definition
    root=Path(root);tracks=Path(tracks);manifest=tool.manifest(root)
    records=json.loads((tracks/'sources.json').read_text())
    if manifest['id']!='doom-shareware' or len(records)!=9:raise ValueError('Expected nine Doom shareware tracks')
    for number,record in enumerate(records,1):
        label=f'e1m{number}';module=f'music/{label}.xm';identity=f'doom-shareware:music/{label}'
        data=(tracks/(label+'.xm')).read_bytes()
        if record['map']!=label.upper() or hashlib.sha256(data).hexdigest()!=record['sha256']:raise ValueError('Music receipt mismatch')
        path=f'definitions/music/{label}.music.json';obj=definition('music','doom-shareware',label)
        obj.update(module=module,gain=1.0,loop='repeat')
        tool.write_atomic(root/module,data);tool.write_atomic(root/path,tool.dump(obj));manifest['assets'][identity]=path
        map_path=tool.safe_path(root,manifest['assets'][f'doom-shareware:map/{label}'])
        obj=tool.read_json(map_path);obj['music']={'level':identity};tool.write_atomic(map_path,tool.dump(obj))
    manifest['release']='0.1.1';tool.save_manifest(root,manifest)
    tool.write_atomic(root/'music/sources.json',tool.dump(records))
    tool.write_atomic(root/'music/README.txt',b'''Doom shareware episode music
Original compositions: Robert Prince; original game assets: id Software.
Sources: D_E1M1 through D_E1M9 in the pinned Doom 1.9 shareware WAD.
The mapping follows the map ID, including E1M9 in the fourth campaign slot.

Self-contained XM 1.04 stereo phrase conversion using the local SC-55.sf2 bank
and the repository's MIT TinySoundFont synthesizer. Exact source MUS event
times, notes, velocities, panning, pitch bends and volume automation are rendered
offline. Mod-wheel vibrato uses a 5 Hz, up-to-half-semitone approximation;
SoundFont reverb and chorus are not synthesized. This is a GM rendition, not
an emulation of Doom's OPL hardware.

The XM instruments contain consecutive sampled stereo phrases, not individually
editable note patterns. Two hard-panned mono voices preserve stereo. Dithered
8-bit PCM at 16726 Hz (12530 Hz for the long E1M3 track) fits the unchanged
8 MiB-per-module and 64 MiB campaign bounds. Original timing is preserved to
the final 20 ms tracker row. No runtime SoundFont, MIDI driver or WAD is needed
for these music files. The user's original SSA ROM remains required by the game.

Scores, artwork and instrument-bank rights remain with their respective owners.
This locally generated pack is not published by the conversion tool.
''')
    report_path=root/'PORT-REPORT.json';report=tool.read_json(report_path)
    report['music']={'format':'XM 1.04','tracks':records,'arrangement':'sampled stereo phrases','runtime_soundfont_required':False}
    tool.write_atomic(report_path,tool.dump(report))
    readme=root/'README.md';body=readme.read_text()
    if '## Original Doom music' not in body:
        body+='''
## Original Doom music

All nine levels use their original D_E1M1..D_E1M9 scores as looping, self-contained
XM tracks. Military Base retains E1M9 music in its reordered campaign slot.
Custom campaign music plays independently of the original campaign's music-style
setting; the Music volume slider still applies. No SoundFont is needed to play.
See music/README.txt and music/sources.json for conversion details and credits.
The XM uses sampled stereo phrases rather than individual editable note patterns.
'''
        tool.write_atomic(readme,body.encode())


def main():
    import argparse
    import sys
    here=Path(__file__).resolve().parent;root=here.parents[3]
    sys.path[:0]=[str(root/'editors/slade-ssa/backend'),str(root/'build/doom-shareware/python')]
    import ssa_tool as tool
    from wad import Wad
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--wad',type=Path,required=True);parser.add_argument('--pack',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--soundfont',type=Path,default=root/'soundfonts/SC-55.sf2')
    parser.add_argument('--renderer',type=Path,default=root/'build/native-windows/Release/ssa_doom_music_render.exe')
    args=parser.parse_args()
    if args.output.exists():raise ValueError('Choose a new output; preserve the installed mod until validation')
    tracks=root/'build/doom-shareware/music';convert(Wad(args.wad),args.soundfont,args.renderer,tracks)
    with tempfile.TemporaryDirectory(prefix='doom-music-',dir=root/'build') as temp:
        source=Path(temp)/'mod';tool.unpack(args.pack,source);attach(source,tracks,tool)
        tool.pack(source,args.output)
    print(args.output)


if __name__=='__main__':main()
