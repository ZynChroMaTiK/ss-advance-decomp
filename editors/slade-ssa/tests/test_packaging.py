import importlib.util
import os
from pathlib import Path
import py_compile
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

HERE = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('ssa_editor_packaging', HERE / 'package.py')
packaging = importlib.util.module_from_spec(spec)
spec.loader.exec_module(packaging)


class PackagingTests(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.TemporaryDirectory()
        self.addCleanup(self.work.cleanup)
        self.root = Path(self.work.name)
        self.backend = self.root / 'editors/slade-ssa/backend'
        self.schemas = self.root / 'editors/slade-ssa/schemas'
        self.dest = self.root / 'build/slade-ssa/bin/Release'
        self.backend.mkdir(parents=True)
        self.schemas.mkdir()
        (self.backend / 'tool.py').write_text('VALUE = 1\n')
        (self.backend / 'table.bin.z').write_bytes(b'fixture data')
        (self.schemas / 'item.json').write_text('{}')

    def test_refresh_noop_and_unowned_files(self):
        self.dest.mkdir(parents=True)
        archive = self.dest / 'ssa-editor.zip'
        archive.write_bytes(b'preserve resources')
        self.assertEqual(packaging.sync_backend(self.root, self.dest), (3, 3))
        extra = self.dest / 'ssa/user-note.txt'
        extra.write_text('preserve')
        paths = [p for p in self.dest.rglob('*') if p.is_file()]
        before = {p: (p.read_bytes(), p.stat().st_mtime_ns) for p in paths}
        self.assertEqual(packaging.sync_backend(self.root, self.dest), (0, 3))
        self.assertEqual(before, {p: (p.read_bytes(), p.stat().st_mtime_ns) for p in paths})
        (self.backend / 'new.py').write_text('VALUE = 3\n')
        (self.schemas / 'item.json').write_text('{"version":2}')
        self.assertEqual(packaging.sync_backend(self.root, self.dest), (2, 4))
        self.assertEqual(extra.read_text(), 'preserve')
        self.assertEqual(archive.read_bytes(), b'preserve resources')

    def test_changed_module_invalidates_all_its_bytecode_variants(self):
        packaging.sync_backend(self.root, self.dest)
        module = self.dest / 'ssa/tool.py'
        caches = [Path(py_compile.compile(str(module), doraise=True, optimize=mode)) for mode in (0, 1, 2)]
        extra = caches[0].parent / 'unrelated.cpython-test.pyc'
        extra.write_bytes(b'preserve')
        (self.backend / 'tool.py').write_text('VALUE = 2\n')  # Same length, possibly same second.
        self.assertEqual(packaging.sync_backend(self.root, self.dest), (1, 3))
        self.assertTrue(all(not p.exists() for p in caches))
        self.assertEqual(extra.read_bytes(), b'preserve')
        output = subprocess.check_output([sys.executable, '-c', 'import tool; print(tool.VALUE)'], cwd=module.parent, text=True)
        self.assertEqual(output.strip(), '2')
        regenerated = list(caches[0].parent.glob('tool.*.pyc'))
        self.assertTrue(regenerated)
        packaging.sync_backend(self.root, self.dest)
        self.assertTrue(all(p.exists() for p in regenerated))

    def test_failed_replace_keeps_previous_file_and_cleans_temporary(self):
        packaging.sync_backend(self.root, self.dest)
        target = self.dest / 'ssa/tool.py'
        old = target.read_bytes()
        (self.backend / 'tool.py').write_text('VALUE = 2\n')
        with patch.object(packaging.os, 'replace', side_effect=PermissionError('fixture failure')):
            with self.assertRaises(PermissionError):
                packaging.copy_changed(self.backend / 'tool.py', target)
        self.assertEqual(target.read_bytes(), old)
        self.assertFalse(list(target.parent.glob('.tool.py.*')))

    def test_backend_cli_needs_no_upstream_checkout_and_preserves_resources(self):
        script = self.backend.parent / 'package.py'
        shutil.copyfile(HERE / 'package.py', script)
        self.dest.mkdir(parents=True)
        (self.dest / 'ssa-editor.zip').write_bytes(b'preserve resources')
        for expected in ('3/3', '0/3'):
            completed = subprocess.run([sys.executable, str(script), '--backend-only'], capture_output=True, text=True)
            self.assertEqual(completed.returncode, 0, completed.stderr)
            self.assertIn(expected, completed.stdout)
        self.assertEqual((self.dest / 'ssa-editor.zip').read_bytes(), b'preserve resources')

    def test_redirected_bytecode_directory_is_not_followed(self):
        packaging.sync_backend(self.root, self.dest)
        outside = self.root / 'outside'
        outside.mkdir()
        sentinel = outside / 'tool.cpython-test.pyc'
        sentinel.write_bytes(b'preserve')
        try:
            os.symlink(outside, self.dest / 'ssa/__pycache__', target_is_directory=True)
        except OSError:
            self.skipTest('directory symlinks unavailable')
        (self.backend / 'tool.py').write_text('VALUE = 2\n')
        with self.assertRaises(ValueError):
            packaging.sync_backend(self.root, self.dest)
        self.assertEqual(sentinel.read_bytes(), b'preserve')
        self.assertEqual((self.dest / 'ssa/tool.py').read_text(), 'VALUE = 1\n')
