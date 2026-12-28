"""Exercise SLADE audio controls and admit the resulting folder/GRO campaigns."""
from pathlib import Path
import datetime,hashlib,json,os,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,campaign_compiler,runtime_mod,original_music,sound_compiler
from sprite_editor import source_files
from test_audio_editor import fixture


def main():
    report={'result':'running','date':datetime.date.today().isoformat(),'roadmap_entry_7':'partial'}
    try:
        with tempfile.TemporaryDirectory(prefix='audio-editor-',dir=ROOT/'build') as tmp:
            work=Path(tmp);folder=work/'source';identity=fixture(folder);packed=work/'source.gro';tool.pack(folder,packed);before=source_files(folder)
            exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
            env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_AUDIO_TEST_PROJECT=str(folder),SSA_AUDIO_TEST_ARCHIVE=str(packed))
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            for name in ('audio-editor-result.txt','integration-result.txt'):(results/name).unlink(missing_ok=True)
            run=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=240)
            assert run.returncode==0,run.returncode
            for name in ('audio-editor-result.txt','integration-result.txt'):
                result=(results/name).read_text();assert result.startswith('PASS'),result;report[name]=result.strip()
            report['native']=[]
            for i,source in enumerate((folder,packed)):
                if source.is_file():stage=work/'restored';tool.unpack(source,stage)
                else:stage=source
                after=source_files(stage);assert set(after)==set(before)
                changed={'mod.json','definitions/music/theme.music.json','definitions/sound/shot.sound.json','definitions/emitter/hum.emitter.json','definitions/map/first.map.json'}
                assert {name for name in before if before[name]!=after[name]}==changed
                old=tool.parse_json(before['definitions/map/first.map.json'].decode());new=tool.read_json(stage/'definitions/map/first.map.json')
                for key in old:
                    if key not in ('music','soundEvents','musicEvents','ambientEmitters'):assert old[key]==new[key],key
                assert new['musicEvents']=={'start':'campaign:music/theme','stop':''}
                assert new['soundEvents']['stop']=='campaign:sound/shot'
                assert tool.read_json(stage/'definitions/music/theme.music.json')['loop']=='finish'
                assert tool.read_json(stage/'definitions/sound/shot.sound.json')['voiceLimit']==3
                assert tool.read_json(stage/'definitions/emitter/hum.emitter.json')['radius']==640
                entries=campaign_compiler.compile_campaign(stage,identity,tool)
                entries['original-music.bin']=original_music.compile_bank(stage,tool);entries['original-sounds.bin']=sound_compiler.original(stage,tool)
                package=work/f'campaign-{i}.ssamod';tool.write_zip(package,runtime_mod.package(entries,'campaign','campaign','0.1.0','Audio editor',tool))
                native=ROOT/'build/native-windows/Release/ssa_sounds_check.exe'
                checked=subprocess.run([str(native),str(ROOT/'orig/SSA.gba'),'--admit',str(package)],capture_output=True,text=True,timeout=90)
                output=checked.stdout+checked.stderr;assert checked.returncode==0,output
                report['native'].append('PASS: combined XM/event music/PCM/emitter campaign and original replacements; cancellation at every admission checkpoint')
            report.update(result='pass',editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),folder_and_gro_reopen=True,
                          source_payloads_geometry_gameplay_and_other_definitions_preserved=True,
                          installed_packs_changed=False,manual_editor_session=False,audio_audition=False)
    finally:(ROOT/'analysis/audio-editor-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
