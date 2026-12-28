"""Remove generated materials that lost all references during map adaptation."""
import json


def prune(b):
    used={side[k].upper() for side in b.source['sidedef'] for k in ('texturetop','texturemiddle','texturebottom') if side[k]!='-'}
    used.update(s['onTexture'].upper() for s in b.switches)
    assert used<=set(b.aliases),('Missing material references',used-set(b.aliases))
    unused=sorted(set(b.aliases)-used);removed=[]
    for alias in unused:
        identity=b.aliases.pop(alias);path=b.manifest['assets'].pop(identity)
        material=json.loads((b.root/path).read_text());removed.extend((path,material['image']))
    # These files are generated inside this new build directory, never assets
    # from the installed/possibly edited source pack.
    kept_images={json.loads((b.root/b.manifest['assets'][identity]).read_text())['image'] for identity in b.aliases.values()}
    for path in sorted(set(removed)-kept_images):
        target=(b.root/path).resolve();assert target.is_relative_to(b.root.resolve())
        target.unlink()
    b.wall_report['texture_mapping']={alias:info for alias,info in b.wall_report['texture_mapping'].items() if alias in used}
    return dict(removed_aliases=unused,removed_files=sorted(set(removed)-kept_images),used_aliases=sorted(used))
