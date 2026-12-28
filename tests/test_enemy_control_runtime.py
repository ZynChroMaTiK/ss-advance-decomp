"""Native generic enemy combat/aim/projectile integration, all real maps."""
from pathlib import Path
import ast,hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1]
BUILD=ROOT/'build/native-tests';BUILD.mkdir(parents=True,exist_ok=True)
# Build the controller's real dependencies, not unrelated frontends, sessions
# and every future source file in the repository. Keep strict sanitizer flags.
tree=ast.parse((ROOT/'tests/test_script_spawn.py').read_text())
base=next(ast.literal_eval(n.value) for n in tree.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='sources' for t in n.targets))
extra='''enemy_cd_runtime enemy_cd enemy_navigation enemy_lifecycle enemy_motion
enemy_queries enemy_targeting enemy_ray ray_traversal ray_intercepts
combat_damage combat_explosion combat_rewards combat_runtime
enemy_control enemy_ranged enemy_boss enemy_control_runtime weapon_aim
projectile_runtime sector_clip projectile_create projectile_motion projectile_controller
projectile_bounce projectile_effect particle_create projectile_target projectile_extended
actor_animation'''.split()
sources=sorted({ROOT/'src'/name for name in base}|{ROOT/'src'/f'{name}.c' for name in extra})
binary=BUILD/'test_enemy_control_runtime'
subprocess.run(['gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined','-fno-sanitize-recover=all','-no-pie','-I',str(ROOT/'include'),str(ROOT/'tests/test_enemy_control_runtime.c'),*map(str,sources),'-o',str(binary)],check=True)
env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0')
result=subprocess.run([str(binary),str(ROOT/'orig/SSA.gba')],capture_output=True,text=True,env=env)
if result.returncode:
    print(result.stdout);print(result.stderr);result.check_returncode()
report=json.loads(result.stdout)
report.update(status='passed',rom_sha1=hashlib.sha1((ROOT/'orig/SSA.gba').read_bytes()).hexdigest(),
    scope='Native CE..D6 controllers, real map queries/motion/autoaim/projectile creation/contact damage/group release and animation clocks. Includes converted Gunrilla firing through a retained cleared slot reused for its projectile on all16maps, with foreign-target and unregistered-source guards. Script fixtures place original enemy definitions at real player starts. Projectile flight is separately tested; here created projectiles are counted then released. Audio is observed, not played.',
    source_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sources+[
        ROOT/'src/projectile_runtime_internal.h',ROOT/'tests/test_enemy_control_runtime.c',
        ROOT/'tests/test_enemy_cd_runtime.c',ROOT/'tests/test_script_spawn.c',Path(__file__)]})
(ROOT/'analysis/native-enemy-control-runtime-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
