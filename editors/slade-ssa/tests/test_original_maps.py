"""Original geometry conversion, bounds, publication and preservation contracts."""
from pathlib import Path
import hashlib
import json
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(ROOT/'editors/slade-ssa/backend'))
import original_maps as importer
import ssa_tool as tool
from map_source import parse
from png_profile import decode, palette_bytes
from sprite_editor import source_files


class OriginalMaps(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rom_path=ROOT/'orig/SSA.gba';cls.rom=importer.read_rom(cls.rom_path)

    def test_all_original_geometry_and_hashes(self):
        known=json.loads((ROOT/'analysis/native-map-assets-validation.json').read_text())['maps']
        for index in range(16):
            with self.subTest(index=index):
                text,report,colors,images=importer.geometry(self.rom,index);source=parse(text)
                self.assertEqual(report['decodedSha256'],known[index]['decoded_sha256'])
                self.assertFalse(report['runtimeReady']);self.assertEqual(report['scope'],'geometry-draft')
                raw,consumed=importer.decode_lz77(self.rom[report['romOffset']:]);rows=importer.records(raw)
                self.assertEqual(consumed,report['compressedBytes'])
                for i,v in enumerate(source['vertex']):self.assertEqual((v['x'],v['y']),struct.unpack('<hh',rows['vertices'][report['vertexSourceIndices'][i]]))
                self.assertEqual(report['originalVertices'],[v.hex() for v in rows['vertices']])
                used_vertices={v for row in rows['lines'] for v in struct.unpack_from('<HH',row)}
                self.assertEqual(set(report['vertexSourceIndices']),used_vertices)
                for i,s in enumerate(source['sector']):
                    row=rows['sectors'][i];floor,ceiling=struct.unpack_from('<hh',row)
                    self.assertEqual((s['heightfloor'],s['heightceiling']),(floor,ceiling if ceiling>floor else floor+128))
                    self.assertEqual((s['texturefloor'],s['textureceiling']),(f'SSA{row[10]:03}',f'SSA{row[11]:03}'))
                    self.assertEqual(report['originalSectors'][i],row.hex())
                for i,s in enumerate(source['sidedef']):
                    row=rows['sides'][i];x,y,upper,middle,lower,sector=struct.unpack('<hh4H',row)
                    self.assertEqual((s['offsetx'],s['offsety'],s['sector']),(x,y,sector))
                    for field,number in zip(('texturetop','texturemiddle','texturebottom'),(upper,middle,lower)):
                        if number==65535:self.assertEqual(s[field],'-')
                        else:
                            actual=next(im for im in images if f'T{im["index"]:03}'==s[field])
                            self.assertEqual(actual['mips'][0]['name'].split(b'\0')[0].lower(),rows['textures'][number][:8].split(b'\0')[0].lower())
                for i,line in enumerate(source['linedef']):
                    row=rows['lines'][i];flags=struct.unpack_from('<H',row,26)[0]
                    self.assertEqual(tuple(report['vertexSourceIndices'][line[k]] for k in ('v1','v2')),struct.unpack_from('<HH',row))
                    front,back=struct.unpack_from('<HH',row,8)
                    self.assertEqual((line['sidefront'],line['sideback']),(front,back if flags&4 else -1))
                    for field,bit in (('blocking',1),('twosided',4),('dontpegtop',8),('dontpegbottom',16)):
                        self.assertEqual(line[field],bool(flags&bit))
                    self.assertEqual(report['originalLines'][i],row.hex())
                self.assertEqual(len(report['originalThings']),len(rows['things']))
                self.assertEqual(len(report['omittedThings'])+1,len(rows['things']))
                start=report['originalThings'][report['selectedStart']];draft=source['thing'][0]
                self.assertEqual((draft['x'],draft['y']),(start['x'],start['y']))
                self.assertEqual([t['rawHex'] for t in report['originalThings']],[r.hex() for r in rows['things']])
                self.assertEqual(importer.geometry(self.rom,index),(text,report,colors,images))

    def test_decoder_truncation_and_oversized_streams(self):
        for index in range(16):
            offset=struct.unpack_from('<I',self.rom,importer.TABLE+4*index)[0]-0x8000000
            data=self.rom[offset:];_,size=importer.decode_lz77(data)
            for count in (0,1,3,4,5,size//2,size-1):
                with self.assertRaises(ValueError):importer.decode_lz77(data[:count])
        for data in (b'\x11\x48\0\0',b'\x10\xff\xff\xff',b'\x10\x48\0\0\x80\0\0'):
            with self.assertRaises(ValueError):importer.decode_lz77(data)

    def test_section_bounds_and_aliases(self):
        offset=struct.unpack_from('<I',self.rom,importer.TABLE)[0]-0x8000000;raw,_=importer.decode_lz77(self.rom[offset:])
        for location,value in ((0,b'BAD!'),(4,b'\0\0'),(28,struct.pack('<I',0xffffffff)),(60,raw[56:60]),(36,struct.pack('<I',len(raw)-1))):
            bad=bytearray(raw);bad[location:location+len(value)]=value
            with self.assertRaises(ValueError):importer.records(bad)

    def test_rom_and_index_rejection(self):
        for index in (-1,16,True,1.0,'0'):
            with self.assertRaises(ValueError):importer.geometry(self.rom,index)
        changed=bytearray(self.rom);changed[-1]^=1
        with self.assertRaises(ValueError):importer.geometry(changed,0)

    def test_changed_rom_before_publication_is_rejected(self):
        with tempfile.TemporaryDirectory(prefix='ssa-map-import-rom-race-') as temp:
            target=Path(temp)/'draft'
            with patch.object(importer,'read_rom',side_effect=[self.rom,ValueError('unsupported or modified SSA ROM')]):
                with self.assertRaisesRegex(ValueError,'modified SSA ROM'):importer.create(target,'imported',self.rom_path,12,tool)
            self.assertFalse(target.exists());self.assertEqual(list(Path(temp).iterdir()),[])

    def test_invalid_namespace_has_no_side_effects(self):
        with tempfile.TemporaryDirectory(prefix='ssa-map-import-name-') as temp:
            target=Path(temp)/'draft'
            for name in ('base','../outside','UPPER','', 'x'*49):
                with self.assertRaises(ValueError):importer.create(target,name,self.rom_path,0,tool)
            self.assertEqual(list(Path(temp).iterdir()),[])

    def test_create_archive_roundtrip_and_exact_artwork(self):
        with tempfile.TemporaryDirectory(prefix='ssa-map-import-test-') as temp:
            work=Path(temp);folder=work/'draft'
            importer.create(folder,'imported',self.rom_path,0,tool)
            report=tool.read_json(folder/'import/original-map.json');m=tool.manifest(folder)
            self.assertFalse(m['overrides']);self.assertFalse(m['dependencies']);self.assertFalse(m['requiredCapabilities'])
            self.assertFalse(tool.validate(folder)['errors'])
            _,_,colors,images=importer.geometry(self.rom,0)
            for im in images:
                actual=decode((folder/f'images/tex{im["index"]:03}.png').read_bytes(),colors);original=im['mips'][0]
                self.assertEqual((actual['width'],actual['height'],actual['pixels']),(original['width'],original['height'],original['pixels']))
                self.assertFalse(actual['masked']);self.assertEqual(actual['palette'],palette_bytes(colors))
            self.assertEqual(report['romSha256'],hashlib.sha256(self.rom_path.read_bytes()).hexdigest())
            before=source_files(folder);archive=work/'draft.gro';tool.pack(folder,archive)
            restored=work/'restored';tool.unpack(archive,restored);self.assertEqual(source_files(restored),before)
            with self.assertRaises(ValueError):importer.create(folder,'imported',self.rom_path,0,tool)
            self.assertEqual(source_files(folder),before)

    def test_failure_and_publication_race_leave_destination_alone(self):
        with tempfile.TemporaryDirectory(prefix='ssa-map-import-failure-') as temp:
            work=Path(temp);target=work/'draft'
            with patch.object(tool,'validate',return_value={'errors':['injected admission failure']}):
                with self.assertRaisesRegex(ValueError,'injected'):importer.create(target,'imported',self.rom_path,13,tool)
            self.assertFalse(target.exists());self.assertEqual(list(work.iterdir()),[])
            original=tool.publish_import
            def occupied(stage,root):
                root.mkdir();(root/'keep.txt').write_bytes(b'foreign');return original(stage,root)
            with patch.object(tool,'publish_import',side_effect=occupied):
                with self.assertRaisesRegex(ValueError,'destination changed'):importer.create(target,'imported',self.rom_path,13,tool)
            self.assertEqual([p.name for p in target.iterdir()],['keep.txt']);self.assertEqual((target/'keep.txt').read_bytes(),b'foreign')


if __name__=='__main__':unittest.main()
