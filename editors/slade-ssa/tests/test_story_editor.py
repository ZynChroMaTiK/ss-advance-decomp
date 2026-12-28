import copy,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import story_editor as editor,ssa_tool as tool,campaign_compiler
from sprite_editor import source_files
from png_profile import encode,decode
from campaign_fixtures import campaign


def fixture(root):
    identity=campaign(root);tool.add(root,'cutscene','intro');palette=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
    for name,color in (('story',5),('story-next',7)):tool.write_atomic(root/f'images/{name}.png',encode(128,128,bytes([color])*16384,palette))
    path=root/'definitions/cutscene/intro.cutscene.json';obj=tool.read_json(path)
    obj.update(palette='campaign:palette/main',music='base:music/unused-72',panels=[{'image':'images/story.png','text':'Arrival\n\nThe story begins.','durationMs':2000}]);tool.write_atomic(path,tool.dump(obj))
    path=root/'definitions/campaign/main.campaign.json';obj=tool.read_json(path);obj['chapters']=[{'event':'intro','cutscene':'campaign:cutscene/intro'}];tool.write_atomic(path,tool.dump(obj))
    return identity


class StoryEditorTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.work=Path(tmp.name);self.root=self.work/'source';self.identity=fixture(self.root)
        self.model=self.work/'model.zip';self.request=self.work/'state.bin';self.preview=self.work/'preview.zip'
    def open(self,kind='campaign',source=None):
        path='definitions/campaign/main.campaign.json' if kind=='campaign' else 'definitions/cutscene/intro.cutscene.json'
        editor.inspect(source or self.root,path,self.model,tool)
        with zipfile.ZipFile(self.model) as archive:return editor.unpack(archive.read('state.bin'))
    def save(self,state,source=None,check=False,preview=False):
        self.request.write_bytes(editor.pack(state));return editor.edit(source or self.root,self.request,tool,check,self.preview if preview else None)
    def reorder(self,state):
        state['tables'][0].reverse();state['value']='Edited campaign';state['carry']=False
        state['tables'][1].append(['chapter-end','campaign:map/second','campaign:cutscene/intro']);return state

    def test_folder_and_gro_campaign_order_exits_and_panels_roundtrip(self):
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            before=source_files(source);state=self.reorder(self.open(source=source));self.save(state,source,check=True);self.assertEqual(source_files(source),before);self.save(state,source)
            changed=source_files(source);expected={'definitions/campaign/main.campaign.json','definitions/map/first.map.json','definitions/map/second.map.json'}
            self.assertEqual({p for p in before if before[p]!=changed[p]},expected)
            for name,target in [('first','end'),('second','campaign:map/first')]:self.assertEqual(tool.parse_json(changed[f'definitions/map/{name}.map.json'].decode())['exits'],{'leave':target})
            self.assertEqual(self.open(source=source)['tables'],state['tables'])
            state=self.open('cutscene',source);state['tables'][0].append(['images/story-next.png','The next panel.','3000']);state['value']='base:music/unused-79';before=source_files(source)
            self.save(state,source,preview=True);self.assertEqual(source_files(source),before)
            with zipfile.ZipFile(self.preview) as archive:self.assertEqual(decode(archive.read('preview.png'))['pixels'],bytes([5])*16384)
            self.save(state,source);after=source_files(source);self.assertEqual({p for p in before if before[p]!=after[p]},{state['path']})
            self.assertEqual(self.open('cutscene',source)['tables'],state['tables'])
        entries=campaign_compiler.compile_campaign(self.root,self.identity,tool);self.assertIn('presentation.bin',entries)

    def test_shared_map_conflict_is_rejected_without_writes(self):
        tool.add(self.root,'campaign','shared');path=self.root/'definitions/campaign/shared.campaign.json';other=tool.read_json(self.root/'definitions/campaign/main.campaign.json');other['id']='campaign:campaign/shared';tool.write_atomic(path,tool.dump(other))
        before=source_files(self.root)
        with self.assertRaisesRegex(ValueError,'shared campaign'):self.save(self.reorder(self.open()))
        self.assertEqual(source_files(self.root),before)
        state=self.open();state['value']='Safe title edit';self.save(state);self.assertEqual(tool.read_json(path),other)

    def test_local_linked_edits_preserve_package_metadata(self):
        manifest=tool.manifest(self.root);manifest['dependencies']=[{'id':'basepack','release':'0.1.0'}]
        manifest['requiredCapabilities']=['indexed-world-v1'];manifest['overrides']={'basepack:material/wall':'campaign:material/wall'}
        tool.write_atomic(self.root/'mod.json',tool.dump(manifest));before=(self.root/'mod.json').read_bytes()
        self.save(self.reorder(self.open()));state=self.open('cutscene');state['tables'][0][0][1]='A local story edit.';self.save(state)
        self.assertEqual((self.root/'mod.json').read_bytes(),before)

    def test_changed_or_duplicate_exit_markers_reject_route_publication(self):
        path=self.root/'maps/first.udmf';original=path.read_bytes()
        for replacement in (b'user_ssa_exit = "missing";',b'user_ssa_exit = "leave"; user_ssa_exit = "leave";'):
            path.write_bytes(original.replace(b'user_ssa_exit = "leave";',replacement));before=source_files(self.root)
            with self.assertRaises(ValueError):self.save(self.reorder(self.open()))
            self.assertEqual(source_files(self.root),before)

    def test_duplicate_empty_wrong_type_and_missing_map_rejected(self):
        for rows in ([],[['campaign:map/first']]*2,[['campaign:cutscene/intro']],[['campaign:map/missing']]):
            state=self.open();state['tables'][0]=rows;before=source_files(self.root)
            with self.subTest(rows=rows),self.assertRaises(ValueError):self.save(state)
            self.assertEqual(source_files(self.root),before)
        path=self.root/'definitions/map/first.map.json';obj=tool.read_json(path);obj['exits']={};tool.write_atomic(path,tool.dump(obj))
        with self.assertRaisesRegex(ValueError,'existing named exit'):self.save(self.open())

    def test_chapter_boundaries_duplicates_and_after_map_fields(self):
        for row in (['intro','','campaign:cutscene/intro'],['chapter-end','campaign:map/second','campaign:cutscene/intro'],['chapter-end','missing','campaign:cutscene/intro'],['ending','campaign:map/first','campaign:cutscene/intro'],['custom','','campaign:cutscene/intro'],['ending','','campaign:map/first']):
            state=self.open();state['tables'][1].append(row)
            with self.subTest(row=row),self.assertRaises(ValueError):self.save(state)

    def test_text_duration_and_music_constraints(self):
        for column,value in ((1,''),(1,'*markup'),(1,'non ASCII: é'),(1,'\n'*49+'text'),(2,'999'),(2,'600001'),(2,'1000.5'),(0,'')):
            state=self.open('cutscene');state['tables'][0][0][column]=value;before=source_files(self.root)
            with self.subTest(column=column,value=value),self.assertRaises(ValueError):self.save(state)
            self.assertEqual(source_files(self.root),before)
        state=self.open('cutscene');state['value']='campaign:music/custom'
        with self.assertRaises(ValueError):self.save(state)
        for title in ('A'*64,'bad\ntitle','bad*title'):
            state=self.open();state['value']=title
            with self.subTest(title=title),self.assertRaises(ValueError):self.save(state)

    def test_palette_size_transparency_and_payload_validation(self):
        palette=tool.read_json(self.root/'definitions/palette/main.palette.json')['colors']
        for w,mask,colors in ((64,False,palette),(128,True,palette),(128,False,[c^1 for c in palette])):
            tool.write_atomic(self.root/'images/bad.png',encode(w,w,bytes([5])*(w*w),colors,mask));state=self.open('cutscene');state['tables'][0][0][0]='images/bad.png'
            with self.subTest(w=w,mask=mask),self.assertRaises(ValueError):self.save(state)

    def test_panel_and_campaign_aggregate_limits(self):
        state=self.open('cutscene');state['tables'][0]*=5
        with self.assertRaises(ValueError):editor.pack(state)
        # Nine unique story events, each reusing a four-panel cutscene, exceed 32.
        base=tool.read_json(self.root/'definitions/map/first.map.json');maps=['campaign:map/first','campaign:map/second']
        for i in range(6):
            name=f'extra{i}';tool.add(self.root,'map',name);identity='campaign:map/'+name;obj=dict(base,id=identity);maps.append(identity);tool.write_atomic(self.root/f'definitions/map/{name}.map.json',tool.dump(obj))
        cp=self.root/'definitions/campaign/main.campaign.json';campaign=tool.read_json(cp);campaign['maps']=maps
        campaign['chapters']=[{'event':'intro','cutscene':'campaign:cutscene/intro'},{'event':'ending','cutscene':'campaign:cutscene/intro'}]+[{'event':'chapter-end','afterMap':ref,'cutscene':'campaign:cutscene/intro'} for ref in maps[:-1]]
        tool.write_atomic(cp,tool.dump(campaign));state=self.open('cutscene');state['tables'][0]*=4
        with self.assertRaisesRegex(ValueError,'32'):self.save(state)

    def test_draft_panel_palette_and_noop_source_preservation(self):
        before=source_files(self.root);self.save(self.open());self.save(self.open('cutscene'));self.assertEqual(source_files(self.root),before)
        path=self.root/'definitions/cutscene/intro.cutscene.json';obj=tool.read_json(path);obj.update(palette='',panels=[]);tool.write_atomic(path,tool.dump(obj))
        state=self.open('cutscene');state['tables'][0]=[['images/story.png','Repaired draft.','2000']];self.save(state)
        self.assertEqual(tool.read_json(path)['palette'],'campaign:palette/main')

    def test_stale_source_and_mid_transaction_failure_roll_back_all_maps(self):
        state=self.reorder(self.open());(self.root/'notes.txt').write_text('external edit')
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        state=self.reorder(self.open());before=source_files(self.root);original=tool.write_atomic;failed=False
        def fail(path,data):
            nonlocal failed
            if Path(path).name=='main.campaign.json' and not failed:failed=True;raise OSError('injected campaign write failure')
            return original(path,data)
        with patch.object(tool,'write_atomic',side_effect=fail),self.assertRaises(OSError):self.save(state)
        self.assertEqual(source_files(self.root),before)

    def test_private_exchange_bounds_and_scrapped_policy_rejection(self):
        data=editor.pack(self.open('cutscene'));self.assertEqual(editor.pack(editor.unpack(data)),data)
        for bad in (b'',data[:-1],data+b'x',b'x'*65537):
            with self.assertRaises(ValueError):editor.unpack(bad)
        state=self.open('cutscene');state['tables'][0][0][1]='x'*2048
        with self.assertRaises(ValueError):editor.pack(state)
        path=self.root/'definitions/cutscene/intro.cutscene.json';original=tool.read_json(path)
        for key,value in (('overlay',True),('skip','forbidden'),('replay','always')):
            obj=dict(original,**{key:value});tool.write_atomic(path,tool.dump(obj))
            with self.assertRaises(ValueError):self.open('cutscene')
        obj=copy.deepcopy(original);obj['panels'][0]['voice']='voice.wav';tool.write_atomic(path,tool.dump(obj))
        with self.assertRaises(ValueError):self.open('cutscene')


if __name__=='__main__':unittest.main()
