"""Compile a saved SSA mod and immediately play it in an isolated test session."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'editors/slade-ssa/backend'))
import ssa_tool as tool
import source_mod
from png_profile import require


def prepare(source,work,rom,campaign_id=None,level=None,cache=None):
    """Prepare reusable data; keep test progress in a separate temporary folder."""
    try:result=source_mod.prepare(source,rom,cache,campaign_id,lease_pid=os.getpid())
    except ValueError as error:raise ValueError(str(error).replace('--mod-campaign','--campaign-id')) from error
    wall=result['kind'] in ('textures','graphics')
    require(wall or level is None,'--level is only for original graphics mods; campaigns choose their entry map')
    print('Mod cache: '+('reused' if result['cacheHit'] else 'prepared')+' '+result['path'],flush=True)
    arguments=['--mod',str(Path(source).resolve())]
    if cache is not None:arguments+=['--cache-dir',str(Path(cache).resolve())]
    if campaign_id is not None:arguments+=['--mod-campaign',campaign_id]
    return arguments+(['--level',str(result['level'] if level is None else level)] if wall else [
        '--campaign-save-dir',str(work/'checkpoints'),'--campaign-new'])


def main(argv=None):
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path,help='mod folder, .gro or linked campaign profile JSON')
    parser.add_argument('--cache-dir',type=Path)
    parser.add_argument('--campaign-id')
    parser.add_argument('--level',type=int,choices=range(12))
    parser.add_argument('--rom',type=Path,default=ROOT/'orig/SSA.gba')
    parser.add_argument('--game',type=Path,default=ROOT/'build/native-windows/Release/ssa_native_game.exe')
    parser.add_argument('--smoke-frames',type=int,help='automated launch check; closes after this many frames')
    args=parser.parse_args(argv)
    try:
        source=args.source.resolve();rom=args.rom.resolve();game=args.game.resolve()
        require(source.exists(),'Source does not exist: '+str(source))
        require(rom.is_file(),'ROM not found: '+str(rom))
        require(game.is_file(),'Game not found; build it first or pass --game: '+str(game))
        require(args.smoke_frames is None or args.smoke_frames>0,'--smoke-frames must be positive')
        # This private temporary directory owns only the test session/checkpoints.
        # Prepared data stays in the separate reusable source cache.
        with tempfile.TemporaryDirectory(prefix='ssa-play-') as temporary:
            work=Path(temporary);arguments=prepare(source,work,rom,args.campaign_id,args.level,args.cache_dir)
            if args.smoke_frames is not None:arguments+=['--smoke','--mute','--smoke-frames',str(args.smoke_frames)]
            print('Starting test session. Close the game to return to editing.',flush=True)
            return subprocess.run([str(game),str(rom),*arguments],cwd=work,check=False).returncode
    except (ValueError,OSError) as error:
        print('Mod test failed: '+str(error),file=sys.stderr);return 1


if __name__=='__main__':raise SystemExit(main())
