import copy,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import actor_editor as editor,ssa_tool as tool,map_compiler,map_source
from sprite_editor import source_files
from png_profile import decode
from sprite_fixtures import populate
from map_fixtures import text


def fixture(root):
    tool.init(root,'props');tool.new_map(root,'first');source,obj,sprite=populate(root,tool)
    for kind,name,base,x in [('enemy','guard',5,480),('pickup','supply',26,640)]:
        tool.add(root,kind,name);path=root/f'definitions/{kind}/{name}.{kind}.json';value=tool.read_json(path);value['baseType']=base;tool.write_atomic(path,tool.dump(value))
        source['thing'].append(dict(type=101 if kind=='enemy' else 102,x=x,y=128,angle=0,height=0,user_ssa_id=name,user_ssa_definition=value['id']))
    tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(source)))
    path=root/'definitions/map/first.map.json';value=tool.read_json(path);value['gameplay']={'title':'Actor test'};tool.write_atomic(path,tool.dump(value))
    return source


class ActorEditorTests(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup);self.work=Path(temp.name);self.root=self.work/'source';self.geometry=fixture(self.root)
        self.model=self.work/'model.zip';self.request=self.work/'state.bin'
    def open(self,kind='object',source=None):
        name={'object':'prop','enemy':'guard','pickup':'supply'}[kind];path=f'definitions/{kind}/{name}.{kind}.json'
        editor.inspect(source or self.root,path,self.model,tool)
        with zipfile.ZipFile(self.model) as archive:return editor.unpack(archive.read('state.bin'))
    def save(self,state,source=None,check=False,output=None):
        self.request.write_bytes(editor.pack(state));return editor.edit(source or self.root,self.request,tool,check,output)
    def field(self,state,key,value):
        for row in state['tables']['fields']:
            if row[0]==key:row[1]=value;return
        self.fail(key)
    def solid(self,source=None):
        state=self.open(source=source)
        for key,value in dict(shape='cylinder',radius='24',height='96').items():self.field(state,key,value)
        return state
    def geometry_write(self,source):tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(source)))

    def test_all_inspectors_folder_gro_save_preview_and_source_preservation(self):
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            for kind in editor.FIELDS:
                state=self.solid(source) if kind=='object' else self.open(kind,source)
                if kind=='enemy':self.field(state,'baseType','6')
                if kind=='pickup':self.field(state,'baseType','27')
                before=source_files(source);self.save(state,source,check=True)
                if kind=='object':
                    preview=self.work/'preview.zip';self.save(state,source,output=preview)
                    with zipfile.ZipFile(preview) as archive:self.assertEqual(decode(archive.read('preview.png'))['pixels'],decode(before['images/prop.png'])['pixels'])
                self.assertEqual(before,source_files(source));self.save(state,source);after=source_files(source)
                self.assertEqual({n for n in before if before[n]!=after[n]},{state['path']});self.assertEqual(set(before),set(after));self.assertEqual(self.open(kind,source)['tables'],state['tables'])
            if source.is_file():stage=self.work/'restored';tool.unpack(source,stage)
            else:stage=source
            self.assertIn('scene.bin',map_compiler.compile_map(stage,'props:map/first',tool))

    def test_noop_and_collision_removal(self):
        before=source_files(self.root)
        for kind in editor.FIELDS:self.save(self.open(kind))
        self.assertEqual(before,source_files(self.root));self.save(self.solid());state=self.open();self.field(state,'shape','none');self.save(state)
        self.assertEqual(tool.read_json(self.root/state['path'])['collision'],{'shape':'none'})

    def test_profile_bounds_start_boundary_and_height_rejected(self):
        for key,values in [('radius',['0','33','129','1.5']),('height',['0','193','1025']),('shape',['box','oriented-box'])]:
            for value in values:
                state=self.solid();self.field(state,key,value);before=source_files(self.root)
                with self.subTest(key=key,value=value),self.assertRaises(ValueError):self.save(state)
                self.assertEqual(before,source_files(self.root))
        for x,y in [(150,128),(320,10)]:
            source=copy.deepcopy(self.geometry);source['thing'][1].update(x=x,y=y);self.geometry_write(source)
            with self.assertRaisesRegex(ValueError,'overlaps player start|intersects sector boundary'):self.save(self.solid())

    def test_enemy_height_ankh_exit_and_invalid_original_slots(self):
        state=self.open('enemy');self.field(state,'baseType','10')
        with self.assertRaisesRegex(ValueError,'exceeds ceiling'):self.save(state)
        for kind,slots in [('enemy',[0,4,17]),('pickup',[0,25,30,45,49,63])]:
            for slot in slots:
                state=self.open(kind);self.field(state,'baseType',str(slot))
                with self.subTest(kind=kind,slot=slot),self.assertRaises(ValueError):self.save(state)
        path=self.root/'definitions/pickup/supply.pickup.json';value=tool.read_json(path);value['baseType']=48;tool.write_atomic(path,tool.dump(value))
        path=self.root/'definitions/map/first.map.json';value=tool.read_json(path);value['gameplay']['exit']='ankh';tool.write_atomic(path,tool.dump(value))
        state=self.open('pickup');self.field(state,'baseType','27')
        with self.assertRaisesRegex(ValueError,'exactly one ankh'):self.save(state)

    def test_excluded_mechanics_not_silently_removed(self):
        for kind,key,value in [('object','interaction','use'),('object','health',1),('object','drops',['reward']),('enemy','behavior','new:behavior/ai'),('enemy','attacks',[{}]),('pickup','amount',2),('pickup','inventoryEffect','new:effect/power')]:
            state=self.open(kind);path=self.root/state['path'];before=path.read_bytes();obj=tool.read_json(path);obj[key]=value;tool.write_atomic(path,tool.dump(obj));changed=source_files(self.root)
            with self.subTest(kind=kind,key=key),self.assertRaises(ValueError):self.open(kind)
            self.assertEqual(changed,source_files(self.root));path.write_bytes(before)

    def test_shared_maps_all_validated_and_animation_does_not_migrate_bsp(self):
        tool.new_map(self.root,'second');source=copy.deepcopy(self.geometry);source['thing'][1]['x']=150
        tool.write_atomic(self.root/'maps/second.udmf',map_source.encode_source(text(source)))
        with self.assertRaisesRegex(ValueError,'overlaps player start'):self.save(self.solid())
        source['thing'][1]['x']=320;tool.write_atomic(self.root/'maps/second.udmf',map_source.encode_source(text(source)))
        tool.add(self.root,'animation','prop');path=self.root/'definitions/animation/prop.animation.json';value=tool.read_json(path);value['sprite']='props:sprite/prop';tool.write_atomic(path,tool.dump(value))
        state=self.open();self.field(state,'animation','props:animation/prop');before=source_files(self.root)
        with self.assertRaisesRegex(ValueError,'sector tree gameplay'):self.save(state)
        self.assertEqual(before,source_files(self.root))
        for name in ('first','second'):
            path=self.root/f'definitions/map/{name}.map.json';value=tool.read_json(path);value.update(spatialProfile='sector-tree',gameplay={'title':'Animated'});tool.write_atomic(path,tool.dump(value))
        state=self.open();self.field(state,'animation','props:animation/prop');self.save(state)
        self.assertIn(b'SSADECO1',map_compiler.compile_map(self.root,'props:map/first',tool)['scene.bin'])

    def test_wrong_bindings_images_and_health(self):
        for key,value in [('sprite','props:enemy/guard'),('sprite','props:sprite/missing'),('animation','props:sprite/prop')]:
            state=self.open();self.field(state,key,value)
            with self.assertRaises(ValueError):self.save(state)
        state=self.open('enemy')
        self.assertEqual(state['tables']['fields'][0][0],'baseType')
        for value in ('-1','1','30000','30001','nan'):
            invalid=copy.deepcopy(state)
            invalid['tables']['fields'].append(['health',value])
            with self.assertRaises(ValueError):self.save(invalid)
        (self.root/'images/prop.png').write_bytes(b'bad png')
        with self.assertRaises(ValueError):self.save(self.open())

    def test_unplaced_wide_limits_and_linked_override_boundary(self):
        source=copy.deepcopy(self.geometry);source['thing']=[t for t in source['thing'] if t.get('type')!=100];self.geometry_write(source)
        state=self.solid();self.field(state,'radius','128');self.field(state,'height','1024');self.save(state)
        manifest=tool.manifest(self.root);manifest['dependencies']=[{'id':'basepack','release':'0.1.0'}]
        manifest['requiredCapabilities']=['indexed-world-v1'];manifest['overrides']={'basepack:material/wall':'props:material/wall'}
        tool.write_atomic(self.root/'mod.json',tool.dump(manifest));original=(self.root/'mod.json').read_bytes()
        state=self.solid();self.save(state);self.assertEqual((self.root/'mod.json').read_bytes(),original)
        self.geometry_write(self.geometry);state=self.solid();before=source_files(self.root)
        with self.assertRaisesRegex(ValueError,'resolved local project'):self.save(state)
        self.assertEqual(before,source_files(self.root))

    def test_shared_palette_change_and_solid_overlap_rejected(self):
        source=copy.deepcopy(self.geometry);source['thing'].append(dict(source['thing'][1],x=340,user_ssa_id='second-prop'));self.geometry_write(source)
        with self.assertRaisesRegex(ValueError,'objects overlap'):self.save(self.solid())
        self.geometry_write(self.geometry);tool.add(self.root,'palette','other');path=self.root/'definitions/palette/other.palette.json';value=tool.read_json(path);value['colors'][0]^=1;tool.write_atomic(path,tool.dump(value))
        tool.new_map(self.root,'second');tool.write_atomic(self.root/'maps/second.udmf',map_source.encode_source(text(self.geometry)))
        path=self.root/'definitions/map/second.map.json';value=tool.read_json(path);value['palette']='props:palette/other';tool.write_atomic(path,tool.dump(value))
        before=source_files(self.root)
        with self.assertRaisesRegex(ValueError,'palette'):self.save(self.solid())
        self.assertEqual(before,source_files(self.root))

    def test_stale_recheck_and_failed_publication(self):
        state=self.solid();(self.root/'notes.txt').write_text('edit')
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        state=self.solid();before=source_files(self.root)
        with patch.object(editor,'source_files',side_effect=[before,dict(before,extra=b'changed')]),self.assertRaisesRegex(ValueError,'during'):self.save(state)
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            state=self.solid(source);before=source_files(source)
            with patch.object(tool,'write_atomic' if source.is_dir() else 'write_source_zip',side_effect=OSError('injected failure')),self.assertRaises(OSError):self.save(state,source)
            self.assertEqual(before,source_files(source))

    def test_ipc_limits_identity_and_output_protection(self):
        state=self.open();data=editor.pack(state);self.assertEqual(editor.pack(editor.unpack(data)),data)
        for bad in (b'',data[:-1],data+b'x',b'x'*65537):
            with self.assertRaises(ValueError):editor.unpack(bad)
        state['tables']['fields'][0][0]='geometry'
        with self.assertRaisesRegex(ValueError,'renamed'):self.save(state)
        state=self.open();state['tables']['fields'][0][1]='x'*1025
        with self.assertRaises(ValueError):editor.pack(state)
        with self.assertRaisesRegex(ValueError,'outside'):self.save(self.solid(),output=self.root/'preview.zip')


if __name__=='__main__':unittest.main()
