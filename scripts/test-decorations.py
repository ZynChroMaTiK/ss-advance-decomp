"""Synthetic scenery timeline/direction admission and native integration."""
from pathlib import Path
import copy,json,struct,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_compiler,map_source
from catalog import definition
from png_profile import encode
from sprite_fixtures import populate
from map_fixtures import text

def main():
    output=ROOT/'build/decorations';output.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as temporary:
        root=Path(temporary)/'mod';tool.init(root,'decorations');tool.new_map(root,'first')
        source,obj,sprite=populate(root,tool);manifest=tool.manifest(root)
        palette=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
        pixels=bytes(20+(x//32)*2+y//32 if 4<=x%32<28 and 2<=y%32<32 else 0 for y in range(64) for x in range(256))
        tool.write_atomic(root/'images/prop.png',encode(256,64,pixels,palette,True))
        sprite.update(directions=8,frames=[dict(name=f'd{d}f{f}',rect=[d*32,f*32,32,32],pivot=[16,32]) for d in range(8) for f in range(2)])
        anim=definition('animation','decorations','prop');anim.update(sprite=sprite['id'],sequences={'idle':{'frames':[{'frame':'d0f0','ticks':3},{'frame':'d0f1','ticks':5}],'loop':True}})
        obj['animation']=anim['id'];source['thing'].append(dict(source['thing'][1],x=500,angle=180,user_ssa_id='second'))
        for kind,value in (('sprite',sprite),('object',obj),('animation',anim)):
            path=f'definitions/{kind}/prop.{kind}.json';tool.write_atomic(root/path,tool.dump(value));manifest['assets'][value['id']]=path
        tool.save_manifest(root,manifest)
        path=root/manifest['assets']['decorations:map/first'];m=tool.read_json(path);m.update(spatialProfile='sector-tree',gameplay={'title':'Decoration test'});tool.write_atomic(path,tool.dump(m))
        tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(source)))
        entries=map_compiler.compile_map(root,m['id'],tool);scene=entries['scene.bin'];at=scene.index(b'SSADECO1')
        assert struct.unpack_from('<H',scene,50)[0]&2048
        good=output/'good.zip';tool.write_zip(good,entries);bad=[]
        def mutation(name,offset,data):
            e=dict(entries);s=bytearray(scene);s[offset:offset+len(data)]=data;e['scene.bin']=bytes(s)
            dest=output/(name+'.zip');tool.write_zip(dest,e);bad.append(dest)
        for name,offset,data in [('objects-zero',at+8,b'\0\0'),('banks-zero',at+10,b'\0\0'),('banks-excess',at+10,b'\x41\0'),
            ('directions',at+16,b'\x07\0'),('frames',at+18,b'\x21\0'),('steps',at+20,b'\x41\0'),('loop',at+22,b'\x02\0'),
            ('unknown-frame',at+24,b'\x02\0'),('zero-ticks',at+26,b'\0\0'),('long-ticks',at+26,struct.pack('<H',3601)),
            ('empty-frame',at+32,bytes(1024)),('missing-flag',50,struct.pack('<H',struct.unpack_from('<H',scene,50)[0]&~2048))]:mutation(name,offset,data)
        placements=at+32+16*1024
        for name,offset,data in [('bank-index',placements+10,b'\x01\0'),('reserved',placements+12,b'\x01\0'),('reserved-byte',placements+15,b'\x01'),('outside',placements,struct.pack('<h',-100)),('below-floor',placements+4,struct.pack('<h',-1))]:mutation(name,offset,data)
        for name,change in [('bad-direction',lambda:sprite.update(directions=4)),('bad-duration',lambda:anim['sequences']['idle']['frames'][0].update(ticks=0)),('bad-pivot',lambda:sprite['frames'][1].update(pivot=[0,0]))]:
            old_sprite,old_anim=copy.deepcopy(sprite),copy.deepcopy(anim);change()
            for kind,value in (('sprite',sprite),('animation',anim)):tool.write_atomic(root/f'definitions/{kind}/prop.{kind}.json',tool.dump(value))
            try:map_compiler.compile_map(root,m['id'],tool)
            except ValueError:pass
            else:raise AssertionError(name+' accepted')
            sprite,anim=old_sprite,old_anim
            for kind,value in (('sprite',sprite),('animation',anim)):tool.write_atomic(root/f'definitions/{kind}/prop.{kind}.json',tool.dump(value))
        command=[ROOT/'build/native-windows/Release/ssa_decorations_check.exe',ROOT/'orig/SSA.gba',good,*bad]
        result=subprocess.run([str(p) for p in command],capture_output=True,text=True,timeout=180)
        log=result.stdout+result.stderr;(output/'native.log').write_text(log);print(log);assert result.returncode==0
        report=dict(result='passed',native_malformed_cases=len(bad),source_malformed_cases=3,log=log)
        (ROOT/'analysis/decorative-sprites-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
