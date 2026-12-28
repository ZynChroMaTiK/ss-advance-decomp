"""Original graphics bindings; fixed ROM layouts and semantic decal inks."""
import copy,struct
from pathlib import Path
from frozen_files import FrozenPath
from png_profile import require,encode
from sprite_editor import source_files,digest,bounded_updates
import base_graphics,base_textures

MAGIC=b'SSAGED01';MAX_STATE=8*1024*1024
TABLES={'graphics':{'bindings':(2,4096)}}


def context(files,tool):
    root=FrozenPath(files);m=tool.manifest(root)
    require(not m['overrides'],'convert legacy texture overrides or resolve the linked project before graphics binding edits')
    return root,m


def output_path(source,rom,output):
    require(output is not None and not Path(output).resolve().is_relative_to(Path(source).resolve()),'output must be outside the mod')
    require(Path(output).resolve()!=Path(rom).resolve(),'output must not replace the original ROM')


def pack(state):
    require(isinstance(state['digest'],bytes) and len(state['digest'])==32 and state['kind'] in TABLES and isinstance(state['tables'],dict) and
            set(state['tables'])==set(TABLES[state['kind']]),'invalid graphics editor tables')
    def text(value):
        require(isinstance(value,str) and (not value or value.isprintable()) and len(value.encode('utf-8'))<=1024,'invalid graphics editor text')
        data=value.encode('utf-8');return struct.pack('<I',len(data))+data
    result=MAGIC+state['digest']+text(state['path'])+text(state['kind'])+struct.pack('<I',len(state['tables']))
    for name,(columns,limit) in TABLES[state['kind']].items():
        rows=state['tables'][name];require(isinstance(rows,list) and len(rows)<=limit,'graphics table exceeds row limit')
        result+=text(name)+struct.pack('<II',columns,len(rows))
        for row in rows:
            require(isinstance(row,list) and len(row)==columns,'invalid graphics row')
            for value in row:result+=text(value)
    require(len(result)<=MAX_STATE,'graphics editor state exceeds 8 MiB');return result


def unpack(data):
    require(56<=len(data)<=MAX_STATE and data[:8]==MAGIC,'invalid graphics editor state');at=40
    def word():
        nonlocal at
        require(at+4<=len(data),'truncated graphics editor state');n=struct.unpack_from('<I',data,at)[0];at+=4;return n
    def text():
        nonlocal at
        n=word();require(n<=1024 and at+n<=len(data),'invalid graphics string');value=data[at:at+n].decode('utf-8');at+=n
        require(not value or value.isprintable(),'invalid graphics editor text');return value
    state=dict(digest=data[8:40],path=text(),kind=text(),tables={});count=word()
    require(state['kind'] in TABLES and count==len(TABLES[state['kind']]),'invalid graphics editor kind/count')
    for _ in range(count):
        name=text();columns=word();rows=word()
        require(name not in state['tables'] and name in TABLES[state['kind']] and columns==TABLES[state['kind']][name][0] and rows<=TABLES[state['kind']][name][1],'invalid graphics table')
        state['tables'][name]=[[text() for _ in range(columns)] for _ in range(rows)]
    require(at==len(data),'trailing graphics editor data');pack(state);return state


def inspect(source,rom,output,tool):
    files=source_files(source);root,m=context(files,tool)
    assets=base_graphics.catalog(base_textures.read_rom(rom))
    state=dict(digest=digest(files),path='mod.json',kind='graphics',tables={'bindings':[[k,v] for k,v in sorted(m.get('graphics',{}).items())]})
    images=[name for name in files if name.endswith('.png') and name.isprintable() and not name.startswith('resources/')]
    output_path(source,rom,output)
    tool.write_zip(output,{'state.bin':pack(state),'targets.txt':'\n'.join(sorted(assets)).encode(),'images.txt':'\n'.join(sorted(images)).encode()})
    return 'Loaded original graphics bindings. Original layouts and palettes remain fixed.'


def plan(files,state,rom,tool,selected=None):
    require(digest(files)==state['digest'],'mod changed since graphics bindings opened; reopen it')
    require(state['path']=='mod.json' and state['kind']=='graphics','graphics editor target changed')
    root,m=context(files,tool);updated=copy.deepcopy(m);mapping={}
    for key,path in state['tables']['bindings']:
        require(key and path and key not in mapping,'missing or duplicate original graphics binding')
        require(path in files,'missing or wrong-case image path: '+path);tool.author_path(root,path)
        mapping[key]=path
    if mapping:updated['graphics']=mapping;base_graphics.validate_mapping(updated)
    else:updated.pop('graphics',None)
    updates={} if updated==m else {'mod.json':tool.dump(updated)};bounded_updates(files,updates,tool)
    tool.manifest(FrozenPath(dict(files,**updates)))
    assets=base_graphics.catalog(base_textures.read_rom(rom));chosen={};preview=None;target_key=None
    for row,(key,path) in enumerate(mapping.items()):
        canonical,priority,im,source,data=base_graphics.replacement(root,key,path,assets,tool)
        if canonical not in chosen or chosen[canonical][0]<=priority:
            chosen[canonical]=(priority,source['pixels']!=im['pixels'],key)
        if row==selected:
            preview={'original.png':encode(im['width'],im['height'],im['pixels'],im['palette'],im.get('masked',False)),
                     'replacement.png':encode(im['width'],im['height'],source['pixels'],im['palette'],im.get('masked',False))}
            target_key=canonical
            detail=f"{key}: {im['width']} x {im['height']}, {im['layout']}, {'masked index 0' if im.get('masked',False) else 'opaque'}."
    require(selected is None or preview is not None,'select a binding row to preview')
    info=f'Validated {len(mapping)} bindings; {sum(v[1] for v in chosen.values())} effective changed targets.'
    if preview is not None:
        info+='\n'+detail
        if chosen[target_key][2]!=list(mapping)[selected]:info+=' This legacy alias is shadowed by '+chosen[target_key][2]+'.'
    info+='\nUnchanged targets retain earlier mod layers or ROM fallback. Compile the full mod for campaign/linked and native admission.'
    return updates,preview,info


def edit(source,request,rom,tool,check=False,output=None,selected=0):
    with Path(request).open('rb') as stream:state=unpack(stream.read(MAX_STATE+1))
    source=Path(source);before=source_files(source)
    updates,preview,info=plan(before,state,rom,tool,selected if output is not None else None)
    if output is not None:
        output_path(source,rom,output)
        tool.write_zip(output,preview);return info
    if check:return info
    require(source_files(source)==before,'mod changed during graphics validation; retry')
    if updates:
        source=source.resolve()
        if source.is_dir():tool.commit_files(source,{tool.safe_path(source,k):v for k,v in updates.items()})
        else:tool.write_source_zip(source,dict(before,**updates))
    return 'Saved original graphics bindings.\n'+info
