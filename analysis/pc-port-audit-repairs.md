# PC port audit repairs — 2026-10-27

Subsequent work: [GPU reflection composition](vulkan-reflection-composition.md)
moves eligible reflection blending/shadow resolution onto the GPU and retains
main-view color through those passes. The measurements below describe the
earlier surface-sampling repair; the follow-up records its own paired benchmark.

Follow-up to [the audit](pc-port-security-optimization-audit.md). The confirmed
S1/S2/S3 availability issues are repaired, followed by source-loading and renderer
optimizations. These changes are installed in the local Release game and the
bundled game/editor Python backends. No release, commit or push was performed.

## Mod input and cache preparation

`bounded_zip.py` checks the archive end record, directory bounds, actual record
count and cumulative metadata before constructing Python's `ZipFile`. It reads
at most 65,557 bytes to locate the end record, then walks fixed-size directory
headers. Source archives retain the 4,096-entry limit; metadata has a separate
limit of `min(8 MiB, entries * 1024 + 65536)`. Nested map ZIPs have their own
three-entry limit. ZIP64, multi-disk and noncanonical directory layouts are
rejected. Existing path, link, encryption, compression, expanded-size and CRC
checks remain. Preflight and decoding use the same open stream.

Bad DEFLATE, truncated archives and excessive JSON nesting now produce validation
errors. JSON nesting is capped at 64 containers, excluding brackets inside
quoted strings. A bad source gets its own Mods-list error without removing valid
neighbours. There is no blanket catch of arbitrary programming exceptions.

Discovery now freezes each source once and shares that private snapshot between
metadata inspection, all campaign choices, identity hashing and compilation.
Linked compilation also reuses the staged dependencies. Path collision checking
maintains an incremental case-folded set. Content/compiler/ROM hashes, cache
locking, atomic publication and native validation remain mandatory. A concurrent
source edit is observed on the next preparation; the current preparation uses
its frozen content consistently. Warm hits still stage one snapshot to disk.

The hostile 20,000-entry fixture is rejected before `ZipFile` allocates directory
objects: measured Python peak allocation fell from 11,580,047 to 78,480 bytes.
Both malformed-mod probes now retain the valid campaign. The warm-catalogue
fixture uses one snapshot instead of two. Actual filesystem times vary; the
post-fix audit probes overlapped other tests, so they are not a controlled startup
benchmark.

Filter-zero indexed PNG rows bypass predictor iteration. The 1024x1024 probe
measured 0.0029 seconds per decode versus the audit's 0.173 seconds. Filters 1–4,
palette/CRC rules and bounded decompression remain unchanged. Graphics layer
merging uses a bounded 8,192-slot target index, retaining last-layer wins,
canonical/legacy stain alias precedence, deep ownership, atomic failure and the
4,096-target / 64 MiB limits. No native merge speedup is claimed without a timing
benchmark.

## UDP admission

Incomplete handshakes occupy a separate 64-entry challenge table, never the 15
guest transport slots. A challenge is scoped to an address **and port**, uses a
random 64-bit token and expires after 10 seconds. A valid READY allocates the
transport slot. One pending challenge per endpoint and a 32-response budget per
250 ms bound responses; retries consume at most half that interval's budget.
Full pending tables use bounded replacement, and pending expiry emits no player
departure. Multiple players behind one IP remain supported.

The original local denial probe now leaves zero player slots pending and a real
guest joins before the old timeout. Tests also cover response limits, forged and
expired READY tokens, shared-IP endpoints, and 1/4/16-player sessions with packet
loss and reordering. Packet layout and arena compatibility `0x5353410F` stay
unchanged. This addresses the demonstrated incomplete-handshake slot exhaustion;
it is not protection against unlimited network flooding or hostile established
players.

## Vulkan surface sampling

Vulkan now selects stain, dry-edge, glint, ripple and shoreline decal texels in
the fragment shader using the same semantic-ink sheets, palette choices, integer
hashes and animation clocks as the CPU samplers. A lazily exported, bounded edge
index shares geometry with the CPU and refreshes sector heights/colors each
pass. Content-checked uploads support replacement sheets and same-address edits.
Specialized pipelines keep the surface shader out of ordinary walls, actors and
effects-off draws. GBA/software paths and full native reflection resolution are
unchanged. Indexed distance-dither policy or oversized edge data retains CPU
sampling rather than silently changing appearance.

The same-rasterizer comparison passed 16 camera/animation phases, eight using
replacement sheets mutated in place: zero pixel, reflection-mask or depth
differences across 4,379,312 pixel comparisons. The broader Vulkan suite passes
8,842,691 checks with zero validation errors, including sprite order, sky
reflections and postprocessing. Software/GBA surface tests pass 47,886,011
checks. This is fixture coverage, not a full campaign playthrough or proof of
bit-identical geometric edge rounding on every GPU.

Isolated Release benchmark: RTX 4060 Laptop GPU, 1920x1080, 60 frames per case,
validation and AA/AF/AO/motion blur disabled. Measurements exclude simulation,
audio and window presentation and are individual runs, not game-wide FPS.
All eight benchmark cases retain identical pixel, depth and reflection-mask
hashes to the pre-repair run.

| Fixture | Audit ms | Repaired ms |
| --- | ---: | ---: |
| Start, effects off | 7.980 | 8.123 |
| Pool, decals | 13.924 | 8.339 |
| Pool, decals and reflections | 25.196 | 18.452 |
| Pool, reflections and shadows | 27.320 | 21.130 |

**O2 is partially addressed:** expensive decal selection has moved to the GPU,
but reflection span grouping/compositing, CPU-visible color/depth data and
synchronous GPU readbacks remain. Keeping all attachments resident across main,
reflection, postprocessing and presentation requires a further pipeline change;
no fence was removed while CPU consumers still depend on it. Warm-cache
hashing without disk staging and reducing repeated layer deep copies are also
remaining optimization opportunities, not security blockers.

## Validation and preserved inputs

See [machine-readable results](pc-port-audit-repairs-validation.json) and
[repeated audit probes](pc-modding-repairs-probes.json).

* 55 Python tests: hostile inputs, browser, source cache, authoring transactions,
  linked packages and unified graphics.
* Fresh UDP transport/admission and arena-session checks; focused CTest entries.
* Native graphics checks across the complete original target catalogue; current
  and legacy decal sheets, aliases, dimensions and malformed records.
* Real Heritage/Asterion stacking: 40,753 frontend checks, both load orders,
  saved order, toggles, retry and GBA/software/Vulkan rendering.
* Runtime packages: 49 malformed outer packages and seven inner-consumer cases,
  metadata/identity checks, campaign advance/end and isolated Windows launches.
* Local Release game rebuilt; game and SLADE backend copies match source.

The supplied ROM, installed Heritage/Asterion archives, artwork and normal player
profiles were not edited. Heritage crosshair exclusions stay in place. This is a
targeted repair/validation pass, not comprehensive fuzzing or a dependency CVE
audit.
