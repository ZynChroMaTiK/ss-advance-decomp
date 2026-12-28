# Homepage combat scenes

The homepage renders real Three.js worlds using the existing vendored r180.
It loads complete wall, floor and ceiling geometry, directional actor sprites,
and original item placements. No videos or depth photographs are used. Native
simulation runs only in the offline export tool; browser actors and effects
stay frozen while the camera moves.

Herkat uses the Colt in first person. Slave Compound shows Sam with the rocket
launcher in third person against its original Cyclops encounter. Praetorian
Fort uses the cannon in first person against its original Gunrilla. Enemies
are original map actors or original encounter-script spawns. Equipped weapons
must be authored pickups or part of the original level-start loadout. All
11 / 41 / 20 pickups retain their animation identities and X/Y placements.

The encounters advance for 135 / 105 / 25 ticks, respectively. The isolated
export checks the tick and world checksum before and after extracting artwork.
It never opens an audio device or reads/writes profiles, settings or saves.
Transient hurt-palette flashes are omitted from the long freezes: world assets
use the same original level palette as the wall archive.

`export.inc` reads live map heights and side textures, frozen actor frames and
directions, shadow masks, native surface stains and edge stains, water glints
and sky artwork. First-person weapons come from the native OAM compositor.
`export.py` builds complete directed wall spans and uses the existing validated
convex floor loops. It packs images with extruded borders and checks every
packed image against its native RGBA bytes. No ROM, executable or raw map is
placed in the website.

The browser shares `geometry.js` with the level viewer. Textures retain nearest
magnification, mipmaps and anisotropic filtering. It adds depth-tested sprites,
native shadow footprints, mirrored-camera water reflections, MSAA, screen-space
ambient occlusion, sky light shafts and subtle camera motion blur. These are
browser implementations of the enhancements, not pixel-identical Vulkan output.
Surface detail and ripple phase are baked at the frozen tick; water reflections
update with the camera. The weapon overlay is drawn after world postprocessing.

`hero-camera.js` fixes first-person position to the exported native view origin.
Time and pointer input change yaw/pitch only: no orbit, translation or bob.
Third person keeps its slow orbit. Portrait screens widen vertical FOV instead
of pulling the camera backwards. The projection, view weapon and muzzle flash
share the viewport center at every width. The third-person shoulder offset is
110 native units, with a 58-degree vertical field of view to keep Sam and the
far ledge inside the central composition. First-person scenes retain 50 degrees.

## Rebuild on Windows

Use your own European ROM, MSVC, Python and Pillow. Build the native
`ssa_native_vulkan_check` Release target first. The export links those engine
libraries but never invokes Vulkan or a native renderer. Libraries and headers
must belong to the same source revision. No engine code is modified.

```powershell
python tools/site_hero/build.py --build build/native-windows --output build/site-hero-three/exporter --export
python tools/site_hero/export.py --exporter build/site-hero-three/exporter/export.exe --rom orig/SSA.gba --evidence build/site-hero-three/export
```

Serve `site/` locally to review all three scenes. Posters are 1536 by 864 WebP
captures from this Three.js renderer at time zero. `capture.c` retains the older
offline photography entry point and `encode.py` for historical native-renderer
evidence; neither is used by this website pipeline.

Only the selected scene loads. At most two layers exist during a dissolve.
Disposed layers abort fetches and release textures, image bitmaps, geometry,
targets and contexts. Render size is bounded at 1600 by 1000 pixels and DPR 1.5;
reflections are bounded at 768 pixels wide. Offscreen, hidden-tab and route
changes stop drawing. Reduced motion and Save-Data use stills without loading
Three.js, with scene selection available and no Play/Pause button. A motion
preference change stops or resumes drawing; a stopped resize repaints once. Failed
assets, unavailable WebGL2 and lost contexts retain the poster and controls.

Run `node scripts/test_site_hero.mjs` and the other ten site checks. Browser
evidence covers GPU draw suspension, actual camera origins, natural cycling,
six viewport sizes, rapid selection/disposal and fallback paths. See
`analysis/site-hero-three-2026-12-28.md`. Earlier photography evidence remains
historical in `analysis/site-hero-2026-12-28.md` and its dated build directory.
