# Consistent full-width appbar — 28 December 2026

The appbar's inner container now spans the viewport on every page. Its width
does not depend on the active route; the original responsive gutters remain.
Reading pages retain their separate content widths.

All 137 reference pages and the secret-source page use the main page's canonical
logo, navigation and GitHub link. `scripts/site_navigation.py` shares that markup
from `site/index.html`, including prefix-correct links. Contextual downloads and
the back-to-map link are preserved below the header. Existing document bodies
match exactly after excluding those relocated links; the shell update is
idempotent. Both generators use the same helper for future rebuilds.

`site/appbar.js` measures the fixed header once for both the main application and
standalone pages, including mobile wrapping and font changes. Reference anchors
respect the reserved header space. Navigation also works without JavaScript.

Validation: all 11 site checks pass, including 430 HTTP resources and 2,392 local
links/fragments. Chrome checks compare the actual header, inner container and
child rectangles across nine page types at 1920, 1440, 1024, 390 and 320 pixels:
45 cases match exactly, without horizontal overflow. Three JavaScript-disabled
pages also retain the full-width navigation. Browser page errors: zero.

Evidence, screenshots, original document-body comparisons and check logs are in
`build/site-appbar-2026-12-28/`. The review server recorded canceled image requests
while navigating away from the graphics gallery; browser checks completed
successfully. Game code, assets, saves, binaries and prior evidence are unchanged.
