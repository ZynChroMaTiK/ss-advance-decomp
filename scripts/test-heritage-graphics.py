"""Validate the actual enhancement archive and its startup/rendering integration."""
from pathlib import Path
import hashlib,json,os,shutil,subprocess,sys,tempfile,time,zipfile
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'editors/slade-ssa/backend'))
import source_mod,base_textures

def main():
    rom=ROOT/'orig/SSA.gba';archive=ROOT/'mods/heritage-graphics.gro'
    report_path=ROOT/'analysis/heritage-graphics-validation.json'
    report=json.loads(report_path.read_text())
    assert hashlib.sha256(rom.read_bytes()).hexdigest()==base_textures.SHA256
    assert hashlib.sha256(archive.read_bytes()).hexdigest()==report['archiveSHA256']
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        manifest=json.loads(z.read('mod.json'))
        assert manifest['format']=='ssa.mod' and manifest['release']=='0.11.1'
        assert len(manifest['graphics'])==report['authoredTargets']
        excluded={'menu/00','menu/02','menu/03','menu/06','menu/07','sprite/289','sprite/298'}
        excluded.update(f'sprite/{i:03}' for i in (*range(63,110),*range(110,265)))
        boink={f'sprite/{i:03}' for i in (140,141,*range(144,235),247,248,249,250,256,257,263,264)}
        excluded-=boink
        assert boink.issubset(manifest['graphics'])
        assert excluded==set(report['excludedTargets'])
        assert not excluded.intersection(manifest['graphics'])
        assert all('graphics/'+key+'.png' not in z.namelist() for key in excluded)
        assert len(manifest['graphics'])+len(excluded)==3636
        assert len([k for k in manifest['graphics'] if k.startswith('decal/')])==9
        assert not any('/decal/'+surface+'/stains-' in n for n in z.namelist() for surface in ('floor','ceiling'))
        for key,path in manifest['graphics'].items():
            if key.startswith('decal/stains-'):
                import io
                im=Image.open(io.BytesIO(z.read(path)))
                assert im.size==(512,512)
                assert not im.crop((0,0,128,128)).getbbox()
                assert not im.crop((384,384,512,512)).getbbox()
        assert not any(n.lower().endswith(('.gro','.ssamod','.gba')) for n in z.namelist())
        assert not any(n.lower().endswith(('.zip','.ssm','.ssaproj')) for n in z.namelist())
        assert 'resources/PLAYPAL' in z.namelist()
        report['sourceEntries']=len(z.namelist())
    start=time.perf_counter();first=source_mod.prepare(archive,rom,source_mod.default_cache())
    report['prepareSeconds']=round(time.perf_counter()-start,3)
    second=source_mod.prepare(archive,rom,source_mod.default_cache())
    assert second['cacheHit'] and first['key']==second['key']
    report['cacheReuse']=True
    with tempfile.TemporaryDirectory(prefix='heritage-test-',dir=ROOT/'build') as temp:
        work=Path(temp);mods=work/'mods';mods.mkdir();shutil.copyfile(archive,mods/archive.name)
        save=work/'save.dat';save.write_bytes(b'original profile sentinel')
        result=subprocess.run([str(ROOT/'build/native-windows/Release/ssa_graphics_frontend_win32_check.exe'),str(rom),str(mods),str(save)],
            capture_output=True,text=True,timeout=180,env=dict(os.environ,SSA_PYTHON=sys.executable),cwd=ROOT)
        print(result.stdout,end='');print(result.stderr,end='');result.check_returncode()
        assert save.read_bytes()==b'original profile sentinel'
        report['frontend']=result.stdout.strip();report['profilePreserved']=True
    shots=ROOT/'assets/heritage-graphics/screenshots';shots.mkdir(exist_ok=True)
    for stem in ('menu-enabled','game-0','game-1','game-2'):
        Image.open(ROOT/'build/graphics-overrides'/(stem+'.bmp')).save(shots/(stem+'.png'))
    report.update(result='pass',romSHA256=base_textures.SHA256,campaignPlaythrough=False)
    report_path.write_text(json.dumps(report,indent=2)+'\n')
    print('PASS enhancement archive, cache reuse, native startup/toggles and all three renderers')

if __name__=='__main__':main()
