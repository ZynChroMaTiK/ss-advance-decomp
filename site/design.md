# Serious Sam Advance website

The site helps players download the Windows port, find setup help, and explore the original maps and artwork. Retain the release facts from the existing site; development progress is not a new release announcement.

## Identity

Use the existing Serious Sam Advance logo and original WOFF fonts. The display face is Serious Advance White; body text is Segoe UI with Arial and sans-serif fallbacks. Consolas is reserved for commands and keyboard keys. Keep original graphics and screenshots unmodified and preserve their aspect ratio.

The palette comes from the existing site: dark green `#101611`, raised surface `#172019`, lime `#c0ef78`, light text `#f1f4e9`. All CSS colours and faces are declared in `tokens.css`; existing viewer-specific colours are retained as legacy tokens.

## Composition

Reading pages use a centred 1440px container. The levels, graphics and field-guide tools use the full window width. Desktop gutters are 48px, with 24px and 16px mobile steps. The fixed appbar and its contents span the full window on every route and reference page, with the same responsive gutters and navigation. Appbar width never depends on the active page's content width. Its measured height reserves space above the page and offsets sticky controls and anchor targets. These widths follow the user's 28 December 2026 revision.

The homepage has a full-width frozen-combat hero rendered with the vendored Three.js. Complete native encounter snapshots cycle through Herkat, Slave Compound and Praetorian Fort. First-person views rotate at the actual player eye, with the view weapon anchored to the camera; third-person views orbit slowly. Mouse input adds a small look adjustment. Keep the original map geometry, item placements, artwork and enhanced surface detail, with live shadows, water reflections and postprocessing. Center the scene projection at every viewport width; keep the weapon and muzzle flash on that same center. Keep the scene full width, but align hero copy and scene controls to the same 1440px container and responsive gutters as the reading content. Use a hero height of 85svh, bounded at 640?900px on desktop, with the left copy vertically centered independently of the bottom-right scene controls. Use only directional (linear) vignette gradients: shade from left to right behind the copy, with separate top and bottom edge fades. On small screens, stack copy above the scene in a 760px hero, or 780px below 520px wide to allow for wrapped actions. Keep the third-person shoulder offset small enough to frame Sam and his opponents together. Reading content below retains its 1440px width. The appbar independently spans the full viewport. Feature links are wide rows. Release information is grouped separately. Use direct headings and short descriptions; omit repeated subtitles, generic encouragement and instructions already obvious from control labels.

The features and download routes use the same identity with readable paragraphs and clear section divisions. The graphics gallery and map viewer retain their established controls, selections and application state. Application controls use the body face rather than display lettering.

## Interaction and maintenance

Use one lime primary action per visible page. Secondary actions are quieter outlined buttons or text links. Interactive elements have immediate keyboard focus rings and minimum 44px targets. Page layouts adapt without horizontal overflow. Content remains visible without animation, and reduced motion disables transitions.

Preserve route IDs, link destinations, input IDs, values, defaults, names, application scripts and assets. `index.html` is hand-authored and supplies the canonical appbar markup through `scripts/site_navigation.py`; generated documentation and exported data remain owned by their existing generators.

Styles load in the established order. `styles.css` imports `tokens.css` and `base.css`; `wiki.css`, `graphics.css`, `gba-font.css` and `accessibility.css` apply their specific rules. The final shared responsive rules are in `accessibility.css`.

`hero.css` follows the shared styles and owns only the full-bleed hero. Never let it change the map, graphics or reference tools. Hero motion is silent and suspended offscreen, on other routes and in hidden tabs. There is no Play/Pause button in the hero. Reduced motion and Save-Data use stills without loading Three.js; scene selection remains available. A changed motion preference takes effect immediately. Retain the poster fallback and keyboard scene controls; never require WebGL to reach the download. See `tools/site_hero/README.md` for native export provenance and rebuilding. Do not reintroduce videos or image-plane depth reprojection.

## Verification

Use the existing `scripts/test_site*.mjs` and Python site checks. On Windows, run Python checks with `-X utf8`. Hallmark's render checks require Node, Puppeteer Core and Chrome; installation of these validation tools is separate from the buildless site.

The redesign's before/after screenshots and detailed copy-change ledger are retained under `build/hallmark-redesign/site/.hallmark/`, outside the published site.

## Restored original identity

Retain the original animated grid/stone background and primary green lettering, explicitly requested on 31 October 2026. The existing headline emphasis uses Serious Advance Green with normal font style; contextual labels use the primary green colour. Do not remove these details in future cleanup passes.

The background keeps the original two textures, integer scaling, eight stepped phases, 1.071533203125-second cycle and 0.12 opacity. Reduced-motion mode keeps it static. This requested restoration takes precedence over generic Hallmark preferences for still backgrounds or single-colour headlines.
