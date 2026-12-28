"""Local package graph declarations; complete graph admission belongs to build profiles."""
import copy,struct
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import require
from sprite_editor import source_files,digest,bounded_updates
from catalog import schema,validate_shape
import package_resolver as resolver

MAGIC=b'SSAGRD01';MAX_STATE=1024*1024
TABLES={'declarations':{'dependencies':(2,16),'capabilities':(1,len(resolver.CAPABILITIES)),'overrides':(2,4096)}}

def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and state['kind'] in TABLES and isinstance(state['tables'],dict) and
            set(state['tables'])==set(TABLES[state['kind']]),'invalid declaration editor tables')
    def text(value):
        require(isinstance(value,str) and (not value or value.isprintable()) and len(value.encode('utf-8'))<=1024,'invalid declaration editor text')
        data=value.encode('utf-8');return struct.pack('<I',len(data))+data
    result=MAGIC+state['digest']+text(state['path'])+text(state['kind'])+struct.pack('<I',len(state['tables']))
    for name,(columns,limit) in TABLES[state['kind']].items():
        rows=state['tables'][name];require(isinstance(rows,list) and len(rows)<=limit,'declaration table exceeds row limit')
        result+=text(name)+struct.pack('<II',columns,len(rows))
        for row in rows:
            require(isinstance(row,list) and len(row)==columns,'invalid declaration row')
            for value in row:result+=text(value)
    require(len(result)<=MAX_STATE,'declaration editor state exceeds 1 MiB');return result


def unpack(data):
    require(56<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid declaration editor state');at=40
    def word():
        nonlocal at
        require(at+4<=len(data),'truncated declaration editor state');n=struct.unpack_from('<I',data,at)[0];at+=4;return n
    def text():
        nonlocal at
        n=word();require(n<=1024 and at+n<=len(data),'invalid declaration string');value=data[at:at+n].decode('utf-8');at+=n
        require(not value or value.isprintable(),'invalid declaration editor text');return value
    state=dict(digest=data[8:40],path=text(),kind=text(),tables={});count=word()
    require(state['kind'] in TABLES and count==len(TABLES[state['kind']]),'invalid declaration editor kind/count')
    for _ in range(count):
        name=text();columns=word();rows=word()
        require(name not in state['tables'] and name in TABLES[state['kind']] and columns==TABLES[state['kind']][name][0] and rows<=TABLES[state['kind']][name][1],'invalid declaration table')
        state['tables'][name]=[[text() for _ in range(columns)] for _ in range(rows)]
    require(at==len(data),'trailing declaration editor data');pack(state);return state


def context(files,tool):
    root=FrozenPath(files);m=tool.read_json(root/'mod.json')
    require(isinstance(m,dict) and isinstance(m.get('dependencies'),list) and isinstance(m.get('requiredCapabilities'),list) and
            isinstance(m.get('overrides'),dict),'invalid package declaration containers')
    require(len(m['dependencies'])<=16 and len(m['requiredCapabilities'])<=len(resolver.CAPABILITIES) and len(m['overrides'])<=4096,'declaration table exceeds limits')
    require(isinstance(m.get('assets'),dict) and len(m['assets'])<=4096,'declaration editor registry exceeds 4096 entries')
    require(not any(k.startswith('base:') for k in m['overrides']),'original wall overrides use the existing original asset editors')
    # Allow repair of invalid graph declarations while still checking all other manifest fields.
    clean=copy.deepcopy(m);clean.update(dependencies=[],requiredCapabilities=[],overrides={})
    tool.manifest(FrozenPath(dict(files,**{'mod.json':tool.dump(clean)})))
    return m


def owned(files,m,tool):
    root=FrozenPath(files);result={}
    for identity,rel in m['assets'].items():
        require(isinstance(identity,str) and tool.ID.fullmatch(identity) and identity.startswith(m['id']+':'),'asset registry must use owned IDs')
        value=tool.read_json(tool.safe_path(root,rel))
        if isinstance(value,dict) and isinstance(value.get('format'),str) and value['format'].startswith('ssa.') and value['format'][4:] in resolver.KINDS and value.get('id')==identity:
            result[identity]=value
    return result


def inspect(source,output,tool):
    files=source_files(source);m=context(files,tool)
    deps=m['dependencies'];require(all(isinstance(d,dict) and set(d)=={'id','release'} for d in deps),'dependency rows need id and release')
    state=dict(digest=digest(files),path='mod.json',kind='declarations',tables={
        'dependencies':[[d['id'],d['release']] for d in deps],
        'capabilities':[[c] for c in m['requiredCapabilities']],
        'overrides':[[k,v] for k,v in m['overrides'].items()]})
    choices=sorted(owned(files,m,tool));require(all(len(s.encode())<=1024 for s in choices),'asset ID exceeds editor string limit')
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'snapshot must be outside the mod')
    tool.write_zip(output,{'state.bin':pack(state),'capabilities.txt':'\n'.join(resolver.CAPABILITIES).encode(),'owned.txt':'\n'.join(choices).encode()})
    return 'Loaded package declarations. Local validation does not resolve other packages; validate a build profile before linking or playing.'


