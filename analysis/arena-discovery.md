# Arena discovery and native catalogue

The 2026-11-08 milestone adds arena discovery to the normal mod-loading worker.
Arena sources and packages can appear in **Options > Mods**, with the existing
enable/disable and ordering controls. The subsequent
[selection milestone](arena-selection.md) completes Multiplayer > Arena selection
and Host/Join admission. Entry 16 is delivered; the roadmap is at 17/18.

## Discovery scope

The worker finds registered arena maps in saved folders/GRO that have no campaign
or original-replacement choices. It recognizes arena intent using the existing
type-2/type-3 placements or arena schedule binding. Every choice still has to pass
the full arena compiler. Multiple arenas in one source share one frozen snapshot
and compile into separate single-arena runtime packages.

Projects with existing campaign/replacement choices retain their established
discovery behavior. An unused arena draft cannot invalidate a working campaign
or replacement pack. Their arenas remain available through explicit arena export
where the existing export contract permits it. This milestone does not admit
mixed runtime consumers or change linker/replacement restrictions.

Exported `.ssamod` files are discovered for runtime v2 kind `arena` only. Other
runtime kinds report an unsupported-discovery status; their existing explicit
launch paths remain unchanged. Duplicate installed IDs reject as before, including
a source and exported package carrying the same ID. Install one form per ID.
Metadata inspection uses the bounded ZIP reader and existing ID/title/release
rules; runtime package links/reparse points reject. Metadata is not admission.

Source preparation has a private `arena_package=True` choice. Its cache key and
kind differ from a development arena preview, and its bytes match a direct runtime
export. Existing source CLI receipts, preview keys and preview/package network
identity separation remain unchanged. Native reader/compiler PID/birth leases
protect managed generations. Disabled sources do not compile or enter native
runtime admission until re-enabled.

## Native admission and ownership

Private `SSAMENU4` extends the version-3 catalogue with kind-4 arena records. It
keeps the same bounded row layout and source metadata. Arena rows have zero
campaign levels and empty level-name storage; capacity comes from native admission,
not a Python hint. Versions 1, 2 and 3 remain readable and do not admit kind 4.
The limits remain 32 installed mods and 64 emitted content choices in total.

The worker independently loads every enabled package through the runtime arena
consumer, checking ROM, payload, capabilities, map geometry, starts and items.
It binds the admitted package ID to the discovered owner key, rejecting an ID
change during the metadata/native-admission window. A failed package marks its
owner unavailable while other owners continue loading.

Admitted arenas have their own catalogue array: title, owner, player capacity,
full native package identity and content path. They do not become campaigns or
graphics layers, and discovery does not install an active gameplay consumer.
Reordering remaps arena owners; disabled/re-enabled scans rebuild the catalogue.
Native consumer memory is released after admission, while source cache leases
keep the prepared paths available. The future selection step must load again,
compare identity and transfer owned bytes before opening a network session.

The UI thread receives the completed catalogue after the worker joins. Existing
progress, cancellation, preference and invalid-mod handling remain in force.
No arena reload, saved-game mechanism, executable mod code or network download is
introduced.

## Verification

`python scripts/test-arena-discovery.py` covers eight Python tests and a real
hidden native worker/menu integration. Folder/GRO/exported packages agree; warm
package and preview caches stay separate; disabled sources do not compile;
multiple arenas use one snapshot; duplicates, bounds and mixed campaign drafts
retain the documented behavior.

The native gate admits three arenas from source/runtime fixtures, isolates a
malformed package, checks capacity/identity, reorders owners and disables/re-enables
the source. It rejects five malformed receipts and a changed package ID. Actual
reader PID/birth leases are observed while the worker is alive. Unicode/spaced
paths, source/archive preservation and an untouched profile sentinel pass.

The existing browser, arena-source, source-mod and prepared-cache suites run
45 tests: 44 pass and one Windows symlink-creation case is skipped. The normal
campaign browser integration passes 5,430 checks, including progression, settings,
music, original-wall replacement, persistence and return-to-menu. Evidence is in
[arena-discovery-validation.json](arena-discovery-validation.json) and
[mod-browser-validation.json](mod-browser-validation.json). All 54 backend files
match both native and editor distributions.

Co-op and the later replacement showcase remain unfinished. Arena selection is
covered by its separate delivery gate. Asterion, installed packs, the ROM, existing features, user saves and
all 33 scrapped exclusions remain intact.
