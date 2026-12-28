import copy,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import audio_editor as editor,ssa_tool as tool,campaign_compiler
from sprite_editor import source_files
from test_sounds import sounds
from test_xm import module


def fixture(root):
    identity=sounds(root);tool.add(root,'music','theme')
    path=root/'definitions/music/theme.music.json';obj=tool.read_json(path)
    obj['module']='music/theme.xm';tool.write_atomic(root/obj['module'],bytes(module()));tool.write_atomic(path,tool.dump(obj))
    m=tool.manifest(root);m['soundtrack']={'music/110':'campaign:music/theme'};tool.save_manifest(root,m)
    return identity


class AudioEditorTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.work=Path(tmp.name);self.root=self.work/'source';self.identity=fixture(self.root)
        self.model=self.work/'model.zip';self.request=self.work/'state.bin'
    def open(self,kind='map',source=None):
        path={'music':'definitions/music/theme.music.json','sound':'definitions/sound/shot.sound.json','emitter':'definitions/emitter/hum.emitter.json','map':'definitions/map/first.map.json','replacements':'mod.json'}[kind]
        editor.inspect(source or self.root,path,self.model,tool)
        with zipfile.ZipFile(self.model) as archive:return editor.unpack(archive.read('state.bin'))
    def save(self,state,source=None,check=False):
        self.request.write_bytes(editor.pack(state));return editor.edit(source or self.root,self.request,tool,check)
    def field(self,state,key,value):
        for row in state['tables']['fields']:
            if row[0]==key:row[1]=value;return
        self.fail(key)

    def test_all_inspectors_roundtrip_folder_and_gro_preserve_other_bytes(self):
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            for kind in editor.TABLES:
                state=self.open(kind,source);before=source_files(source)
                if kind in ('music','sound'):self.field(state,'gain','0.5')
                elif kind=='emitter':self.field(state,'radius','640')
                elif kind=='map':
                    self.field(state,'level','campaign:music/theme');state['tables']['musicEvents']=[['start','campaign:music/theme'],['stop','']]
                    state['tables']['soundEvents'].append(['stop','campaign:sound/shot'])
                else:
                    state['tables']['soundtrack'].append(['music/111','campaign:music/theme']);state['tables']['sounds'].append(['sound/008','campaign:sound/shot'])
                self.save(state,source,check=True);self.assertEqual(source_files(source),before)
                self.save(state,source);after=source_files(source)
                self.assertEqual(set(before),set(after));self.assertEqual([key for key in before if before[key]!=after[key]],[state['path']])
                self.assertEqual(self.open(kind,source)['tables'],state['tables'])
            stage=source
            if source.is_file():stage=self.work/'restored';tool.unpack(source,stage)
            entries=campaign_compiler.compile_campaign(stage,self.identity,tool)
            self.assertIn('music.bin',entries);self.assertIn('sounds.bin',entries)

    def test_stale_source_and_noop_are_safe(self):
        state=self.open();before=source_files(self.root);self.save(state);self.assertEqual(source_files(self.root),before)
        (self.root/'notes.txt').write_text('external edit');before=source_files(self.root)
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        self.assertEqual(source_files(self.root),before)

    def test_invalid_gain_loop_voice_spatial_and_radius(self):
        for kind,key,values in [('music','gain',['nan','inf','-1','4.1']),('music','loop',['true','random']),
                                ('sound','loop',['True','true']),('sound','spatial',['stereo','none']),
                                ('sound','priority',['-1','256','1.5']),('sound','voiceLimit',['0','33']),
                                ('emitter','radius',['0','32001','1.0']),('emitter','activation',['level-start','zone']),('emitter','loop',['false'])]:
            for value in values:
                state=self.open(kind);self.field(state,key,value);before=source_files(self.root)
                with self.subTest(kind=kind,key=key,value=value),self.assertRaises(ValueError):self.save(state)
                self.assertEqual(source_files(self.root),before)

    def test_unknown_duplicate_wrong_type_and_looping_event_bindings(self):
        for table,rows in [('musicEvents',[['missing','campaign:music/theme']]),('musicEvents',[['start','campaign:sound/shot']]),
                           ('musicEvents',[['start',''],['start','']]),('soundEvents',[['stop','']]),
                           ('soundEvents',[['stop','campaign:sound/ambient']]),('soundEvents',[['stop','campaign:music/theme']])]:
            state=self.open();state['tables'][table]=rows;before=source_files(self.root)
            with self.subTest(table=table,rows=rows),self.assertRaises(ValueError):self.save(state)
            self.assertEqual(source_files(self.root),before)

    def test_music_stop_differs_from_unbound_and_audio_removal_preserves_gameplay(self):
        state=self.open();state['tables']['musicEvents']=[['stop','']];self.save(state)
        obj=tool.read_json(self.root/state['path']);self.assertEqual(obj['musicEvents'],{'stop':''});events=obj['gameplay']
        state=self.open();state['tables']['musicEvents']=[];state['tables']['soundEvents']=[];state['tables']['ambientEmitters']=[];self.save(state)
        obj=tool.read_json(self.root/state['path']);self.assertNotIn('musicEvents',obj);self.assertNotIn('soundEvents',obj);self.assertNotIn('ambientEmitters',obj);self.assertEqual(obj['gameplay'],events)

    def test_ambient_boundaries_heights_and_events(self):
        for col,value in [(0,'campaign:sound/ambient'),(1,'0'),(1,'-100'),(1,'32001'),(2,'1.5'),(3,'192'),(3,'-1'),(4,''),(4,'missing'),(5,'missing')]:
            state=self.open();state['tables']['ambientEmitters'][0][col]=value;before=source_files(self.root)
            with self.subTest(col=col,value=value),self.assertRaises(ValueError):self.save(state)
            self.assertEqual(source_files(self.root),before)

    def test_original_targets_types_and_optional_removal(self):
        for table,rows in [('soundtrack',[['music/109','campaign:music/theme']]),('soundtrack',[['music/134','campaign:music/theme']]),
                           ('soundtrack',[['music/110','campaign:sound/shot']]),('sounds',[['sound/110','campaign:sound/shot']]),
                           ('sounds',[['sound/007','campaign:sound/local']]),('sounds',[['sound/007','campaign:sound/ambient']])]:
            state=self.open('replacements');state['tables'][table]=rows
            with self.subTest(table=table,rows=rows),self.assertRaises(ValueError):self.save(state)
        state=self.open('replacements');state['tables']={'soundtrack':[],'sounds':[]};self.save(state)
        m=tool.manifest(self.root);self.assertNotIn('soundtrack',m);self.assertNotIn('sounds',m)

    def test_repair_draft_payload_and_payload_validation(self):
        path=self.root/'definitions/music/theme.music.json';obj=tool.read_json(path);obj['module']='';tool.write_atomic(path,tool.dump(obj))
        state=self.open('music');self.field(state,'module','music/theme.xm');self.save(state)
        for payload in ('../escape.xm','music/missing.xm','sounds/shot.wav'):
            state=self.open('music');self.field(state,'module',payload)
            with self.assertRaises(ValueError):self.save(state)
        (self.root/'music/theme.xm').write_bytes(b'invalid XM');state=self.open('music')
        with self.assertRaises(ValueError):self.save(state)

    def test_ipc_bounds_field_identity_and_truncation(self):
        state=self.open();data=editor.pack(state);self.assertEqual(editor.pack(editor.unpack(data)),data)
        for bad in (b'',data[:-1],data+b'x',b'x'*65537):
            with self.assertRaises(ValueError):editor.unpack(bad)
        for mutate in (lambda s:s['tables'].update(extra=[]),lambda s:s['tables'].update(musicEvents=[['stop','']]*65),
                       lambda s:s['tables']['fields'][0].__setitem__(1,'x'*1025),lambda s:s['tables']['fields'][0].__setitem__(1,'x\ny')):
            bad=copy.deepcopy(state);mutate(bad)
            with self.assertRaises(ValueError):editor.pack(bad)
        state['tables']['fields'][0][0]='gameplay'
        with self.assertRaisesRegex(ValueError,'renamed'):self.save(state)

    def test_failed_folder_and_archive_publication_preserve_source(self):
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            state=self.open('music',source);self.field(state,'gain','0.5');before=source_files(source)
            with patch.object(tool,'write_atomic' if source.is_dir() else 'write_source_zip',side_effect=OSError('injected publication failure')),self.assertRaises(OSError):self.save(state,source)
            self.assertEqual(source_files(source),before)


if __name__=='__main__':unittest.main()
