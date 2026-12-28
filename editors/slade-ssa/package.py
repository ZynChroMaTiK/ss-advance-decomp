"""Package locally built SLADE SSA resources; never downloads or bundles the ROM."""
from pathlib import Path
import argparse
import os
import shutil
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'tools/slade-ssa'
DEST = ROOT / 'build/slade-ssa/bin/Release'


def copy_changed(source, destination):
    """Replace one generated file atomically; retain unchanged files and caches."""
    data = source.read_bytes()
    if destination.is_file() and destination.read_bytes() == data:
        return False
    destination.parent.mkdir(parents=True, exist_ok=True)
    if destination.suffix == '.py':
        cache = destination.parent / '__pycache__'
        if cache.exists():
            if cache.resolve() != destination.parent.resolve() / '__pycache__':
                raise ValueError('Refusing to remove bytecode through a redirected cache directory: ' + str(cache))
            # Same-second edits can retain the timestamp/size used by Python's
            # bytecode cache. Invalidate only this changed module's variants.
            for compiled in cache.glob(destination.stem + '.*.pyc'):
                compiled.unlink()
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=destination.parent, prefix='.' + destination.name + '.', delete=False) as output:
            temporary = Path(output.name)
            output.write(data)
        os.replace(temporary, destination)
    finally:
        if temporary is not None and temporary.exists():
            temporary.unlink()
    return True


def sync_backend(root=ROOT, destination=DEST):
    """Refresh the Python/data/schema bundle without requiring a C++ checkout."""
    backend = root / 'editors/slade-ssa/backend'
    schemas = root / 'editors/slade-ssa/schemas'
    if not backend.is_dir() or not schemas.is_dir():
        raise ValueError('SSA backend and schema source directories are required')
    pairs = [(path, destination / 'ssa' / path.name)
             for path in sorted([*backend.glob('*.py'), *backend.glob('*.bin.z')])]
    pairs += [(path, destination / 'ssa/schemas' / path.name) for path in sorted(schemas.glob('*.json'))]
    changed = sum(copy_changed(source, target) for source, target in pairs)
    return changed, len(pairs)


def package_resources():
    DEST.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(DEST / 'ssa-editor.zip', 'w', compression=zipfile.ZIP_DEFLATED) as archive:
        def add(rel, data):
            info = zipfile.ZipInfo(rel, (1980,1,1,0,0,0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            archive.writestr(info, data)
        for path in sorted((SOURCE / 'dist/res').rglob('*')):
            if path.is_file():
                rel = path.relative_to(SOURCE / 'dist/res').as_posix()
                if rel.startswith(('config/games/', 'config/ports/', 'config/languages/', 'scripts/', 'palettes/')) and rel not in ('config/games/ssa.cfg','config/languages/ssa-json.txt'):
                    continue
                if rel in ('config/executables.cfg', 'config/nodebuilders.cfg'):
                    add(rel, b'')
                else:
                    add(rel, path.read_bytes())
        add('palettes/SSA grayscale.pal', bytes(c for i in range(256) for c in [((i % 32) << 3) | ((i % 32) >> 2)] * 3))
    (DEST / 'ssa').mkdir(exist_ok=True)
    shutil.copyfile(SOURCE / 'dist/res/config/games/ssa.cfg', DEST / 'ssa/ssa.cfg')
    shutil.copyfile(SOURCE / 'LICENSE', DEST / 'COPYING-SLADE.txt')
    shutil.copyfile(ROOT / 'tools/slade-ssa.lock.json', DEST / 'upstream-lock.json')
    for path in (ROOT / 'tools/slade-vcpkg/installed/x64-windows-static/share').glob('*/copyright'):
        (DEST / 'licenses').mkdir(exist_ok=True)
        shutil.copyfile(path, DEST / 'licenses' / (path.parent.name + '.txt'))
    for path in (SOURCE / 'thirdparty').rglob('*'):
        if path.is_file() and path.name.lower() in ('license', 'licence.txt'):
            (DEST / 'licenses').mkdir(exist_ok=True)
            shutil.copyfile(path, DEST / 'licenses' / ('bundled-' + path.parent.name + '.txt'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--backend-only', action='store_true', help='refresh backend/data/schemas without rebuilding editor resources')
    args = parser.parse_args()
    if not args.backend_only:
        package_resources()
    changed, total = sync_backend()
    print(f'Refreshed SSA backend: {changed}/{total} files updated in {DEST / "ssa"}')
    if not args.backend_only:
        print('Packaged SLADE resources, SSA backend and upstream license in', DEST)


if __name__ == '__main__':
    main()
