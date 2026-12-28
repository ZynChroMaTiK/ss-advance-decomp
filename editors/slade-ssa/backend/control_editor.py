"""Existing map movers, switch bindings and teleport settings; no new behaviors."""
import copy,struct
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import require
from sprite_editor import source_files,digest,bounded_updates
from audio_editor import integer
import map_source,map_references,map_compiler

MAGIC=b'SSACTL01';MAX_STATE=65536
TABLES={'controls':{'movers':(8,25),'switches':(4,16),'teleports':(4,16)}}
KEYS={'movers':['sector','kind','lower','upper','speed','waitTicks','radius'],'switches':['id','line','onTexture','movers'],'teleports':['sector','x','y','angle']}


def context(files,path,tool):
    root=FrozenPath(files)
    try:m=tool.manifest(root)
    except ValueError:m=tool.manifest(root,graph=True)
    require(path in m['assets'].values(),'select a registered map definition')
    obj=tool.read_json(tool.safe_path(root,path));tool.validate_shape(obj,tool.schema('map'))
    require(m['assets'].get(obj['id'])==path and obj['sourceMap'],'select a registered authored map')
    require(not obj['netricsa'],'custom NETRICSA remains unsupported')
    cfg=obj.get('gameplay',{});require(isinstance(cfg,dict),'gameplay must be an object')
    for name,keys in KEYS.items():
        rows=cfg.get(name,[]);require(isinstance(rows,list) and len(rows)<=TABLES['controls'][name][1],'control row limit exceeded')
        require(all(isinstance(row,dict) and set(row)<=set(keys) for row in rows),'unsupported '+name+' fields')
    source=map_source.parse(map_source.read_source(tool.safe_path(root,obj['sourceMap']).read_bytes()))
    return root,m,obj,source


def display_ref(value):
    require(type(value) is int or isinstance(value,str),'invalid geometry reference')
    return ('index:' if type(value) is int else 'id:')+str(value)


def tables(obj):
    result={};cfg=obj.get('gameplay',{})
    for name,keys in KEYS.items():
        result[name]=[]
        for i,row in enumerate(cfg.get(name,[])):
            values=[str(i)] if name=='movers' else []
            for key in keys:
                value=row.get(key,'')
                if key in ('sector','line'):value=display_ref(value)
                elif key=='movers':
                    value=row.get(key,[]);require(isinstance(value,list) and all(type(v) is int for v in value),'invalid mover targets');value=','.join(map(str,value))
                else:value=str(value)
                values.append(value)
            result[name].append(values)
    return result


def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and state['kind'] in TABLES and isinstance(state['tables'],dict) and
            set(state['tables'])==set(TABLES[state['kind']]),'invalid control editor tables')
    def text(value):
        require(isinstance(value,str) and (not value or value.isprintable()) and len(value.encode('utf-8'))<=1024,'invalid control editor text')
        data=value.encode('utf-8');return struct.pack('<I',len(data))+data
    result=MAGIC+state['digest']+text(state['path'])+text(state['kind'])+struct.pack('<I',len(state['tables']))
    for name,(columns,limit) in TABLES[state['kind']].items():
        rows=state['tables'][name];require(isinstance(rows,list) and len(rows)<=limit,'control table exceeds row limit')
        result+=text(name)+struct.pack('<II',columns,len(rows))
        for row in rows:
            require(isinstance(row,list) and len(row)==columns,'invalid control row')
            for value in row:result+=text(value)
    require(len(result)<=MAX_STATE,'control editor state exceeds 64 KiB');return result


