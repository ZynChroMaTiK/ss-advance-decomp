"""Exercise gameplay music with both original boss controllers and authored cues."""
from pathlib import Path
import hashlib,io,json,runpy,struct,subprocess,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,original_music,ssa_tool as tool,sprite_editor
from test_boss_phases import fixture
from test_xm import module
from test_sounds import wav
OUT=ROOT/'build/coop-gameplay-music'
ROM=ROOT/'orig/SSA.gba'
EXE=ROOT/'build/native-windows/Release/ssa_coop_boss_check.exe'
REPORT=ROOT/'analysis/coop-gameplay-music-validation.json'
SOURCES=('scripts/test-coop-gameplay-music.py','scripts/test-coop-checked.py','tests/test_coop_boss.c','tests/coop_gameplay_music.inc',
         'tests/test_coop_selection.c','tests/test_coop_ranged.c','tests/test_coop_rockets.c',
         'src/coop_preview.c','src/coop_session.c','src/coop_internal.h','src/coop_melee.c','src/coop_music.inc',
         'include/ssa/coop_preview.h','include/ssa/coop_session.h','src/audio.c','src/audio/music_replacements.c','src/audio/xm.c',
         'include/ssa/music_replacements.h','include/ssa/audio.h','src/enemy_activation.c','src/enemy_boss.c',
         'editors/slade-ssa/backend/coop_compiler.py','editors/slade-ssa/backend/original_music.py',
         'editors/slade-ssa/backend/event_music.py','editors/slade-ssa/tests/test_boss_phases.py',
         'editors/slade-ssa/tests/test_xm.py','editors/slade-ssa/tests/test_sounds.py')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def hashes(paths):return {p.relative_to(ROOT).as_posix():sha(p) for p in paths}
def entries(p):
    with zipfile.ZipFile(p) as z:return {n:z.read(n) for n in z.namelist()}
def track(root,name,gain,repeat):
    tool.add(root,'music',name)
    path=root/f'definitions/music/{name}.music.json'
    obj=tool.read_json(path)
    obj.update(module=f'music/{name}.xm',gain=gain,loop='repeat' if repeat else 'finish')
    data=module();data[345]=48+int(gain*12)
    tool.write_atomic(root/obj['module'],bytes(data));path.write_bytes(tool.dump(obj))
    return obj['id']
def export(root,plan,label):
    before=sprite_editor.source_files(root)
    path=OUT/(label+'.json');path.write_bytes(tool.dump(plan))
    dest=OUT/(label+'.zip')
    coop_compiler.export(root,plan['campaign'],path,dest,tool)
    result=entries(dest)
    assert result['original-music.bin']==original_music.compile_bank(root,tool)
    assert dest.read_bytes()==tool.zip_bytes(result) and before==sprite_editor.source_files(root)
    return result
def extend(root,plan):
    path=root/'definitions/campaign/main.campaign.json';campaign=tool.read_json(path)
    model=tool.read_json(root/'definitions/map/second.map.json')
    last=root/'definitions/map/second.map.json'
    for index in range(2,16):
        name=f'level{index}';tool.new_map(root,name)
        target=root/f'definitions/map/{name}.map.json'
        value=tool.read_json(target)
        value.update(gameplay=model['gameplay'],exits={'leave':'end'})
        (root/value['sourceMap']).write_bytes((root/model['sourceMap']).read_bytes())
        prior=tool.read_json(last);prior['exits']['leave']=value['id'];last.write_bytes(tool.dump(prior))
        last=target;target.write_bytes(tool.dump(value))
        plan['maps'][value['id']]=plan['maps'][campaign['maps'][0]]
        campaign['maps'].append(value['id'])
    path.write_bytes(tool.dump(campaign))
