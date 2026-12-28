# Homepage combat scenes

The homepage uses silent native-rendered orbit loops with synchronized depth
for subtle mouse parallax. It does **not** run the game simulation or a complete
3D level mesh in the browser. This keeps the native lighting, water reflections,
sprite shadows, decals and Vulkan postprocessing intact.

Three original encounters are photographed in Herkat Upper, Slave Compound and
Praetorian Fort. Herkat and the Fort use first person with the native Colt and
cannon sprites; the Compound uses third person with the rocket launcher. Enemies
are actual map actors or original encounter-script spawns, never hand-placed
substitutes. Herkat queues its original first-courtyard line-trigger script.
The other two scenes use the original guards in their original rooms.

Equipped weapons must occur in the map or its original level-start loadout.
The Colt and rocket launcher have authored pickups; the Fort's original loadout
includes the cannon. The capture doesn't consume or relocate any pickup: all
11 / 41 / 20 original item actors retain their identities and X/Y coordinates.
Enemies and particles advance through ordinary native simulation for 135 / 105 /
50 ticks, then freeze. Explosions, muzzle flashes and projectiles come from that
simulation. Every camera frame checks the frozen tick and arena checksum.
The helper never opens an audio device or reads/writes player settings, profiles
or saves. HUD counters are suppressed; first-person weapon sprites use the native
OAM compositor. Their depth mask keeps them attached to the camera during mouse
parallax. The first-person camera sweep is smaller than the third-person orbit.

All native graphics switches are enabled, including AA, AF, AO and motion blur
(mask 15). Classic gameplay, enhanced weapons, third-person, jump and corpse
retention are enabled. These are base-game scenes, without third-party mods.
As with the normal renderer, individual effects need suitable geometry: water
reflections are visible in the Compound scene.

## Rebuild on Windows

Use your own European ROM, a Vulkan-capable GPU, MSVC, Python, Pillow and FFmpeg
with the libx264 encoder. First build `ssa_native_vulkan_check` in the repository's
normal CMake Release build. The helper links that build's static libraries;
they must match the capture source revision. No engine source needs changing.

```powershell
python tools/site_hero/build.py --build build/native-windows --output build/site-hero-capture
python tools/site_hero/encode.py --capture build/site-hero-capture/capture.exe --rom orig/SSA.gba --ffmpeg C:/Tools/ffmpeg.exe --output site/assets/hero --evidence build/site-hero-capture/evidence
```

`build.py` uses `vswhere`; `--visual-studio` can select an installation explicitly.
Never put the ROM, executable or raw capture files in `site/`.

Each 10-second, 24 FPS H.264 file is 1920×864: the left 1536×864 contains RGB;
the upper-right 384×216 contains averaged inverse depth (64 / view depth).
The remaining right-hand area is black. Color and depth share one decoder and
cannot drift apart. Videos contain no audio track. Posters are WebP.

The browser uses a small WebGL pass, limited to 1920×1080 drawing pixels, and
uploads video textures only for new decoded frames. At most two scene layers
exist during a dissolve. Old decoders, textures and contexts are released.
Pause, offscreen, hidden-tab and route changes suspend decoding and drawing.
Reduced motion and Save-Data start with stills and no video downloads; visitors
can explicitly start playback. Missing WebGL, failed media or lost contexts
leave the still image and scene controls usable.

Run `node scripts/test_site_hero.mjs` and the existing site checks. Browser checks
also cover camera cycling, parallax, responsive framing, paused resizing,
resource cleanup and the fallback paths. Capture provenance and local browser
evidence for this version are recorded in `analysis/site-hero-2026-12-28.md`.
