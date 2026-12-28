"""Compose inspector edits on one campaign, round-trip GRO and admit runtime exports."""
from pathlib import Path
import copy,datetime,hashlib,importlib,io,json,subprocess,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_source,map_compiler,campaign_compiler,runtime_mod,base_graphics,base_textures
from sprite_editor import source_files
from png_profile import encode
from test_audio_editor import fixture as audio_fixture
from map_fixtures import polygons,text
from link_fixtures import linked
ROM=ROOT/'orig/SSA.gba'

def field(state,key,value):
    for row in state['tables']['fields']:
        if row[0]==key:row[1]=value;return
    raise AssertionError(key)

def fixture(root):
    audio_fixture(root);palette=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
    def image(name,w,h,pixels,masked=False):tool.write_atomic(root/name,encode(w,h,pixels,palette,masked))
    for name,color in [('wall-next',7),('animated',5),('switch',9)]:image(f'images/{name}.png',64,64,bytes([color])*4096)
    image('images/layer.png',4,4,bytes([0,9,0,11])*4,True)
    for name,ink in [('prop',24),('prop-next',17)]:
        image(f'images/{name}.png',64,32,bytes(ink+x//32 if 4<=x%32<28 and 2<=y<32 else 0 for y in range(32) for x in range(64)),True)
    image('images/story.png',128,128,bytes([5])*16384)
    image('images/sky.png',640,120,bytes((x//16+y//8)%256 for y in range(120) for x in range(640)))
    image('images/sky-next.png',640,120,bytes((x//16+y//8+7)%256 for y in range(120) for x in range(640)))
    def asset(kind,name,**values):
        tool.add(root,kind,name);path=root/f'definitions/{kind}/{name}.{kind}.json';obj=tool.read_json(path);obj.update(values);path.write_bytes(tool.dump(obj));return obj
    asset('material','animated',image='images/animated.png');asset('material','switch',image='images/switch.png')
    fam=root/'definitions/family/main.family.json';obj=tool.read_json(fam);obj['materials']['animated']='campaign:material/animated';obj['aliases']['ANIWALL']='campaign:material/animated';fam.write_bytes(tool.dump(obj))
    asset('sprite','prop',image='images/prop.png',worldSize=[64,64]);asset('object','prop',sprite='campaign:sprite/prop')
    asset('enemy','guard',baseType=5);asset('pickup','supply',baseType=26)
    asset('sky','panorama',image='images/sky.png')
    asset('cutscene','intro',palette='campaign:palette/main',panels=[{'image':'images/story.png','text':'Arrival','durationMs':1000}])
    path=root/'maps/first.udmf';parsed=map_source.parse(map_source.read_source(path.read_bytes()));source={k:parsed[k] for k in ('vertex','linedef','sidedef','sector','thing')};source['sidedef'][0]['texturemiddle']='ANIWALL'
    for kind,name,x,y in [(100,'prop',352,64),(101,'guard',680,192),(102,'supply',640,64)]:
        source['thing'].append(dict(type=kind,x=x,y=y,angle=0,height=0,user_ssa_id=name,user_ssa_definition=f'campaign:{ {100:"object",101:"enemy",102:"pickup"}[kind]}/{name}'))
    path.write_bytes(map_source.encode_source(text(source)))
    source=polygons([[(x,0),(x,256),(x+256,256),(x+256,0)] for x in (0,256,512)],ceilings=[384]*3);source['sector'][2]['user_ssa_exit']='leave'
    (root/'maps/second.udmf').write_bytes(map_source.encode_source(text(source)))
    base_graphics.declare_palettes(root,base_textures.read_rom(ROM),tool)
    art=base_graphics.catalog(base_textures.read_rom(ROM))['wall/egypt/000/0'];pixels=bytearray(art['pixels']);pixels[0]^=1
    tool.write_atomic(root/'images/original-wall.png',encode(art['width'],art['height'],pixels,art['palette']))

class Workflow:
    def __init__(self,work,source,report):self.work=work;self.source=source;self.report=report;self.count=len(report['edits'])
    def edit(self,module,path,change):
        editor=importlib.import_module(module+'_editor');self.count+=1;model=self.work/f'model-{self.count}.zip';request=self.work/f'request-{self.count}.bin'
        before=source_files(self.source)
        if module=='package':editor.inspect(self.source,model,tool)
        elif module=='graphics':editor.inspect(self.source,ROM,model,tool)
        else:editor.inspect(self.source,path,model,tool)
        with zipfile.ZipFile(model) as z:state=(editor.unpack_state if module=='sprite' else editor.unpack)(z.read('state.bin'))
        change(state);request.write_bytes((editor.pack_state if module=='sprite' else editor.pack)(state))
        if module=='material':editor.edit(self.source,request,tool,self.work/f'preview-{self.count}.zip')
        elif module=='sprite':editor.plan(before,state,tool)
        elif module=='graphics':editor.edit(self.source,request,ROM,tool,True)
        else:editor.edit(self.source,request,tool,True)
        assert before==source_files(self.source),'validation wrote source: '+module
        if module=='sprite':editor.apply(self.source,request,tool)
        elif module=='graphics':editor.edit(self.source,request,ROM,tool)
        else:editor.edit(self.source,request,tool)
        after=source_files(self.source);changed=sorted(n for n in set(before)|set(after) if before.get(n)!=after.get(n));assert changed,(module,path)
        allowed={path} if path else {'mod.json'}
        if module=='sprite':allowed|={'mod.json','definitions/sprite/prop.sprite.json','definitions/animation/prop.animation.json','images/scenery/prop.png'}
        if module=='exit':allowed.add('maps/first.udmf')
        assert all(n in allowed or module in ('material','family') and n.startswith('resources/textures/') for n in changed),(module,changed)
        # Every edit preserves authored artwork and the fixed palette; generated canvas/previews may change.
        for n,data in before.items():
            if n.startswith('images/') and not n.startswith('images/scenery/') or n.startswith('definitions/palette/'):
                assert after[n]==data,(module,n)
        self.report['edits'].append({'editor':module,'path':path,'container':'GRO' if self.source.is_file() else 'folder','changed':changed})
        print('EDIT',module,path,flush=True)

def run(work,report):
    root=work/'campaign';fixture(root);flow=Workflow(work,root,report)
    first='definitions/map/first.map.json';second='definitions/map/second.map.json'
    def geometry(data):
        value=map_source.parse(map_source.read_source(data))
        for sector in value['sector']:sector.pop('user_ssa_exit',None)
        return value
    initial_geometry={name:geometry((root/f'maps/{name}.udmf').read_bytes()) for name in ('first','second')}
    import material_editor as material
    stale_model=work/'stale-model.zip';material.inspect(root,'definitions/material/animated.material.json',stale_model,tool)
    with zipfile.ZipFile(stale_model) as z:stale=z.read('state.bin')
    flow.edit('package',None,lambda s:field(s,'title','Integrated editor campaign'))
    request=work/'stale-request.bin';request.write_bytes(stale);before=source_files(root)
    try:material.edit(root,request,tool)
    except ValueError as error:assert 'changed since' in str(error)
    else:raise AssertionError('Cross-editor stale request accepted')
    assert source_files(root)==before;report['cross_editor_stale_rejected']=True
    flow.edit('family','definitions/family/main.family.json',lambda s:(s['materials'].append(['switch','campaign:material/switch']),s['aliases'].append(['SWON','campaign:material/switch'])))
    flow.edit('material','definitions/material/animated.material.json',lambda s:s.update(image='images/wall-next.png'))
    for path in (first,second):flow.edit('entry',path,lambda s:(field(s,'spatialProfile','sector-tree'),field(s,'titleOverride','true'),field(s,'title','Integrated map')))
    flow.edit('entry','definitions/sky/panorama.sky.json',lambda s:field(s,'image','images/sky-next.png'))
    # Bind the stationary panorama and an existing loadout through the map inspector.
    flow.edit('entry',first,lambda s:(field(s,'sky','campaign:sky/panorama'),field(s,'titleOverride','true'),field(s,'title','Integrated first map'),field(s,'loadout','true'),field(s,'health','90'),field(s,'armor','10')))
    flow.edit('atlas','definitions/sprite/prop.sprite.json',lambda s:field(s,'image','images/prop-next.png'))
    def timeline(s):
        frame=copy.deepcopy(s['frames'][0]);frame.update(name='alternate',rect=[32,0,32,32]);s['frames'].append(frame);s['steps']=[[0,3],[1,5]]
    flow.edit('sprite','definitions/object/prop.object.json',timeline)
    flow.edit('actor','definitions/object/prop.object.json',lambda s:(field(s,'shape','cylinder'),field(s,'radius','20'),field(s,'height','64')))
    flow.edit('actor','definitions/enemy/guard.enemy.json',lambda s:field(s,'baseType','6'))
    flow.edit('actor','definitions/pickup/supply.pickup.json',lambda s:field(s,'baseType','27'))
    def controls(s):
        s['tables']['movers']=[['0','id:sector1','door','','224','4','90','256']]
        s['tables']['switches']=[['relay','id:line2','SWON','0']]
        s['tables']['teleports']=[['id:sector2','160','128','180']]
    flow.edit('control',second,controls)
    flow.edit('encounter',first,lambda s:s['tables']['events'][0].__setitem__(9,'3'))
    baseline={n:map_compiler.compile_map(root,f'campaign:map/{n}',tool,campaign=True)['map.wod'] for n in ('first','second')}
    packed=work/'edited.gro';tool.pack(root,packed);assert source_files(packed)==source_files(root);flow.source=packed
    # Continue on the same project through its GRO representation.
    for kind,name,key,value in [('music','theme','gain','0.5'),('sound','shot','voiceLimit','3'),('emitter','hum','radius','640')]:
        flow.edit('audio',f'definitions/{kind}/{name}.{kind}.json',lambda s,k=key,v=value:field(s,k,v))
    flow.edit('audio',first,lambda s:(field(s,'level','campaign:music/theme'),s['tables'].__setitem__('musicEvents',[['start','campaign:music/theme'],['stop','']])))
    flow.edit('audio','mod.json',lambda s:s['tables']['soundtrack'].append(['music/111','campaign:music/theme']))
    flow.edit('story','definitions/cutscene/intro.cutscene.json',lambda s:(s['tables'][0].append(['images/story.png','The second panel.','1500']),s.update(value='base:music/unused-72')))
    flow.edit('story','definitions/campaign/main.campaign.json',lambda s:(s.update(value='Edited campaign route'),s['tables'][1].append(['intro','','campaign:cutscene/intro'])))
    flow.edit('exit',first,lambda s:field(s,'name','finish'))
    flow.edit('graphics',None,lambda s:s['tables']['bindings'].append(['wall/egypt/000/0','images/original-wall.png']))
    restored=work/'restored';tool.unpack(packed,restored);assert source_files(packed)==source_files(restored)
    for name,value in initial_geometry.items():assert geometry((restored/f'maps/{name}.udmf').read_bytes())==value
    entries=campaign_compiler.compile_campaign(restored,'campaign:campaign/main',tool)
    for i,name in enumerate(('first','second')):
        with zipfile.ZipFile(io.BytesIO(entries[f'maps/{i:03}.zip'])) as z:assert z.read('map.wod')==baseline[name]
    package=work/'combined.ssamod';runtime_mod.export(restored,package,tool,'campaign:campaign/main',ROM)
    with zipfile.ZipFile(package) as z:manifest=json.loads(z.read('mod.json'))
    required={'decorative-sprites-v1','sector-movers-v1','sector-teleports-v1','event-music-v1','campaign-sounds-v1','ambient-emitters-v1','campaign-presentation-v1','original-xm-v1','original-sounds-v1','original-graphics-v1','campaign-replacements-v1'}
    assert required<=set(manifest['requiredCapabilities']),(required-set(manifest['requiredCapabilities']))
    native=ROOT/'build/native-windows/Release/ssa_sounds_check.exe'
    result=subprocess.run([str(native),str(ROM),'--admit',str(package)],capture_output=True,text=True,timeout=120)
    assert result.returncode==0,result.stdout+result.stderr
    again=work/'again.gro';tool.pack(restored,again);assert source_files(again)==source_files(packed)
    again_root=work/'again';tool.unpack(again,again_root);again_package=work/'again.ssamod';runtime_mod.export(again_root,again_package,tool,'campaign:campaign/main',ROM)
    assert package.read_bytes()==again_package.read_bytes()
    report.update(runtime_capabilities=manifest['requiredCapabilities'],native={'result':'pass','helper':'ssa_sounds_check --admit','scope':'combined runtime admission and cancellation at every checkpoint','output':result.stdout+result.stderr},compiled_geometry_unchanged=True,
                  authored_art_and_palettes_preserved=True,source_geometry_and_placements_preserved=True,unrelated_resources_preserved_each_edit=True,folder_gro_roundtrip=True,runtime_export=True,reexport_byte_identical=True)
    # A separate linked branch observes the existing no-original-bank/no-animation linker boundary.
    linked_root=work/'linked';linked_root.mkdir();profile=linked(linked_root)
    import declaration_editor as de,profile_editor as pe
    src=linked_root/'patch';model=work/'declarations.zip';request=work/'declarations.bin';de.inspect(src,model,tool)
    with zipfile.ZipFile(model) as z:state=de.unpack(z.read('state.bin'))
    state['tables']['capabilities'].append(['static-maps-v1']);request.write_bytes(de.pack(state));de.edit(src,request,tool)
    patch=linked_root/'patch.gro';tool.pack(src,patch);pe.inspect(profile,model,tool)
    with zipfile.ZipFile(model) as z:state=pe.unpack(z.read('state.bin'))
    state['tables']['packages'][0]=['patch.gro'];state['tables']['winners']=[['campaign:material/wall','patch:material/wall']];request.write_bytes(pe.pack(state))
    review=work/'review.zip';pe.edit(profile,request,tool,'check',review)
    with zipfile.ZipFile(review) as z:request.write_bytes(z.read('state.bin'))
    pe.edit(profile,request,tool,'save');target=work/'linked.ssamod';runtime_mod.export(profile,target,tool)
    from package_resolver import build
    preview=work/'linked.zip';tool.write_zip(preview,build(profile,tool)[0]);native=ROOT/'build/native-windows/Release/ssa_campaign_preview_check.exe'
    result=subprocess.run([str(native),str(ROM),str(preview)],capture_output=True,text=True,timeout=90);assert result.returncode==0,result.stdout+result.stderr
    report.update(linked_declaration_profile_export=True,linked_native=result.stdout+result.stderr)

def create_from_drafts(work,report):
    """New Definition templates become usable assets through inspector operations."""
    from test_sounds import wav
    from test_xm import module
    root=work/'drafts';tool.init(root,'campaign');tool.new_map(root,'first')
    # Author a separate exit room through the same UDMF interchange used by Map Save.
    rooms=polygons([[(x,0),(x,256),(x+256,256),(x+256,0)] for x in (0,256,512)])
    tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(rooms)))
    for kind,name in [('sprite','prop'),('object','prop'),('enemy','guard'),('pickup','supply'),('material','newwall'),('family','next'),
                      ('music','theme'),('sound','shot'),('emitter','hum'),('sky','panorama'),('cutscene','intro'),('campaign','main')]:tool.add(root,kind,name)
    colors=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
    for name,w,h,masked in [('prop',32,32,True),('newwall',64,64,False),('sky',640,120,False),('story',128,128,False)]:
        tool.write_atomic(root/f'images/{name}.png',encode(w,h,bytes([17])*(w*h),colors,masked))
    tool.write_atomic(root/'music/theme.xm',bytes(module()));tool.write_atomic(root/'sounds/shot.wav',wav())
    flow=Workflow(work,root,report);start=len(report['edits']);path='definitions/map/first.map.json'
    flow.edit('material','definitions/material/newwall.material.json',lambda s:s.update(image='images/newwall.png'))
    flow.edit('family','definitions/family/next.family.json',lambda s:s.update(materials=[['wall','campaign:material/newwall']],aliases=[['SSAWALL','campaign:material/newwall']]))
    flow.edit('entry',path,lambda s:(field(s,'titleOverride','true'),field(s,'title','Created through inspectors'),field(s,'family','campaign:family/next'),field(s,'spatialProfile','sector-tree')))
    flow.edit('atlas','definitions/sprite/prop.sprite.json',lambda s:field(s,'image','images/prop.png'))
    flow.edit('actor','definitions/object/prop.object.json',lambda s:field(s,'sprite','campaign:sprite/prop'))
    def animate(s):s['frames'].append(dict(copy.deepcopy(s['frames'][0]),name='alternate'));s['steps']=[[0,3],[1,5]]
    flow.edit('sprite','definitions/object/prop.object.json',animate)
    flow.edit('actor','definitions/enemy/guard.enemy.json',lambda s:field(s,'baseType','5'))
    flow.edit('actor','definitions/pickup/supply.pickup.json',lambda s:field(s,'baseType','26'))
    flow.edit('audio','definitions/music/theme.music.json',lambda s:field(s,'module','music/theme.xm'))
    flow.edit('audio','definitions/sound/shot.sound.json',lambda s:field(s,'sample','sounds/shot.wav'))
    flow.edit('audio','definitions/emitter/hum.emitter.json',lambda s:(field(s,'sound','campaign:sound/shot'),field(s,'loop','false'),field(s,'activation','event')))
    flow.edit('entry','definitions/sky/panorama.sky.json',lambda s:field(s,'image','images/sky.png'))
    flow.edit('entry',path,lambda s:field(s,'sky','campaign:sky/panorama'))
    flow.edit('story','definitions/cutscene/intro.cutscene.json',lambda s:s['tables'].__setitem__(0,[['images/story.png','Created through the story inspector.','1000']]))
    sector=map_source.parse(map_source.read_source((root/'maps/first.udmf').read_bytes()))['sector'][-1]['user_ssa_id']
    flow.edit('exit',path,lambda s:(field(s,'enabled','true'),field(s,'name','finish'),field(s,'sector','id:'+sector),field(s,'target','end')))
    flow.edit('story','definitions/campaign/main.campaign.json',lambda s:(s.update(value='Created campaign'),s['tables'].__setitem__(0,[['campaign:map/first']]),s['tables'][1].append(['intro','','campaign:cutscene/intro'])))
    flow.edit('encounter',path,lambda s:s['tables']['events'].append(['0','start','','','','','','','','2','']))
    flow.edit('audio',path,lambda s:(field(s,'level','campaign:music/theme'),s['tables']['soundEvents'].append(['start','campaign:sound/shot'])))
    packed=work/'created.gro';tool.pack(root,packed);restored=work/'created-restored';tool.unpack(packed,restored);assert source_files(restored)==source_files(root)
    exported=work/'created.ssamod';runtime_mod.export(restored,exported,tool,'campaign:campaign/main')
    result=subprocess.run([str(ROOT/'build/native-windows/Release/ssa_sounds_check.exe'),str(ROM),'--admit',str(exported)],capture_output=True,text=True,timeout=120)
    assert result.returncode==0,result.stdout+result.stderr
    report['creation_from_templates']={'result':'pass','inspector_edits':len(report['edits'])-start,'raw_definition_edits':False,
        'animation_created_by_timeline':True,'native_runtime_admission':True,'source_roundtrip':True}

def main():
    report={'result':'running','date':datetime.date.today().isoformat(),'edits':[]};rom_hash=hashlib.sha256(ROM.read_bytes()).hexdigest()
    try:
        with tempfile.TemporaryDirectory(prefix='ssa-editor-composition-') as tmp:
            work=Path(tmp);run(work,report);create_from_drafts(work,report)
        assert hashlib.sha256(ROM.read_bytes()).hexdigest()==rom_hash
        report.update(result='pass',installed_packs_changed=False,rom_and_saves_changed=False,manual_editor_session=False,full_manual_playthrough=False)
    except Exception as error:report.update(result='fail',error=str(error));raise
    finally:(ROOT/'analysis/editor-composition-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