def prepare(work):
    OUT.mkdir(exist_ok=True)
    root=work/'source';plan=fixture(root)
    level=track(root,'level',0.875,True);victory=track(root,'victory',0.625,False)
    custom=track(root,'custom',0.375,True)
    manifest=tool.manifest(root);manifest['soundtrack']={'music/131':level}
    (root/'mod.json').write_bytes(tool.dump(manifest))
    sparse=export(root,plan,'sparse')
    tool.add(root,'sound','effect');path=root/'definitions/sound/effect.sound.json'
    obj=tool.read_json(path);obj.update(sample='sounds/effect.wav',loop=False,spatial='mono',voiceLimit=32,gain=0.75)
    path.write_bytes(tool.dump(obj));tool.write_atomic(root/obj['sample'],wav())
    manifest=tool.manifest(root);manifest['sounds']={'sound/001':obj['id']}
    manifest['soundtrack']={f'music/{i}':victory if i in (120,127) else level for i in range(110,134)}
    (root/'mod.json').write_bytes(tool.dump(manifest))
    full=export(root,plan,'full')
    assert list(full)==['campaign.zip','original-music.bin','original-sounds.bin','spawns.bin']
    assert all(full[k]==sparse[k] for k in ('campaign.zip','spawns.bin'))
    planfile=OUT/'full.json';gro=work/'source.gro';tool.pack(root,gro)
    coop_compiler.export(gro,plan['campaign'],planfile,OUT/'packed.zip',tool)
    assert sha(OUT/'packed.zip')==sha(OUT/'full.zip')
    tests=[]
    def case(label,profile,values):
        package=OUT/(label+'.zip');expected=OUT/(label+'.expected')
        tool.write_zip(package,values)
        domain=1+int('original-sounds.bin' in values)+2*int('original-music.bin' in values)
        raw=f'SSACOOP{domain}'.encode()+b''.join(hashlib.sha256(values[n]).digest() for n in
            ('campaign.zip','spawns.bin','original-sounds.bin','original-music.bin') if n in values)
        expected.write_bytes(bytes([profile])+hashlib.sha256(raw).digest() if profile!=255 else b'\xff')
        tests.append((package,expected))
    for kind in (14,15):
        for players in (2,4,16):
            name=f'boss-{kind}-{players}'
            legacy=entries(ROOT/f'build/coop-boss/{name}.zip')
            assert set(legacy)=={'campaign.zip','spawns.bin'}
            for i,source in enumerate(({},sparse,full)):
                case(f'{name}-{i}',i,{**source,**legacy})
    path=root/'definitions/map/first.map.json';base=tool.read_json(path)
    for profile in (3,4):
        obj=dict(base);obj['gameplay']=dict(base['gameplay'],events=[dict(id='change',bounds=[800,800,950,950])])
        if profile==3:obj['music']={'level':custom}
        obj['musicEvents']={'change':'' if profile==3 else custom}
        path.write_bytes(tool.dump(obj))
        case(f'authored-{profile}',profile,export(root,plan,f'export-{profile}'))
    path.write_bytes(tool.dump(base));extend(root,plan)
    case('long',5,export(root,plan,'export-long'))
    bank=full['original-music.bin']
    for name,at,value in [('magic',0,0),('count',8,25),('reserved',12,1),('offset',16,401),
                           ('size',20,0),('gain',24,262145),('repeat',28,2),('xm',400,0)]:
        bad=bytearray(bank);struct.pack_into('<I',bad,at,value)
        case('invalid-'+name,255,dict(full,**{'original-music.bin':bytes(bad)}))
    for name,bad in [('empty',b''),('short',bank[:-1]),('tail',bank+b'x')]:
        case('invalid-'+name,255,dict(sparse,**{'original-music.bin':bad}))
    case('invalid-order',255,full)
    with zipfile.ZipFile(io.BytesIO(tool.zip_bytes(full))) as source,zipfile.ZipFile(tests[-1][0],'w') as z:
        for n in ('campaign.zip','original-sounds.bin','original-music.bin','spawns.bin'):
            z.writestr(source.getinfo(n),source.read(n))
    return tests

