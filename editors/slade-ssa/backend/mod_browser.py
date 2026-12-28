"""Discover local editable mods and prepare a bounded menu catalogue.

The native frontend independently validates every prepared runtime package.
"""
import argparse
import hashlib
from pathlib import Path
import struct
import zipfile
import json
from contextlib import contextmanager
import source_mod
import ssa_tool as tool
from png_profile import require
from bounded_zip import open_zip
import runtime_mod,editor_maps
import loading_progress

def text(value,size):
    return ''.join(c if 32<=ord(c)<=126 else ' ' for c in str(value)).encode('ascii')[:size-1].ljust(size,b'\0')

def disabled_keys(path):
    """Private native preference handoff; never a runtime admission authority."""
    with Path(path).open('rb') as stream:data=stream.read(12+128*32+1)
    require(len(data)>=12 and data[:8]==b'SSADIS01','invalid disabled-mod handoff')
    count=struct.unpack_from('<I',data,8)[0]
    require(count<=128 and len(data)==12+32*count,'invalid disabled-mod count')
    keys={data[i:i+32] for i in range(12,len(data),32)}
    require(len(keys)==count,'duplicate disabled-mod key')
    return keys

@contextmanager
def catalogue_source(source,rom,cache,lease_pid,arenas):
    if source.suffix.lower()=='.ssamod':
        require(not source.is_symlink() and not getattr(source.lstat(),'st_file_attributes',0)&0x400,'runtime package links/reparse points are unsupported')
        with open_zip(source,59,runtime_mod.MAX_PACKAGE) as archive:
            info=archive.getinfo('mod.json');require(info.file_size<=4096,'runtime manifest exceeds 4096 bytes')
            manifest=json.loads(archive.read(info))
        require(isinstance(manifest,dict) and manifest.get('format')=='ssa.runtime-mod' and manifest.get('version')==2 and manifest.get('kind')=='arena','runtime browser discovery requires an arena v2 package')
        runtime_mod.validate_metadata(manifest.get('id'),manifest.get('release'),manifest.get('title'))
        def compiled(choice):return {'path':str(source.resolve()),'kind':'arena'}
        yield manifest['id'],manifest['title'],{},[('arena',None)],compiled
        return
    with source_mod.frozen_source(source,rom,cache,lease_pid=lease_pid) as (frozen,compile_choice):
        if frozen.is_file():
            profile=tool.read_json(frozen);identity='profile:'+profile['campaign'];title=source.stem;choices=[('campaign',None)]
            assets={}
            for package in [frozen.parent/p for p in profile['packages']]:
                manifest=tool.manifest(package,graph=True)
                assets.update({key:tool.read_json(tool.safe_path(package,path)) for key,path in manifest['assets'].items()})
        else:
            manifest=tool.manifest(frozen);identity=manifest['id'];title=manifest['title']
            assets={key:tool.read_json(tool.safe_path(frozen,path)) for key,path in manifest['assets'].items()}
            choices=([('replacement',None)] if manifest['overrides'] or manifest.get('graphics') or manifest.get('soundtrack') or manifest.get('sounds') else [])
            choices += [('campaign',key) for key,value in sorted(assets.items()) if value.get('format')=='ssa.campaign']
            # Keep existing campaign/replacement discovery authoritative for mixed
            # projects; standalone arena sources opt into the new consumer.
            if arenas and not choices:
                choices += [('arena',key) for key,value in sorted(assets.items()) if value.get('format')=='ssa.map' and editor_maps.arena(frozen,value,tool,draft=True)]
            require(choices,'No playable campaign, arena or graphics replacements' if arenas else 'No playable campaign or graphics replacements')
        def compiled(choice):
            kind,identity=choice
            return compile_choice(arena_id=identity,arena_package=True) if kind=='arena' else compile_choice(identity)
        yield identity,title,assets,choices,compiled

