"""Bounded build-profile controls; source packages are immutable inputs."""
import copy,hashlib,os,stat,struct,tempfile
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import require
from sprite_editor import digest as files_digest
import package_resolver as resolver

MAGIC=b'SSAPRF01';MAX_STATE=1024*1024;MAX_REPORT=4*1024*1024;ZERO=bytes(32)
TABLES={'profile':{'fields':(2,1),'packages':(1,16),'winners':(2,4096)}}


def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and isinstance(state['review'],bytes) and len(state['review'])==32 and state['kind'] in TABLES and isinstance(state['tables'],dict) and
            set(state['tables'])==set(TABLES[state['kind']]),'invalid profile editor tables')
    def text(value):
        require(isinstance(value,str) and (not value or value.isprintable()) and len(value.encode('utf-8'))<=1024,'invalid profile editor text')
        data=value.encode('utf-8');return struct.pack('<I',len(data))+data
    result=MAGIC+state['digest']+state['review']+text(state['path'])+text(state['kind'])+struct.pack('<I',len(state['tables']))
    for name,(columns,limit) in TABLES[state['kind']].items():
        rows=state['tables'][name];require(isinstance(rows,list) and len(rows)<=limit,'profile table exceeds row limit')
        result+=text(name)+struct.pack('<II',columns,len(rows))
        for row in rows:
            require(isinstance(row,list) and len(row)==columns,'invalid profile row')
            for value in row:result+=text(value)
    require(len(result)<=MAX_STATE,'profile editor state exceeds 1 MiB');return result


