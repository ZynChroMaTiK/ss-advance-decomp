Editing a mod as a plain folder

Put each project directly under mods with mod.json at the project root.
For example, a project named MyMod can contain these files.

  mods\MyMod\mod.json                         Mod manifest
  mods\MyMod\maps\first.udmf                  Editable map
  mods\MyMod\definitions\map\first.map.json   Map settings
  mods\MyMod\images\                          Indexed artwork

Save directly in the folder. The game reads the files on the next launch.
For a separate test session run
  .\play-mod.cmd "mods\MyMod"

To start a new folder, use SSA > New Mod > Basic workspace in SLADE SSA.
Add a playable campaign, arena or replacements and validate the project.
To unpack an existing GRO, first move it outside mods. For example, run
  python editors/slade-ssa/backend/ssa_tool.py unpack "mods\MyMod" --source "mods-disabled\MyMod.gro"

Use a new destination folder. Keep only one installed copy of each mod ID.
Avoid an extra enclosing folder such as mods\MyMod\MyMod\mod.json.

Other supported formats

GRO is the unified editable format for all modding: replacements, additions and
their combinations, across graphics, audio, campaigns, gameplay and other content.
Campaigns can include original graphics and audio replacements in one archive.
Other packs can layer over them through the Mods load order.
See analysis/modding-formats.md for scope and limits.
Linked campaign profile JSON files are also supported; keep their package paths valid.

Start the game normally. Loading mods uses the animated grid screen.
Enable/disable installed mods in Options > Mods. Left/Right or row arrows change
load order. Later mods win per matching graphics target. Order is saved automatically.
Play enabled campaigns in Single Player > Custom campaigns.
The first level is unlocked; completing a level unlocks the next.

Source mods require Python 3.10+ (SSA_PYTHON can select its executable).
Saved edits are prepared automatically when the game starts. Press F5 in
single-player source gameplay for supported artwork edits. Restart for
structural changes. Unchanged source reuses the cache.
Campaign progress, toggles and load order live in save.dat.mods, separate from the cache.

Create original graphics replacements with SSA > New Mod > Original asset replacements.
It imports walls, world sprites, weapon/HUD sprites, skies, menus, fonts,
NETRICSA and story images. Preserve original sizes, palettes and transparency.
Save a .gro here and restart. Only changed images compile; an untouched import
is an editing reference, not a playable enhancement. Texture-only imports use the
same graphics format. Multiple packs can coexist; later matching targets win. Old texture sources load automatically;
Convert Legacy Texture Mod optionally saves a unified source copy. Keep only one
copy of each mod ID installed. See analysis/modding-original-graphics.md.
Use Import Original Assets inside an existing folder or .gro to add references
or replacement targets. Existing images and edits are preserved. Campaign mods
can import references and include replacements.

Edit installed archives in place with the modding toolkit
  edit-ssa.cmd "mods\MyMod.gro"
or use SSA > Open Mod File and select any .gro here. Edit existing images/JSON
or open embedded maps. Save the changed entry/map, then save the outer .gro.
Restart the game to prepare changed content. No export or manual cache clearing
is needed. Content changes start separate campaign unlocks.

For folder projects, use Save Mod Archive only when you want a .gro for sharing.
Git ignores installed mods, disabled copies and local example sources.
Back up your projects separately before editing.
