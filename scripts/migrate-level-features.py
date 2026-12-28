"""Convert a legacy SSA source folder or GRO into a new editable GRO.

Only this offline converter understands old layered artwork. Never rewrite
a source in place. Rebuild runtime packages and caches from the converted GRO.
"""
import argparse
from collections import Counter
from pathlib import Path
import sys
import tempfile

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'editors/slade-ssa/backend'))
import map_source
from png_profile import decode,encode,require
from sprite_editor import source_files
import ssa_tool as tool


def _render(material,palette,read):
    base=decode(read(material['image']),palette)
    if 'layers' not in material:
        return base
    layers=material['layers']
    require(isinstance(layers,list) and 1<=len(layers)<=32,'composite material requires 1..32 layers')
    w,h=base['width'],base['height']
    require(w<=512 and h<=512,'composite material canvas exceeds 512x512')
    pixels=bytearray(base['pixels'])
    for layer in layers:
        require(isinstance(layer,dict) and set(layer)=={'image','x','y'},'composite layer requires only image, x and y')
        require(all(type(layer[k]) is int and -512<=layer[k]<=512 for k in ('x','y')),'composite offsets must be integers in -512..512')
        require(isinstance(layer['image'],str) and layer['image'].lower().endswith('.png'),'composite layers must use indexed PNG')
        image=decode(read(layer['image']),palette);lw,lh=image['width'],image['height']
        require(lw<=512 and lh<=512,'composite layer exceeds 512x512')
        x0,y0=layer['x'],layer['y']
        require(x0<w and y0<h and x0+lw>0 and y0+lh>0,'composite layer lies entirely outside the canvas')
        for y in range(max(0,y0),min(h,y0+lh)):
            for x in range(max(0,x0),min(w,x0+lw)):
                color=image['pixels'][(y-y0)*lw+x-x0]
                if color or not image['masked']:pixels[y*w+x]=color
    return dict(base,pixels=bytes(pixels))


def migrate_geometry(data,counts):
    text=map_source.read_source(data)
    updated,changes=map_source.normalize_legacy_portals(text)
    if not changes:
        return data
    for row in changes:
        counts['low rails' if row['kind']=='removed-bottom-peg' else 'screens opened']+=1
    return map_source.make_zip(updated) if data.startswith(b'PK') else map_source.encode_source(updated)


def convert(original):
    files=original.copy()
    counts=Counter()

    def read(path):
        return tool.parse_json(files[path].decode('utf-8'))

    manifest=read('mod.json')
    assets=manifest['assets']
    caps=manifest.get('requiredCapabilities',[])
    updated=['sector-tree-v1' if c=='convex-cells-v1' else c for c in caps
             if c not in ('material-animation-v1','bottom-pegged-fences-v1')]
    if updated!=caps:
        manifest['requiredCapabilities']=updated
        files['mod.json']=tool.dump(manifest)
    visited=set()
    for path in assets.values():
        obj=read(path)
        kind=obj['format']
        if kind=='ssa.map':
            if obj.get('spatialProfile')=='convex-cells':
                obj['spatialProfile']='sector-tree'
                counts['sector trees']+=1
            for actor in obj.get('gameplay',{}).get('actors',[]):
                if actor.pop('health',0):
                    counts['enemy overrides']+=1
            geo=obj.get('sourceMap')
            if geo and geo not in visited:
                files[geo]=migrate_geometry(files[geo],counts)
                visited.add(geo)
        elif kind=='ssa.enemy' and obj.get('health'):
            obj['health']=0
            counts['enemy overrides']+=1
        elif kind=='ssa.material':
            if 'animation' in obj:
                # The old compiler required frame zero to equal the base image.
                obj.pop('animation')
                counts['animations frozen']+=1
            if 'layers' in obj:
                palette=read(assets[obj.get('editor',{}).get('palette',manifest['editor']['palette'])])['colors']
                image=_render(obj,palette,files.__getitem__)
                dest=f"images/baked-{counts['composites']}.png"
                require(dest not in {p.casefold() for p in files},'baked image path already exists')
                files[dest]=encode(image['width'],image['height'],image['pixels'],palette,image['masked'])
                obj['image']=dest
                del obj['layers']
                counts['composites']+=1
        if obj!=read(path):
            files[path]=tool.dump(obj)
    return files,counts


def migrate(source,output):
    require(output.suffix.lower()=='.gro' and not output.exists(),'choose a new .gro output')
    require(not source.is_dir() or source.resolve() not in output.resolve().parents,
            'write the output outside the source folder')
    files,counts=convert(source_files(source))

    output.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as stage:
        for name,payload in files.items():
            target=tool.safe_path(Path(stage),name)
            target.parent.mkdir(exist_ok=True,parents=True)
            target.write_bytes(payload)
        validation=tool.validate(Path(stage))
        require(not validation['errors'],str(validation['errors'][:5]))
        archive=Path(stage)/'converted.gro'
        tool.write_source_zip(archive,files)
        require(source_files(archive)==files,'converted archive did not round-trip')
        with output.open('xb') as target:
            target.write(archive.read_bytes())
    print(source,'->',output,dict(counts))


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    migrate(args.source,args.output)
