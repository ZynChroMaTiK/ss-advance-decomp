"""Bounded coverage-guided decoder smoke campaign (Linux/WSL + GCC).

All generated inputs stay in build/mod-fuzz. No ROM or installed pack is needed.
This is a reproducible starting corpus/campaign, not a security certification.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import io
import json
import os
from pathlib import Path
import random
import re
import select
import struct
import subprocess
import sys
import tempfile
import time
import zipfile
import zlib

ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool
import map_source, map_compiler, room_compiler, png_profile, bounded_zip
from map_fixtures import corridor,split_layout,text

def seeds(work):
    """Generate public authoring fixtures; never copy original game assets."""
    result=[]
    with tempfile.TemporaryDirectory(prefix='source-',dir=work) as temp:
        root=Path(temp)/'source';tool.init(root,'fuzz');tool.new_map(root,'first')
        result.append(('room',tool.zip_bytes(room_compiler.compile_room(root,'fuzz:map/first',tool))))
        for name,layout in [('corridor',corridor()),('split',split_layout())]:
            (root/'maps/first.udmf').write_bytes(map_source.encode_source(text(layout)))
            result.append((name,tool.zip_bytes(map_compiler.compile_map(root,'fuzz:map/first',tool))))
        definition=root/'definitions/map/first.map.json';obj=tool.read_json(definition)
        obj['gameplay']={'loadout':{'weapons':[1]}};tool.write_atomic(definition,tool.dump(obj))
        layout=corridor();layout['sector'][1].update(user_ssa_surface='water',texturefloor='SSA009')
        layout['sector'][2].update(user_ssa_surface='lava',texturefloor='SSA010')
        (root/'maps/first.udmf').write_bytes(map_source.encode_source(text(layout)))
        result.append(('architecture',tool.zip_bytes(map_compiler.compile_map(root,'fuzz:map/first',tool,campaign=True))))
        from fence_fixtures import populate
        fence=Path(temp)/'fences';tool.init(fence,'fuzzfence');tool.new_map(fence,'first');populate(fence,tool,objects=True)
        result.append(('masked-sprites',tool.zip_bytes(map_compiler.compile_map(fence,'fuzzfence:map/first',tool))))
    # Small, legal XM with one instrument/sample, no copyrighted music.
    import runpy
    xm=runpy.run_path(str(ROOT/'editors/slade-ssa/examples/modding-showcase/create.py'))['music']()
    palette=[i | i<<5 | i<<10 for i in range(32)]*8
    png=png_profile.encode(16,16,bytes(range(256)),palette,True)
    return result,xm,png

def build(work):
    native=['src/room_preview.c','src/map_assets.c','src/texture_assets.c','src/geometry.c','src/audio/xm.c']
    native+=['third_party/libxmp/'+p for p in re.findall(r'src/lite/[\w-]+\.c',(ROOT/'third_party/libxmp/CMakeLists.txt').read_text())]
    flags=['gcc','-std=c11','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all',
           '-fno-omit-frame-pointer','-fno-pie','-ffunction-sections','-fdata-sections',
           '-I'+str(ROOT/'include'),'-I'+str(ROOT/'third_party/libxmp/include'),
           '-DLIBXMP_STATIC','-DLIBXMP_CORE_PLAYER','-DLIBXMP_CORE_DISABLE_IT']
    sources=native+['tests/fuzz_mod_decoders.c']
    dependencies={ROOT/p for p in sources}
    dependencies.update((ROOT/'include').rglob('*.h'))
    dependencies.update((ROOT/'src').glob('*.h'));dependencies.update((ROOT/'src').glob('*.inc'))
    for extension in ('*.h','*.c'):dependencies.update((ROOT/'third_party/libxmp').rglob(extension))
    compiler=subprocess.check_output(['gcc','--version'],text=True)
    signature=hashlib.sha256(json.dumps([flags,compiler,[(str(p.relative_to(ROOT)),hashlib.sha256(p.read_bytes()).hexdigest()) for p in sorted(dependencies)]],sort_keys=True).encode()).hexdigest()
    exe=work/'decoders';stamp=work/'build-signature.json'
    if exe.exists() and stamp.exists():
        saved=json.loads(stamp.read_text())
        if saved=={'inputs':signature,'binary':hashlib.sha256(exe.read_bytes()).hexdigest()}:return exe,native
    objects=[];log=work/'build.log'
    with log.open('w') as output:
        objects=[str(work/f'object-{index}.o') for index in range(len(sources))]
        def compile_one(pair):
            index,source=pair
            cmd=flags+(['-fsanitize-coverage=trace-pc'] if index<len(native) else [])
            return subprocess.run(cmd+['-c',str(ROOT/source),'-o',objects[index]],capture_output=True,text=True)
        with ThreadPoolExecutor(max_workers=4) as pool:
            for result in pool.map(compile_one,enumerate(sources)):
                output.write(result.stdout+result.stderr);result.check_returncode()
        subprocess.run(['gcc','-fsanitize=address,undefined','-no-pie','-Wl,--gc-sections',*objects,'-lm','-o',str(exe)],stdout=output,stderr=output,check=True)
    stamp.write_text(json.dumps({'inputs':signature,'binary':hashlib.sha256(exe.read_bytes()).hexdigest()})+'\n')
    return exe,native

class Native:
    def __init__(self,exe,work):
        self.log=(work/'sanitizer.log').open('wb');self.work=work
        env=dict(os.environ,ASAN_OPTIONS='detect_leaks=1:halt_on_error=1:allocator_may_return_null=1:hard_rss_limit_mb=512',
                 UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1')
        self.p=subprocess.Popen([str(exe)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=self.log,env=env,bufsize=0)
    def run(self,kind,data):
        # Persist the exact reproducer before entering native code.
        (self.work/'last-input.bin').write_bytes(data)
        (self.work/'last-kind.txt').write_text(str(kind)+'\n')
        payload=struct.pack('<II',kind,len(data))+data
        # poll handles partial writes and a decoder that hangs or exits early.
        sent=0;result=bytearray();deadline=time.monotonic()+10
        while len(result)<8196:
            remaining=deadline-time.monotonic()
            if remaining<=0:raise RuntimeError('native decoder exceeded 10-second case budget')
            readable,writable,_=select.select([self.p.stdout],[self.p.stdin] if sent<len(payload) else [],[],remaining)
            if writable:
                count=os.write(self.p.stdin.fileno(),payload[sent:sent+4096]);sent+=count
            if readable:
                block=os.read(self.p.stdout.fileno(),8196-len(result))
                if not block:raise RuntimeError('native decoder exited; inspect sanitizer.log and last-input.bin')
                result.extend(block)
        return bool(struct.unpack_from('<I',result)[0]),bytes(result[4:])
    def close(self):
        self.p.stdin.close()
        try:code=self.p.wait(timeout=10)
        except subprocess.TimeoutExpired:self.p.kill();self.p.wait();raise RuntimeError('decoder shutdown timeout')
        finally:self.log.close()
        if code:raise RuntimeError(f'decoder exited with status {code}')
    def abort(self):
        self.p.kill();self.p.wait();self.log.close()

def mutate(data,rng):
    out=bytearray(data);op=rng.randrange(5)
    if not out:return bytes([rng.randrange(256)])
    at=rng.randrange(len(out))
    if op==0:out[at]^=1<<rng.randrange(8)
    elif op==1:
        values=[0,1,2,16,32,64,128,255,256,32767,32768,65535,0xffffffff]
        width=rng.choice([1,2,4]);out[at:at+width]=(rng.choice(values)&((1<<(width*8))-1)).to_bytes(width,'little')[:len(out)-at]
    elif op==2:del out[at:at+rng.randrange(1,min(32,len(out)-at)+1)]
    elif op==3:out[at:at]=rng.randbytes(rng.randrange(1,17))
    else:del out[at:]
    return bytes(out)

def mutate_map(data,rng):
    # Repair only packaging and WOD digest, never the consumer's semantics.
    try:
        with zipfile.ZipFile(io.BytesIO(data)) as archive:entries={name:archive.read(name) for name in ('map.wod','preview.json','scene.bin')}
    except (ValueError,KeyError,zipfile.BadZipFile):return mutate(data,rng)
    member=rng.choice(['map.wod','map.wod','scene.bin','scene.bin','preview.json'])
    entries[member]=mutate(entries[member],rng)
    if len(entries['scene.bin'])>=40:
        scene=bytearray(entries['scene.bin']);scene[8:40]=hashlib.sha256(entries['map.wod']).digest();entries['scene.bin']=bytes(scene)
    return tool.zip_bytes(entries)

def mutate_png(data,rng):
    try:
        at=8;chunks=[]
        while at<len(data):
            size,kind=struct.unpack_from('>I4s',data,at);end=at+12+size
            if end>len(data):return mutate(data,rng)
            chunks.append([kind,data[at+8:at+8+size]]);at=end
        i=rng.randrange(len(chunks))
        if chunks[i][0]==b'IDAT' and rng.randrange(2):
            try:chunks[i][1]=zlib.compress(mutate(zlib.decompress(chunks[i][1]),rng))
            except zlib.error:chunks[i][1]=mutate(chunks[i][1],rng)
        else:chunks[i][1]=mutate(chunks[i][1],rng)
        return png_profile.SIGNATURE+b''.join(png_profile.chunk(kind,body) for kind,body in chunks)
    except (ValueError,struct.error):return mutate(data,rng)

def python_decode(kind,data):
    reached=set()
    def trace(frame,event,arg):
        if not frame.f_code.co_filename.endswith(('png_profile.py','bounded_zip.py')):return None
        if event=='line':
            reached.add((Path(frame.f_code.co_filename).name,frame.f_lineno))
        return trace
    accepted=False
    sys.settrace(trace)
    try:
        if kind=='png':png_profile.decode(data)
        else:
            with bounded_zip.open_zip(data,4096,32*1024*1024) as archive:
                for entry in archive.infolist():archive.read(entry)
        accepted=True
    except ValueError:pass
    finally:sys.settrace(None)
    return accepted,reached

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases',type=int,default=2000,help='mutations per target (map, XM, source ZIP, PNG)')
    parser.add_argument('--seed',type=int,default=20261027)
    parser.add_argument('--prepare-only',action='store_true')
    parser.add_argument('--replay',type=Path,help='replay one saved input instead of mutating')
    parser.add_argument('--kind',choices=['map','xm','zip','png'],help='decoder for --replay')
    args=parser.parse_args();assert 1<=args.cases<=100000
    work=ROOT/'build/mod-fuzz';work.mkdir(parents=True,exist_ok=True)
    if args.prepare_only:
        maps,xm,png=seeds(work)
        for name,data in maps+[('music',xm),('indexed',png)]: (work/(name+'.seed')).write_bytes(data)
        print('Prepared synthetic seeds in '+str(work));return
    if sys.platform!='linux':raise SystemExit('Run under Linux/WSL with GCC and ASan/UBSan available.')
    if args.replay:
        if not args.kind:parser.error('--replay requires --kind')
        data=args.replay.read_bytes()
        if len(data)>8*1024*1024:parser.error('replay exceeds 8 MiB')
        if args.kind in ('map','xm'):
            exe,_=build(work);native=Native(exe,work)
            try:accepted,_=native.run(args.kind=='xm',data);native.close()
            except Exception:native.abort();raise
        else:accepted,_=python_decode(args.kind,data)
        print('Replay: '+('accepted' if accepted else 'rejected')+' without sanitizer/parser failure');return
    report={'result':'running','seed':args.seed,'mutations_per_target':args.cases,'targets':{},'coverage':'GCC trace-pc bitmap for native decoders; Python line feedback for ZIP/PNG; corpus capped at 256 per target','limitations':['Bounded smoke campaign, not exhaustive fuzzing','Does not test native SLADE wxWidgets image decoder, complete runtime/campaign packages or gameplay','Native XM playback limited to 2048 stereo samples per accepted input']}
    (ROOT/'analysis/mod-decoder-fuzz-validation.json').write_text(json.dumps(report,indent=2)+'\n')
    started=time.monotonic();native=None
    try:
        maps,xm,png=seeds(work)
        exe,sources=build(work);native=Native(exe,work)
        report['compiler']=subprocess.check_output(['gcc','--version'],text=True).splitlines()[0]
        report['sources_sha256']={p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in sources+['tests/fuzz_mod_decoders.c','scripts/fuzz-modding.py']}
        compressed=io.BytesIO()
        with zipfile.ZipFile(io.BytesIO(maps[0][1])) as source, zipfile.ZipFile(compressed,'w',compression=zipfile.ZIP_DEFLATED) as dest:
            for name in source.namelist():dest.writestr(name,source.read(name))
        pngs=[png]
        for mode in range(1,5):
            at=8;image=png_profile.SIGNATURE
            while at<len(png):
                size,kind=struct.unpack_from('>I4s',png,at);body=png[at+8:at+8+size];at+=12+size
                if kind==b'IDAT':body=zlib.compress((bytes([mode])+bytes(16))*16)
                image+=png_profile.chunk(kind,body)
            pngs.append(image)
        for target,initial in [('map',[data for _,data in maps]),('xm',[xm]),('zip',[maps[0][1],compressed.getvalue()]),('png',pngs)]:
            rng=random.Random(args.seed+len(report['targets']));corpus=list(initial);seen=set();accepted=0;novel=0
            for index in range(len(initial)+args.cases):
                data=initial[index] if index<len(initial) else rng.choice(corpus)
                if index>=len(initial):
                    data=(mutate_map(data,rng) if target=='map' and rng.randrange(4) else
                          mutate_png(data,rng) if target=='png' and rng.randrange(4) else mutate(data,rng))
                if len(data)>8*1024*1024:continue
                if target in ('map','xm'):
                    ok,bits=native.run(target=='xm',data)
                    reached={i*8+j for i,value in enumerate(bits) if value for j in range(8) if value&(1<<j)}
                else:
                    (work/'last-python.bin').write_bytes(data);(work/'last-python-target.txt').write_text(target)
                    ok,reached=python_decode(target,data)
                if index<len(initial) and not ok:raise RuntimeError(f'valid {target} seed rejected')
                accepted+=ok
                if reached-seen:
                    novel+=1;seen.update(reached)
                    if index>=len(initial) and len(corpus)<256:corpus.append(data)
                if index and index%500==0:print(f'{target}: {index} cases, {len(seen)} coverage sites',flush=True)
            corpus_dir=work/('corpus-'+target);corpus_dir.mkdir(exist_ok=True)
            for data in corpus:(corpus_dir/(hashlib.sha256(data).hexdigest()+'.bin')).write_bytes(data)
            report['targets'][target]={'executions':len(initial)+args.cases,'accepted':accepted,'rejected':len(initial)+args.cases-accepted,'coverage_sites':len(seen),'novel_inputs':novel,'retained_corpus':len(corpus)}
        native.close();native=None;report['result']='pass'
    except Exception as error:
        report['error']=repr(error);report['result']='fail'
        if native:native.abort()
        raise
    finally:
        report['seconds']=time.monotonic()-started
        (ROOT/'analysis/mod-decoder-fuzz-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        runs=work/'runs';runs.mkdir(exist_ok=True)
        (runs/f'{args.seed}-{args.cases}-{time.time_ns()}.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report['targets'],indent=2))

if __name__=='__main__':main()
