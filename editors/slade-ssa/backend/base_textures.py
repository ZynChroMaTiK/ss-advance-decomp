"""Pinned-ROM wall texture provider and original-consumer override compiler."""
import hashlib
import os
import re
import struct
import tempfile
from pathlib import Path
from png_profile import require,encode,decode,palette_bytes

SHA1='4ff48d8c18b70a5184758f1917343ae85a70858e'
SHA256='f3eafb3cb3a7e19d4a0daad87a6d60e9250b2a4e1075779aca8af1b1e3981258'
FAMILIES=('egypt','rome')
COUNTS=(101,121)
PROFILE=b'{"format":"ssa.texture-overrides","version":1}\n'
TARGET=re.compile(r'base:material/(egypt|rome)/([0-9]{3})\Z')


def target(identity):
    match=TARGET.fullmatch(identity) if isinstance(identity,str) else None
    require(match is not None,'unsupported base texture ID: '+str(identity))
    family=FAMILIES.index(match[1]);index=int(match[2])
    require(index<COUNTS[family],'base texture index outside catalog')
    return family,index


def check_overrides(m):
    families=set()
    require(isinstance(m.get('assets'),dict),'invalid registry')
    for key,value in m['overrides'].items():
        family,_=target(key);families.add(family)
        require(isinstance(value,str) and value.startswith(m['id']+':') and value in m['assets'],'base replacement must be an owned registered asset')
    require(len(families)==1,'original texture overrides use one family/palette per mod')


def read_rom(path):
    require(path.stat().st_size==8388608,'expected the supported 8 MiB SSA ROM')
    data=path.read_bytes();require(hashlib.sha256(data).hexdigest()==SHA256,'unsupported or modified SSA ROM')
    return data


def catalog(data,family):
    require(family in FAMILIES,'select egypt or rome');f=FAMILIES.index(family)
    colors=list(struct.unpack_from('<256H',data,0x454a5c+f*512))
    require(all(c<32768 for c in colors),'invalid ROM palette')
    archives=[]
    for mip in range(3):
        offset=struct.unpack_from('<I',data,0x44aef4+(16+f*3+mip)*4)[0]-0x8000000
        require(data[offset:offset+4]==b'WOD0','missing texture archive')
        count=struct.unpack_from('<H',data,offset+8)[0];table=struct.unpack_from('<I',data,offset+32)[0]
        require(count==COUNTS[f],'unexpected ROM texture count')
        images=[]
        for i in range(count):
            name,w,h,payload=struct.unpack_from('<8sHHI',data,offset+table+i*16)
            require(w and h and 72<=payload and payload+w*h<=table,'invalid ROM image span')
            pixels=data[offset+payload:offset+payload+w*h]
            images.append({'name':name,'width':w,'height':h,'pixels':bytes(pixels[x*h+y] for y in range(h) for x in range(w))})
        archives.append(images)
    def key(name):return name.split(b'\0',1)[0].lower()
    textures=[]
    for i,base in enumerate(archives[0]):
        mips=[base]
        for mip in (1,2):
            image=next((im for im in archives[mip] if key(im['name'])==key(base['name'])),None)
            require(image is not None and (image['width'],image['height'])==(base['width']>>mip,base['height']>>mip),'unsupported base mip layout')
            mips.append(image)
        textures.append({'id':f'base:material/{family}/{i:03}','index':i,'mips':mips})
    return colors,textures


def describe(rom,family):
    colors,images=catalog(read_rom(rom),family)
    return {'format':'ssa.base-texture-catalog','version':1,'romSha1':SHA1,'family':family,'palette':colors,
            'textures':[{'id':im['id'],'nameHex':im['mips'][0]['name'].hex(),'name':im['mips'][0]['name'].decode('ascii').rstrip('\0 '),
                         'width':im['mips'][0]['width'],'height':im['mips'][0]['height']} for im in images]}


