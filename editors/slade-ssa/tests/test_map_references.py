"""Stable source-sector references survive table reordering without source edits."""
import copy,json,struct,sys,tempfile,unittest,zipfile
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool,map_compiler
import map_references as refs,map_source
from map_fixtures import polygons,text

class MapReferences(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.root=Path(tmp.name)/'mod'
        tool.init(self.root,'references');tool.new_map(self.root,'test');self.path=self.root/'definitions/map/test.map.json'
        self.source=polygons([[(x,0),(x,256),(x+256,256),(x+256,0)] for x in (0,256,512)],ceilings=[224]*3)
        self.obj=tool.read_json(self.path)
        self.obj['gameplay']={'actors':[{'type':5,'x':64,'y':64,'angle':0,'activateSector':'sector2'}],
            'movers':[{'sector':'sector1','kind':'door'}],
            'teleports':[{'sector':'sector2','x':128,'y':128,'angle':0}]}
    def compile(self,obj=None):
        tool.write_atomic(self.path,tool.dump(self.obj if obj is None else obj));tool.write_atomic(self.root/self.obj['sourceMap'],text(self.source).encode())
        return map_compiler.compile_map(self.root,'references:map/test',tool,campaign=True)
    def numeric(self,indices):
        obj=copy.deepcopy(self.obj)
        obj['gameplay']['actors'][0]['activateSector']=indices[2];obj['gameplay']['movers'][0]['sector']=indices[1];obj['gameplay']['teleports'][0]['sector']=indices[2]
        return obj
    def test_stable_and_legacy_compile_identically_after_reorder(self):
        before=self.compile();self.assertEqual(before,self.compile(self.numeric([0,1,2])))
        self.source['sector'].reverse()
        for side in self.source['sidedef']:side['sector']=2-side['sector']
        after=self.compile();self.assertEqual(tool.read_json(self.path),self.obj)
        self.assertEqual(after,self.compile(self.numeric([2,1,0])))
        self.assertNotEqual(before['map.wod'],after['map.wod'])
    def test_missing_and_duplicate_identity_fail(self):
        for field,key in [('actors','activateSector'),('movers','sector'),('teleports','sector')]:
            obj=copy.deepcopy(self.obj);obj['gameplay'][field][0][key]='deleted-sector'
            with self.assertRaisesRegex(ValueError,'sector reference'):self.compile(obj)
        self.source['sector'][1]['user_ssa_id']='sector2'
        with self.assertRaisesRegex(ValueError,'duplicate stable'):self.compile()

    def test_numeric_migration_merge_and_undo(self):
        before=copy.deepcopy(self.source);after=copy.deepcopy(before)
        after['sector'][1]['user_ssa_aliases']='7:sector2';after['sector'].pop()
        obj=self.numeric([0,1,2]);obj['gameplay'].pop('teleports');obj['gameplay']['encounters']={'later':{'activateSector':2}}
        result=refs.retarget(obj,before,after)
        self.assertEqual(result['gameplay']['actors'][0]['activateSector'],'sector2')
        self.assertEqual(result['gameplay']['encounters']['later']['activateSector'],'sector2')
        self.assertEqual(refs.retarget(result,after,before),result) # Undo restores original owner.
        self.assertEqual(refs.index(after['sector'])['sector2'],1)
        self.assertEqual(obj['gameplay']['actors'][0]['activateSector'],2)
    def test_deleted_and_conflicting_merge_bindings(self):
        after=copy.deepcopy(self.source);after['sector'].pop()
        with self.assertRaisesRegex(ValueError,'removed referenced'):refs.retarget(self.obj,self.source,after)
        after['sector'][1]['user_ssa_aliases']='7:sector2'
        obj=copy.deepcopy(self.obj);obj['gameplay']['movers'].append({'sector':'sector2','kind':'door'})
        with self.assertRaisesRegex(ValueError,'conflicting movers'):refs.retarget(obj,self.source,after)
    def test_alias_bounds_and_collisions(self):
        self.assertEqual(len(refs.aliases({'user_ssa_aliases':''.join(f'{len(str(i))}:{i}' for i in range(64))})),64)
        self.assertEqual(refs.aliases({'user_ssa_aliases':'2:é'}),['é'])
        for value in ('x:a','01:a','2:a','1:a1:a','0:', '1:'+chr(233),''.join(f'{len(str(i))}:{i}' for i in range(65))):
            with self.subTest(value=value),self.assertRaises(ValueError):refs.aliases({'user_ssa_aliases':value})
        source=copy.deepcopy(self.source);source['sector'][0]['user_ssa_aliases']='7:sector1'
        with self.assertRaisesRegex(ValueError,'ambiguous map identity'):map_source.parse(text(source))
    def test_snapshot_updates_every_registered_view_and_rejects_bad_inputs(self):
        self.compile(self.numeric([0,1,2]));m=tool.manifest(self.root);m['assets']['references:map/other']='definitions/map/other.map.json'
        other=self.numeric([0,1,2]);other['id']='references:map/other'
        entries={'before/mod.json':tool.dump(m),'path.txt':self.obj['sourceMap'].encode(),'before/'+self.obj['sourceMap']:text(self.source).encode(),
                 'after.udmf':text(self.source).encode()}
        for identity,rel in m['assets'].items():entries['before/'+rel]=tool.dump(other) if identity==other['id'] else (self.root/rel).read_bytes()
        result=refs.plan(entries,tool);self.assertEqual(set(result),{'definitions/map/test.map.json','definitions/map/other.map.json'})
        for data in result.values():self.assertEqual(json.loads(data)['gameplay']['movers'][0]['sector'],'sector1')
        bad=dict(entries);bad['path.txt']=b'../escape.udmf'
        with self.assertRaises(ValueError):refs.plan(bad,tool)

    def test_private_ipc_rejection_preserves_output(self):
        self.compile(self.numeric([0,1,2]));manifest=tool.manifest(self.root)
        old='definitions/map/test.map.json';alternate='definitions/map/test.definition'
        manifest['assets']['references:map/test']=alternate
        entries={'before/mod.json':tool.dump(manifest),'path.txt':self.obj['sourceMap'].encode(),
                 'before/'+self.obj['sourceMap']:text(self.source).encode(),'after.udmf':text(self.source).encode()}
        for rel in manifest['assets'].values():entries['before/'+rel]=(self.root/(old if rel==alternate else rel)).read_bytes()
        def encode(items):
            return b'SSAREF01'+struct.pack('<I',len(items))+b''.join(struct.pack('<II',len(n.encode()),len(v))+n.encode()+v for n,v in items)
        source=self.root.parent/'request.bin';output=self.root.parent/'updates.zip';valid=encode(list(entries.items()))
        source.write_bytes(valid);refs.snapshot(source,output,tool)
        with zipfile.ZipFile(output) as z:
            self.assertEqual(z.namelist(),[alternate]);self.assertEqual(json.loads(z.read(alternate))['gameplay']['actors'][0]['activateSector'],'sector2')
        saved=output.read_bytes()
        cases=[valid[:-1],valid+b'x',b'BADMAGIC'+valid[8:],valid[:8]+struct.pack('<I',4099)+valid[12:],
               valid[:12]+struct.pack('<II',1025,0)+valid[20:],valid[:12]+struct.pack('<II',1,32*1024*1024+1)+valid[20:],
               encode(list(entries.items())+[('path.txt',b'duplicate')]),encode([p for p in entries.items() if p[0]!='before/'+alternate])]
        for data in cases:
            source.write_bytes(data)
            with self.subTest(size=len(data)),self.assertRaises((ValueError,KeyError)):refs.snapshot(source,output,tool)
            self.assertEqual(output.read_bytes(),saved)
        source.write_bytes(valid)
        with self.assertRaisesRegex(ValueError,'separate'):refs.snapshot(source,source,tool)

    def test_sector_alias_compile_equivalence_and_sentinel(self):
        expected=self.compile()
        self.source['sector'][2]['user_ssa_id']='surviving-sector';self.source['sector'][2]['user_ssa_aliases']='7:sector2'
        self.assertEqual(expected,self.compile())
        obj=copy.deepcopy(self.obj);obj['gameplay']['actors'][0]['activateSector']=65535
        self.assertEqual(refs.retarget(obj,self.source,self.source),obj)

if __name__=='__main__':unittest.main()
