import copy
import io
import shutil
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool
import package_resolver as resolver
import campaign_compiler
from link_fixtures import linked


class ResolverTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.work=Path(self.temp.name);self.profile=linked(self.work)
    def tearDown(self):self.temp.cleanup()
    def edit(self,path,**values):
        path=self.work/path;obj=tool.read_json(path);obj.update(values);path.write_bytes(tool.dump(obj))
    def build(self):return resolver.build(self.profile,tool)
    def test_link_order_owner_and_effect(self):
        entries,lock,_=self.build();self.assertEqual(lock['order'],['campaign','patch'])
        self.assertEqual(lock['overrides'],{'campaign:material/wall':'patch:material/wall'})
        self.assertEqual(entries,self.build()[0])
        base=campaign_compiler.compile_campaign(self.work/'campaign','campaign:campaign/main',tool)
        for name in ('maps/000.zip','maps/001.zip'):
            with zipfile.ZipFile(io.BytesIO(entries[name])) as z:scene=z.read('scene.bin')
            with zipfile.ZipFile(io.BytesIO(base[name])) as z:original=z.read('scene.bin')
            self.assertNotEqual(scene,original);self.assertEqual(scene[-4096:],bytes([7])*4096)
        self.assertEqual(entries['resolution.bin'][8:].hex(),resolver.digest(entries['content.lock.json']))
        for name,sha in lock['compiled'].items():self.assertEqual(resolver.digest(entries[name]),sha)
    def test_dependency_failures(self):
        for deps in ([{'id':'absent','release':'0.1.0'}],[{'id':'campaign','release':'2.0.0'}],
                     [{'id':'campaign','release':'*'}],[{'id':'patch','release':'0.1.0'}],
                     [{'id':'campaign','release':'0.1.0'}]*2):
            self.edit('patch/mod.json',dependencies=deps)
            with self.subTest(deps=deps),self.assertRaises(ValueError):self.build()
        self.edit('patch/mod.json',dependencies=[{'id':'campaign','release':'0.1.0'}])
        self.edit('campaign/mod.json',dependencies=[{'id':'patch','release':'0.1.0'}])
        with self.assertRaisesRegex(ValueError,'cycle'):self.build()
    def test_dependency_required_for_references(self):
        self.edit('patch/mod.json',dependencies=[])
        with self.assertRaisesRegex(ValueError,'undeclared dependency'):self.build()
    def test_override_rejection(self):
        for overrides in ({'base:material/wall':'patch:material/wall'}, {'campaign:material/wall':'campaign:material/wall'},
                          {'campaign:material/wall':'patch:palette/main'}, {'campaign:material/absent':'patch:material/wall'}):
            self.edit('patch/mod.json',overrides=overrides)
            with self.subTest(overrides=overrides),self.assertRaises(ValueError):self.build()
    def test_conflicts_explicit_winner_and_chain(self):
        tool.init(self.work/'other','other')
        self.edit('other/mod.json',dependencies=[{'id':'campaign','release':'0.1.0'}],overrides={'campaign:material/wall':'other:material/wall'})
        self.edit('demo.profile.json',packages=['patch','other','campaign'])
        with self.assertRaisesRegex(ValueError,'ambiguous'):self.build()
        self.edit('demo.profile.json',overrides={'campaign:material/wall':'patch:material/wall'})
        self.assertEqual(self.build()[1]['overrides']['campaign:material/wall'],'patch:material/wall')
        self.edit('other/mod.json',dependencies=[{'id':'patch','release':'0.1.0'}],overrides={'patch:material/wall':'other:material/wall'})
        with self.assertRaisesRegex(ValueError,'chains'):self.build()
    def test_identity_scope(self):
        initial=self.build()[0]
        (self.work/'patch/notes.txt').write_text('ignored authoring notes')
        self.assertEqual(initial,self.build()[0])
        self.edit('patch/mod.json',release='0.1.1')
        changed=self.build()[0];self.assertNotEqual(initial['content.lock.json'],changed['content.lock.json'])
        self.assertEqual(initial['maps/000.zip'],changed['maps/000.zip'])
    def test_missing_payload_has_no_cross_package_fallback(self):
        image=tool.read_json(self.work/'patch/definitions/material/wall.material.json')['image']
        (self.work/'patch'/image).unlink()
        with self.assertRaisesRegex(ValueError,'owning-package payload'):self.build()
    def test_capability_palette_and_consumer_rejection(self):
        self.edit('patch/mod.json',requiredCapabilities=['masked-walls-v1'])
        with self.assertRaisesRegex(ValueError,'capability'):self.build()
        self.edit('patch/mod.json',requiredCapabilities=[])
        self.edit('patch/definitions/material/wall.material.json',worldUnitsPerTexel=3)
        with self.assertRaises(ValueError):self.build()
    def test_archive_directory_equivalence(self):
        expected=self.build()[0]
        for name in ('campaign','patch'):
            root=self.work/name;entries={p.relative_to(root).as_posix():p.read_bytes() for p in root.rglob('*') if p.is_file()}
            archive=self.work/(name+'.ssaproj');tool.write_project_zip(archive,entries)
            # Repack with different metadata, entry order and compression.
            with zipfile.ZipFile(archive) as z:items=[(i,z.read(i)) for i in z.namelist()]
            with zipfile.ZipFile(archive,'w',compression=zipfile.ZIP_DEFLATED) as z:
                z.comment=b'container-only';
                for item,data in reversed(items):z.writestr(item,data)
        self.edit('demo.profile.json',packages=['patch.ssaproj','campaign.ssaproj'])
        self.assertEqual(expected,self.build()[0])
    def test_archive_hash_and_path_rejection(self):
        archive=self.work/'bad.ssaproj'
        with zipfile.ZipFile(archive,'w') as z:z.writestr('../escape',b'bad')
        self.edit('demo.profile.json',packages=['bad.ssaproj','campaign'])
        with self.assertRaises(ValueError):self.build()
        self.assertFalse((self.work/'escape').exists())
    def test_output_and_duplicate_package_protection(self):
        output=self.work/'keep.zip';output.write_bytes(b'keep')
        self.edit('demo.profile.json',packages=['patch','patch','campaign'])
        with self.assertRaises(ValueError):resolver.export(self.profile,output,tool)
        self.assertEqual(output.read_bytes(),b'keep')
        self.edit('demo.profile.json',packages=['patch','campaign'])
        with self.assertRaises(ValueError):resolver.export(self.profile,self.work/'campaign/output.zip',tool)
        self.assertFalse((self.work/'campaign/output.zip').exists())

    def test_duplicate_versions_and_invalid_definition(self):
        shutil.copytree(self.work/'patch',self.work/'second-release')
        self.edit('second-release/mod.json',release='0.2.0')
        self.edit('demo.profile.json',packages=['patch','second-release','campaign'])
        with self.assertRaisesRegex(ValueError,'one release'):self.build()
        self.edit('demo.profile.json',packages=['patch','campaign'])
        self.edit('patch/definitions/material/wall.material.json',format=17)
        with self.assertRaisesRegex(ValueError,'string format'):self.build()

    def test_source_index_tampering(self):
        root=self.work/'patch';entries={p.relative_to(root).as_posix():p.read_bytes() for p in root.rglob('*') if p.is_file()}
        archive=self.work/'patch.ssaproj';tool.write_project_zip(archive,entries)
        with zipfile.ZipFile(archive) as z:entries={name:z.read(name) for name in z.namelist()}
        entries['mod.json']+=b' ';tool.write_zip(archive,entries)
        self.edit('demo.profile.json',packages=['patch.ssaproj','campaign'])
        with self.assertRaisesRegex(ValueError,'hash mismatch'):self.build()

    def test_linked_palette_mismatch(self):
        from png_profile import encode
        palette=tool.read_json(self.work/'patch/definitions/palette/main.palette.json')['colors'];palette[7]^=1
        path=tool.read_json(self.work/'patch/definitions/material/wall.material.json')['image']
        (self.work/'patch'/path).write_bytes(encode(64,64,bytes([7])*4096,palette))
        with self.assertRaises(ValueError):self.build()

    def test_case_aliases_and_zip_links(self):
        for names in ([('mod.json',b'{}',0o100644),('MOD.JSON',b'{}',0o100644)], [('link',b'target',0o120777)]):
            archive=self.work/'bad.ssaproj'
            with zipfile.ZipFile(archive,'w') as z:
                for name,data,mode in names:
                    info=zipfile.ZipInfo(name);info.external_attr=mode<<16;z.writestr(info,data)
            self.edit('demo.profile.json',packages=['bad.ssaproj','campaign'])
            with self.assertRaises(ValueError):self.build()


if __name__=='__main__':unittest.main()
