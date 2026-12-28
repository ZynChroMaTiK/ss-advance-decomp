"""Flatten legacy editable map/resource containers without changing authored art."""
from pathlib import Path
import tempfile
import map_source
from png_profile import require

ARCHIVES=('.zip','.gro','.ssm','.ssaproj','.ssamod')

def canonical_entries(entries,tool):
    if not any(name.lower().endswith(ARCHIVES) for name in entries):return entries
    with tempfile.TemporaryDirectory(prefix='ssa-flat-mod-') as temp:
        root=Path(temp)/'mod';root.mkdir()
        for name,data in entries.items():tool.write_atomic(tool.safe_path(root,name),data)
        manifest=tool.manifest(root);changes={};removed=set();names={name.casefold():name for name in entries}
        for rel in manifest['assets'].values():
            obj=tool.read_json(root/rel)
            if obj['format']!='ssa.map' or not obj.get('sourceMap'):continue
            old=obj['sourceMap'];text=map_source.read_source(entries[old]);new=str(Path(old).with_suffix('.udmf')).replace('\\','/')
            data=map_source.encode_source(text)
            existing=names.get(new.casefold())
            if existing is not None:new=existing
            require(new==old or new not in entries or entries[new]==data,'flat map path already contains different data: '+new)
            require(new not in changes or changes[new]==data,'conflicting flat map source: '+new)
            changes[new]=data;names[new.casefold()]=new
            if old!=new:removed.add(old);obj['sourceMap']=new;changes[rel]=tool.dump(obj)
        for name in removed:tool.safe_path(root,name).unlink()
        for name,data in changes.items():tool.write_atomic(tool.safe_path(root,name),data)
        tool.refresh_resources(root)
        result={p.relative_to(root).as_posix():p.read_bytes() for p in root.rglob('*') if p.is_file()}
        nested=[p for p in result if p.lower().endswith(ARCHIVES)]
        require(not nested,'unrecognized nested archive; move it outside the mod: '+', '.join(nested))
        require(len(result)<=4096 and all(len(data)<=tool.MAX_FILE for data in result.values()) and
                sum(map(len,result.values()))<=tool.MAX_PROJECT,'flattened mod exceeds source limits')
        report=tool.validate(root);require(not report['errors'],'\n'.join(report['errors']))
        return result

def flatten(source,tool,backup=None):
    """Explicit, rechecked in-place migration; folders use the recovery journal."""
    import source_mod
    source=Path(source)
    require(not source.is_symlink() and not getattr(source.lstat(),'st_file_attributes',0)&0x400,
            'mod source links/reparse points are unsupported')
    source=source.resolve()
    require(source.is_dir() or source.suffix.lower() in ('.gro','.ssm','.ssaproj'),'select an editable mod folder/archive')
    with tempfile.TemporaryDirectory(prefix='ssa-flat-migrate-') as temp:
        _,before=source_mod.snapshot(source,Path(temp)/'before')
        after=canonical_entries(before,tool)
        if after==before:return 'Mod already uses flat editable files.'
        _,current=source_mod.snapshot(source,Path(temp)/'check')
        require(current==before,'mod changed during migration; save/close other editors and retry')
        if backup:
            backup=Path(backup).resolve()
            require(not backup.exists() and backup!=source and not backup.is_relative_to(source),'backup must be a new file outside the mod')
            if source.is_dir():tool.write_source_zip(backup,before)
            else:tool.write_atomic(backup,source.read_bytes())
        if source.is_dir():
            updates={source/p:data for p,data in after.items() if before.get(p)!=data}
            updates.update({source/p:None for p in before.keys()-after.keys()});tool.commit_files(source,updates)
        else:tool.write_source_zip(source,after)
    return f'Flattened editable mod: {source}. Map text and authored artwork retained.'
