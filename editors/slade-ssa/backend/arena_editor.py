"""Arena settings and saved-source editor actions; no runtime format changes."""
import copy,os,socket,struct,subprocess,tempfile
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import require
from sprite_editor import source_files,digest,bounded_updates
import editor_maps,map_source,map_compiler

MAGIC=b'SSAARE01';MAX_STATE=65536
FIELDS=['mapId','playerStarts','itemPads','itemSchedule']

def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and state['kind']=='arena' and
            set(state['tables'])=={'fields'} and len(state['tables']['fields'])==4,'invalid arena settings table')
    def text(value):
        require(isinstance(value,str) and (not value or value.isprintable()) and len(value.encode('utf-8'))<=1024,'invalid arena text')
        data=value.encode('utf-8');return struct.pack('<I',len(data))+data
    result=MAGIC+state['digest']+text(state['path'])+text(state['kind'])+struct.pack('<I',1)+text('fields')+struct.pack('<II',2,4)
    for row in state['tables']['fields']:
        require(isinstance(row,list) and len(row)==2,'invalid arena row')
        result+=b''.join(text(v) for v in row)
    require(len(result)<=MAX_STATE,'arena settings exceed 64 KiB');return result

def unpack(data):
    require(56<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid arena settings');at=40
    def word():
        nonlocal at
        require(at+4<=len(data),'truncated arena settings');v=struct.unpack_from('<I',data,at)[0];at+=4;return v
    def text():
        nonlocal at
        n=word();require(n<=1024 and at+n<=len(data),'invalid arena string');v=data[at:at+n].decode('utf-8');at+=n;return v
    state=dict(digest=data[8:40],path=text(),kind=text(),tables={})
    require(word()==1 and text()=='fields' and word()==2 and word()==4,'invalid arena table layout')
    state['tables']['fields']=[[text(),text()] for _ in range(4)]
    require(at==len(data),'trailing arena settings');pack(state);return state

def context(files,path,tool):
    root=FrozenPath(files);m=tool.manifest(root)
    require(path in m['assets'].values(),'select a registered arena map definition')
    obj=tool.read_json(tool.safe_path(root,path));tool.validate_shape(obj,tool.schema('map'))
    require(m['assets'].get(obj['id'])==path and editor_maps.arena(root,obj,tool),'place arena player starts in this map first')
    source=map_source.parse(map_source.read_source(tool.safe_path(root,obj['sourceMap']).read_bytes()))
    starts=sum(t.get('type')==2 for t in source['thing']);pads=sum(t.get('type')==3 for t in source['thing'])
    rows=[[k,v] for k,v in zip(FIELDS,[obj['id'],str(starts),str(pads),str(obj.get('gameplay',{}).get('arenaRespawn',0))])]
    return root,m,obj,rows

def maps(source,tool):
    files=source_files(source);root=FrozenPath(files);m=tool.manifest(root);result=[]
    for identity,path in m['assets'].items():
        value=tool.read_json(tool.safe_path(root,path))
        if isinstance(value,dict) and value.get('format')=='ssa.map' and editor_maps.arena(root,value,tool,draft=True):result.append(identity)
    return '\n'.join(sorted(result))

def inspect(source,path,output,tool):
    files=source_files(source);_,_,_,rows=context(files,path,tool)
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'snapshot must be outside the mod')
    tool.write_zip(output,{'state.bin':pack(dict(digest=digest(files),path=path,kind='arena',tables={'fields':rows}))})
    return 'Loaded arena counts and original item schedule. Counts are derived from map placements.'

