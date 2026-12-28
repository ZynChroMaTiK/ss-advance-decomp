"""Private co-op spawn compiler and independent native admission gate."""
from pathlib import Path
import argparse,copy,hashlib,json,os,struct,subprocess,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,campaign_compiler,ssa_tool as tool,sprite_editor
from test_coop_compiler import fixture,obstruction

def main(unit_timeout=240):
    output=ROOT/'build/coop-admission';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release'
    r=subprocess.run([sys.executable,'-m','unittest','discover','-s','editors/slade-ssa/tests','-p','test_coop_compiler.py'],cwd=ROOT,capture_output=True,text=True,timeout=unit_timeout)
    (output/'unit.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
    units=r.stderr.strip();results=[]
    with tempfile.TemporaryDirectory(dir=output,prefix='team entry Ω ') as tmp:
        work=Path(tmp)
        for players in (2,4,16):
            root=work/f'source{players}';plan=fixture(root,players,players!=2,20000 if players==16 else 0);before=sprite_editor.source_files(root)
            plan_file=work/f'spawns{players}.json';plan_file.write_bytes(tool.dump(plan));gro=work/f'source{players}.gro';tool.pack(root,gro)
            good=output/f'coop-{players}.zip';from_gro=work/f'gro-{players}.zip'
            # Exercise the actual CLI; input source and spawn plan remain unchanged.
            cmd=[sys.executable,str(ROOT/'editors/slade-ssa/backend/ssa_tool.py'),'compile-coop',str(root),'--campaign-id',plan['campaign'],'--source',str(plan_file),'--output',str(good)]
            cli=subprocess.run(cmd,capture_output=True,text=True,timeout=120);assert cli.returncode==0,cli.stdout+cli.stderr
            coop_compiler.export(gro,plan['campaign'],plan_file,from_gro,tool);assert good.read_bytes()==from_gro.read_bytes()
            assert sprite_editor.source_files(root)==before==sprite_editor.source_files(gro) and plan_file.read_bytes()==tool.dump(plan)
            with zipfile.ZipFile(good) as z:entries={n:z.read(n) for n in z.namelist()}
            assert entries['campaign.zip']==tool.zip_bytes(campaign_compiler.compile_campaign(root,plan['campaign'],tool))
            alternate=copy.deepcopy(entries);changed=bytearray(entries['spawns.bin']);struct.pack_into('<H',changed,48+128+8+4,123);alternate['spawns.bin']=bytes(changed)
            changed_heading=work/f'changed-heading-{players}.zip';tool.write_zip(changed_heading,alternate)
            bad=[]
            def malformed(name,change):
                data=copy.deepcopy(entries);blob=bytearray(data['spawns.bin']);change(data,blob);data['spawns.bin']=bytes(blob)
                path=work/f'{players}-{name}.zip';tool.write_zip(path,data);bad.append(path)
            def u16(offset,value):return lambda d,b:struct.pack_into('<H',b,offset,value)
            malformed('magic',lambda d,b:b.__setitem__(0,0))
            for name,at,value in [('map-count',8,1),('zero-players',10,0),('too-many',10,17),('reserved',12,1),('heading',48+128+8+4,256),('row-reserved',48+128+8+6,1),('outside',48+128+8,65500),('boundary',48+128+8,47),('exit',48+128+8,1152),('primary',48+128,129)]:malformed(name,u16(at,value))
            malformed('identity',lambda d,b:b.__setitem__(16,b[16]^1))
            malformed('map-id',lambda d,b:b.__setitem__(48,ord('x')))
            malformed('map-order',lambda d,b:b.__setitem__(slice(48,176),b[48+128+8*players:48+256+8*players]))
            malformed('overlap',lambda d,b:b.__setitem__(slice(184,192),b[176:184]))
            malformed('truncated',lambda d,b:b.pop())
            malformed('extra',lambda d,b:b.append(0))
            malformed('extra-member',lambda d,b:d.update({'unexpected.bin':b'x'}))
            if players==4:
                for kind in ('actor','water','mover','scenery'):
                    special=work/kind;spec=obstruction(special,kind)
                    campaign=tool.zip_bytes(campaign_compiler.compile_campaign(special,spec['campaign'],tool))
                    blob=b'SSACSP01'+struct.pack('<HHI',2,4,0)+hashlib.sha256(campaign).digest()
                    for identity,starts in spec['maps'].items():
                        blob+=campaign_compiler.string(identity,True)+b''.join(struct.pack('<hhHH',s['x'],s['y'],(((90-s['angle'])*65536//360)&65535)>>8,0) for s in starts)
                    p=work/f'obstructed-{kind}.zip';tool.write_zip(p,{'campaign.zip':campaign,'spawns.bin':blob});bad.append(p)
            for name,payload in [('trailing',good.read_bytes()+b'x'),('truncated-zip',good.read_bytes()[:-1]),('singleplayer',entries['campaign.zip'])]:
                p=work/f'{players}-{name}.zip';p.write_bytes(payload);bad.append(p)
            r=subprocess.run([str(native/'ssa_coop_preview_check.exe'),str(good),str(changed_heading),*map(str,bad)],capture_output=True,text=True,timeout=180)
            (output/f'native-{players}.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
            results.append(dict(players=players,profile='bsp' if players==2 else 'wide sector-tree' if players==16 else 'sector-tree',malformed=len(bad),output=r.stdout.strip()))
    backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
    for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends),str(dest)
    report=dict(result='pass',date='2026-11-08',status='entry17 partial: explicit team spawn compilation and native campaign admission; 17 of18 delivered',
                source_tests=units,unit_timeout_seconds=unit_timeout,native=results,source_plan_and_gro_preserved=True,folder_gro_exports_identical=True,
                singleplayer_campaign_bytes_unchanged=True,backend_files=len(backends),backend_distributions_identical=True,
                executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (native/'ssa_coop_preview_check.exe',native/'ssa_native_game.exe')},
                limitations='Private admission preview only; no co-op game initialization, simulation, combat, progression, death/retry, networking, editor controls or runtime mod kind. No saves, live co-op reload or showcase.')
    (ROOT/'analysis/coop-admission-validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print(units)
    for result in results:print(result['players'],result['output'])
    print('PASS exact single-player campaign payloads, folder/GRO export, preserved sources/plan and matching backend distributions')
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--unit-timeout',type=int,default=240,help='Compiler unit-test time budget in seconds (default: 240); assertions are unchanged.')
    args=parser.parse_args()
    if args.unit_timeout<=0:parser.error('--unit-timeout must be positive')
    main(args.unit_timeout)
