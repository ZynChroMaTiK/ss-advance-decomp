"""Conservation and bounded conversion checks for the pinned original maps."""
from pathlib import Path
from collections import defaultdict
import json,struct,sys,unittest,zlib
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(ROOT/'editors/slade-ssa/backend'))
import original_maps as original,original_map_adaptation as conversion
from map_source import parse


class Adaptation(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.rom=original.read_rom(ROOT/'orig/SSA.gba')

    def test_all_16_area_endpoints_and_supported_actors(self):
        script_count=0
        for index in range(16):
            with self.subTest(map=index):
                text,report,palette,_=original.geometry(self.rom,index);old=parse(text)
                script_count+=len(report['originalScripts'])
                raw,_=original.decode_lz77(self.rom[report['romOffset']:]);rows=original.records(raw)
                output,gameplay=conversion.adapt(text,report,raw,rows,palette);new=parse(output)
                for repair in report['topologyRepairs']:
                    self.assertEqual(index,1);self.assertEqual(repair['line'],560)
                    self.assertEqual(old['sidedef'][repair['side']]['sector'],repair['fromSector'])
                    old['sidedef'][repair['side']]['sector']=repair['toSector']
                expected=defaultdict(int);actual=defaultdict(int)
                for line in old['linedef']:
                    a,b=(old['vertex'][line[k]] for k in ('v1','v2'));area=a['x']*b['y']-b['x']*a['y']
                    expected[old['sidedef'][line['sidefront']]['sector']]-=area
                    if line['sideback']>=0:expected[old['sidedef'][line['sideback']]['sector']]+=area
                for line in new['linedef']:
                    a,b=(new['vertex'][line[k]] for k in ('v1','v2'));area=a['x']*b['y']-b['x']*a['y']
                    actual[report['cellOriginalSectors'][new['sidedef'][line['sidefront']]['sector']]]-=area
                    if line['sideback']>=0:actual[report['cellOriginalSectors'][new['sidedef'][line['sideback']]['sector']]]+=area
                self.assertEqual(dict(expected),{s:actual[s] for s in expected})
                self.assertTrue(all(expected[s]==0 for s in report['unboundedSectors']))
                boundaries=defaultdict(list)
                for line in new['linedef']:
                    a,b=((new['vertex'][line[k]]['x'],new['vertex'][line[k]]['y']) for k in ('v1','v2'))
                    for side,p,q in ((line['sidefront'],a,b),(line['sideback'],b,a)):
                        if side>=0:boundaries[report['cellOriginalSectors'][new['sidedef'][side]['sector']]].append((p,q))
                for line in old['linedef']:
                    front=old['sidedef'][line['sidefront']]['sector'];back=old['sidedef'][line['sideback']]['sector'] if line['sideback']>=0 else -1
                    if front==back:continue
                    a,b=((old['vertex'][line[k]]['x'],old['vertex'][line[k]]['y']) for k in ('v1','v2'))
                    for sector,p,q in ((front,a,b),(back,b,a)):
                        if sector<0 or sector in report['unboundedSectors']:continue
                        dx,dy=q[0]-p[0],q[1]-p[1];length=dx*dx+dy*dy;coverage=0
                        for c,d in boundaries[sector]:
                            if conversion.cross(p,q,c) or conversion.cross(p,q,d):continue
                            start=dx*(c[0]-p[0])+dy*(c[1]-p[1]);end=dx*(d[0]-p[0])+dy*(d[1]-p[1])
                            if 0<=start<end<=length:coverage+=end-start
                        self.assertEqual(coverage,length,(index,sector,p,q))
                old_points={(v['x'],v['y']) for v in old['vertex']}
                self.assertTrue({(v['x'],v['y']) for v in new['vertex']}<=old_points)
                self.assertEqual(len(report['vertexSourceIndices']),len(new['vertex']))
                for v,i in zip(new['vertex'],report['vertexSourceIndices']):self.assertEqual((v['x'],v['y']),struct.unpack('<hh',rows['vertices'][i]))
                imported=set(report['importedActorThings']);omitted={r['thing'] for r in report['omittedActors']}
                self.assertFalse(imported&omitted)
                self.assertEqual({t['index'] for t in report['omittedThings']},omitted)
                self.assertEqual(imported|omitted,set(range(len(report['originalThings'])))-{report['selectedStart']})
                for actor,i in zip(gameplay['actors'],report['importedActorThings']):
                    old_actor=report['originalThings'][i]
                    self.assertEqual((actor['type'],actor['x'],actor['y']),(old_actor['type'],old_actor['x'],old_actor['y']))
                    self.assertEqual(round(actor['angle']*65536/360)&65535,old_actor['heading'])
                    self.assertFalse(old_actor['parameter'])
                # No wall image/palette data is generated or remapped by subdivision.
                aliases={entry['alias'] for entry in report['wallTextures']}
                self.assertTrue({s[k] for s in new['sidedef'] for k in ('texturetop','texturemiddle','texturebottom')}<=aliases|{'-'})
        self.assertEqual(script_count,116)

    def test_malformed_partition_recipe_rejected(self):
        _,report,_,_=original.geometry(self.rom,0);raw,_=original.decode_lz77(self.rom[report['romOffset']:]);rows=original.records(raw)
        blob=(ROOT/'editors/slade-ssa/backend/original-map-cells.bin.z').read_bytes();recipe=json.loads(zlib.decompress(blob))
        values=[blob[:-1],blob+b'extra',zlib.compress(b' '*262145),b'x'*65537]
        changed=json.loads(json.dumps(recipe));changed['maps'][0]['decodedSha256']='0'*64;values.append(zlib.compress(json.dumps(changed).encode()))
        changed=json.loads(json.dumps(recipe));changed['maps'][0]['cells'][0][1][0]=65535;values.append(zlib.compress(json.dumps(changed).encode()))
        changed=json.loads(json.dumps(recipe));changed['maps'][0]['cells']*=20;values.append(zlib.compress(json.dumps(changed).encode()))
        for data in values:
            with patch.object(Path,'read_bytes',return_value=data):
                with self.assertRaises((ValueError,zlib.error)):conversion.partition(raw,rows,0)


if __name__=='__main__':unittest.main()
