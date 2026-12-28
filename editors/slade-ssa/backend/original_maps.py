"""Pinned-ROM geometry drafts, with explicit adaptations and omitted semantics.

This is not a behavioral level converter. Original compiled archives stay private
to the reader; the editor receives ordinary indexed assets and SSA UDMF only.
"""
import hashlib
import json
import os
from pathlib import Path
import struct
import tempfile

from base_textures import catalog, SHA256
from map_source import KINDS, parse, encode_source
from png_profile import require, encode, palette_bytes

TABLE = 0x44aef4
SECTIONS = ('things','textures','sectors','nodes','leaves','segments','sides','lines','vertices','reject','blockmap')
STRIDES = (12,16,20,32,8,16,12,40,4,2,2)


def read_rom(path):
    with path.open('rb') as stream:
        require(os.fstat(stream.fileno()).st_size==8388608,'expected the supported 8 MiB SSA ROM')
        data=stream.read(8388609)
    require(len(data)==8388608 and hashlib.sha256(data).hexdigest()==SHA256,'unsupported or modified SSA ROM')
    return data


def decode_lz77(data):
    require(len(data)>=4 and data[0]==0x10,'invalid original map compression header')
    length=int.from_bytes(data[1:4],'little')
    require(72<=length<=262140,'original map decoded size outside bounds')
    out=bytearray();pos=4
    while len(out)<length:
        require(pos<len(data),'truncated original map flags')
        flags=data[pos];pos+=1
        for bit in range(7,-1,-1):
            if len(out)==length:break
            if flags&(1<<bit):
                require(pos+2<=len(data),'truncated original map reference')
                pair=int.from_bytes(data[pos:pos+2],'big');pos+=2
                distance=(pair&4095)+1;count=(pair>>12)+3
                require(distance<=len(out) and count<=length-len(out),'invalid original map reference')
                for _ in range(count):out.append(out[-distance])
            else:
                require(pos<len(data),'truncated original map literal')
                out.append(data[pos]);pos+=1
    return bytes(out),pos


def records(data):
    require(len(data)>=72 and data[:4]==b'WOD0' and struct.unpack_from('<H',data,4)[0]*4==len(data),'invalid original WOD0 header')
    result={};spans=[]
    for i,(name,stride) in enumerate(zip(SECTIONS,STRIDES)):
        count=struct.unpack_from('<H',data,6+2*i)[0];offset=struct.unpack_from('<I',data,28+4*i)[0]
        if count:
            end=offset+count*stride
            require(72<=offset<end<=len(data),'invalid original section: '+name)
            require(all(end<=a or offset>=b for a,b in spans),'overlapping original sections')
            spans.append((offset,end))
        result[name]=[data[offset+j*stride:offset+(j+1)*stride] for j in range(count)]
    require(all(result[k] for k in ('vertices','lines','sides','sectors')),'original map has no geometry')
    lists=[];listed_bytes=0
    for row in result['sectors']:
        count=struct.unpack_from('<H',row,8)[0];offset=struct.unpack_from('<I',row,12)[0]
        require(not count or 72<=offset and offset+count*2<=len(data),'invalid original sector list')
        listed_bytes+=count*2
        require(listed_bytes<=len(data),'original sector lists exceed aggregate limit')
        lists.append(data[offset:offset+count*2].hex() if count else '')
    result['sectorLists']=lists
    return result


