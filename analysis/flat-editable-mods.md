# Flat editable mod cleanup

The canonical editable format remains one `.gro` ZIP with root `mod.json`.
It now contains plain UTF-8 `maps/*.udmf` sources and loose generated editor
resources under `resources/PLAYPAL`, `resources/flats/` and `resources/textures/`.
There is no additional map/resource archive to open, rebuild or maintain.

The compiler, source cache, original-asset templates, campaign generators and
test fixtures consume this layout. SLADE detects flat maps in both folders and
archives, previews/opens them and saves edited text back to the same entry.
Palette/texture resources use a read-only in-memory view; it writes no ZIP.
Map Save As exports a plain UDMF copy without changing the registered map binding.
Refresh selects one family's resource view while retaining all authored families.

Legacy ordered three-entry map ZIPs remain bounded read inputs. Exporting an old
folder to `.gro` flattens recognized source containers. An explicit migration is
also available after saving and closing the mod:

```powershell
python editors/slade-ssa/backend/ssa_tool.py flatten mods/example.gro --output build/example-backup.gro
```

The optional output is a new backup file outside the source. Migration validates
staged content, rejects conflicting paths and unknown nested archives, rechecks
the original for concurrent edits, then publishes atomically. Folder changes use
the recovery journal, including removed generated files. The source archive,
per-file and total byte limits still apply. Existing legacy readers and native
consumer admission remain mandatory.

## Installed packs

- Asterion Signal: six map ZIPs and three generated resource ZIPs replaced by
  plain map text and loose editor resources.
- Heritage Graphics: two generated resource ZIPs replaced by loose resources.
- Both packs: zero nested archives. All 3,592 authored image/palette/audio files
  checked across the packs are byte-identical, as are all six extracted map texts.
  Compiled runtime packages were compared byte-for-byte before/after migration
  and are identical. The ROM is unchanged.

Exact backups are under `build/mod-layout-backups`. Embedded workflow text and
repository documentation were updated. No artwork was regenerated. Source cache
keys change because source paths change, so a first load prepares fresh content;
compiled content identities and progression remain unchanged.

## Verification and scope

See [migration evidence](flat-editable-mods-validation.json),
[editor verification](slade-ssa-validation.json),
[mod browser verification](mod-browser-validation.json), and
[Heritage verification](heritage-graphics-validation.json).
`test_flat_mod.py` covers legacy migration, byte-identical compiled campaigns,
backup/idempotence, export, conflicts, unknown archives, concurrent modification,
failed publication and raw-map bounds. The native editor suite exercises flat map
open/edit/save in a folder and `.gro`, generated resources and archive reopening.

This cleanup covers active source packages and their authoring pipeline. Internal
legacy preview adapters still construct bounded temporary ZIPs for existing
native consumers; final runtime v2 packages already store flat logical files.
Those are not nested archives shipped inside editable mods. Dependency downloads,
the editor's own application resource archive, test fixtures, backups and historical
release artifacts are retained. No release, deployment or commit is part of this change.
