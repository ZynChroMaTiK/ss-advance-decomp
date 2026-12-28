import json,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool,base_graphics as graphics,base_textures,campaign_compiler
from campaign_fixtures import campaign
from texture_fixtures import ROM
from png_profile import decode,encode

@unittest.skipUnless(ROM.exists(),'local original ROM required')
class OriginalImportTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.assets=graphics.catalog(ROM.read_bytes())
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.work=Path(self.temp.name);self.root=self.work/'mod';tool.init(self.root,'import-test')
        self.mock=patch.object(graphics,'catalog',return_value=self.assets);self.mock.start();self.addCleanup(self.mock.stop)
    def files(self,root=None):
        root=root or self.root
        return {p.relative_to(root).as_posix():p.read_bytes() for p in root.rglob('*') if p.is_file()}
    def run_import(self,source=None,mode='references'):
        return graphics.import_original(source or self.root,ROM,tool,'skies',mode)
    def test_campaign_references_preserve_compiled_content(self):
        root=self.work/'campaign';identity=campaign(root);before=campaign_compiler.compile_campaign(root,identity,tool)
        graphics.import_original(root,ROM,tool,'skies');m=tool.manifest(root)
        self.assertNotIn('graphics',m);self.assertEqual(len(m['editor']['originalAssets']),4)
        self.assertEqual(before,campaign_compiler.compile_campaign(root,identity,tool))
        graphics.import_original(root,ROM,tool,'skies','replacements')
        self.assertEqual(len(tool.manifest(root)['graphics']),4)
        self.assertEqual(before,campaign_compiler.compile_campaign(root,identity,tool))
    def test_folder_repeat_preserves_edits_and_promotes_references(self):
        self.run_import();m=tool.manifest(self.root);path=self.root/m['editor']['originalAssets']['sky/egypt']
        im=self.assets['sky/egypt'];pixels=bytearray(im['pixels']);pixels[0]^=1
        path.write_bytes(encode(im['width'],im['height'],pixels,im['palette']));before=self.files()
        self.run_import();self.assertEqual(before,self.files())
        self.run_import(mode='replacements');m=tool.manifest(self.root)
        self.assertEqual(m['graphics']['sky/egypt'],m['editor']['originalAssets']['sky/egypt'])
        self.assertEqual(decode(path.read_bytes(),im['palette'])['pixels'],bytes(pixels))
        self.assertIn('graphics.bin',graphics.compile_overrides(self.root,ROM,tool))
    def test_ssm_import_and_noop_preserve_existing_entries(self):
        source=self.work/'saved.gro';tool.pack(self.root,source)
        with zipfile.ZipFile(source) as z:before={n:z.read(n) for n in z.namelist()}
        self.run_import(source)
        with zipfile.ZipFile(source) as z:
            for name,data in before.items():
                if name!='mod.json':self.assertEqual(z.read(name),data)
            self.assertIn('original/sky/egypt.png',z.namelist());self.assertNotIn('graphics',json.loads(z.read('mod.json')))
        saved=source.read_bytes();self.run_import(source);self.assertEqual(source.read_bytes(),saved)
    def test_untracked_name_collision_is_preserved(self):
        im=self.assets['sky/egypt'];existing=self.root/'original/sky/egypt.png'
        # A valid, independently authored image already occupies the import path.
        palette=tool.read_json(self.root/'definitions/palette/main.palette.json')['colors']
        tool.write_atomic(existing,encode(1,1,b'\1',palette));saved=existing.read_bytes()
        self.run_import();m=tool.manifest(self.root)
        self.assertEqual(existing.read_bytes(),saved)
        self.assertEqual(m['editor']['originalAssets']['sky/egypt'],'original/sky/egypt-1.png')
    def test_shared_stain_import_preserves_legacy_ceiling_edits(self):
        graphics.declare_palettes(self.root,ROM.read_bytes(),tool)
        im=self.assets['decal/stains-0'];pixels=bytearray(im['pixels']);pixels[128]^=1
        saved=encode(512,512,pixels,im['palette'],True);path=self.root/'edited-ceiling.png'
        path.write_bytes(saved);m=tool.manifest(self.root)
        m['graphics']={'decal/ceiling/stains-0':'edited-ceiling.png'};tool.save_manifest(self.root,m)
        before=graphics.compile_overrides(self.root,ROM,tool)
        graphics.import_original(self.root,ROM,tool,'decals','replacements');m=tool.manifest(self.root)
        self.assertEqual(m['graphics']['decal/stains-0'],'edited-ceiling.png')
        self.assertEqual(path.read_bytes(),saved)
        self.assertEqual(before,graphics.compile_overrides(self.root,ROM,tool))
    def test_partial_folder_write_rolls_back(self):
        before=self.files();write=tool.write_atomic;failed=False
        def fail(path,data):
            nonlocal failed
            if path==self.root/'original/sky/rome.png' and not failed:failed=True;raise OSError('injected write failure')
            return write(path,data)
        with patch.object(tool,'write_atomic',side_effect=fail):
            with self.assertRaises(OSError):self.run_import()
        self.assertTrue(failed);self.assertEqual(before,self.files())
        self.assertFalse((self.root/tool.TRANSACTION).exists())
    def test_archive_write_failure_keeps_saved_source(self):
        source=self.work/'saved.gro';tool.pack(self.root,source);saved=source.read_bytes()
        with patch.object(tool,'write_source_zip',side_effect=OSError('injected archive failure')):
            with self.assertRaises(OSError):self.run_import(source)
        self.assertEqual(saved,source.read_bytes())
    def test_concurrent_external_edit_is_not_overwritten(self):
        before=self.files();validate=tool.validate
        def external(root,*args,**kwargs):
            (self.root/'external.txt').write_text('external edit')
            return validate(root,*args,**kwargs)
        with patch.object(tool,'validate',side_effect=external):
            with self.assertRaisesRegex(ValueError,'changed during import'):self.run_import()
        after=self.files();self.assertEqual(after.pop('external.txt'),b'external edit');self.assertEqual(before,after)
    def test_invalid_reference_path_and_rom_fail_without_changes(self):
        m=tool.manifest(self.root);m['editor']['originalAssets']={'sky/egypt':'../outside.png'};tool.save_manifest(self.root,m);before=self.files()
        with self.assertRaises(ValueError):self.run_import()
        self.assertEqual(before,self.files())
        bad=self.work/'bad.gba';bad.write_bytes(b'invalid')
        with self.assertRaises(ValueError):graphics.import_original(self.root,bad,tool,'skies')
        self.assertEqual(before,self.files())

if __name__=='__main__':unittest.main()