def network_packages():
    result=[]
    for count in (2,4,16):
        base=entries(ROOT/f'build/coop-lifecycle/lifecycle-{count}.zip')
        assert set(base)=={'campaign.zip','spawns.bin'}
        for ff in (0,1):
            bank=entries(OUT/('full.zip' if ff else 'sparse.zip'))
            package=OUT/f'network-{count}-{ff}.zip'
            tool.write_zip(package,{**bank,**base})
            result.append((package,count,ff))
    return result

def main():
    checked=runpy.run_path(str(ROOT/'scripts/test-coop-checked.py'))
    executables=[EXE,checked['EXE']]
    sources=[ROOT/n for n in SOURCES]
    before=hashes([*sources,*executables,ROM])
    with tempfile.TemporaryDirectory(prefix='SSA co-op soundtrack ') as work:
        cases=prepare(Path(work))
    network=network_packages()
    inputs=[ROM]+[p for pair in cases for p in pair]+[p for p,_,_ in network]
    original=hashes(inputs)
    logs={};totals=[0,0,0];rejected=0
    for package,expected in cases:
        r=subprocess.run([EXE,ROM,package,expected],cwd=OUT,capture_output=True,text=True,timeout=180)
        label=package.stem;logs[label]=r.stdout.strip()
        assert r.returncode==0,(label,r.stdout,r.stderr)
        print(label,r.stdout.strip(),flush=True)
        if label.startswith('invalid-'):
            assert r.stdout.strip()=='PASS invalid music package'
            rejected+=1
        else:
            fields=r.stdout.split()
            assert fields[:3]==['PASS','gameplay','music'] and fields[4::2]==['frames','digests','cancellations']
            totals=[x+int(y) for x,y in zip(totals,fields[3::2])]
    assert len(cases)==33 and rejected==12 and totals==[3506176,404,650]
    teams=[checked['processes'](OUT,ROM,*row) for row in network]
    assert before==hashes([*sources,*executables,ROM]) and original==hashes(inputs)
    report=dict(result='pass',date='2026-12-19',cases=len(cases)-rejected,rejected=rejected,
        pcm_frames=totals[0],unchanged_digests=totals[1],cancellations=totals[2],logs=logs,
        processes=teams,source_sha256=hashes(sources),executable_sha256=hashes(executables),input_sha256=original,
        scope='Private session music. Native boss controllers with controlled placement, health and damage. '
              'ROM, sparse and complete replacement banks, authored priority and silence, all 16 map indices, '
              'late attach, fatal retry, advance, cancellation and completion. PCM reference uses the same '
              'native mixer with independent decoders and commands. Separate checked loopback processes use banked '
              'packages and controlled lifecycle fixtures. No checked owner device playback or continuous campaign.')
    REPORT.write_text(json.dumps(report,indent=2)+'\n')
    print('PASS gameplay music',totals,'and six checked teams with banked packages')
def audit():
    subprocess.run([sys.executable,ROOT/'scripts/test-coop-checked.py','--audit-only'],cwd=ROOT,check=True)
    report=json.loads(REPORT.read_text())
    assert report['result']=='pass' and report['cases']==21 and report['rejected']==12 and len(report['processes'])==6
    san=ROOT/'analysis/coop-gameplay-music-sanitizer-validation.json'
    replay=json.loads(san.read_text())
    assert replay['result']=='pass' and replay['logs']==report['logs'] and replay['input_sha256']==report['input_sha256']
    for record in (report,replay):
        for key in ('source_sha256','executable_sha256','input_sha256'):
            for path,digest in record.get(key,{}).items():assert sha(ROOT/path)==digest,f'Stale music evidence {path}'
    prior=ROOT/'analysis/coop-checked-validation.json'
    report['regression_evidence_sha256']=hashes([prior,san])
    REPORT.write_text(json.dumps(report,indent=2)+'\n')
    print('PASS co-op gameplay music and prior regression evidence')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
