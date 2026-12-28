import copy,sys,tempfile,unittest,zipfile
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool,map_compiler,map_source,editor_maps
import actor_editor,atlas_editor,entry_editor,material_editor,family_editor,sprite_editor
from frozen_files import FrozenPath
from png_profile import encode
from test_arena_items import item_fixture
from map_fixtures import text

def fixture(root):
    source=item_fixture(root,True)
    colors=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
    pixels=bytes(17 if 4<=x<28 and 2<=y<32 else 0 for y in range(32) for x in range(32))
    tool.write_atomic(root/'images/atlas-next.png',encode(32,32,pixels,colors,True))
    for name,index in (('sky',9),('sky-next',11)):
        tool.write_atomic(root/f'images/{name}.png',encode(640,120,bytes([index])*(640*120),colors))
    path=root/tool.add(root,'sky','panorama');obj=tool.read_json(path);obj['image']='images/sky.png';tool.write_atomic(path,tool.dump(obj))
    path=root/tool.add(root,'material','alt');obj=tool.read_json(path);obj['image']='images/next.png';tool.write_atomic(path,tool.dump(obj))
    return source

def field(state,key,value):
    for row in state['tables']['fields']:
        if row[0]==key:row[1]=value;return
    raise AssertionError(key)

def inspect(module,source,path,model):
    module.inspect(source,path,model,tool)
    with zipfile.ZipFile(model) as z:data=z.read('state.bin')
    return (module.unpack_state if module is sprite_editor else module.unpack)(data)

def save(module,source,state,request,check=False):
    request.write_bytes((module.pack_state if module is sprite_editor else module.pack)(state))
    if module is sprite_editor:return module.apply(source,request,tool)
    if module is material_editor:return module.edit(source,request,tool)
    return module.edit(source,request,tool,check)

def operations():
    def timeline(s):
        s['frames']=[dict(s['frames'][0],name='idle0'),dict(s['frames'][0],name='idle1')]
        s['steps']=[[0,3],[1,5]]
    return [
        (actor_editor,'definitions/pickup/health.pickup.json',lambda s:field(s,'baseType','40')),
        (actor_editor,'definitions/object/prop.object.json',lambda s:field(s,'radius','28')),
        (atlas_editor,'definitions/sprite/prop.sprite.json',lambda s:field(s,'image','images/atlas-next.png')),
        (sprite_editor,'definitions/object/prop.object.json',timeline),
        (material_editor,'definitions/material/wall.material.json',lambda s:s.update(image='images/next.png')),
        (family_editor,'definitions/family/main.family.json',lambda s:s.update(materials=[['wall','arena:material/alt']],aliases=[['SSAWALL','arena:material/alt']])),
        (entry_editor,'definitions/map/first.map.json',lambda s:(field(s,'title','Edited arena'),field(s,'sky','arena:sky/panorama'))),
        (entry_editor,'definitions/sky/panorama.sky.json',lambda s:field(s,'image','images/sky-next.png')),
    ]

class ArenaEditorTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup);self.work=Path(self.tmp.name)
        self.root=self.work/'source';self.geometry=fixture(self.root);self.model=self.work/'model.zip';self.request=self.work/'state.bin'
    def open(self,module,path,source=None):return inspect(module,source or self.root,path,self.model)
    def test_composed_folder_and_gro_workflows(self):
        archive=self.work/'source.gro';tool.pack(self.root,archive);baseline=map_compiler.compile_arena(self.root,'arena:map/first',tool);results=[]
        for source in (self.root,archive):
            before=sprite_editor.source_files(source)
            for module,path,change in operations():
                state=self.open(module,path,source);change(state);save(module,source,state,self.request)
                with self.assertRaises(ValueError):save(module,source,state,self.request)
            after=sprite_editor.source_files(source);self.assertEqual(before['maps/first.udmf'],after['maps/first.udmf'])
            self.assertEqual(before['images/prop.png'],after['images/prop.png'])
            destination=source
            if source.is_file():destination=self.work/'restored';tool.unpack(source,destination)
            result=map_compiler.compile_arena(destination,'arena:map/first',tool);results.append(result)
            self.assertEqual(result['map.wod'],baseline['map.wod']);self.assertEqual(result['starts.bin'],baseline['starts.bin']);self.assertNotEqual(result['scene.bin'],baseline['scene.bin'])
        self.assertEqual(results[0],results[1])
    def test_pickup_ankh_rejected_without_source_mutation(self):
        state=self.open(actor_editor,'definitions/pickup/health.pickup.json');field(state,'baseType','48');before=sprite_editor.source_files(self.root)
        with self.assertRaises(ValueError):save(actor_editor,self.root,state,self.request)
        self.assertEqual(before,sprite_editor.source_files(self.root))
    def test_collision_checks_every_player_start_and_item_pad(self):
        # Move a pad near existing scenery: old radius24 fits, edited radius32 does not.
        self.geometry['thing'][-1].update(x=572,y=512)
        tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(self.geometry)))
        map_compiler.compile_arena(self.root,'arena:map/first',tool)
        state=self.open(actor_editor,'definitions/object/prop.object.json');field(state,'radius','32')
        before=sprite_editor.source_files(self.root)
        with self.assertRaises(ValueError):save(actor_editor,self.root,state,self.request)
        self.assertEqual(before,sprite_editor.source_files(self.root))
    def test_entry_rejects_loadout_and_preserves_schedule(self):
        state=self.open(entry_editor,'definitions/map/first.map.json');field(state,'loadout','true');field(state,'health','150')
        before=sprite_editor.source_files(self.root)
        with self.assertRaises(ValueError):save(entry_editor,self.root,state,self.request)
        self.assertEqual(before,sprite_editor.source_files(self.root))
    def test_timeline_rejects_bsp_downgrade(self):
        module,path,change=operations()[3];state=self.open(module,path);change(state);save(module,self.root,state,self.request)
        state=self.open(entry_editor,'definitions/map/first.map.json');field(state,'spatialProfile','bsp')
        with self.assertRaises(ValueError):save(entry_editor,self.root,state,self.request)
    def test_related_material_rejects_broken_arena(self):
        self.geometry['thing'][1]['type']=1 # Mixed campaign/arena starts must never reroute to campaign acceptance.
        tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(self.geometry)))
        state=self.open(material_editor,'definitions/material/wall.material.json');state['image']='images/next.png'
        with self.assertRaises(ValueError):save(material_editor,self.root,state,self.request)
    def test_unrelated_arena_does_not_block_material_draft(self):
        self.geometry['thing'][1]['type']=1;tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(self.geometry)))
        state=self.open(material_editor,'definitions/material/alt.material.json');state['image']='images/wall.png'
        save(material_editor,self.root,state,self.request)
    def test_public_campaign_compiler_still_rejects_arena(self):
        with self.assertRaises(ValueError):map_compiler.compile_map(self.root,'arena:map/first',tool,campaign=True)
        self.assertEqual(editor_maps.compile_map(self.root,'arena:map/first',tool),map_compiler.compile_arena(self.root,'arena:map/first',tool))

if __name__=='__main__':unittest.main()