def plan(files,state,tool):
    require(state['digest']==digest(files),'mod changed since declarations opened; reopen it')
    require(state['path']=='mod.json' and state['kind']=='declarations','declaration target cannot change')
    m=context(files,tool);obj=copy.deepcopy(m);tables=state['tables']
    obj['dependencies']=[dict(id=row[0],release=row[1]) for row in tables['dependencies']]
    obj['requiredCapabilities']=[row[0] for row in tables['capabilities']]
    pairs=tables['overrides'];require(len({row[0] for row in pairs})==len(pairs),'duplicate override target')
    obj['overrides']=dict(pairs)
    for dep in obj['dependencies']:require(tool.NAME.fullmatch(dep['id']) and dep['id']!='base','invalid/reserved dependency ID')
    # Empty declarations also work for standalone original replacements.
    if any(obj[k] for k in ('dependencies','requiredCapabilities','overrides')):resolver.check_manifest(obj)
    assets=owned(files,m,tool)
    for target,replacement in obj['overrides'].items():
        require(tool.ID.fullmatch(target) and tool.ID.fullmatch(replacement),'invalid override asset ID')
        require(replacement in assets,'replacement must be a registered supported owned asset')
        value=assets[replacement];validate_shape(value,schema(value['format'][4:]),replacement)
        if target.startswith(m['id']+':'):
            require(target in assets and assets[target]['format']==value['format'],'local override target is missing or has a different type')
    require(not set(obj['overrides'])&set(obj['overrides'].values()),'override chains/cycles are unsupported')
    updates={} if obj==m else {'mod.json':tool.dump(obj)}
    bounded_updates(files,updates,tool)
    return updates,('Validated local declarations only. Use Validate profile to check dependency availability, exact releases, '
        'reachability/cycles, external target types, conflicting winners and full campaign admission. Assets and package identity fields are unchanged.')


def edit(source,request,tool,check=False):
    with Path(request).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    source=Path(source);before=source_files(source);updates,info=plan(before,state,tool)
    require(source_files(source)==before,'mod changed during declaration validation; retry')
    if check:return info
    if updates:
        source=source.resolve()
        if source.is_dir():tool.commit_files(source,{tool.safe_path(source,k):v for k,v in updates.items()})
        else:tool.write_source_zip(source,dict(before,**updates))
    return 'Saved package declarations.\n'+info


def has_graph(root,tool):
    m=tool.read_json(root/'mod.json')
    return isinstance(m,dict) and bool(m.get('dependencies') or m.get('requiredCapabilities') or
        any(not k.startswith('base:') for k in m.get('overrides',{})))


def archive_validation(files,tool):
    """Editable graph packages are drafts; no unresolved graph is certified runnable."""
    m=context(files,tool);state=dict(digest=digest(files),path='mod.json',kind='declarations',tables={
        'dependencies':[[d['id'],d['release']] for d in m['dependencies']],
        'capabilities':[[c] for c in m['requiredCapabilities']], 'overrides':list(map(list,m['overrides'].items()))})
    state=unpack(pack(state));plan(files,state,tool)
    root=FrozenPath(files)
    for identity,rel in m['assets'].items():
        obj=tool.read_json(tool.safe_path(root,rel));require(isinstance(obj,dict) and isinstance(obj.get('format'),str),'invalid source definition')
        kind=obj['format'].removeprefix('ssa.')
        require(obj.get('id')==identity and kind in tool.TEMPLATES,'invalid source definition')
        validate_shape(obj,schema(kind),rel);tool.check_payload_paths(root,obj)
    return {'result':'pass','scope':'dependency-authoring-draft','assets':len(m['assets']),'errors':[],
            'warnings':['Local declarations and definition shapes only. Validate a build profile before linking or playing.'],'runtimeReady':False}


def export(source,output,tool):
    require(output.suffix.lower()=='.gro','new dependency packages use .gro')
    require(not output.resolve().is_relative_to(source.resolve()),'write exports outside the source package')
    before=source_files(source);archive_validation(before,tool)
    from flat_mod import ARCHIVES
    require(not any(n.lower().endswith(ARCHIVES) for n in before),'dependency source export requires flat files; flatten before adding declarations')
    require(source_files(source)==before,'mod changed during dependency export; retry')
    tool.write_source_zip(output,before)
    return 'Saved editable dependency package: '+str(output)+'. Validate a build profile before linking or playing.'



