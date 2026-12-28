"""Prepare editable .gro/folder mods into a disposable validated-runtime cache.

Only engine-owned compiler code runs. Mod JSON is data, never Python/plugins.
"""
import argparse
from contextlib import contextmanager, ExitStack
import hashlib
import json
import os
from pathlib import Path
import struct
import sys
import tempfile
import time
import zipfile
import ssa_tool as tool
import runtime_mod
import package_resolver as resolver
import base_textures
import prepared_cache
from png_profile import require
from frozen_files import FrozenPath
from loading_progress import report as loading_status, stage, run


def default_cache():
    base=os.environ.get('LOCALAPPDATA')
    if base:return Path(base)/'SeriousSamAdvance/Cache/Mods'
    return Path(os.environ.get('XDG_CACHE_HOME',str(Path.home()/'.cache')))/'SeriousSamAdvance/Mods'


def compiler_digest():
    digest=hashlib.sha256(b'SSASOURCE1')
    root=Path(__file__).parent
    for path in sorted([*root.glob('*.py'),*root.glob('*.bin.z')]):
        digest.update(path.name.encode());digest.update(hashlib.sha256(path.read_bytes()).digest())
    return digest.hexdigest()


@contextmanager
def locked(path):
    with path.open('a+b') as file:
        if not file.tell():file.write(b'0');file.flush()
        deadline=time.monotonic()+60
        while True:
            try:
                file.seek(0)
                if os.name=='nt':
                    import msvcrt
                    msvcrt.locking(file.fileno(),msvcrt.LK_NBLCK,1)
                else:
                    import fcntl
                    fcntl.flock(file,fcntl.LOCK_EX|fcntl.LOCK_NB)
                break
            except OSError:
                require(time.monotonic()<deadline,'another mod preparation is still running; try again')
                time.sleep(.05)
        try:yield
        finally:
            file.seek(0)
            if os.name=='nt':msvcrt.locking(file.fileno(),msvcrt.LK_UNLCK,1)
            else:fcntl.flock(file,fcntl.LOCK_UN)


def snapshot(source,stage,cache=None,*,materialize=True):
    """Freeze all inputs before hashing/compilation, including linked packages."""
    if source.is_file() and source.suffix.lower()=='.json':
        profile=tool.read_json(source)
        require(isinstance(profile,dict) and profile.get('format')=='ssa.build-profile','select a .gro mod or linked profile JSON')
        paths=profile.get('packages')
        require(isinstance(paths,list) and 1<=len(paths)<=16 and all(isinstance(p,str) and p for p in paths),'invalid source package list')
        logical={};replacement=[];total=0
        for i,path in enumerate(paths):
            name=f'packages/{i:03}'
            package=(source.parent/path).resolve()
            require(cache is None or (cache!=package and not cache.is_relative_to(package)),
                    'cache must be outside every linked source mod')
            files=resolver.snapshot(package,stage/name,tool,materialize=materialize)
            total+=sum(map(len,files.values()))
            require(total<=tool.MAX_PROJECT,'combined source packages exceed 256 MiB')
            logical.update({name+'/'+key:value for key,value in files.items()});replacement.append(name)
        profile=dict(profile);profile['packages']=replacement
        logical['profile.json']=tool.dump(profile)
        if materialize:tool.write_atomic(stage/'profile.json',logical['profile.json'])
        return stage/'profile.json',logical
    return stage/'mod',resolver.snapshot(source,stage/'mod',tool,materialize=materialize)


@contextmanager
def frozen_source(source,rom,cache=None,*,lease_pid=None):
    """One private snapshot for metadata and every campaign/cache choice."""
    loading_status('Reading mod files')
    source=Path(source).resolve();rom=Path(rom).resolve()
    require(source.exists(),'mod source does not exist')
    base_textures.read_rom(rom) # Pin the ROM even on cache hits.
    cache=(Path(cache) if cache else default_cache()).resolve()
    require(cache!=source and not cache.is_relative_to(source),'cache must be outside the source mod')
    with ExitStack() as cleanup:
        # Validate all source paths/bytes once, but do not write them on a hit.
        target,files=run(0,1000,snapshot,source,FrozenPath({}),cache,materialize=False)
        loading_status('Checking file contents')
        target=FrozenPath(files,'profile.json' if source.suffix.lower()=='.json' and source.is_file() else '.')
        hashes={}
        for number,(name,data) in enumerate(sorted(files.items())):
            loading_status('Checking file contents',number,len(files),start=1000,end=1500)
            hashes[name]=hashlib.sha256(data).hexdigest()
        loading_status('Checking file contents',len(files),len(files),start=1000,end=1500)
        compiler=compiler_digest()
        staged=None
        def materialize():
            nonlocal staged
            if staged is None:
                loading_status('Preparing files')
                root=Path(cleanup.enter_context(tempfile.TemporaryDirectory(prefix='ssa-source-')))
                for number,(name,data) in enumerate(files.items()):
                    loading_status('Preparing files',number,len(files))
                    path=tool.safe_path(root,name);path.parent.mkdir(parents=True,exist_ok=True)
                    path.write_bytes(data) # Private, unpublished compiler input.
                loading_status('Preparing files',len(files),len(files))
                staged=root/'profile.json' if target.is_file() else root
            return staged
        def compile_choice(campaign_id=None,*,arena_id=None,arena_package=False):
            from asset_cache import session,CATEGORIES
            with session(cache,compiler,tool,locked,memory_images=True) as artifacts:
                result=_prepare_frozen(target,files,hashes,compiler,rom,cache,campaign_id,materialize,lease_pid,arena_id=arena_id,arena_package=arena_package)
                result['artifacts']={k:artifacts[k] for k in ('hits','misses','pruned',*(kind+suffix for kind in CATEGORIES for suffix in ('Hits','Misses')))}
                return result
        yield target,compile_choice