def discover(directory,rom,cache=None,progress=None,disabled=None,*,lease_pid=None,reload_sources=False,arenas=False,details=None,work=None):
    directory=Path(directory);mods=[];campaigns=[];ids=set()
    if arenas:reload_sources=True
    version=b'SSAMENU4' if arenas else b'SSAMENU3' if reload_sources else b'SSAMENU2' if disabled is not None else b'SSAMENU1'
    if not directory.exists():return version+struct.pack('<II',0,0)
    require(directory.is_dir(),'mods path must be a directory')
    sources=sorted((p for p in directory.iterdir() if
        (p.is_dir() and (p/'mod.json').is_file()) or (p.is_file() and p.suffix.lower() in ('.gro','.ssm','.ssaproj','.json',*(['.ssamod'] if arenas else [])))),key=lambda p:p.name.casefold())
    require(len(sources)<=32,'at most 32 installed mods are supported')
    if progress:progress(0,len(sources),'Scanning mods')
    for source in sources:
        title=source.stem;identity='path:'+source.name;error='';entries=[];deferred=False
        if progress:progress(len(mods),len(sources),title)
        try:
            with loading_progress.scope(lambda caption: details(len(mods),len(sources),title,caption) if details else None,
                                        work=(lambda caption,fraction: work(len(mods),len(sources),title,caption,fraction)) if work else None), \
                 catalogue_source(source,rom,cache,lease_pid,arenas) as (identity,title,assets,choices,compile_choice):
                if progress:progress(len(mods),len(sources),title)
                require(identity not in ids,'Duplicate installed mod ID');ids.add(identity)
                deferred=disabled is not None and hashlib.sha256(identity.encode()).digest() in disabled
                require(len(campaigns)+len(choices)<=64,'at most 64 installed content choices')
                for number,choice in enumerate([] if deferred else choices):
                    with loading_progress.stage(1500+8500*number//len(choices),1500+8500*(number+1)//len(choices)):
                        prepared=compile_choice(choice)
                        path=prepared['path'].encode('utf-16-le')+b'\0\0';require(len(path)<=4096,'prepared path exceeds menu limit')
                        with open_zip(prepared['path'], 59, 65 * 1024 * 1024) as archive:
                            if prepared['kind']=='campaign':
                                meta=archive.read('content/campaign.bin');count=struct.unpack_from('<H',meta,8)[0]
                                label=meta[144:272].split(b'\0',1)[0].decode('ascii')
                                names=[]
                                for i in range(count):
                                    key=meta[272+i*136:400+i*136].split(b'\0',1)[0].decode('ascii')
                                    names.append(assets.get(key,{}).get('editor',{}).get('title',key.split('/')[-1]))
                                kind=1
                            elif prepared['kind']=='arena':
                                count=0;names=[];kind=4
                                value=assets.get(choice[1],{});label=value.get('gameplay',{}).get('title') or value.get('editor',{}).get('title') or title
                            else:count=0;names=[];label=title;kind=3 if prepared['kind']=='graphics' else 2
                        entries.append(struct.pack('<III',len(mods),kind,count)+text(label,64)+path.ljust(4096,b'\0')+
                                       b''.join(text(name,64) for name in names)+bytes((16-count)*64))
                        if reload_sources:
                            origin=str(source.resolve()).encode('utf-16-le')+b'\0\0'
                            require(len(origin)<=4096,'source path exceeds menu limit')
                            entries[-1]+=origin.ljust(4096,b'\0')+text(choice[1] or '',128)
        except (ValueError,OSError,KeyError,TypeError,AttributeError,IndexError,struct.error,zipfile.BadZipFile) as exc:
            error=str(exc);entries=[];deferred=False
        campaigns.extend(entries)
        mods.append(hashlib.sha256(identity.encode()).digest()+text(title,64)+text(error,96)+
                    (struct.pack('<I',deferred) if disabled is not None or reload_sources else b''))
        if progress:progress(len(mods),len(sources),title)
    return version+struct.pack('<II',len(mods),len(campaigns))+b''.join(mods)+b''.join(campaigns)

def progress_packet(done,total,title,detail='',fraction=0):
    require(0<=done<=total<=32 and 0<=fraction<=10000 and (done<total or fraction==0),'invalid loading progress')
    return b'SSAPRG03'+struct.pack('<II',done,total)+text(title,64)+text(detail,64)+struct.pack('<I',fraction)


def main():
    p=argparse.ArgumentParser();p.add_argument('directory',type=Path);p.add_argument('--rom',required=True,type=Path)
    p.add_argument('--receipt',required=True,type=Path);p.add_argument('--cache-dir',type=Path)
    p.add_argument('--progress',type=Path);p.add_argument('--disabled-keys',type=Path)
    p.add_argument('--lease-pid',type=int);p.add_argument('--reload-sources',action='store_true');p.add_argument('--arenas',action='store_true');a=p.parse_args()
    last=[-1,0]
    def progress(done,total,title,detail='',fraction=None):
        if done!=last[0]:last[:]=[done,0]
        if fraction is not None:last[1]=max(last[1],fraction)
        if a.progress:
            try:tool.write_atomic(a.progress,progress_packet(done,total,title,detail,last[1]))
            except OSError:pass  # Optional presentation must not fail source loading.
    tool.write_atomic(a.receipt,discover(a.directory,a.rom,a.cache_dir,progress,
                                      disabled_keys(a.disabled_keys) if a.disabled_keys else None,lease_pid=a.lease_pid,reload_sources=a.reload_sources,arenas=a.arenas,work=progress))
if __name__=='__main__':main()