def plan(files,state,tool):
    require(state['digest']==digest(files),'mod changed since arena settings opened; reopen it')
    root,m,original,old=context(files,state['path'],tool);rows=state['tables']['fields']
    require(state['kind']=='arena' and [r[0] for r in rows]==FIELDS and rows[:3]==old[:3],'arena map identity and placement counts are read-only')
    value=rows[3][1];require(value in ('0','12','13','14','15'),'select none or an original arena schedule 12..15')
    obj=copy.deepcopy(original)
    if value!=old[3][1]:
        cfg=obj.setdefault('gameplay',{})
        if value=='0':cfg.pop('arenaRespawn',None)
        else:cfg['arenaRespawn']=int(value)
        if not cfg and 'gameplay' not in original:obj.pop('gameplay')
    updates={} if obj==original else {state['path']:tool.dump(obj)}
    bounded_updates(files,updates,tool)
    editor_maps.compile_map(FrozenPath(dict(files,**updates)),obj['id'],tool)
    return updates,f'Validated arena: {old[1][1]} player starts and {old[2][1]} item pads. Original schedule only; full native admission occurs when playing.'

def edit(source,request,tool,check=False):
    with Path(request).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    before=source_files(source);updates,info=plan(before,state,tool)
    if check:return info
    require(source_files(source)==before,'mod changed during arena validation; retry')
    if updates:
        source=Path(source).resolve()
        if source.is_dir():tool.commit_files(source,{tool.safe_path(source,k):v for k,v in updates.items()})
        else:tool.write_source_zip(source,dict(before,**updates))
    return 'Saved arena settings.\n'+info

def export(source,identity,output,tool,*,runtime=False):
    source=Path(source);output=Path(output)
    extension='.ssamod' if runtime else '.zip'
    require(output.suffix.lower()==extension and not output.resolve().is_relative_to(source.resolve()),'save the '+extension+' outside the authoring mod')
    before=source_files(source)
    manifest=tool.manifest(FrozenPath(before))
    require(isinstance(identity,str) and identity in manifest['assets'],'select a registered arena map ID')
    if runtime:require(not any(manifest.get(k) for k in ('dependencies','overrides','graphics','soundtrack','sounds')),'arena packages do not admit linked sources or original replacement banks')
    with tempfile.TemporaryDirectory(prefix='ssa-arena-export-') as tmp:
        root=Path(tmp)
        for name,data in before.items():
            path=tool.safe_path(root,name);path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
        result=map_compiler.compile_arena(root,identity,tool)
    if runtime:
        from runtime_mod import package
        result=package(result,'arena',manifest['id'],manifest['release'],manifest['title'],tool)
    require(source_files(source)==before,'mod changed during arena compilation; retry')
    tool.write_zip(output,result)
    if runtime:return f'Exported arena mod: {output}\nLaunch with --host/--join and --arena-mod. All peers require the same package identity.'
    return f'Compiled arena preview: {output}\nLaunch with --host/--join and --arena-preview; export-arena creates a runtime package.'

def play(source,identity,rom,game,tool,*,cache=None,frames=None):
    import source_mod
    require(isinstance(identity,str) and bool(identity),'select an arena map ID')
    require(game is not None and rom is not None,'select the native game and original ROM')
    game=Path(game).resolve();rom=Path(rom).resolve();source=Path(source).resolve()
    require(game.is_file(),'native game executable not found')
    require(frames is None or type(frames) is int and 1<=frames<=36000,'test frames must be 1..36000')
    source_files(source) # Same saved-folder/GRO admission as the editor actions.
    source_mod.prepare(source,rom,cache,arena_id=identity,lease_pid=os.getpid())
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as probe:
        probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
    args=[str(game),str(rom),'--host','1','--port',str(port),'--arena-source',str(source),'--arena-id',identity]
    if cache is not None:args+=['--cache-dir',str(Path(cache).resolve())]
    startup=None
    if frames is not None:
        args+=['--net-frames',str(frames),'--mute','--resolution','320x240']
        if os.name=='nt':startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    with tempfile.TemporaryDirectory(prefix='ssa-play-arena-') as tmp:
        with tempfile.TemporaryFile() as log:
            result=subprocess.run(args,cwd=tmp,stdout=log,stderr=subprocess.STDOUT,startupinfo=startup)
            length=log.tell();log.seek(max(0,length-1024*1024));message=log.read().decode('utf-8','replace')
        require(result.returncode==0,'Arena playtest failed (exit '+str(result.returncode)+'):\n'+message)
    return 'Arena playtest finished.\n'+message
