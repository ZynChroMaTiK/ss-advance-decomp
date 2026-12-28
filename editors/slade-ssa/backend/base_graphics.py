"""Editable original graphics, with fixed geometry and original indexed palettes.

No ROM writes or executable mod data. Runtime consumers validate every target
independently; IDs never address arbitrary ROM bytes.
"""
from pathlib import Path
import os,struct,tempfile,zlib
from png_profile import encode,decode,require
import base_textures
from loading_progress import report as loading_status, run

PROFILE=b'{"format":"ssa.graphics-overrides","version":1}\n'
SELECTIONS=('all','walls','egypt','rome','actors','sprites','skies','presentation','decals')
MENU_BLOCKS=((0xa8368,256,128,'tiles'),(0xb5434,192,64,'logo'),
             (0xaaeec,8,8,'tiles'),(0xaaf38,72,48,'tiles'),
             (0xab39c,240,160,'map'),(0xafe4c,240,160,'map'))

def decompress(rom,offset):
    kind=rom[offset];n=int.from_bytes(rom[offset+1:offset+4],'little');p=offset+4;out=bytearray()
    require(kind in (0x10,0x30) and 0<n<=1048576,'invalid original image block')
    while len(out)<n:
        c=rom[p];p+=1
        if kind==0x30:
            size=(c&127)+(3 if c&128 else 1)
            if c&128:out.extend(bytes([rom[p]])*size);p+=1
            else:out.extend(rom[p:p+size]);p+=size
        else:
            for bit in range(7,-1,-1):
                if len(out)==n:break
                if c&(1<<bit):
                    pair=int.from_bytes(rom[p:p+2],'big');p+=2;distance=(pair&4095)+1
                    require(distance<=len(out),'invalid original image backreference')
                    for _ in range((pair>>12)+3):out.append(out[-distance])
                else:out.append(rom[p]);p+=1
    require(len(out)==n,'original image overrun');return bytes(out)

