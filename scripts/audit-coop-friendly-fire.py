"""Bind the executed co-op damage, blast and session-policy gates to current sources."""
from pathlib import Path
import hashlib,json,sys

ROOT=Path(__file__).resolve().parents[1]
REPORT=ROOT/'analysis/coop-friendly-fire-validation.json'
SOURCES=('src/combat_runtime.c','include/ssa/combat_runtime.h','src/coop_session.c',
         'src/coop_pickups.c','include/ssa/coop_session.h','tests/test_coop_damage.c',
         'tests/test_coop_blasts.c','tests/test_coop_advance.c','scripts/test-coop-damage.py',
         'scripts/test-coop-blasts.py','scripts/test-coop-advance.py','scripts/audit-coop-friendly-fire.py')
GATES=('coop-damage','coop-blasts','coop-advance','coop-footsteps','coop-sounds','coop-music',
       'coop-exits','coop-knockback','coop-encounters','coop-melee','coop-cd','coop-selection',
       'coop-weapons','coop-pickups','coop-retry','coop-hazards','coop-switches','coop-movers',
       'coop-controls','coop-motion','coop-entry','coop-admission','control-editor',
       'encounter-editor','event-music','sounds','arena-selection','arena-package',
       'arena-discovery','mod-browser','multiplayer-content','native-combat-runtime',
       'native-pickup-runtime','native-enemy-control-runtime')

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def evidence():
    hashes={};reports={};native=ROOT/'build/native-windows/Release'
    for name in GATES:
        path=ROOT/f'analysis/{name}-validation.json';report=json.loads(path.read_text());reports[name]=report
        if not name.startswith('native-'):assert report['result']=='pass',name
        for filename,expected in report.get('source_sha256',{}).items():
            source=ROOT/filename if '/' in filename else ROOT/'src'/filename
            assert digest(source)==expected,f'Stale {name} source: {filename}'
        executables=report.get('executable_sha256',{})
        if isinstance(executables,str):
            executables={str(native/'ssa_mod_browser_win32_check.exe'):executables,
                         str(native/'ssa_native_game.exe'):report['main_game_sha256']}
        for filename,expected in executables.items():
            exe=Path(filename)
            if not exe.is_absolute():exe=(ROOT if len(exe.parts)>1 else native)/exe
            assert digest(exe)==expected,f'Stale {name} executable: {filename}'
        hashes[str(path.relative_to(ROOT))]=digest(path)
    d,b,a=(reports['coop-'+n] for n in ('damage','blasts','advance'))
    assert d['self_hit_comparisons']==1430784 and d['friendly_fire_comparisons']==715392 and d['protected_teammate_hits']==715612
    assert b['blast_plans']==50864 and b['single_target_evaluations']==790704 and b['friendly_fire_policies']==[False,True]
    assert a['friendly_fire_lifecycle_cases']==44 and a['policy_cancellations']==176
    backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
    for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):
        assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
    return dict(result='pass',date='2026-11-21',status='17/18 delivered; co-op remains private/partial',
        policy=dict(self_damage='original campaign rules',friendly_fire='toggleable, default off',
                    session_change='increments generation on change; preserves tick/world; retained through retry/advance'),
        original_damage_comparisons=d['original_comparisons'],self_hit_comparisons=d['self_hit_comparisons'],
        friendly_fire_comparisons=d['friendly_fire_comparisons'],protected_teammate_hits=d['protected_teammate_hits'],
        blast_plans=b['blast_plans'],single_target_evaluations=b['single_target_evaluations'],
        lifecycle_cases=a['friendly_fire_lifecycle_cases'],policy_cancellations=a['policy_cancellations'],
        backend_files=len(backends),backend_distributions_identical=True,
        source_sha256={name:digest(ROOT/name) for name in SOURCES},regression_evidence_sha256=hashes,
        limitations='Private damage policy and session setting only. Synthetic projectile attribution, controlled positions and fatal hazards; no weapon fire/projectile dispatch, uninterrupted playthrough, individual lifecycle, network agreement/protocol or launch toggle. Full native-game sanitizer remains blocked by prior unrelated portability errors; component sanitizer gates pass.')

current=evidence()
if '--audit-only' in sys.argv:
    assert json.loads(REPORT.read_text())==current,'Stale friendly-fire evidence; rerun gates then this audit'
else:REPORT.write_text(json.dumps(current,indent=2)+'\n')
print('PASS current co-op friendly-fire policy, lifecycle, component sanitizers and regression evidence')
