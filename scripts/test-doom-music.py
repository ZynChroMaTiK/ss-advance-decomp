"""Verify installed Doom XM bindings, complete playback and frontend admission."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import zipfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'editors/slade-ssa/backend'))
import source_mod


def main():
    pack=ROOT/'mods/doom-shareware.gro';rom=ROOT/'orig/SSA.gba';build=ROOT/'build/native-windows/Release'
    with zipfile.ZipFile(pack) as archive:
        manifest=json.loads(archive.read('mod.json'));records=json.loads(archive.read('music/sources.json'))
        assert manifest['release'] in ('0.1.1','0.2.0','0.3.0') and len(records)==9
        for i,r in enumerate(records,1):
            label=f'e1m{i}';definition=json.loads(archive.read(f'definitions/map/{label}.map.json'))
            assert definition['music']=={'level':f'doom-shareware:music/{label}'}
            assert hashlib.sha256(archive.read(f'music/{label}.xm')).hexdigest()==r['sha256']
        assert not any(n.lower().endswith(('.zip','.sf2','.wad','.gro')) for n in archive.namelist())
    prepared=source_mod.prepare(pack,rom)
    test=subprocess.run([str(build/'ssa_doom_music_check.exe'),str(rom),prepared['path']],cwd=ROOT,capture_output=True,text=True,timeout=120)
    assert test.returncode==0,test.stdout+test.stderr
    # The actual frontend must admit the music-bearing source and reach gameplay.
    command=[str(build/'ssa_native_game.exe'),str(rom),'--mod',str(pack),'--campaign-save-dir',str(ROOT/'build/doom-shareware/music-test-saves'),
             '--smoke','--smoke-frames','90','--mute','--resolution','480x320']
    smoke=subprocess.run(command,cwd=ROOT,capture_output=True,text=True,timeout=120)
    assert smoke.returncode==0,smoke.stdout+smoke.stderr
    frames=[json.loads(line) for line in smoke.stdout.splitlines() if line.startswith('{"result"')]
    assert frames and frames[-1]['result']=='pass'
    report=dict(result='pass',release=manifest['release'],pack_sha256=hashlib.sha256(pack.read_bytes()).hexdigest(),pack_bytes=pack.stat().st_size,
                tracks=records,native_checks=test.stdout.splitlines(),frontend=frames[-1],frontend_exit_code=smoke.returncode,
                runtime_bytes=Path(prepared['path']).stat().st_size,source_cache_key=prepared['key'],nested_archives=0,
                runtime_soundfont_required=False,arrangement='SC-55 sampled stereo phrases; not editable individual-note patterns',
                full_campaign_playthrough=False,original_rom_sha1=hashlib.sha1(rom.read_bytes()).hexdigest())
    (ROOT/'analysis/doom-shareware-music-validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print(test.stdout,end='');print('PASS installed GRO frontend: 90 frames')


if __name__=='__main__':main()