def prepare(source,rom,cache=None,campaign_id=None,*,lease_pid=None,arena_id=None):
    with frozen_source(source,rom,cache,lease_pid=lease_pid) as (_,compile_choice):
        return compile_choice(campaign_id,arena_id=arena_id)


def _prepare_frozen(target,files,hashes,compiler,rom,cache,campaign_id,materialize=None,lease_pid=None,*,arena_id=None,arena_package=False):
    profile=target.is_file();wall=False;level=0
    require(type(arena_package) is bool and (not arena_package or arena_id is not None),'arena package preparation needs an explicit arena ID')
    if arena_id is not None:
        require(not profile and campaign_id is None,'arena source needs a saved folder/GRO and no campaign choice or linked profile')
        definition=tool.manifest(target);identity=definition['id']
        require(isinstance(arena_id,str) and arena_id in definition['assets'] and
                tool.read_json(tool.safe_path(target,definition['assets'][arena_id])).get('format')=='ssa.map','choose a registered arena map ID')
        require(not any(definition.get(k) for k in ('dependencies','overrides','graphics','soundtrack','sounds')),
                'arena source launch does not admit linked packages or original replacement banks')
    elif profile:
        require(campaign_id is None,'linked profiles already choose their campaign')
        definition=tool.read_json(target)
        require(isinstance(definition.get('campaign'),str),'profile needs a campaign ID')
        identity=definition['campaign'].split(':',1)[0]
    else:
        definition=tool.manifest(target);identity=definition['id'];wall=bool(definition['overrides'])
        if (definition.get('graphics') or definition.get('soundtrack') or definition.get('sounds')) and campaign_id is None:
            level=6 if definition.get('graphics') and all(key.startswith(('wall/rome/','sky/rome')) for key in definition['graphics']) else 0
        elif wall:
            require(campaign_id is None,'wall mods do not accept a campaign choice')
            require(all(key.startswith('base:material/') for key in definition['overrides']),
                    'custom overrides need a linked profile JSON')
            families={key.split('/')[1] for key in definition['overrides']}
            require(len(families)==1 and families<={'egypt','rome'},'wall mod needs one original family')
            level=0 if families=={'egypt'} else 6
        elif campaign_id is None:
            choices=sorted(key for key,path in definition['assets'].items()
                if tool.read_json(tool.safe_path(target,path)).get('format')=='ssa.campaign')
            require(len(choices)==1,'Choose --mod-campaign; available campaigns: '+(', '.join(choices) or '(none)'))
            campaign_id=choices[0]
    require(tool.NAME.fullmatch(identity) is not None and identity!='base','invalid mod ID')
    record={'compiler':compiler,'rom':base_textures.SHA256,'campaign':campaign_id,'files':hashes}
    if arena_id is not None:record['arena']=arena_id
    if arena_package:record['arenaPackage']=True
    key=hashlib.sha256(tool.dump(record)).hexdigest()
    directory=(prepared_cache.register(cache,identity,key,lease_pid,tool,locked)
               if lease_pid is not None else cache/identity/key)
    for item in (directory.parent,directory):
        if item.exists() or item.is_symlink():
            require(not item.is_symlink() and not getattr(item.lstat(),'st_file_attributes',0)&0x400,
                    'cache links/reparse points are unsupported')
        item.mkdir(parents=True,exist_ok=True)
    output=directory/'content.bin';index=directory/'cache.json';kind='graphics' if not profile and campaign_id is None and (definition.get('graphics') or definition.get('soundtrack') or definition.get('sounds') or wall) else 'campaign'
    if arena_id is not None:kind='arena' if arena_package else 'arena-preview'
    for item in (directory.parent,directory,output,index,directory/'prepare.lock'):
        if item.exists() or item.is_symlink():
            require(not item.is_symlink() and not getattr(item.lstat(),'st_file_attributes',0)&0x400,
                    'cache links/reparse points are unsupported')
    loading_status('Checking prepared content')
    with locked(directory/'prepare.lock'):
        hit=False
        try:
            saved=tool.read_json(index)
            require(output.stat().st_size<=(8*1024*1024 if kind=='arena-preview' else runtime_mod.MAX_PACKAGE),'cached content exceeds limit')
            hit=(saved=={'key':key,'sha256':hashlib.sha256(output.read_bytes()).hexdigest(),'kind':kind,'level':level})
        except (OSError,ValueError):pass
        if not hit:
            if materialize:target=run(500,1000,materialize)
            with stage(1000,9500):
                if arena_id is not None:
                    from map_compiler import compile_arena
                    entries=compile_arena(target,arena_id,tool)
                    if arena_package:release,title=definition['release'],definition['title']
                elif profile:
                    entries,lock,_=resolver.build(target,tool,frozen_files=files)
                    release=next(p['release'] for p in lock['packages'] if p['id']==identity)
                    title=entries['campaign.bin'][144:272].split(b'\0',1)[0].decode('ascii')
                else:
                    release,title=definition['release'],definition['title']
                    if kind=='graphics':
                        from original_music import compile_replacements
                        entries=compile_replacements(target,rom,tool)
                    else:
                        from campaign_compiler import compile_campaign
                        jobs=1+sum(bool(definition.get(key)) for key in ('graphics','soundtrack','sounds'));job=1
                        entries=run(0,10000//jobs,compile_campaign,target,campaign_id,tool)
                        if definition.get('graphics'):
                            from base_graphics import compile_overrides
                            entries['graphics.bin']=run(10000*job//jobs,10000*(job+1)//jobs,compile_overrides,target,rom,tool)['graphics.bin'];job+=1
                        if definition.get('soundtrack'):
                            from original_music import compile_bank
                            entries['original-music.bin']=run(10000*job//jobs,10000*(job+1)//jobs,compile_bank,target,tool);job+=1
                        if definition.get('sounds'):
                            from sound_compiler import original
                            entries['original-sounds.bin']=run(10000*job//jobs,10000*(job+1)//jobs,original,target,tool)
            loading_status('Saving prepared content',start=9500)
            content=tool.zip_bytes(entries if kind=='arena-preview' else runtime_mod.package(entries,kind,identity,release,title,tool))
            tool.write_atomic(output,content)
            tool.write_atomic(index,tool.dump({'key':key,'sha256':hashlib.sha256(content).hexdigest(),'kind':kind,'level':level}))
    if hit:loading_status('Using prepared content',start=10000)
    # Store-packaged Python can redirect AppData writes. Resolve the existing
    # file so the ordinary native executable opens the same physical bytes.
    result={'path':str(output.resolve(strict=True)),'kind':kind,'level':level,'cacheHit':hit,'key':key}
    if lease_pid is not None:
        try:result['cleanup']=prepared_cache.prune(cache,tool,locked,keep=directory)
        except (OSError,ValueError):result['cleanup']={'generations':0,'bytes':0,'pinned':0,'preserved':1}
    return result


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path);parser.add_argument('--rom',required=True,type=Path)
    parser.add_argument('--cache-dir',type=Path);parser.add_argument('--campaign-id')
    parser.add_argument('--arena-id',help='compile one registered arena map into a private preview')
    parser.add_argument('--receipt',type=Path)
    parser.add_argument('--lease-pid',type=int,help='reader process lifetime for managed cache cleanup')
    args=parser.parse_args()
    try:
        result=prepare(args.source,args.rom,args.cache_dir,args.campaign_id,lease_pid=args.lease_pid,arena_id=args.arena_id)
        if args.receipt:
            path=result['path'].encode('utf-16-le')+b'\0\0'
            require(len(path)<=65536,'prepared cache path too long')
            tool.write_atomic(args.receipt,b'SSASRC01'+struct.pack('<II',{'campaign':1,'textures':2,'graphics':3,'arena-preview':4}[result['kind']],result['level'])+path)
        print('Mod cache: '+('reused' if result['cacheHit'] else 'prepared')+' '+result['path'],flush=True)
        return 0
    except (ValueError,OSError,KeyError,zipfile.BadZipFile) as error:
        print('Mod preparation failed: '+str(error),file=sys.stderr);return 1


if __name__=='__main__':raise SystemExit(main())
