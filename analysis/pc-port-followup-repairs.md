# PC port and modding follow-up repairs

Implemented 2026-10-27 against the findings in
[the follow-up audit](pc-port-followup-audit.md). Machine-readable evidence is in
[pc-port-followup-repairs-validation.json](pc-port-followup-repairs-validation.json).
The native game and SLADE SSA editor were rebuilt locally. No release, commit or
push was performed. ROM and installed Heritage/Asterion archives are unchanged.

## Save integrity and archive admission (F1–F3)

Native SLADE ZIP saves now check entry creation, writes, compressed copying,
entry/archive closure, stream closure and file flush. A unique sibling staging
file is fully reopened and validated before atomic publication. Backup failures
abort the save. Filename, backing storage, entry state and clean flags update
only after success. Nested in-memory archive saves commit by swapping a completed
buffer. Failure tests preserve the previous file and unsaved edits, including
Save As. These are injected failures, not a physical power-loss experiment.

Native ZIP opening now checks bounded central/local metadata before copying or
decoding: 4,096 entries, 32 MiB per file, 256 MiB expanded and 288 MiB container.
Unsupported flags/versions, ZIP64/multidisk, unsafe/colliding paths, malformed
sizes and CRC failures are rejected. Lazy reads use a private immutable backing
snapshot, so external replacement of the original archive cannot change admitted
bytes. This structural admission still allows editable drafts; it does not
pretend to certify runtime gameplay semantics. Runtime consumer validation stays
mandatory. Native ZIP limits apply to the SSA editor's ZIP handler generally.

Python ZIP preflight now rejects unsupported extraction versions and flags,
checks local/central header agreement, and normalizes unsupported decoder errors.
The three 116-byte audit reproductions now produce one failed mod alongside two
valid neighbours instead of aborting the catalogue.

## Warm-cache preparation (F4)

Source discovery and metadata resolution use a read-only logical-file snapshot.
Warm hits hash and validate the frozen bytes without creating thousands of
temporary files. Only compilation on a miss materializes that same snapshot.
Linked dependencies, source mutation detection, content identities and native
admission remain in place. Compiler changes naturally invalidate older caches.

Measured warm preparation on this machine:

| Installed source | Before | After |
| --- | ---: | ---: |
| Heritage Graphics (3,581 files) | 8.61 s | 0.37 s |
| Asterion Signal (244 files) | 1.11 s | 0.11 s |

These are source/cache preparation timings, not complete game startup timings.
Cold preparation was also exercised; no cold-speed improvement is claimed.
Disabled mods are still eagerly admitted during catalogue loading.

## Vulkan readback and reflections (F5, partial)

An optional compact completion path reads RGB plus depth/material code instead
of the full UV/depth/material tuple. A dedicated RG32F render attachment supplies
the compact data directly; the full auxiliary image remains on the GPU for
postprocessing. The CPU path falls back when it requires UVs for surface shading.
The original completion callback remains supported.

The Godrays toggle no longer automatically disables GPU reflection composition.
A conservative span probe permits acceleration only when no shaft can cover the
reflection rows. Visible rays, indexed rendering and other existing fallback
conditions retain CPU composition. Successful GPU composition never consumes the
deliberately stale CPU reflection scratch buffers.

Alternating-order 90-frame comparisons at 1920×1080 on an RTX 4060 Laptop GPU:

| Case | Full readback mean | Compact mean | Pixel hashes |
| --- | ---: | ---: | --- |
| Reflections, shadows off | 19.649 ms | 18.306 ms | Identical |
| Reflections, shadows on | 21.143 ms | 19.476 ms | Identical |

Scene readback fell from 43.790 to 27.969 MiB/frame (36.1%); upload remains
16.389 MiB/frame. Both benchmark branches use GPU reflection composition.
An earlier compute-based compaction prototype was slower and was discarded.
Synchronous readback/fence waits and CPU presentation dependencies still exist;
this is not a fully GPU-resident renderer.

## Cancellation and verification

Native runtime/campaign admission now accepts an optional borrowed cancellation
callback, checked between maps/tracks and before publishing ownership. The
browser supplies its cancel event and a five-minute native-validation deadline.
Cancellation releases partial allocations and never exposes a partial package.
Individual bounded decoder/hash operations remain non-preemptible.

Verified on the rebuilt binaries:

- All 150 Python authoring tests passed, including unsupported ZIP features,
  linked sources, immutable snapshots, source edits and staging-free warm hits.
- Native editor self-test/integration passed, including 25 ZIP safety checks,
  save-failure injection, external archive changes, nested saves and malformed
  input. The tracked upstream patch reverse-checks against the working checkout.
- Runtime package suite passed with 56 malformed packages, legacy and flat
  consumers, source compile/play smoke tests and cancellation at each callback.
- Installed-mod stacking passed 35,274 checks across layer order, campaign
  preservation, saved order, toggles and renderers.
- Vulkan passed 8,842,783 checks, 34 draws and 18 sprite-order cases, with zero
  validation errors. Accelerated reflection tests cover 13 scene views and the
  no-visible-ray path. General Vulkan/software rasterization is not universally
  pixel-identical; the existing small differences remain recorded.
- Software/GBA surface checks passed 47,886,011 checks across 61 draws.

## Remaining recommendations

Subsequent follow-up (2026-10-27): disabled-mod deferral is now implemented and
tested. Sources retain bounded structural checks, while prepared-cache access,
compilation and native runtime admission wait until explicit enable. Enabling and
Clear Data use the existing loading worker and retain saved order/progress.
See [mod browser behavior](mod-browser.md) and
[validation](mod-deferred-loading-validation.json). The measured two-pack warm
Python catalogue scan was 0.52–0.56 s enabled versus 0.36–0.39 s disabled; the
disabled branch produced zero prepared packages. Cold compilation and native
package loading are avoided entirely for those rows. These are not complete
startup timings.

F1–F3 are repaired; F4's repeated disk staging is removed, while deferred loading
of disabled mods was completed in the subsequent follow-up above. F5 is improved and measured but
full GPU residency still requires a larger renderer/presentation change.
Shared immutable native entry views, consolidated capability declarations and
broader coverage-guided sanitizer fuzzing remain separate follow-ups. The initial
bounded decoder campaign and CI job are now implemented; see
[decoder sanitizer testing](mod-decoder-fuzzing.md) for scope and results. No full campaign
playthrough, physical disk-failure test or comprehensive dependency security
review was performed in this repair pass.
