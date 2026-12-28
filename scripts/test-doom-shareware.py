"""Validate the locally generated Doom adaptation; no WAD download or extraction."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import zipfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'editors/slade-ssa/backend'))
import ssa_tool as tool


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pack',type=Path,default=ROOT/'mods/doom-shareware.gro')
    parser.add_argument('--runtime',type=Path,default=ROOT/'build/doom-shareware/final-runtime.zip')
    args=parser.parse_args();work=ROOT/'build/doom-shareware/admission-fixtures';work.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(args.pack) as archive:
        assert not any(n.lower().endswith(('.zip','.wad','.gro','.ssm','.ssaproj','.ssamod')) for n in archive.namelist())
        assert sum(n.startswith('maps/') and n.endswith('.udmf') for n in archive.namelist())==9
        report=json.loads(archive.read('PORT-REPORT.json'))
        palette=json.loads(archive.read('definitions/palette/main.palette.json'))['colors']
    rom=(ROOT/'orig/SSA.gba').read_bytes()
    assert hashlib.sha1(rom).hexdigest()=='4ff48d8c18b70a5184758f1917343ae85a70858e'
    original=struct.unpack_from('<256H',rom,0x454a5c)
    assert set(original)<=set(palette) and len(palette)==256
    assert all(m['exit_reachable'] for m in report['maps'])
    with zipfile.ZipFile(args.runtime) as archive:entries={n:archive.read(n) for n in archive.namelist()}
    paths=[]
    def bad_map(label,mapid,entry,offset,blob):
        prefix=f'content/maps/{mapid:03}/';e={n[len(prefix):]:d for n,d in entries.items() if n.startswith(prefix)}
        p=bytearray(e[entry]);p[offset:offset+len(blob)]=blob;e[entry]=bytes(p)
        if entry=='map.wod':
            p=bytearray(e['scene.bin']);p[8:40]=hashlib.sha256(e[entry]).digest();e['scene.bin']=bytes(p)
        out=work/(label+'.zip');tool.write_zip(out,e);paths.append(out)
    wod=entries['content/maps/000/map.wod'];leaf=struct.unpack_from('<I',wod,44)[0];seg=struct.unpack_from('<I',wod,48)[0]
    flags=entries['content/maps/000/scene.bin'][50]
    bad_map('wrong-leaf',0,'map.wod',leaf+4,b'\x01\0')
    bad_map('missing-edge',0,'map.wod',leaf,b'\x02\0')
    bad_map('wrong-segment',0,'map.wod',seg,b'\xff\xff')
    bad_map('without-tree',0,'scene.bin',51,bytes([entries['content/maps/000/scene.bin'][51]&~32]))
    bad_map('without-architecture',0,'scene.bin',50,bytes([flags&~32]))
    bad_map('bad-flags',0,'scene.bin',51,b'\x80')
    scene=entries['content/maps/000/scene.bin'];objects=564
    for _ in range(struct.unpack_from('<H',scene,48)[0]):objects+=16+struct.unpack_from('<I',scene,objects+12)[0]
    assert struct.unpack_from('<H',scene,objects)[0]>0
    bad_map('prop-count',0,'scene.bin',objects,struct.pack('<H',65))
    bad_map('prop-radius',0,'scene.bin',objects+4+10,struct.pack('<H',33))
    bad_map('prop-height',0,'scene.bin',objects+4+12,struct.pack('<H',257))
    bad_map('prop-outside',0,'scene.bin',objects+4,struct.pack('<h',32767))
    scene=entries['content/maps/003/scene.bin'];at=scene.index(b'SSATELE1')
    bad_map('transport-source',3,'scene.bin',at+12,b'\xff\xff')
    bad_map('transport-outside',3,'scene.bin',at+14,struct.pack('<h',9000))
    bad_map('transport-count',3,'scene.bin',at+8,struct.pack('<H',17))
    bad_map('transport-flag',3,'scene.bin',50,bytes([scene[50]&~128]))
    for cap in ('sector-tree-v1','sector-teleports-v1'):
        e=dict(entries);m=json.loads(e['mod.json']);m['requiredCapabilities'].remove(cap);e['mod.json']=tool.dump(m)
        out=work/(cap+'.zip');tool.write_zip(out,e);paths.append(out)
    command=[ROOT/'build/native-windows/Release/ssa_convex_cells_check.exe',ROOT/'orig/SSA.gba',args.runtime,*paths]
    result=subprocess.run(list(map(str,command)),cwd=ROOT,capture_output=True,text=True,timeout=300)
    assert result.returncode==0,result.stdout+result.stderr
    evidence=dict(result='pass',pack=str(args.pack.relative_to(ROOT)) if args.pack.is_relative_to(ROOT) else str(args.pack),
                  pack_sha256=hashlib.sha256(args.pack.read_bytes()).hexdigest(),maps=report['maps'],nested_archives=0,
                  original_palette_colors_preserved=len(set(original)),native_output=result.stdout.splitlines(),
                  malformed_packages=len(paths),full_campaign_playthrough=False,original_rom_sha1=hashlib.sha1(rom).hexdigest())
    (ROOT/'analysis/doom-shareware-validation.json').write_text(json.dumps(evidence,indent=2)+'\n')
    print(result.stdout,end='')


if __name__=='__main__':main()
