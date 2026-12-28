import copy,io,json,struct,sys,tempfile,unittest,zipfile
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool,map_compiler,material_image,package_resolver
from png_profile import encode,decode
from link_fixtures import linked


class MaterialLayerTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.work=Path(self.temp.name);self.root=self.work/'source';tool.init(self.root,'layers');tool.new_map(self.root,'first')
        self.path=self.root/'definitions/material/wall.material.json';self.mat=tool.read_json(self.path)
        self.palette=tool.read_json(self.root/'definitions/palette/main.palette.json')['colors']
        self.write('images/wall.png',64,64,bytes([5])*4096)
        self.write('images/layer.png',4,4,bytes([0,9,0,11])*4,True)
        self.mat['layers']=[{'image':'images/layer.png','x':-1,'y':1}];self.save()
    def write(self,name,w,h,pixels,masked=False):tool.write_atomic(self.root/name,encode(w,h,pixels,self.palette,masked))
    def save(self):tool.write_atomic(self.path,tool.dump(self.mat))
    def test_layers_only_in_offline_migration(self):
        import runpy
        from sprite_editor import source_files
        convert=runpy.run_path(str(Path(__file__).resolve().parents[3]/'scripts/migrate-level-features.py'))['convert']
        self.assertTrue(tool.validate(self.root)['errors'])
        with self.assertRaises(ValueError):material_image.load(self.root,self.mat,self.palette,tool)
        with self.assertRaises(ValueError):map_compiler.compile_map(self.root,'layers:map/first',tool)
        with self.assertRaises(ValueError):tool.refresh_resources(self.root)
        self.mat['animation']={'frames':[{'image':'images/wall.png','ticks':2},{'image':'images/next.png','ticks':2}],'loop':True}
        self.write('images/next.png',64,64,bytes([7])*4096)
        self.save()
        original=source_files(self.root)
        files,counts=convert(original)
        self.assertEqual(counts,{'animations frozen':1,'composites':1})
        self.assertEqual(source_files(self.root),original)
        obj=json.loads(files['definitions/material/wall.material.json'])
        self.assertNotIn('animation',obj)
        self.assertNotIn('layers',obj)
        self.assertEqual(decode(files[obj['image']],self.palette)['pixels'][64:68],bytes([9,5,11,5]))
        self.assertEqual(convert(files),(files,{}))

    def test_malformed_layers_palette_size_paths_and_transforms(self):
        saved=copy.deepcopy(self.mat)
        for layers in ([],None,[{'image':'images/layer.png','x':True,'y':0}],
                       [{'image':'images/layer.png','x':512,'y':512}],
                       [{'image':'images/layer.png','x':0,'y':0,'alpha':.5}],
                       [{'image':'../outside.png','x':0,'y':0}],
                       [{'image':'images/LAYER.png','x':0,'y':0}],saved['layers']*33):
            self.mat=copy.deepcopy(saved);self.mat['layers']=layers;self.save()
            with self.subTest(layers=layers):self.assertTrue(tool.validate(self.root)['errors'])
        self.mat=saved;self.save();wrong=list(self.palette);wrong[1]^=1
        tool.write_atomic(self.root/'images/layer.png',encode(4,4,bytes(16),wrong,True));self.assertTrue(tool.validate(self.root)['errors'])
        self.write('images/layer.png',1024,1,bytes(1024));self.assertTrue(tool.validate(self.root)['errors'])
    def test_linked_packages_reject_layer_payloads(self):
        folder=self.work/'linked';folder.mkdir();profile=linked(folder);root=folder/'patch'
        path=root/'definitions/material/wall.material.json';mat=tool.read_json(path);mat['layers']=[{'image':'images/layer.png','x':0,'y':0}]
        tool.write_atomic(root/'images/layer.png',encode(2,2,bytes([11])*4,self.palette));tool.write_atomic(path,tool.dump(mat))
        with self.assertRaises(ValueError):package_resolver.build(profile,tool)


if __name__=='__main__':unittest.main()
