"""Package display metadata only; preserve IDs, content and dependency graphs."""
import copy,struct
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import require
from sprite_editor import source_files,digest,bounded_updates
from runtime_mod import validate_metadata

MAGIC=b'SSAPED01';MAX_STATE=65536
FIELDS=['id','title','release']
TABLES={'package':{'fields':(2,3)}}


def context(files,tool):
    root=FrozenPath(files)
    try:m=tool.manifest(root)
    except ValueError:m=tool.manifest(root,graph=True)
    return m


def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and state['kind'] in TABLES and isinstance(state['tables'],dict) and
            set(state['tables'])==set(TABLES[state['kind']]),'invalid package editor tables')
    def text(value):
        require(isinstance(value,str) and (not value or value.isprintable()) and len(value.encode('utf-8'))<=1024,'invalid package editor text')
        data=value.encode('utf-8');return struct.pack('<I',len(data))+data
    result=MAGIC+state['digest']+text(state['path'])+text(state['kind'])+struct.pack('<I',len(state['tables']))
    for name,(columns,limit) in TABLES[state['kind']].items():
        rows=state['tables'][name];require(isinstance(rows,list) and len(rows)<=limit,'package table exceeds row limit')
        result+=text(name)+struct.pack('<II',columns,len(rows))
        for row in rows:
            require(isinstance(row,list) and len(row)==columns,'invalid package row')
            for value in row:result+=text(value)
    require(len(result)<=MAX_STATE,'package editor state exceeds 64 KiB');return result


def unpack(data):
    require(56<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid package editor state');at=40
    def word():
        nonlocal at
        require(at+4<=len(data),'truncated package editor state');n=struct.unpack_from('<I',data,at)[0];at+=4;return n
    def text():
        nonlocal at
        n=word();require(n<=1024 and at+n<=len(data),'invalid package string');value=data[at:at+n].decode('utf-8');at+=n
        require(not value or value.isprintable(),'invalid package editor text');return value
    state=dict(digest=data[8:40],path=text(),kind=text(),tables={});count=word()
    require(state['kind'] in TABLES and count==len(TABLES[state['kind']]),'invalid package editor kind/count')
    for _ in range(count):
        name=text();columns=word();rows=word()
        require(name not in state['tables'] and name in TABLES[state['kind']] and columns==TABLES[state['kind']][name][0] and rows<=TABLES[state['kind']][name][1],'invalid package table')
        state['tables'][name]=[[text() for _ in range(columns)] for _ in range(rows)]
    require(at==len(data),'trailing package editor data');pack(state);return state



def inspect(source,output,tool):
    files=source_files(source);m=context(files,tool)
    state=dict(digest=digest(files),path='mod.json',kind='package',tables={'fields':[[k,m[k]] for k in FIELDS]})
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'snapshot must be outside the mod')
    tool.write_zip(output,{'state.bin':pack(state)})
    return 'Loaded package title and release. Package ID is read-only.'


def plan(files,state,tool):
    require(state['digest']==digest(files),'mod changed since package settings opened; reopen it')
    original=context(files,tool)
    require(state['path']=='mod.json' and state['kind']=='package' and [r[0] for r in state['tables']['fields']]==FIELDS,'package properties cannot be added, removed or renamed')
    values=dict(state['tables']['fields'])
    require(values['id']==original['id'],'package ID is read-only; assets and dependencies are not renamed')
    validate_metadata(values['id'],values['release'],values['title'])
    obj=copy.deepcopy(original);obj.update(title=values['title'],release=values['release'])
    updates={} if obj==original else {'mod.json':tool.dump(obj)}
    bounded_updates(files,updates,tool);context(dict(files,**updates),tool)
    return updates,'Validated package metadata. Compile/export for content admission. Exported identity changes with metadata; existing checkpoints are not migrated.'


def edit(source,request,tool,check=False):
    with Path(request).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    source=Path(source);before=source_files(source);updates,info=plan(before,state,tool)
    if check:return info
    require(source_files(source)==before,'mod changed during package validation; retry')
    if updates:
        source=source.resolve()
        if source.is_dir():tool.commit_files(source,{tool.safe_path(source,k):v for k,v in updates.items()})
        else:tool.write_source_zip(source,dict(before,**updates))
    return 'Saved package title and release.\n'+info
