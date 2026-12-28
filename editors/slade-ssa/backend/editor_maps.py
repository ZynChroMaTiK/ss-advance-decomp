"""Private inspector routing; public campaign compilation never admits arenas."""
from frozen_files import FrozenPath
import map_source,map_compiler

def arena(root,obj,tool,*,draft=False):
    if isinstance(obj.get('gameplay'),dict) and 'arenaRespawn' in obj['gameplay']:return True
    if not obj.get('sourceMap'):return False
    try:source=map_source.parse(map_source.read_source(tool.safe_path(root,obj['sourceMap']).read_bytes()))
    except (ValueError,OSError):
        if draft:return False # Preserve existing entry/artwork editing of incomplete drafts.
        raise
    return any(t.get('type') in (2,3) for t in source['thing'])

def compile_map(root,identity,tool):
    m=tool.manifest(root);obj=tool.read_json(tool.safe_path(root,m['assets'][identity]))
    competitive=arena(root,obj,tool)
    return map_compiler._compile_map(root,identity,tool,campaign=not competitive,arena=competitive)

def validate_arenas(files,changed_ids,tool):
    """Compile only arena consumers of edited definitions, through typed references.

    Ordinary draft/campaign workflows retain their prior validation contracts.
    This function only reads candidate bytes; publication still belongs to each
    inspector's digest recheck and existing folder/GRO transaction.
    """
    root=FrozenPath(files)
    try:m=tool.manifest(root)
    except ValueError:m=tool.manifest(root,graph=True)
    assets={}
    for key,path in m['assets'].items():
        try:value=tool.read_json(tool.safe_path(root,path))
        except (ValueError,OSError):continue # Unrelated incomplete drafts remain editable.
        if isinstance(value,dict):assets[key]=value
    changed=set(changed_ids);checked=[]
    class LocalTool:
        def manifest(self,unused):return m
        def __getattr__(self,key):return getattr(tool,key)
    def refs(value):
        kind=value.get('format','')
        if kind=='ssa.family':return [ref for field in ('materials','aliases') if isinstance(value.get(field),dict) for ref in value[field].values()]
        if kind=='ssa.map':return [value.get(k,'') for k in ('family','palette','sky')]
        if kind in ('ssa.object','ssa.enemy','ssa.pickup','ssa.animation'):
            return [value.get(k,'') for k in ('sprite','animation')]
        return []
    for identity,obj in assets.items():
        if obj.get('format')!='ssa.map' or not arena(root,obj,tool,draft=True):continue
        pending=[identity,*refs(obj)];seen=set()
        if obj.get('sourceMap'):
            try:
                source=map_source.parse(map_source.read_source(tool.safe_path(root,obj['sourceMap']).read_bytes()))
                pending.extend(t.get('user_ssa_definition','') for t in source['thing'] if t.get('type') in (100,101,102))
            except (ValueError,OSError):pass # Known map/family/sky consumers still compile and reject below.
        while pending:
            key=pending.pop()
            if not isinstance(key,str) or key in seen or key not in assets:continue
            seen.add(key);pending.extend(refs(assets[key]))
        if changed & seen:
            compile_map(root,identity,LocalTool());checked.append(identity)
    return checked
