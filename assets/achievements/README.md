# Achievement icons

Edit the 22 PNGs in `icons/`. These are the current achievement icons, including
the eight secret icons in their revealed form. Filenames are kept stable so
existing edits remain associated with the same achievement. After removals, their
numeric prefixes can differ from the current menu order; use `index.csv` or
`manifest.json` for the current numbers. Removed artwork is kept in `retired/`.

Each image is 16×16 pixels: a one-pixel bronze frame and a 14×14 interior.
Keep the dimensions, filenames and existing eight colors. `palette.gpl` contains
the editor palette; `manifest.json` records the exact RGB values and stable game
IDs. `index.csv` lists the names, and `preview.png` is a labeled reference only.

For Paint.NET, use `palette-paintnet.txt`. Its eight opaque colors repeat across
all 96 slots. Copy it into the folder opened by the Colors window's palette menu
using **Open Palettes Folder**, then select it from that menu.

Use a one-pixel pencil without smoothing. The dark background is opaque in the
game. Edit the individual PNGs, rather than the preview or older exported ZIPs.
Your changes here are the source artwork for future imports; do not overwrite
this directory with regenerated copies of the embedded icons.

## Applying edits

When you ask to apply the edited achievement icons, read the PNGs from this
directory, import them into the game's embedded artwork and rebuild. There is
no automatic startup or build-time import: edits stay here until you request
that step. Preserve any user edits when exporting future previews.

The importer is `python scripts/import-achievement-icons.py` (requires Pillow).
It validates every active PNG, then embeds the exact pixels without resizing,
recoloring or writing to the PNGs. It rejects invalid dimensions, colors, alpha
or shared-frame pixels before changing the native source. Rebuild the game after
importing. `--check` only validates and compares; it returns 1 when an import is
pending and 2 for invalid input. No files are written unless `--report` is given.
