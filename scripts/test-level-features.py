"""Build independent positive and negative admission fixtures for the level profile."""
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
EDITOR=ROOT/'editors/slade-ssa'
sys.path[:0]=[str(EDITOR/'backend'),str(EDITOR/'tests')]
import fence_fixtures
import map_compiler
from map_fixtures import polygons,text
import ssa_tool as tool


def reject_sources(root):
    """Check both validation and map compilation, including valid-looking v1 settings."""
    def reject(name,change):
        path=root/'definitions'/name
        original=path.read_bytes()
        obj=tool.read_json(path)
        change(obj)
        tool.write_atomic(path,tool.dump(obj))
        try:
            assert tool.validate(root)['errors'],name
            try:
                map_compiler.compile_map(root,'probe:map/first',tool)
            except ValueError:
                return
            raise AssertionError('unexpectedly compiled '+name)
        finally:
            tool.write_atomic(path,original)

    for name in ('wall','fence'):
        reject('material/'+name+'.material.json',lambda obj:obj.update(
            animation=dict(frames=[dict(image=obj['image'],ticks=3)]*2,loop=True)))
    reject('material/wall.material.json',lambda obj:obj.update(layers=[dict(image=obj['image'],x=0,y=0)]))
    reject('map/first.map.json',lambda obj:obj.update(spatialProfile='convex-cells'))
    reject('map/first.map.json',lambda obj:obj['gameplay']['actors'][0].update(health=50))
    path=tool.add(root,'enemy','guard')
    reject(path.removeprefix('definitions/'),lambda obj:obj.update(baseType=7,health=50))
    print('PASS retired source options')


def run(work):
    args=[ROOT/'build/native-windows/Release/ssa_level_features_check.exe',ROOT/'orig/SSA.gba']

    def probe(mode,name,entries,scene=None,wod=None):
        scene=bytearray(entries['scene.bin'] if scene is None else scene)
        if wod is not None:
            scene[8:40]=hashlib.sha256(wod).digest()
            entries=dict(entries,**{'map.wod':bytes(wod)})
        path=work/(name+'.zip')
        tool.write_zip(path,dict(entries,**{'scene.bin':bytes(scene)}))
        args.extend([mode,path])

    root=work/'mod'
    tool.init(root,'probe')
    tool.new_map(root,'first')
    path=root/'definitions/map/first.map.json'
    obj=tool.read_json(path)
    obj.update(spatialProfile='sector-tree',gameplay=dict(title='Sector test',actors=[dict(type=7,x=384,y=128)]))
    tool.write_atomic(path,tool.dump(obj))
    source=polygons([[(0,0),(0,512),(256,512),(256,256),(512,256),(512,0)],
                     [(512,0),(512,256),(768,256),(768,0)]])
    (root/'maps/first.udmf').write_text(text(source),encoding='utf8')
    entries=map_compiler.compile_map(root,'probe:map/first',tool)
    probe('concave','concave',entries)
    for flag in (64,8,4096):
        scene=bytearray(entries['scene.bin'])
        struct.pack_into('<H',scene,50,32|flag)
        probe('reject','flag'+str(flag),entries,scene)
    scene=bytearray(entries['scene.bin'])
    scene[scene.index(b'SSAGAME1')+4204+14]=25
    probe('reject','health',entries,scene)
    for offset in (0,8,24):
        wod=bytearray(entries['map.wod'])
        wod[wod.index(b'SSABOX01')+offset]^=1
        probe('reject','badbox'+str(offset),entries,wod=wod)
    obj.pop('spatialProfile')
    tool.write_atomic(path,tool.dump(obj))
    source,_=fence_fixtures.populate(root,tool)
    fence=map_compiler.compile_map(root,'probe:map/first',tool)
    probe('fence','blocking',fence)
    for flag in (4,20,21):
        wod=bytearray(fence['map.wod'])
        line=next(i for i,v in enumerate(source['linedef']) if v.get('twosided'))
        wod[struct.unpack_from('<I',wod,28+7*4)[0]+line*40+26]=flag
        probe('reject','line'+str(flag),fence,wod=wod)
    reject_sources(root)
    for arg in sys.argv[1:]:
        p=Path(arg)
        args.extend(['arena' if p.suffix=='.zip' else 'campaign',p])
    subprocess.run(args,check=True)


if __name__=='__main__':
    with tempfile.TemporaryDirectory() as tmp:
        run(Path(tmp))