def original_controls(rom,index,rows):
    """Bounded evidence for behavior intentionally not executed by the importer."""
    count=rom[0x44dd3c+index];offset=struct.unpack_from('<I',rom,0x44dd4c+index*4)[0]-0x8000000
    require(count<=25 and 0<=offset<=len(rom)-count*20,'invalid original mover table')
    movers=[dict(index=i,sector=struct.unpack_from('<H',rom,offset+i*20)[0],rawHex=rom[offset+i*20:offset+(i+1)*20].hex()) for i in range(count)]
    table=[struct.unpack_from('<I',rom,0x45280c+4*i)[0]-0x8000000 for i in range(16)]
    begin=table[index];end=table[index+1] if index<15 else 0x45280c
    require(0<=begin<=end<=0x45280c and (end-begin)%4==0 and (end-begin)//4<=255,'invalid original script table')
    scripts=[];total=0
    for script in range((end-begin)//4):
        pc=struct.unpack_from('<I',rom,begin+script*4)[0]-0x8000000;commands=[]
        for _ in range(256):
            require(0<=pc<=len(rom)-20 and pc%4==0 and total<4096,'invalid original script span')
            words=list(struct.unpack_from('<5I',rom,pc));command=dict(opcode=words[0],words=words);total+=1
            if words[0]==1:
                at=words[1]-0x8000000;spawns=[]
                for _ in range(256):
                    require(0<=at<=len(rom)-8,'invalid original script spawn span')
                    x,y,kind,heading=struct.unpack_from('<hhHH',rom,at)
                    if not (x or y):break
                    spawns.append(dict(x=x,y=y,type=kind,heading=heading));at+=8
                else:raise ValueError('original spawn list exceeds bound')
                command['spawns']=spawns
            commands.append(command);pc+=20
            if words[0] not in range(1,9):break
        else:raise ValueError('original script exceeds instruction bound')
        scripts.append(dict(id=script+1,commands=commands))
    return dict(originalMovers=movers,originalScripts=scripts,
        originalSpecialLines=[dict(line=i,special=struct.unpack_from('<H',row,36)[0],tail=struct.unpack_from('<H',row,38)[0]) for i,row in enumerate(rows['lines']) if struct.unpack_from('<H',row,36)[0]])


def geometry(rom,index):
    require(type(index) is int and 0<=index<16,'original map index must be 0..15')
    require(len(rom)==8388608 and hashlib.sha256(rom).hexdigest()==SHA256,'unsupported or modified SSA ROM')
    offset=struct.unpack_from('<I',rom,TABLE+index*4)[0]-0x8000000
    require(0<=offset<len(rom)-4,'invalid original map address')
    raw,consumed=decode_lz77(rom[offset:]);r=records(raw)
    family='egypt' if index<6 or index in (12,13) else 'rome'
    colors,images=catalog(rom,family)
    key=lambda name:name.split(b'\0',1)[0].lower()
    lookup={}
    for image in images:lookup.setdefault(key(image['mips'][0]['name']),image['index'])
    used=set();adaptations=[];source={k:[] for k in KINDS}
    def append(kind,values):
        values.setdefault('user_ssa_id',f'rom{index:02}-{kind}-{len(source[kind])}')
        source[kind].append(values)
    vertex_indices=sorted({v for row in r['lines'] for v in struct.unpack_from('<HH',row)})
    require(all(v<len(r['vertices']) for v in vertex_indices),'original line vertex outside table')
    vertex_remap={v:i for i,v in enumerate(vertex_indices)}
    omitted_vertices=[i for i in range(len(r['vertices'])) if i not in vertex_remap]
    if omitted_vertices:adaptations.append(dict(kind='unused-compiled-vertices',indices=omitted_vertices,
        reason='No original linedef references these compiled vertices; omit detached BSP points from editable geometry.'))
    for i in vertex_indices:
        x,y=struct.unpack('<hh',r['vertices'][i]);append('vertex',dict(x=x,y=y,user_ssa_id=f'rom{index:02}-vertex-{i}'))
    for i,row in enumerate(r['sectors']):
        floor,ceiling=struct.unpack_from('<hh',row)
        if ceiling<=floor:
            require(floor<=32639,'closed sector cannot be opened within authoring coordinates')
            adaptations.append(dict(kind='opened-closed-sector',sector=i,originalFloor=floor,originalCeiling=ceiling,draftCeiling=floor+128,
                reason='Draft authoring requires positive clearance; no door or mover behavior has been inferred.'))
            ceiling=floor+128
        append('sector',dict(heightfloor=floor,heightceiling=ceiling,texturefloor=f'SSA{row[10]:03}',textureceiling=f'SSA{row[11]:03}',lightlevel=255))
    def texture(number):
        if number==65535:return '-'
        require(number<len(r['textures']),'original side texture outside descriptors')
        name=key(r['textures'][number][:8]);require(name in lookup,'unresolved original wall texture')
        value=lookup[name];used.add(value);return f'T{value:03}'
    for row in r['sides']:
        x,y,upper,middle,lower,sector=struct.unpack('<hh4H',row)
        append('sidedef',dict(sector=sector,offsetx=x,offsety=y,texturetop=texture(upper),texturemiddle=texture(middle),texturebottom=texture(lower)))
    for i,row in enumerate(r['lines']):
        v1,v2=struct.unpack_from('<HH',row);front,back=struct.unpack_from('<HH',row,8);flags=struct.unpack_from('<H',row,26)[0]
        back=back if flags&4 else -1
        append('linedef',dict(v1=vertex_remap[v1],v2=vertex_remap[v2],sidefront=front,sideback=back,blocking=bool(flags&1),twosided=bool(flags&4),dontpegtop=bool(flags&8),dontpegbottom=bool(flags&16)))
        if flags&~29:adaptations.append(dict(kind='unmapped-line-flags',line=i,flags=flags,unmapped=flags&~29))
    things=[dict(index=i,x=v[0],y=v[1],heading=v[2],type=v[3],parameter=v[4],tail=v[5],rawHex=row.hex())
            for i,row in enumerate(r['things']) for v in [struct.unpack('<hh4H',row)]]
    starts=[t for t in things if t['type']==1]
    require(starts,'original map has no single-player start')
    start=starts[0];angle=(90-round(start['heading']*360/65536))%360
    if ((90-angle)*65536//360)&65535!=start['heading']:
        adaptations.append(dict(kind='rounded-start-heading',thing=start['index'],originalHeading=start['heading'],draftAngle=angle))
    append('thing',dict(x=start['x'],y=start['y'],angle=angle,type=1,height=0,user_ssa_elevation='floor_relative'))
    text='namespace = "SSA";\n'+''.join(kind+'\n{\n'+''.join('    '+k+' = '+json.dumps(v)+';\n' for k,v in obj.items())+'}\n' for kind in KINDS for obj in source[kind])
    parse(text)
    report=dict(format='ssa.original-map-import',version=1,scope='geometry-draft',runtimeReady=False,romSha256=SHA256,
        mapIndex=index,family=family,romOffset=offset,compressedBytes=consumed,decodedBytes=len(raw),decodedSha256=hashlib.sha256(raw).hexdigest(),
        counts={k:len(r[k]) for k in SECTIONS},adaptations=adaptations,selectedStart=start['index'],
        omittedThings=[t for t in things if t['index']!=start['index']],originalThings=things,
        originalSectors=[v.hex() for v in r['sectors']],originalSectorLists=r['sectorLists'],originalLines=[v.hex() for v in r['lines']],
        originalVertices=[v.hex() for v in r['vertices']],vertexSourceIndices=vertex_indices,
        wallTextures=[dict(alias=f'T{i:03}',originalIndex=i,nameHex=images[i]['mips'][0]['name'].hex()) for i in sorted(used)],
        limitations=[
            'Geometry draft only. Actors, pickups, scenery, multiplayer starts, scripts, triggers, movers, switches, teleports and exits are not converted.',
            'Closed sectors are opened to 128 units of clearance for editing; original heights and records are retained in this report.',
            'Original line and sector metadata is retained as raw hex evidence, not executable gameplay.',
            'Original BSP, segments, reject/blockmap acceleration and mip images are not imported; custom compilation rebuilds them under existing limits.',
            'Vertices unused by original linedefs are omitted from editable geometry and retained in this report; wall endpoints do not change.',
            'Palette indices, wall artwork, offsets, flat-color/sky selectors and supported line flags are retained. Lighting is the custom full-bright policy.',
            'No campaign, loadout, music, NETRICSA or cutscene behavior is inferred. No multiplayer compatibility is implied.',
            'Authoring validation does not certify topology, native admission, equivalent rendering, collision or a playable route.'])
    report.update(original_controls(rom,index,r))
    return text,report,colors,[images[i] for i in sorted(used)]


def create(root,namespace,rom_path,index,tool,conversion='draft'):
    require(conversion in ('draft','adapted'),'unknown original map conversion')
    require(tool.NAME.fullmatch(namespace) is not None and namespace!='base','invalid package ID')
    root=Path(os.path.abspath(root))
    def destination():
        for part in (root,*root.parents):
            if os.path.lexists(part):
                require(not part.is_symlink() and not getattr(part.lstat(),'st_file_attributes',0)&0x400,'import destination links/reparse points are unsupported')
        require(not os.path.lexists(root),'original map import needs a new, absent destination directory')
    destination()
    rom=read_rom(rom_path);text,report,colors,images=geometry(rom,index)
    gameplay=None
    if conversion=='adapted':
        from original_map_adaptation import adapt
        raw,_=decode_lz77(rom[report['romOffset']:])
        text,gameplay=adapt(text,report,raw,records(raw),colors)
    else:
        from map_source import normalize_legacy_portals
        text,changes=normalize_legacy_portals(text)
        report['adaptations'].extend(changes)
        if changes:
            report['limitations'].append('Bottom pegging and passable middle textures are omitted. See the recorded line changes.')
    root.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.ssa-map-import-',dir=root.parent) as temporary:
        stage=Path(temporary)/'mod';tool.init(stage,namespace);m=tool.manifest(stage)
        m['assets'].pop(namespace+':material/wall');(stage/'definitions/material/wall.material.json').unlink();(stage/'images/wall.png').unlink()
        m['title']=f'Original SSA map {index:02} - '+('geometry draft' if conversion=='draft' else 'adapted preview')
        palette=tool.definition('palette',namespace,'main');palette['colors']=colors
        (stage/'definitions/palette/main.palette.json').write_bytes(tool.dump(palette));(stage/'palettes/main.pal').write_bytes(palette_bytes(colors))
        family=tool.definition('family',namespace,'main')
        for record in images:
            name=f'tex{record["index"]:03}';im=record['mips'][0];obj=tool.definition('material',namespace,name)
            obj['image']=f'images/{name}.png';obj['editor'].update(originalNameHex=im['name'].hex(),originalTexture=record['id'])
            path=f'definitions/material/{name}.material.json';m['assets'][obj['id']]=path
            (stage/path).write_bytes(tool.dump(obj));(stage/obj['image']).write_bytes(encode(im['width'],im['height'],im['pixels'],colors))
            family['materials'][name]=obj['id'];family['aliases'][f'T{record["index"]:03}']=obj['id']
        (stage/'definitions/family/main.family.json').write_bytes(tool.dump(family));tool.save_manifest(stage,m)
        tool.new_map(stage,'original');m=tool.manifest(stage);obj=tool.read_json(stage/m['assets'][namespace+':map/original'])
        obj['editor']['originalImportReport']='import/original-map.json'
        if gameplay is not None:
            from gameplay_compiler import ENEMIES
            source=parse(text);actors=gameplay.pop('actors')
            for actor,original_index in zip(actors,report['importedActorThings']):
                kind='enemy' if actor['type'] in ENEMIES else 'pickup';name=f'original{actor["type"]:02}'
                definition=tool.definition(kind,namespace,name);definition['baseType']=actor['type']
                if kind=='enemy':definition['health']=0
                path=f'definitions/{kind}/{name}.{kind}.json';m['assets'][definition['id']]=path
                (stage/path).parent.mkdir(exist_ok=True);(stage/path).write_bytes(tool.dump(definition))
                source['thing'].append(dict(x=actor['x'],y=actor['y'],angle=actor['angle'],type=101 if kind=='enemy' else 102,
                    user_ssa_id=f'rom{index:02}-actor-{original_index}',user_ssa_definition=definition['id'],user_ssa_elevation='floor_relative'))
            text='namespace = "SSA";\n'+''.join(kind+'\n{\n'+''.join('    '+k+' = '+json.dumps(v)+';\n' for k,v in item.items())+'}\n' for kind in KINDS for item in source[kind])
            obj.update(spatialProfile='sector-tree',gameplay=gameplay);tool.save_manifest(stage,m)
        (stage/m['assets'][obj['id']]).write_bytes(tool.dump(obj));(stage/obj['sourceMap']).write_bytes(encode_source(text))
        (stage/'import').mkdir();(stage/'import/original-map.json').write_bytes(tool.dump(report))
        (stage/'IMPORT-README.txt').write_text('Original SSA import — review adaptations before use.\n\n'+'\n'.join(report.get('conversionLimits',report['limitations']))+'\n\nReview import/original-map.json before adapting gameplay.\n',encoding='utf-8')
        tool.refresh_resources(stage)
        validation=tool.validate(stage);require(not validation['errors'],'\n'.join(validation['errors']))
        if gameplay is not None:
            from map_compiler import compile_map
            compiled=compile_map(stage,obj['id'],tool)
            report['compiledPreview']={k:hashlib.sha256(v).hexdigest() for k,v in compiled.items()}
            report['compiledPreviewReady']=True
            (stage/'import/original-map.json').write_bytes(tool.dump(report))
        require(read_rom(rom_path)==rom,'ROM changed during original map import')
        destination();tool.publish_import(stage,root)
    if conversion=='adapted':
        return f'Imported original map {index:02} as a compiled map adaptation: {root}\n{report["adaptedCells"]} cells; {report["importedActors"]} supported actors.\nScripts, doors, hazards and progression are not reproduced. Review IMPORT-README.txt and import/original-map.json before use.'
    return f'Imported original map {index:02} as a geometry draft: {root}\n{len(report["adaptations"])} adaptations; {len(report["omittedThings"])} thing records omitted.\nNot a playable conversion. Review IMPORT-README.txt and import/original-map.json.'