def untile(data,w,h):
    return bytes(data[((y//8)*(w//8)+x//8)*64+(y%8)*8+x%8] for y in range(h) for x in range(w))

def tile(data,w,h):
    return bytes(data[(ty*8+y)*w+tx*8+x] for ty in range(h//8) for tx in range(w//8) for y in range(8) for x in range(8))

def catalog(rom):
    def u16(at):return struct.unpack_from('<H',rom,at)[0]
    def u32(at):return struct.unpack_from('<I',rom,at)[0]
    def pal(at):return list(struct.unpack_from('<256H',rom,at))
    result={};world=[pal(0x454a5c+512*f) for f in range(2)];ui=pal(0xa8168);obj=pal(0x79effc);obj[0]=0
    def add(key,kind,a,b,w,h,pixels,palette,layout='linear',**extra):
        result[key]=dict(kind=kind,a=a,b=b,width=w,height=h,pixels=pixels,palette=palette,layout=layout,**extra)
    for f,family in enumerate(base_textures.FAMILIES):
        colors,images=base_textures.catalog(rom,family)
        for entry in images:
            for mip,im in enumerate(entry['mips']):add(f'wall/{family}/{entry["index"]:03}/{mip}',0,f,entry['index']*3+mip,im['width'],im['height'],im['pixels'],colors,'columns')
    seen=set()
    for resource in range(142):
        table=u32(0x449d2c+12*resource)
        if not table:continue
        table-=0x8000000
        for image in range(1,u32(table)+1):
            at=u32(table+4*image)-0x8000000
            if at in seen:continue
            seen.add(at);w=u16(at+28);h=u16(at+30);pixels=bytearray(w*h);base=at+32+w*2
            for x in range(w):
                p=base+u16(at+32+2*x);y=0
                while y<h:
                    c=rom[p];p+=1;n=c&127;require(n and y+n<=h,'invalid original actor packet')
                    if not c&128:
                        for j in range(n):pixels[(y+j)*w+x]=rom[p+j]
                        p+=n
                    y+=n
            add(f'actor/{resource:03}/{image:04}',1,resource,image,w,h,bytes(pixels),world[0],'columns',masked=True)
    widths=((8,16,32,64),(16,32,32,64),(8,8,16,32));heights=((8,16,32,64),(8,8,16,32),(16,32,32,64))
    signed=lambda n: (n&511)-512 if n&256 else n&511
    for image in range(311):
        at=u32(0x44b710+4*image)-0x8000000;parts=[];count=u16(at+4);tiles=u16(at+6);payload=at+28+count*8
        for i in range(count):
            a,b,t=struct.unpack_from('<HHH',rom,at+28+i*8);shape=a>>14;size=b>>14
            parts.append((signed(b),signed(a),widths[shape][size],heights[shape][size],t))
        left=min(p[0] for p in parts);top=min(p[1] for p in parts);w=max(x+pw for x,y,pw,ph,t in parts)-left;h=max(y+ph for x,y,pw,ph,t in parts)-top
        pixels=bytearray(w*h)
        for x,y,pw,ph,t in reversed(parts):
            data=untile(rom[payload+64*t:payload+64*t+pw*ph],pw,ph)
            for yy in range(ph):
                for xx in range(pw):
                    if data[yy*pw+xx]:pixels[(y-top+yy)*w+x-left+xx]=data[yy*pw+xx]
        add(f'sprite/{image:03}',2,image,0,w,h,bytes(pixels),obj,'sprite',masked=True,parts=parts,left=left,top=top,tiles=tiles)
    for f in range(2):
        at=0x46285c+f*60*768
        # The native sky provider uses the same pinned sampling windows.
        add(f'sky/{base_textures.FAMILIES[f]}',3,f,0,640,120,b''.join(rom[at+y*768:at+y*768+640] for y in range(120)),world[f])
    upper=zlib.decompress(Path(__file__).with_name('sky_extensions.bin.z').read_bytes())
    require(len(upper)==2*640*60,'invalid bundled upper skies')
    for f in range(2):
        add(f'sky/{base_textures.FAMILIES[f]}/upper',3,f,1,640,60,upper[f*38400:(f+1)*38400],world[f])
    for i,(at,w,h,layout) in enumerate(MENU_BLOCKS):
        data=decompress(rom,at)
        if layout=='logo':
            pieces=[untile(data[j*4096:(j+1)*4096],64,64) for j in range(3)]
            pixels=b''.join(pieces[j][y*64:(y+1)*64] for y in range(64) for j in range(3))
        elif layout=='map':
            entries=struct.unpack('<600H',decompress(rom,0xb4eec));pixels=bytearray(w*h)
            for y in range(h):
                for x in range(w):
                    entry=entries[(y//8)*30+x//8];xx=x&7;yy=y&7
                    if entry&1024:xx=7-xx
                    if entry&2048:yy=7-yy
                    pixels[y*w+x]=data[(entry&1023)*64+yy*8+xx]
            pixels=bytes(pixels)
        else:pixels=untile(data,w,h)
        add(f'menu/{i:02}',4,i,0,w,h,pixels,ui,layout,masked=i in (1,2,3))
    for i,(at,dim) in enumerate(((0xb697c,16),(0xb7a60,8)),6):
        raw=decompress(rom,at);expanded=bytes(v for b in raw for v in (b&15,b>>4));w=dim*16;h=dim*8;pixels=bytearray(w*h)
        for glyph in range(126):
            data=untile(expanded[glyph*dim*dim:(glyph+1)*dim*dim],dim,dim)
            for y in range(dim):pixels[((glyph//16)*dim+y)*w+(glyph%16)*dim:((glyph//16)*dim+y)*w+(glyph%16+1)*dim]=data[y*dim:(y+1)*dim]
        add(f'menu/{i:02}',4,i,0,w,h,bytes(pixels),ui,'font',dim=dim,masked=True)
    for offset,table,count,dim,label in ((8,0x44cf48,23,64,'netricsa'),(31,0x44cfa4,8,128,'story')):
        for i in range(count):add(f'{label}/{i:02}',4,offset+i,0,dim,dim,untile(decompress(rom,u32(table+4*i)-0x8000000),dim,dim),ui,'tiles',masked=True)
    from decal_graphics import catalog as decals
    result.update(decals())
    return result

def payload(im,pixels):
    from asset_cache import bytes_result
    size=im['tiles']*64 if im['layout']=='sprite' else 63*im['dim']**2 if im['layout']=='font' else im['width']*im['height']
    return bytes_result('graphics',[im,pixels],lambda:_payload(im,pixels),size)

def _payload(im,pixels):
    w,h=im['width'],im['height'];layout=im['layout']
    if layout=='decal':
        from decal_graphics import validate
        validate(im,pixels)
        return pixels
    if layout=='columns':return bytes(pixels[y*w+x] for x in range(w) for y in range(h))
    if layout=='tiles':return tile(pixels,w,h)
    if layout=='logo':return b''.join(tile(b''.join(pixels[y*w+j*64:y*w+(j+1)*64] for y in range(64)),64,64) for j in range(3))
    if layout=='font':
        d=im['dim'];require(max(pixels)<16,'font images use only palette indices0..15');raw=b''
        require(not any(pixels[y*w+x] for y in range(7*d,8*d) for x in range(14*d,16*d)),'last two font cells must be blank')
        for glyph in range(126):raw+=tile(b''.join(pixels[(glyph//16*d+y)*w+glyph%16*d:(glyph//16*d+y)*w+(glyph%16+1)*d] for y in range(d)),d,d)
        return bytes(raw[i]|raw[i+1]<<4 for i in range(0,len(raw),2))
    if layout=='sprite':
        raw=bytearray(im['tiles']*64);written={};covered=set()
        for x,y,pw,ph,t in im['parts']:
            for yy in range(ph):
                for xx in range(pw):
                    pos=(y-im['top']+yy)*w+x-im['left']+xx;v=pixels[pos];covered.add(pos)
                    at=t*64+((yy//8)*(pw//8)+xx//8)*64+(yy%8)*8+xx%8
                    require(at not in written or written[at]==v,'conflicting shared sprite tiles')
                    raw[at]=v;written[at]=v
        require(all(i in covered or not v for i,v in enumerate(pixels)),'sprite pixels outside original pieces')
        return bytes(raw)
    return pixels

def validate_mapping(m):
    values=m.get('graphics',{})
    require(isinstance(values,dict) and 0<len(values)<=4096,'graphics requires1..4096 original target/image mappings')
    require(not m.get('overrides'),'graphics and legacy overrides cannot share a mod; use wall targets in graphics')
    require(all(isinstance(k,str) and isinstance(v,str) and v.endswith('.png') for k,v in values.items()),'graphics values must be PNG paths')

def replacement(root,key,path,assets,tool):
    """Shared original-layout admission for compilation and binding previews."""
    from decal_graphics import canonical_target,normalize_source
    key,priority=canonical_target(key)
    require(key in assets,'unknown original graphics target: '+key);im=assets[key]
    source=decode(tool.author_path(root,path).read_bytes(),im['palette'])
    if im['kind']==5:source=normalize_source(im,source)
    require((source['width'],source['height'])==(im['width'],im['height']),'replacement changes original dimensions: '+key)
    require(source['masked']==im.get('masked',False),'replacement changes transparency: '+key)
    return key,priority,im,source,payload(im,source['pixels'])


def compile_overrides(root,rom,tool):
    m=tool.manifest(root)
    if m['overrides']:
        family,_,replacements=run(0,2000,base_textures.replacement_images,root,rom,tool);records=[]
        for number,(index,base,decoded) in enumerate(replacements):
            loading_status('Compiling graphics',number,len(replacements),start=2000,end=10000)
            for mip,(im,old) in enumerate(zip(decoded,base)):
                if im['pixels']==old['pixels']:continue
                data=payload(dict(im,layout='columns'),im['pixels'])
                records.append(((0,family,index*3+mip),struct.pack('<6HI',0,family,index*3+mip,im['width'],im['height'],0,len(data))+data))
        loading_status('Compiling graphics',len(replacements),len(replacements),start=2000,end=10000)
        return compiled_records(records)
    validate_mapping(m);assets=catalog(base_textures.read_rom(rom));records=[]
    report=run(0,2000,tool.validate,root);require(not report['errors'],'\n'.join(report['errors']))
    chosen={}
    for number,(key,path) in enumerate(m['graphics'].items()):
        loading_status('Compiling graphics',number,len(m['graphics']),start=2000,end=10000)
        key,priority,im,source,data=replacement(root,key,path,assets,tool)
        if key in chosen and chosen[key][0]>priority:continue
        chosen[key]=(priority,None if source['pixels']==im['pixels'] else
            ((im['kind'],im['a'],im['b']),struct.pack('<6HI',im['kind'],im['a'],im['b'],im['width'],im['height'],0,len(data))+data))
    loading_status('Compiling graphics',len(m['graphics']),len(m['graphics']),start=2000,end=10000)
    records.extend(record for _,record in chosen.values() if record is not None)
    return compiled_records(records)

def compiled_records(records):
    require(records,'no changed original graphics');records.sort()
    magic=(b'SSAGFX03' if any(key[0]==5 and key[1]<4 for key,_ in records) else
           b'SSAGFX02' if any(key[0]==5 for key,_ in records) else b'SSAGFX01')
    header=magic+struct.pack('<II',len(records),0)+bytes.fromhex(base_textures.SHA256)
    return {'graphics.bin':header+b''.join(data for _,data in records),'preview.json':PROFILE}

def declare_palettes(root,rom,tool):
    m=tool.manifest(root)
    from decal_graphics import catalog as decals
    art=decals()
    palettes=[(name,list(struct.unpack_from('<256H',rom,offset))) for name,offset in
              (('original-egypt',0x454a5c),('original-rome',0x454c5c),('original-sprites',0x79effc),('original-menu',0xa8168))]
    palettes.extend([('decal-dry',art['decal/floor/edges']['palette']),('decal-water',art['decal/water/glints']['palette'])])
    for name,colors in palettes:
        obj=tool.definition('palette',m['id'],name);obj['colors']=colors
        if name=='original-sprites':obj['colors'][0]=0
        path=f'definitions/palette/{name}.palette.json';suffix=0
        while obj['id'] in m['assets'] or (root/path).exists():
            if obj['id'] in m['assets']:
                existing=tool.read_json(tool.safe_path(root,m['assets'][obj['id']]))
                if existing.get('format')=='ssa.palette' and existing.get('colors')==obj['colors']:break
            suffix+=1;obj['id']=f'{m["id"]}:palette/{name}-{suffix}';path=f'definitions/palette/{name}-{suffix}.palette.json'
        else:
            tool.write_atomic(root/path,tool.dump(obj));m['assets'][obj['id']]=path
    tool.save_manifest(root,m)

def selected_assets(data,selection):
    require(selection in SELECTIONS,'invalid original asset selection');assets=catalog(data)
    prefixes={'walls':('wall/',),'egypt':('wall/egypt/',),'rome':('wall/rome/',),
              'actors':('actor/',),'sprites':('sprite/',),'skies':('sky/',),
              'presentation':('menu/','netricsa/','story/'),'decals':('decal/',)}
    return assets if selection=='all' else {key:im for key,im in assets.items() if key.startswith(prefixes[selection])}

def create(root,namespace,rom,tool,selection='all'):
    require(not root.exists() or root.is_dir() and not any(root.iterdir()),'choose a new or empty graphics mod directory')
    data=base_textures.read_rom(rom);assets=selected_assets(data,selection);root.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.ssa-graphics-',dir=root.parent) as temp:
        stage=Path(temp)/'mod';tool.init(stage,namespace);declare_palettes(stage,data,tool);m=tool.manifest(stage);m['graphics']={}
        for key,im in assets.items():
            path='graphics/'+key+'.png';tool.write_atomic(stage/path,encode(im['width'],im['height'],im['pixels'],im['palette'],im.get('masked',False)));m['graphics'][key]=path
        tool.save_manifest(stage,m)
        tool.write_atomic(stage/'README.txt',b'Original graphics mod: edit indexed PNGs in graphics/, preserving dimensions, palette and transparency.\nSave as .gro, put it in mods/, then restart the game. Only changed images are compiled.\nWall and actor mip images must be edited separately. Font metrics and sprite parts stay original.\nDo not use Apply Edited Shared Palette for original graphics. The original ROM remains unchanged.\nThis import contains unmodified artwork as local editing references; it is not an enhancement pack yet.\n')
        report=tool.validate(stage);require(not report['errors'],'\n'.join(report['errors']))
        if root.exists():root.rmdir()
        os.replace(stage,root)
    return f'Imported {len(assets)} original graphics into {root}. Edit PNGs, then pack as .gro.'

def import_original(source,rom,tool,selection='all',mode='references'):
    """Merge a bounded import into a saved folder/archive without replacing edits."""
    import source_mod,package_resolver
    require(not source.is_symlink() and not getattr(source.lstat(),'st_file_attributes',0)&0x400,'source links/reparse points are unsupported')
    source=source.resolve();require(source.is_dir() or source.suffix.lower() in ('.gro','.ssm'),'open a mod folder or saved .gro')
    require(mode in ('references','replacements'),'invalid import mode')
    data=base_textures.read_rom(rom);assets=selected_assets(data,selection)
    with tempfile.TemporaryDirectory(prefix='ssa-original-import-') as temp:
        work=Path(temp);root,before=source_mod.snapshot(source,work/'stage');m=tool.manifest(root)
        if mode=='replacements':
            require(not m['overrides'],'convert the legacy texture source before adding replacement targets')
        declare_palettes(root,data,tool);m=tool.manifest(root)
        refs=m['editor'].setdefault('originalAssets',{})
        require(isinstance(refs,dict) and len(refs)<=4096 and all(isinstance(k,str) and isinstance(v,str) for k,v in refs.items()),'invalid original asset import index')
        mapping=m.setdefault('graphics',{}) if mode=='replacements' else m.get('graphics',{})
        added=0
        for key,im in assets.items():
            aliases=(key,)
            if key.startswith('decal/stains-'):
                aliases+=(key.replace('decal/','decal/floor/'),key.replace('decal/','decal/ceiling/'))
            path=next((collection[k] for collection in (mapping,refs) for k in aliases if k in collection),None)
            if path is not None:
                require(path.endswith('.png') and tool.author_path(root,path).is_file(),'missing imported image: '+str(path))
            else:
                base='original/'+key;path=base+'.png';suffix=0
                while tool.author_path(root,path).exists():suffix+=1;path=f'{base}-{suffix}.png'
                tool.write_atomic(root/path,encode(im['width'],im['height'],im['pixels'],im['palette'],im.get('masked',False)));added+=1
            refs[key]=path
            if mode=='replacements':mapping[key]=path
        tool.save_manifest(root,m);report=run(0,2000,tool.validate,root);require(not report['errors'],'\n'.join(report['errors']))
        after={p.relative_to(root).as_posix():p.read_bytes() for p in root.rglob('*') if p.is_file()}
        require(len(after)<=package_resolver.MAX_FILES and sum(map(len,after.values()))<=tool.MAX_PROJECT,'import exceeds source mod limits; choose fewer assets')
        updates={name:value for name,value in after.items() if before.get(name)!=value}
        if updates:
            _,current=source_mod.snapshot(source,work/'check')
            require(current==before,'mod changed during import; save/close other editors and retry')
            if source.is_dir():tool.commit_files(source,{source/name:value for name,value in updates.items()})
            else:tool.pack(root,source)
    return f'Imported {added} images; preserved {len(assets)-added} existing images. Mode: {mode}. Existing edits and content retained.'

def convert(source,output,rom,tool):
    """Save a canonical editable archive, without mutating the legacy source."""
    import source_mod
    require(output.suffix.lower()=='.gro','converted mods use .gro')
    require(output.resolve()!=source.resolve() and not output.resolve().is_relative_to(source.resolve()) and output.resolve()!=rom.resolve(),'save converted mod outside its source and ROM')
    with tempfile.TemporaryDirectory(prefix='ssa-graphics-convert-') as temp:
        root,_=source_mod.snapshot(source,Path(temp))
        require(root.is_dir(),'select an original texture or graphics mod, not a linked campaign')
        m=tool.manifest(root)
        if m.get('graphics'):
            compile_overrides(root,rom,tool)
        else:
            family,colors,replacements=base_textures.replacement_images(root,rom,tool)
            directory='graphics';suffix=0
            while (root/directory).exists():suffix+=1;directory=f'graphics-{suffix}'
            m['graphics']={};m['overrides']={}
            for index,base,decoded in replacements:
                for mip,im in enumerate(decoded):
                    key=f'wall/{base_textures.FAMILIES[family]}/{index:03}/{mip}';path=directory+'/'+key+'.png'
                    tool.write_atomic(root/path,encode(im['width'],im['height'],im['pixels'],colors));m['graphics'][key]=path
            tool.save_manifest(root,m)
            declare_palettes(root,base_textures.read_rom(rom),tool)
        tool.pack(root,output)
    return f'Saved unified graphics mod: {output}. Original source unchanged.'
