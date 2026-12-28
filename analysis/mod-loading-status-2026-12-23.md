# Brief mod-loading status

The loading screen now has a short activity line below its progress bar. It
reports reading/checking files, preparing files, checking definitions and images,
compiling graphics/maps, building map geometry, preparing music/sounds, saving or
reusing prepared content, and native content validation. Long image/graphics
loops include counts. The footer includes admitted resources once available.
The overall percentage retains its previous meaning; these are work counters,
not an estimated time remaining.

An optional ContextVar callback carries captions within one discovery operation.
Repeated counters update at most five times per second; phase changes and final
counts publish immediately. No callback means no progress I/O. An unavailable
progress file does not abort compilation. The private progress-file record is
`SSAPRG02` (144 bytes, including a separate bounded 64-byte detail field). The
native reader still accepts the old 80-byte `SSAPRG01` record and rejects invalid
sizes, counts, non-ASCII or unterminated text without replacing the last state.
Catalogue, package, save and multiplayer wire formats are unchanged.

Main Release and Vulkan-disabled builds pass. Twenty Python checks cover phases,
throttling, scope restoration, warm reuse, existing discovery and cache behavior;
the three portable callback checks also pass in Linux/WSL. All 37 focused CTests
pass. Native browser fixtures pass in both builds, including malformed/legacy
progress records, visible caption pixels, source discovery, campaign lifecycle,
preferences and lease cleanup. The full-brightness hidden-window capture is
`build/mod-loading-status-2026-12-23/loading-detail.bmp`.

Actual installed Heritage Graphics and Karnak Advance reached and rendered the
title menu with live activity captions. Cold/warm process observations were
98.7/7.0 seconds; these are local observations, not a controlled performance
comparison. Both compiled packages exactly match the previous milestone's
packages, and all 524 protected ROM/mod/save files remain unchanged. The normal
user cache is prepared for this compiler revision. No gameplay timing, renderer
algorithm, audio cleanup or weapon behavior changes; no physical display or
listening claim.

Evidence is sealed in `build/mod-loading-status-2026-12-23`; see
`analysis/mod-loading-status-validation.json`. Previous evidence and before
sources/executable are retained. Rebuild `ssa_mod_tools` and
`ssa_mod_browser_win32_check`, then use `scripts/verify-mod-loading.py` with a
fresh `--evidence-dir`. That runner now includes the progress tests. Preserve the
five-minute worker deadline and the earlier cache bounds and validation rules.
