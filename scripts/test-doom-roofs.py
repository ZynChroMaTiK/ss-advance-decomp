"""Audit installed Doom ceiling coverage and the pool-entrance sky boundary."""
import argparse,json,subprocess,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--runtime',type=Path,required=True)
a=p.parse_args()
run=subprocess.run([str(ROOT/'build/native-windows/Release/ssa_doom_roofs_check.exe'),str(ROOT/'orig/SSA.gba'),str(a.runtime),'--audit'],capture_output=True,text=True,cwd=ROOT)
report=dict(result='pass' if run.returncode==0 else 'fail',exit_code=run.returncode,stdout=run.stdout,stderr=run.stderr,
 pack_sha256=hashlib.sha256((ROOT/'mods/doom-shareware.gro').read_bytes()).hexdigest(),
 scope='Five interior roof samples per open solid-ceiling cell across all nine maps; E1M1 pool entrance sky/lintel pixels in Software, Original and Windows Vulkan.',full_playthrough=False)
(ROOT/'analysis/doom-roofs-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(run.stdout,run.stderr)
raise SystemExit(run.returncode)
