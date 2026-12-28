import copy,json,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import arena_editor,runtime_mod,ssa_tool as tool,map_compiler,sprite_editor
from test_arena_items import item_fixture
from test_arena_preview import fixture

class ArenaPackageTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup);self.work=Path(self.tmp.name);self.root=self.work/'source';item_fixture(self.root)
        self.output=self.work/'arena.ssamod';self.identity='arena:map/first'
    def export(self,source=None):return arena_editor.export(source or self.root,self.identity,self.output,tool,runtime=True)
    def test_folder_gro_equivalence_and_flat_members(self):
        archive=self.work/'source.gro';tool.pack(self.root,archive);before=sprite_editor.source_files(self.root)
        self.export();data=self.output.read_bytes();self.export(archive);self.assertEqual(data,self.output.read_bytes())
        with zipfile.ZipFile(self.output) as z:
            self.assertEqual(set(z.namelist()),{'mod.json','content/map.wod','content/preview.json','content/scene.bin','content/starts.bin'})
            manifest=json.loads(z.read('mod.json'));self.assertEqual(manifest['kind'],'arena');self.assertEqual(manifest['version'],2)
            self.assertEqual(manifest['requiredCapabilities'],['indexed-world-v1','custom-arena-v1','arena-items-v1'])
            self.assertEqual(manifest['payloadSha256'],runtime_mod.content_digest({n:z.read(n) for n in z.namelist() if n!='mod.json'}))
            self.assertTrue(all(i.compress_type==zipfile.ZIP_STORED for i in z.infolist()))
        self.assertEqual(before,sprite_editor.source_files(self.root));self.assertEqual(before,sprite_editor.source_files(archive))
    def test_geometry_only_capability(self):
        source=self.work/'geometry';fixture(source,False);self.export(source)
        with zipfile.ZipFile(self.output) as z:self.assertEqual(json.loads(z.read('mod.json'))['requiredCapabilities'],['indexed-world-v1','custom-arena-v1'])
    def test_reject_mixed_root_banks_and_dependencies(self):
        original=tool.read_json(self.root/'mod.json')
        for key,value in (('graphics',{'sky/egypt':'images/prop.png'}),('soundtrack',{'song/0':'arena:music/test'}),('sounds',{'sound/0':'arena:sound/test'}),('dependencies',[{'id':'other','version':'1.0.0'}]),('overrides',{'base:wall/egypt/0':'arena:material/wall'})):
            m=copy.deepcopy(original);m[key]=value;tool.write_atomic(self.root/'mod.json',tool.dump(m));self.output.write_bytes(b'keep')
            with self.subTest(key=key),self.assertRaises((ValueError,TypeError,KeyError)):self.export()
            self.assertEqual(self.output.read_bytes(),b'keep')
    def test_invalid_metadata_and_map_do_not_replace_output(self):
        self.output.write_bytes(b'keep');m=tool.read_json(self.root/'mod.json');m['release']='01.0.0';tool.write_atomic(self.root/'mod.json',tool.dump(m))
        with self.assertRaises(ValueError):self.export()
        self.assertEqual(self.output.read_bytes(),b'keep')
        m['release']='1.0.0';tool.write_atomic(self.root/'mod.json',tool.dump(m));p=self.root/'definitions/map/first.map.json';obj=tool.read_json(p);obj['gameplay']['arenaRespawn']=99;tool.write_atomic(p,tool.dump(obj))
        with self.assertRaises(ValueError):self.export()
        self.assertEqual(self.output.read_bytes(),b'keep')
    def test_unsupported_versions_members_and_output_paths(self):
        entries=map_compiler.compile_arena(self.root,self.identity,tool)
        for version,extra in ((1,{}),(2,{'music.bin':b'invalid'})):
            with self.assertRaises(ValueError):runtime_mod.package(dict(entries,**extra),'arena','arena','1.0.0','Arena',tool,version)
        for output in (self.root/'arena.ssamod',self.work/'arena.zip'):
            with self.assertRaises(ValueError):arena_editor.export(self.root,self.identity,output,tool,runtime=True)
    def test_source_recheck_before_publication(self):
        self.output.write_bytes(b'keep');original=runtime_mod.package
        def mutate(*args,**kwargs):
            result=original(*args,**kwargs);p=self.root/'mod.json';m=tool.read_json(p);m['title']='Changed';tool.write_atomic(p,tool.dump(m));return result
        with patch.object(runtime_mod,'package',side_effect=mutate),self.assertRaises(ValueError):self.export()
        self.assertEqual(self.output.read_bytes(),b'keep')

if __name__=='__main__':unittest.main()
