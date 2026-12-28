# Live Three.js homepage scenes — 28 December 2026

The homepage now renders complete frozen game worlds with the existing vendored
Three.js r180. It no longer uses camera films or depth-image reprojection. The
three MP4 files were removed from the published asset directory; browser checks
observe no video elements or video requests.

Herkat and Praetorian Fort use first-person Colt/cannon artwork from the native
OAM compositor. Both cameras rotate at the exact prepared native player eye.
Mouse input and elapsed time change orientation only. The Compound keeps a slow
third-person orbit. Portrait screens widen FOV rather than moving the player
eye. The camera projection center, foreground weapon and muzzle overlay remain
aligned, including desktop off-axis framing.

## Content and rendering

An isolated exporter links the existing native engine libraries and stages the
authored encounters. It advances 135, 105 and 25 ticks for Herkat, Compound and
Fort, then exports read-only render snapshots. All 72 original item placements
retain their identity and coordinates; selected weapons belong to each map or
its original start loadout. Enemies are original actors and encounter-script
spawns. The exporter verifies the native tick and world checksum stay unchanged
during extraction. No audio device, user settings, saves or profiles are opened.

The three complete worlds contain 7,055 static triangles, plus their billboard
actors and shadow geometry. Wall spans use frozen native heights and current
side bindings. Convex floor geometry shares the existing viewer helper. Native
stain/edge samplers, frozen water glints, original sky artwork, directional actor
frames and shadow masks are packed with extruded borders. Every packed image
is compared byte-for-byte with its native RGBA source. Initial atlas rollover
and encounter-framing issues were caught during local review and corrected.
The final export evidence is in `palette-export/` under the dated build folder.

Three.js provides depth-tested world rendering, MSAA, mipmaps, anisotropic
filtering, screen-space ambient occlusion, light shafts and modest camera motion
blur. Water uses a clipped mirrored camera and live reflection render target.
View weapons are drawn after world postprocessing. These are browser equivalents
of the enhancements, not a claim of pixel-identical Vulkan output. Native
surface detail and ripple phase are frozen; only the view and reflections move.
Brief whole-screen hurt flashes are omitted consistently from the world palette.

Rendering is bounded at 1600 by 1000 pixels/DPR 1.5; reflection width is at most
768 pixels. Only the selected world loads. At most two layers coexist during
the dissolve, with aborted requests and disposed resources on removal. Still
posters were recaptured using this Three.js implementation.

## Validation and scope

- All 11 existing site checks pass, including the expanded hero check: complete
  geometry, atlas bounds, original pickups, level-specific enemies/weapons,
  directional frames, 1,000 camera samples per scene, and no shipped films.
- Browser component checks render all three worlds and inspect actual camera
  positions/quaternions. Both FPS eye positions remain exactly fixed when time
  and pointer values change; the third-person camera moves around its target.
- Browser lifecycle checks pass: natural cycling, pause, paused resize, route,
  offscreen and hidden-tab suspension, rapid selection, six viewport sizes,
  reduced motion, Save-Data, missing WebGL, failed world load, context loss and
  disabled JavaScript. Downloads and scene controls remain available.
- Browser console/shader checks report no unexpected errors. Design lint has
  zero floor failures; its two existing font/green-heading flags are retained
  because those are explicit user preferences.
- All 473 tracked engine/header/platform files match the working game sources
  after line-ending normalization. No game implementation or release binary was
  changed. Earlier renderer, gameplay and website evidence remains historical.

These are local headless Chrome/SwiftShader checks, not physical-device or FPS
claims. See `analysis/site-hero-three-validation.json` for source/asset hashes,
native snapshot checksums, camera coordinates and browser results. Commands and
ownership details are in `tools/site_hero/README.md`. Evidence and review scripts
are under `build/site-hero-three-2026-12-28/`.
