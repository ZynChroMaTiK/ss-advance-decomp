import copy,json,struct,tempfile,unittest
from pathlib import Path
import sys
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import coop_compiler,campaign_compiler,map_source,ssa_tool as tool,sprite_editor
from campaign_fixtures import campaign
from map_fixtures import polygons,text
from sprite_fixtures import populate

def fixture(root,players=4,convex=False,offset=0):
    identity=campaign(root)
    source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024)],ceilings=[256,256])
    source['sector'][1]['user_ssa_exit']='leave'
    for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
    starts=[dict(x=offset+128+192*(i%4),y=offset+128+192*(i//4),angle=i*22) for i in range(players)]
    for name in ('first','second'):
        (root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
        p=root/f'definitions/map/{name}.map.json';obj=tool.read_json(p);obj['gameplay']={'title':'Team entry fixture','actors':[dict(type=5,x=offset+1536,y=offset+512,angle=0),dict(type=26,x=offset+1600,y=offset+800,angle=0)]}
        if convex:obj['spatialProfile']='sector-tree'
        p.write_bytes(tool.dump(obj))
    return dict(format='ssa.coop-spawns',version=1,campaign=identity,players=players,
                maps={f'campaign:map/{name}':copy.deepcopy(starts) for name in ('first','second')})

def obstruction(root,kind):
    plan=fixture(root);plan['maps']['campaign:map/first'][1].update(x=1152,y=128)
    source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048)],ceilings=[256]*3)
    source['sector'][2]['user_ssa_exit']='leave'
    path=root/'definitions/map/first.map.json';obj=tool.read_json(path)
    for actor in obj['gameplay']['actors']:actor['x']+=1024
    if kind=='actor':obj['gameplay']['actors'][0].update(x=1152,y=128)
    elif kind=='water':source['sector'][1]['user_ssa_surface']='water'
    elif kind=='mover':obj['gameplay']['movers']=[dict(sector='sector1',kind='lift',lower=0,upper=64)]
    elif kind=='scenery':
        _,prop,_=populate(root,tool);prop['collision']=dict(shape='cylinder',radius=24,height=64)
        (root/'definitions/object/prop.object.json').write_bytes(tool.dump(prop))
        source['thing'].append(dict(type=100,x=1152,y=128,angle=0,height=0,user_ssa_id='prop',user_ssa_definition=prop['id']))
    path.write_bytes(tool.dump(obj));(root/'maps/first.udmf').write_bytes(map_source.encode_source(text(source)))
    return plan

class CoopCompilerTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.work=Path(self.temp.name);self.root=self.work/'source';self.plan=fixture(self.root)
    def compile(self):return coop_compiler.compile_plan(self.root,self.plan['campaign'],self.plan,tool)
    def test_exact_campaign_bytes_and_determinism(self):
        before=sprite_editor.source_files(self.root);result=self.compile()
        self.assertEqual(result,self.compile());self.assertEqual(before,sprite_editor.source_files(self.root))
        self.assertEqual(result['campaign.zip'],tool.zip_bytes(campaign_compiler.compile_campaign(self.root,self.plan['campaign'],tool)))
        self.assertEqual(result['spawns.bin'][:16],b'SSACSP01'+struct.pack('<HHI',2,4,0))
    def test_two_and_sixteen_convex_slots(self):
        for count in (2,16):
            root=self.work/f'convex{count}';plan=fixture(root,count,True)
            result=coop_compiler.compile_plan(root,plan['campaign'],plan,tool)
            self.assertEqual(len(result['spawns.bin']),48+2*(128+count*8))
    def test_invalid_plan_shapes(self):
        original=copy.deepcopy(self.plan)
        for change in (lambda p:p.update(players=True),lambda p:p.update(players=17),lambda p:p.update(players=1),
                       lambda p:p.update(version=True),lambda p:p.update(campaign='campaign:campaign/wrong'),
                       lambda p:p.update(extra=1),lambda p:p['maps'].pop('campaign:map/second'),
                       lambda p:p['maps']['campaign:map/first'].pop(),lambda p:p['maps']['campaign:map/first'][1].update(x=True)):
            self.plan=copy.deepcopy(original);change(self.plan)
            with self.assertRaises(ValueError):self.compile()
    def test_bad_spawn_geometry(self):
        original=copy.deepcopy(self.plan)
        for slot,change in ((0,{'angle':90}),(1,{'x':128}),(1,{'x':0}),(1,{'x':47}),(1,{'x':1152}),
                            (1,{'x':-300}),(1,{'angle':360}),(1,{'x':32768}),(1,{'height':1})):
            self.plan=copy.deepcopy(original);self.plan['maps']['campaign:map/first'][slot].update(change)
            with self.assertRaises(ValueError):self.compile()
    def test_actor_reservation(self):
        p=self.root/'definitions/map/first.map.json';obj=tool.read_json(p)
        obj['gameplay']['actors']=[dict(type=5,x=320,y=128,angle=0)]
        p.write_bytes(tool.dump(obj))
        with self.assertRaisesRegex(ValueError,'reserve 256'):self.compile()
    def test_static_dry_entry_and_scenery_collision(self):
        for kind in ('actor','water','mover','scenery'):
            root=self.work/kind;plan=obstruction(root,kind)
            campaign_compiler.compile_campaign(root,plan['campaign'],tool) # Valid single-player source.
            with self.assertRaisesRegex(ValueError,'co-op start'):coop_compiler.compile_plan(root,plan['campaign'],plan,tool)
    def test_folder_gro_export_and_bad_plan_preserves_output(self):
        plan=self.work/'spawns.json';plan.write_bytes(tool.dump(self.plan));gro=self.work/'source.gro';tool.pack(self.root,gro)
        a=self.work/'folder.zip';b=self.work/'gro.zip'
        coop_compiler.export(self.root,self.plan['campaign'],plan,a,tool);coop_compiler.export(gro,self.plan['campaign'],plan,b,tool)
        self.assertEqual(a.read_bytes(),b.read_bytes());before=a.read_bytes()
        plan.write_text('{"format":1,"format":2}')
        with self.assertRaisesRegex(ValueError,'duplicate'):coop_compiler.export(self.root,self.plan['campaign'],plan,a,tool)
        self.assertEqual(a.read_bytes(),before)
    def test_bounds_and_input_protection(self):
        plan=self.work/'spawns.json';plan.write_bytes(b' '*65537)
        with self.assertRaises(ValueError):coop_compiler.export(self.root,self.plan['campaign'],plan,self.work/'out.zip',tool)
        plan.write_bytes(tool.dump(self.plan))
        with self.assertRaises(ValueError):coop_compiler.export(self.root,self.plan['campaign'],plan,self.root/'out.zip',tool)
    def test_changed_source_or_plan_preserves_output(self):
        plan=self.work/'spawns.json';output=self.work/'out.zip';output.write_bytes(b'old output')
        compiled=self.compile()
        for target in (plan,self.root/'mod.json'):
            plan.write_bytes(tool.dump(self.plan));old=target.read_bytes()
            def changed(*args):target.write_bytes(old+b' ');return compiled
            with patch.object(coop_compiler,'compile_plan',side_effect=changed):
                with self.assertRaisesRegex(ValueError,'changed'):coop_compiler.export(self.root,self.plan['campaign'],plan,output,tool)
            self.assertEqual(output.read_bytes(),b'old output');target.write_bytes(old)

if __name__=='__main__':unittest.main()
