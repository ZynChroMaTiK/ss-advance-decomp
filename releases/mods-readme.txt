Mods in Serious Sam Advance Beta 2

Put supported mod archives or editable project folders directly under mods.
An editable folder has mod.json at its root. Avoid an extra enclosing folder
such as mods/MyMod/MyMod/mod.json, and keep only one copy of each mod ID.

Start the game normally and open Options > Mods to enable or disable content
and adjust its load order. Later enabled packs win for matching replacements.
Enabled campaigns appear in Single Player > Custom campaigns and the host
co-op map selector. Every multiplayer participant needs matching enabled content;
the game does not transfer mod files.

Source projects and GRO archives require Python 3.10+ on PATH. Alternatively,
set SSA_PYTHON to your Python executable. The release includes its runtime
compiler and schemas beside the game executable in mod-tools and schemas.
The original campaign without source mods does not need Python.

Changed source is prepared at launch; unchanged content reuses the cache.
Keep save.dat.mods when updating: it holds custom progress, toggles and load order.
Keep backups of your editable projects. No example mods, optional graphics packs
or standalone mod editor are included in this release.