def create(root,namespace,rom,family,tool):
    require(not root.exists() or (root.is_dir() and not any(root.iterdir())),'new base texture mod must be absent or empty')
    colors,images=catalog(read_rom(rom),family)
    root.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.ssa-base-',dir=root.parent) as temp:
        stage=Path(temp)/'project';tool.init(stage,namespace)
        # Replace only the staged starter; publish a complete project once ready.
        m=tool.manifest(stage);m['assets'].pop(namespace+':material/wall')
        (stage/'definitions/material/wall.material.json').unlink();(stage/'images/wall.png').unlink()
        palette=tool.read_json(stage/'definitions/palette/main.palette.json');palette['colors']=colors
        (stage/'definitions/palette/main.palette.json').write_bytes(tool.dump(palette))
        (stage/'palettes/main.pal').write_bytes(palette_bytes(colors))
        fam=tool.read_json(stage/'definitions/family/main.family.json');fam['materials']={};fam['aliases']={}
        for record in images:
            index=record['index'];name=f'tex{index:03}';im=record['mips'][0]
            obj=tool.definition('material',namespace,name);obj['image']=f'images/{name}.png'
            obj['editor'].update(baseTexture=record['id'],originalNameHex=im['name'].hex())
            path=f'definitions/material/{name}.material.json';m['assets'][obj['id']]=path;m['overrides'][record['id']]=obj['id']
            (stage/path).write_bytes(tool.dump(obj));(stage/obj['image']).write_bytes(encode(im['width'],im['height'],im['pixels'],colors))
            fam['materials'][name]=obj['id'];fam['aliases'][f'T{index:03}']=obj['id']
        (stage/'definitions/family/main.family.json').write_bytes(tool.dump(fam));tool.save_manifest(stage,m)
        tool.refresh_resources(stage)
        report=tool.validate(stage);require(not report['errors'],'\n'.join(report['errors']))
        if root.exists():root.rmdir()
        os.replace(stage,root)
    return f'Created {family} wall-texture project: {root}. Paint indexed images in SLADE; Compile Original Texture Overrides emits changed textures only.'


def replacement_images(root,rom,tool):
    m=tool.manifest(root);check_overrides(m)
    report=tool.validate(root);require(not report['errors'],'\n'.join(report['errors']))
    for path in m['assets'].values():
        obj=tool.read_json(tool.safe_path(root,path))
        require(obj['format'] in ('ssa.palette','ssa.family','ssa.material'),'texture override preview admits only palettes, families and materials')
    f=target(next(iter(m['overrides'])))[0];colors,images=catalog(read_rom(rom),FAMILIES[f])
    palette=tool.read_json(tool.safe_path(root,m['assets'][m['editor']['palette']]))['colors']
    require(palette==colors,'replacement palette must exactly match the original family, including index zero')
    replacements=[]
    for identity,replacement in sorted(m['overrides'].items()):
        family,index=target(identity);base=images[index]['mips'];obj=tool.read_json(tool.safe_path(root,m['assets'][replacement]))
        require(obj['format']=='ssa.material' and obj['opacity']=={'mode':'opaque'} and obj['worldUnitsPerTexel']==2 and
                obj['wrapU']==obj['wrapV']=='repeat','original walls require opaque repeating materials at 2 units per texel')
        require('animation' not in obj,'original wall replacements preserve static original materials; animate authored map materials instead')
        from material_image import load
        source=load(root,obj,colors,tool)
        require(not source['masked'] and (source['width'],source['height'])==(base[0]['width'],base[0]['height']),'replacement changes original dimensions or opacity')
        decoded=[source]
        if obj['mips']:
            require(len(obj['mips'])==2,'supply exactly half and quarter mip images')
            for mip,path in enumerate(obj['mips'],1):
                im=decode(tool.safe_path(root,path).read_bytes(),colors)
                require(not im['masked'] and (im['width'],im['height'])==(base[mip]['width'],base[mip]['height']),'invalid original-consumer mip')
                decoded.append(im)
        elif source['pixels']==base[0]['pixels']:decoded=base
        else:
            w,h=source['width'],source['height']
            for mip in (1,2):decoded.append({'width':w>>mip,'height':h>>mip,'pixels':bytes(source['pixels'][(y<<mip)*w+(x<<mip)] for y in range(h>>mip) for x in range(w>>mip))})
        replacements.append((index,base,decoded))
    return f,colors,replacements


def compile_overrides(root,rom,tool):
    """Legacy preview writer retained for existing tools and runtime packages."""
    f,colors,replacements=replacement_images(root,rom,tool);records=[]
    for index,base,decoded in replacements:
        source=decoded[0]
        if all(im['pixels']==old['pixels'] for im,old in zip(decoded,base)):continue
        pixels=b''.join(bytes(im['pixels'][y*im['width']+x] for x in range(im['width']) for y in range(im['height'])) for im in decoded)
        records.append(struct.pack('<H8sHHI',index,base[0]['name'],source['width'],source['height'],len(pixels))+pixels)
    require(records,'no changed original wall textures')
    header=b'SSATEX01'+struct.pack('<HHI',f,len(records),0)+bytes.fromhex(SHA256)+struct.pack('<256H',*colors)
    return {'overrides.bin':header+b''.join(records),'preview.json':PROFILE}


def export(root,rom,output,tool):
    require(output.suffix.lower()=='.zip' and not output.resolve().is_relative_to(root.resolve()) and output.resolve()!=rom.resolve(),'save override ZIP outside the source mod and ROM')
    entries=compile_overrides(root,rom,tool);tool.write_zip(output,entries)
    return f'Compiled original wall texture overrides: {output}\nRun with --texture-overrides "{output}" --level N. This preview never writes campaign progress.'
