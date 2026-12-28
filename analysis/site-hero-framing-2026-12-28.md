# Homepage scene framing, 28 December 2026

Removed the Play/Pause scene button and its event/rendering code. Scene arrows,
numbered selection, automatic cycling and subtle mouse look remain. Reduced motion
and Save-Data use still images without requesting Three.js. A changed reduced-motion
preference stops or resumes drawing immediately. Offscreen, hidden-tab and route
suspension remain intact.

Removed the desktop 0.26 projection shift (13% of viewport width). The sight line,
view weapon and muzzle flash now share the viewport center at every width. Both
first-person cameras retain the exact native eye position; only yaw/pitch change.
Slave Compound uses a 110-unit shoulder offset instead of 200, and a 58-degree
vertical FOV instead of 50, to include Sam and the opposing ledge. First-person
FOV remains 50 degrees, with the existing portrait adaptation. Re-exported all
three 1536x864 fallback WebPs from the actual centered Three.js worlds; their crops
are centered too. No world JSON, actors, pickups, textures or game code changed.

Hero copy now follows the full-width appbar gutters and occupies less horizontal
space. The vignette is localized behind the upper-left copy with a clear center
and a shallower bottom fade. Scene controls align right on desktop and center on
small screens. The Play/Pause button has no replacement label or CTA.

Validation is in `build/site-hero-framing-2026-12-28/`:

- All 11 existing site checks passed. The hero check was rerun after the final
  scene FOV/poster adjustment: three complete worlds, 72 original pickups,
  7,055 map triangles, fixed first-person origins and actor artwork checks.
- Browser review covers three scenes at six widths (1920, 1440, 1024, 768, 390,
  320), 44px scene targets, no horizontal overflow, cycling, preference changes,
  stopped resizing, route/offscreen/tab suspension and rapid scene disposal.
- Reduced motion, Save-Data, unavailable WebGL, failed world loading, lost context
  and no-JavaScript fallbacks retain readable content and the download link.
- Standalone world review checks actual first-person eye invariance and third-person
  orbit movement and supplies the new posters. One attempted capture returned
  ready=false without a diagnostic; its original log is preserved as
  `worlds-first-wider-failure.log`. An unchanged rerun passes all three scenes.
  The cause of that single capture failure is not established.

The isolated worktree is based on 682f146. Only the explicit manifest is mirrored
into the main workspace, with before copies retained. Historical game changes,
root HEAD/index, releases, saves and ROM are untouched.
