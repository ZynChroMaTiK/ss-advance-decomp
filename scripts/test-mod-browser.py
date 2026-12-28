"""Exercise main-game mod loading/menus against generated local source mods."""
import datetime,hashlib,json,os,subprocess,sys,tempfile,runpy,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool
import prepared_cache,source_mod
from campaign_fixtures import campaign
from texture_fixtures import project,ROM
def main():
    report={'result':'running','date':datetime.date.today().isoformat()}
    try:
        with tempfile.TemporaryDirectory(prefix='mod-menu-') as temporary:
            work=Path(temporary);mods=work/'mods';mods.mkdir();source=work/'source';campaign(source)
            melody=runpy.run_path(str(ROOT/'editors/slade-ssa/examples/modding-showcase/create.py'))['music']()
            tool.add(source,'music','main');manifest=tool.manifest(source);mid=manifest['id']+':music/main'
            obj=tool.read_json(source/manifest['assets'][mid]);obj['module']='music/example.xm'
            tool.write_atomic(source/obj['module'],melody);tool.write_atomic(source/manifest['assets'][mid],tool.dump(obj))
            for path in manifest['assets'].values():
                obj=tool.read_json(source/path)
                if obj['format']=='ssa.map':obj['music']={'level':mid};tool.write_atomic(source/path,tool.dump(obj))
            tool.pack(source,mods/'campaign.gro');walls=project(work/'walls',count=1);tool.pack(walls,mods/'walls.gro')
            (mods/'broken.gro').write_bytes(b'invalid source')
            state=work/'normal-save.dat';state.write_bytes(b'normal campaign sentinel')
            env=dict(os.environ,SSA_PYTHON=sys.executable,LOCALAPPDATA=str(work/'local'))
            exe=ROOT/'build/native-windows/Release/ssa_mod_browser_win32_check.exe'
            result=subprocess.run([str(exe),str(ROM),str(mods),str(state)],cwd=ROOT,env=env,capture_output=True,text=True,timeout=120)
            report['output']=result.stdout+result.stderr;print(report['output']);assert result.returncode==0,report['output']
            assert state.read_bytes()==b'normal campaign sentinel'
            cache=Path(env['LOCALAPPDATA'])/'SeriousSamAdvance/Cache/Mods'
            generations=list((cache/'.prepared-v2').glob('*/*/owner.json'));assert len(generations)==2
            retired=prepared_cache.prune(cache,tool,source_mod.locked,now=time.time()+prepared_cache.MAX_AGE+1)
            assert retired['generations']==2 and retired['pinned']==0,retired
            report.update(result='pass',normal_campaign_unchanged=True,executable_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),
                main_game_sha256=hashlib.sha256((exe.parent/'ssa_native_game.exe').read_bytes()).hexdigest(),
                animated_startup=True,loading_progress=True,monotonic_progress=True,validated_resource_count=True,
                xm_audio_lifecycle=True,checkbox_mouse_input=True,locked_level_rejection=True,completed_level_unlock=True,
                progress_persistence=True,death_retry=True,pause_return=True,final_campaign_return=True,
                disabled_mods_deferred=True,asynchronous_reenable=True,deferred_clear_data=True,
                native_reader_leases=True,standalone_source_lease=True,exited_reader_cleanup=retired,isolated_cache=True,
                original_wall_activation=True,original_campaign_playthrough=False,
                screenshots=['mods-loading','mods-progress','mods-ready','mods-list','custom-campaigns','custom-levels','settings-mods','graphics-checkboxes','extras-checkboxes'])
    finally:(ROOT/'analysis/mod-browser-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
if __name__=='__main__':main()