def unpack(data):
    require(88<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid profile editor state');at=72
    def word():
        nonlocal at
        require(at+4<=len(data),'truncated profile editor state');n=struct.unpack_from('<I',data,at)[0];at+=4;return n
    def text():
        nonlocal at
        n=word();require(n<=1024 and at+n<=len(data),'invalid profile string');value=data[at:at+n].decode('utf-8');at+=n
        require(not value or value.isprintable(),'invalid profile editor text');return value
    state=dict(digest=data[8:40],review=data[40:72],path=text(),kind=text(),tables={});count=word()
    require(state['kind'] in TABLES and count==len(TABLES[state['kind']]),'invalid profile editor kind/count')
    for _ in range(count):
        name=text();columns=word();rows=word()
        require(name not in state['tables'] and name in TABLES[state['kind']] and columns==TABLES[state['kind']][name][0] and rows<=TABLES[state['kind']][name][1],'invalid profile table')
        state['tables'][name]=[[text() for _ in range(columns)] for _ in range(rows)]
    require(at==len(data),'trailing profile editor data');pack(state);return state


def path_guard(path):
    for part in (path,*path.parents):
        if part.exists() or part.is_symlink():
            status=part.lstat();require(not part.is_symlink() and not getattr(status,'st_file_attributes',0)&0x400,'profile path links/reparse points are unsupported')


def shape(obj):
    require(isinstance(obj,dict) and set(obj)=={'format','version','packages','campaign','overrides'} and
            obj['format']=='ssa.build-profile' and type(obj['version']) is int and obj['version']==1,'select an SSA build profile')
    require(isinstance(obj['packages'],list) and len(obj['packages'])<=16 and all(isinstance(p,str) and p for p in obj['packages']),'profile needs at most 16 nonempty package paths')
    require(isinstance(obj['campaign'],str) and isinstance(obj['overrides'],dict) and len(obj['overrides'])<=4096 and
            all(isinstance(k,str) and isinstance(v,str) for k,v in obj['overrides'].items()),'invalid campaign/override choices')
    return obj


def original(path,tool):
    path=Path(path).absolute();require(path.suffix.lower()=='.json','build profiles use .json')
    path_guard(path);require(path.parent.is_dir(),'profile parent directory must exist')
    data=None
    if path.exists():
        status=path.stat();require(stat.S_ISREG(status.st_mode) and status.st_size<=MAX_STATE,'profile must be a regular JSON file within 1 MiB')
        with path.open('rb') as stream:data=stream.read(status.st_size+1)
        require(len(data)==status.st_size,'profile changed while reading')
        obj=shape(tool.parse_json(data.decode('utf-8')))
    else:obj=dict(format='ssa.build-profile',version=1,packages=[],campaign='',overrides={})
    token=hashlib.sha256(b'SSAPROF1'+(b'absent' if data is None else b'present'+data)).digest()
    return path,data,obj,token


def paths(profile,obj):
    sources=[(profile.parent/p).absolute() for p in obj['packages']]
    require(len({str(p.resolve()).casefold() for p in sources})==len(sources),'duplicate package source')
    for source in sources:
        require(profile.resolve()!=source.resolve() and not profile.resolve().is_relative_to(source.resolve()),'profile must be outside every selected source package')
    return sources


def output_guard(output,profile,obj):
    require(output is not None and Path(output).resolve()!=profile.resolve(),'editor output must not replace the profile')
    path_guard(Path(output).absolute())
    for source in paths(profile,obj):
        require(Path(output).resolve()!=source.resolve() and not Path(output).resolve().is_relative_to(source.resolve()),'editor output would modify a source package')


def tables(obj):
    return {'fields':[['campaign',obj['campaign']]],'packages':[[p] for p in obj['packages']],'winners':[[k,v] for k,v in obj['overrides'].items()]}


def inspect(profile,output,tool):
    path,_,obj,token=original(profile,tool);output_guard(output,path,obj)
    state=dict(digest=token,review=ZERO,path=str(path),kind='profile',tables=tables(obj))
    tool.write_zip(output,{'state.bin':pack(state)})
    return 'Loaded build profile. Scan packages for campaign and declared override choices, then Validate.'


def candidate(state,path,tool):
    profile,data,old,token=original(path,tool)
    require(state['path']==str(profile) and state['digest']==token,'profile changed since the editor opened; reopen it')
    require(state['kind']=='profile' and [r[0] for r in state['tables']['fields']]==['campaign'],'profile fields cannot be added, removed or renamed')
    winners=state['tables']['winners'];require(len({r[0] for r in winners})==len(winners),'duplicate override target')
    obj=shape(dict(format='ssa.build-profile',version=1,packages=[r[0] for r in state['tables']['packages']],
                   campaign=state['tables']['fields'][0][1],overrides=dict(winners)))
    paths(profile,obj);return profile,data,old,obj


def collect(profile,obj,tool):
    require(obj['packages'],'select 1..16 package paths')
    sources=paths(profile,obj);logical={};total=0;campaigns=[];targets=set();winners=set();lines=[];declarations=0
    for number,source in enumerate(sources):
        path_guard(source)
        files=resolver.snapshot(source,FrozenPath({}),tool,materialize=False)
        total+=sum(map(len,files.values()));require(total<=tool.MAX_PROJECT,'combined source packages exceed 256 MiB')
        prefix=f'packages/{number:03}/';logical.update({prefix+n:data for n,data in files.items()})
        root=FrozenPath(files);raw=tool.read_json(root/'mod.json')
        require(isinstance(raw,dict) and isinstance(raw.get('assets'),dict) and len(raw['assets'])<=4096 and
                isinstance(raw.get('overrides'),dict) and len(raw['overrides'])<=4096,'profile registry/declarations exceed 4096 rows')
        m=tool.manifest(root,graph=True)
        lines.append(m['id']+' '+m['release']+' - '+str(source))
        for dep in m['dependencies']:lines.append('  requires '+dep['id']+' '+dep['release'])
        for target,replacement in m['overrides'].items():
            declarations+=1;require(declarations<=4096,'too many declared overrides for profile editor')
            targets.add(target);winners.add(replacement);lines.append('  declares '+target+' -> '+replacement)
        for identity,rel in m['assets'].items():
            value=tool.read_json(tool.safe_path(root,rel))
            if isinstance(value,dict) and value.get('format')=='ssa.campaign' and value.get('id')==identity:campaigns.append(identity)
        require(len(campaigns)<=4096 and len('\n'.join(lines).encode())<=MAX_REPORT,'profile scan exceeds report limits')
    for choice in campaigns+list(targets)+list(winners):
        require(isinstance(choice,str) and choice.isprintable() and len(choice.encode())<=1024,'invalid profile choice')
    normalized=dict(obj,packages=[f'packages/{n:03}' for n in range(len(sources))]);logical['profile.json']=tool.dump(normalized)
    token=hashlib.sha256(str(profile.resolve()).encode()+b'\0'+tool.dump(obj)+files_digest(logical)).digest()
    return logical,token,{'campaigns':sorted(set(campaigns)),'targets':sorted(targets),'winners':sorted(winners)},lines


def compile_frozen(logical,tool):
    with tempfile.TemporaryDirectory(prefix='ssa-profile-check-') as temp:
        root=Path(temp)
        for name,data in logical.items():tool.write_atomic(tool.safe_path(root,name),data)
        return resolver.build(root/'profile.json',tool,frozen_files=logical)[1]


def publish(path,data,tool,new):
    if not new:tool.write_atomic(path,data);return
    # Atomic create-only publication: a newly occupied destination is preserved.
    fd,name=tempfile.mkstemp(prefix='.ssa-profile-',dir=path.parent)
    try:
        with os.fdopen(fd,'wb') as stream:stream.write(data);stream.flush();os.fsync(stream.fileno())
        os.link(name,path)
    finally:os.unlink(name)


def edit(profile,request,tool,mode,output=None):
    require(mode in ('scan','check','save'),'invalid profile operation')
    with Path(request).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    path,data,old,obj=candidate(state,profile,tool)
    if mode!='save':output_guard(output,path,old);output_guard(output,path,obj)
    logical,review,choices,lines=collect(path,obj,tool)
    if mode=='save':require(state['review']!=ZERO and state['review']==review,'profile/package choices changed since validation; Validate again')
    if mode!='scan':
        lock=compile_frozen(logical,tool);lines+=['','Linked package order: '+' -> '.join(lock['order'])]
        lines+=['Selected '+k+' -> '+v for k,v in lock['overrides'].items()]
    else:lines+=['','Scan only. Validate compiles the full linked campaign.']
    require(len('\n'.join(lines).encode())<=MAX_REPORT,'profile report exceeds 4 MiB')
    # Recheck the profile and every selected package after scan/compilation.
    candidate(state,path,tool)
    require(collect(path,obj,tool)[1]==review,'source packages changed during validation; retry')
    candidate(state,path,tool)
    if mode!='save':
        result=copy.deepcopy(state);result['review']=review if mode=='check' else ZERO
        tool.write_zip(output,{'state.bin':pack(result),'report.txt':'\n'.join(lines).encode(),
                               **{k+'.txt':'\n'.join(v).encode() for k,v in choices.items()}})
        return '\n'.join(lines)
    if obj!=old or data is None:publish(path,tool.dump(obj),tool,data is None)
    return 'Saved build profile. Source packages are unchanged.\n'+'\n'.join(lines)