def unpack(data):
    require(56<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid control editor state');at=40
    def word():
        nonlocal at
        require(at+4<=len(data),'truncated control editor state');n=struct.unpack_from('<I',data,at)[0];at+=4;return n
    def text():
        nonlocal at
        n=word();require(n<=1024 and at+n<=len(data),'invalid control string');value=data[at:at+n].decode('utf-8');at+=n
        require(not value or value.isprintable(),'invalid control editor text');return value
    state=dict(digest=data[8:40],path=text(),kind=text(),tables={});count=word()
    require(state['kind'] in TABLES and count==len(TABLES[state['kind']]),'invalid control editor kind/count')
    for _ in range(count):
        name=text();columns=word();rows=word()
        require(name not in state['tables'] and name in TABLES[state['kind']] and columns==TABLES[state['kind']][name][0] and rows<=TABLES[state['kind']][name][1],'invalid control table')
        state['tables'][name]=[[text() for _ in range(columns)] for _ in range(rows)]
    require(at==len(data),'trailing control editor data');pack(state);return state


def inspect(source,path,output,tool):
    files=source_files(source);root,m,obj,geometry=context(files,path,tool)
    choices={name:['id:'+value for value in map_references.index(geometry[kind])] for name,kind in [('sectors','sector'),('lines','linedef')]}
    family=tool.read_json(tool.safe_path(root,m['assets'][obj['family']]));tool.validate_shape(family,tool.schema('family'))
    choices['textures']=sorted(family['aliases'])
    state=dict(digest=digest(files),path=path,kind='controls',tables=tables(obj))
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'snapshot output must be outside the mod')
    tool.write_zip(output,{'state.bin':pack(state),**{key+'.txt':'\n'.join(values).encode() for key,values in choices.items()}})
    return 'Loaded existing map controls. Mover indices stay fixed; geometry is read-only.'


def plan(files,state,tool):
    require(digest(files)==state['digest'],'mod changed since the control editor opened; reopen it')
    root,m,original,geometry=context(files,state['path'],tool);require(state['kind']=='controls','control editor kind changed')
    obj=copy.deepcopy(original);cfg=obj.setdefault('gameplay',{});old=tables(original)
    def reference(value,kind):
        if value.startswith('id:'):
            value=value[3:];require(value in map_references.index(geometry[kind]),'unknown geometry identity');return value
        require(value.startswith('index:'),'geometry reference must start with id: or index:')
        return integer(value[6:],0,len(geometry[kind])-1)
    for name,keys in KEYS.items():
        rows=state['tables'][name];converted=[]
        for i,row in enumerate(rows):
            if name=='movers':require(row[0]==str(i),'mover rows cannot be reordered or removed from the middle')
            if i<len(old[name]) and row==old[name][i]:converted.append(copy.deepcopy(cfg[name][i]));continue
            record={}
            for key,value in zip(keys,row[1:] if name=='movers' else row):
                if key in ('sector','line'):value=reference(value,'sector' if key=='sector' else 'linedef')
                elif key=='movers':
                    value=[] if not value else [integer(part.strip(),0,24) for part in value.split(',')]
                    require(len(value)==len(set(value)),'mover targets must be unique')
                elif key in ('lower','upper','speed','waitTicks','radius','x','y','angle'):
                    if value=='' and name=='movers':continue
                    value=integer(value,-32000,32000)
                record[key]=value
            converted.append(record)
        if rows!=old[name]:
            if converted:cfg[name]=converted
            else:cfg.pop(name,None)
    if not cfg and 'gameplay' not in original:obj.pop('gameplay')
    updates={} if obj==original else {state['path']:tool.dump(obj)};bounded_updates(files,updates,tool)
    require(not m['overrides'],'maps with replacement overrides require a resolved local project before control editing')
    class LocalTool:
        def manifest(self,unused):return m
        def __getattr__(self,name):return getattr(tool,name)
    compiled=map_compiler._compile_map(FrozenPath(dict(files,**updates)),obj['id'],LocalTool(),campaign=True)
    return updates,compiled,'Validated map geometry and existing mover/switch/teleport rules.\nCompile the campaign/linked build for aggregate resources and native admission.'


def edit(source,request,tool,check=False):
    with Path(request).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    source=Path(source);before=source_files(source);updates,_,info=plan(before,state,tool)
    if check:return info
    require(source_files(source)==before,'mod changed during control validation; retry')
    if updates:
        source=source.resolve()
        if source.is_dir():tool.commit_files(source,{tool.safe_path(source,k):v for k,v in updates.items()})
        else:tool.write_source_zip(source,dict(before,**updates))
    return 'Saved map controls.\n'+info


