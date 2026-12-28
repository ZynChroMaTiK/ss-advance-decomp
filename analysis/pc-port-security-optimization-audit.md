# PC port and modding audit

Follow-up: [2026-10-27 repairs and validation](pc-port-audit-repairs.md).
The findings below preserve the original pre-repair evidence.

Date: 2026-10-27. Source review plus bounded local probes of the current working
tree, including uncommitted port/modding work. This is an audit, not a repair:
production code, installed mods, ROM and player profiles were not edited.

Three availability/security findings are confirmed. No arbitrary code execution,
native memory corruption or archive traversal was demonstrated by this review.
That is not a comprehensive security certification: there was no exhaustive
native fuzzing, dependency CVE inventory, Internet-facing penetration test or full
campaign playthrough. Multiplayer already documents a trusted-peer model.

## Findings, in recommended repair order

### S1 — P2: one malformed mod aborts discovery of every installed mod

Sources: `editors/slade-ssa/backend/mod_browser.py:62`,
`package_resolver.py:95`, `ssa_tool.py:52`, `source_mod.py:173`;
`platform/win32/game_mod_browser.inc:193` handles the failed worker by clearing
the catalogue and displaying the general loading error.

**Reproduced:** a tiny GRO containing invalid DEFLATE data raises `zlib.error`
outside the per-mod exception boundary. A 40,001-byte deeply nested JSON manifest
raises `RecursionError` outside the same boundary. Both were tested with a valid
campaign alongside them; neither scan returned a catalogue. This is failure of
all mod discovery, not a demonstrated crash of the native game process.

Normalize archive decompression/truncation exceptions into validation errors at
the source reader. Enforce bounded JSON nesting and normalize excessive nesting
into a validation error. Keep each bad source isolated in the Mods list while
continuing to load valid neighbours. Extend both browser and direct-source tests;
do not hide programming errors with an unrestricted blanket exception handler.

### S2 — P2: ZIP metadata allocation precedes the entry-count limit

Sources: `editors/slade-ssa/backend/package_resolver.py:79` and
`map_source.py:36`. The snapshot's 4,096-entry check runs only after `ZipFile`
has parsed and allocated the complete central directory. The source container
limit is 288 MiB, much larger than a reasonable metadata budget.

**Reproduced safely:** a 2,200,022-byte ZIP with 20,000 empty entries allocated
all 20,000 metadata objects before rejection. Python allocations peaked at
11,580,047 bytes during the snapshot call, excluding fixture generation. Larger
inputs were deliberately not attempted; process/system exhaustion is a risk,
not a measured outcome here. Nested map ZIPs share the late-check pattern.

Preflight archive metadata with a bounded directory iterator before constructing
the full Python ZIP object. Check actual record count and cumulative name/extra/
comment bytes; trusting the EOCD entry count alone is insufficient. Retain CRC,
path, symlink, compression, expanded-size and native-consumer validation.

### S3 — P2: unauthenticated UDP handshakes consume all guest slots

Sources: `src/net.c:146`–`150`, timeout at `src/net.c:121`.

**Reproduced over loopback:** one UDP socket sent 15 HELLO packets with different
nonces and never completed READY. All 15 peer records became pending, and a real
guest could not join. The real guest joined after the 10-second pending timeout.
This needs neither a completed connection nor a spoofed source address. Existing
connected players were not shown to disconnect; the demonstrated impact is lobby
admission denial. A public forwarded port makes this reachable beyond trusted
players, even though established gameplay assumes trusted peers.

Issue an expiring stateless challenge before allocating a player transport slot,
or separate a tightly bounded pending-handshake table from connected slots.
Rate-limit challenge responses. Avoid a one-client-per-IP rule, which would break
players behind the same NAT. Any handshake protocol change needs coordinated
compatibility/version handling and legitimate 16-player admission tests.

### O1 — high-value startup optimization: reuse one immutable source snapshot

Sources: `editors/slade-ssa/backend/mod_browser.py:31,48`,
`source_mod.py:92`, `package_resolver.py:55,100`.

Discovery snapshots each mod to inspect metadata, then `prepare` snapshots the
original again for each campaign choice, even on cache hits. Linked builds can
snapshot already staged dependencies again. A warm two-map fixture extracted its
50 files twice: 0.124 seconds of a 0.161-second scan in this run.

One actual Heritage snapshot took **6.06 seconds** for 3,581 files / 7,398,631
logical bytes; Asterion took **0.43 seconds** for 244 files / 9,706,600 bytes.
These are single local snapshot measurements, not a measured total startup time
or promised speedup. File count and filesystem work matter more here than bytes.
Each inserted path also rebuilds the entire case-folded name set, producing
quadratic name checking.

Refactor into snapshot/identity preparation and compilation-from-snapshot.
Reuse one frozen snapshot for metadata, all campaign choices and cache checks;
keep native validation mandatory. Maintain a case-folded-name set incrementally.
For warm hits, consider hashing bounded logical entries without writing every
entry to disk; stage only cache misses. Never replace content hashing with only
timestamps, and preserve detection of changing/deleted source inputs. Reusing a
frozen snapshot also avoids metadata and compiled payload observing different
source revisions during a concurrent editor save.

### O2 — substantial render cost: Vulkan still round-trips through the CPU

Sources: `platform/win32/vulkan_renderer.c:353,399,406,412`,
`src/pc_scene.c:369,390,530`, `platform/win32/vulkan_post.inc`.

The hardware pass uploads background colour, renders, copies colour and surface
samples back, and waits synchronously. Surface effects/reflection blending run
on CPU rows; reflected views repeat submission/readback. Optional postprocessing
adds another upload/dispatch/readback. This is an architectural cost, not a
demonstrated synchronization correctness bug.

Fresh Release benchmark, RTX 4060 Laptop GPU, 1920×1080, 60 frames/case,
validation layers disabled and no concurrent audit test processes:

| Scene | Total render ms | Submit/wait ms | CPU effect-row ms |
| --- | ---: | ---: | ---: |
| Start, effects off | 7.980 | 4.720 | 1.121 |
| Pool, decals without reflections | 13.924 | 7.772 | 3.642 |
| Pool, reflections | 25.196 | 7.285 | 8.161 |
| Pool, reflections and shadows | 27.320 | 7.317 | 9.695 |

Wait includes GPU work and synchronization; it is not all removable idle time.
Timings exclude simulation, audio and window presentation. These are selected
renderer fixtures, not game-wide FPS measurements. AA/AF/AO/motion were off.

Prioritize moving water-mask generation, decals and reflection compositing into
GPU passes using the same integer/palette rules. Retain full native reflection
resolution and current appearance. Keep colour/surface attachments resident
between main, reflection and post passes; then investigate asynchronous frame
buffers/presentation. Simply removing the fence would make CPU reads unsafe.
Retain GBA/software fallbacks and validate palette fades, sprite order, mipmaps,
water accents and modded decal sheets against the existing reference tests.

### O3 — smaller optimizations after profiling

* `png_profile.py:94`: filter-zero PNG rows still run Python predictor logic for
  every pixel. A 1024×1024 filter-zero image averaged 0.173 seconds per decode
  over three iterations. Copy those rows directly; retain filters 1–4, palette,
  CRC and bounded decompression checks. This primarily affects cold compilation.
* `src/graphics_overrides.c:87`: merging sorted graphics layers searches the
  accumulated records linearly for every target, then deep-copies the composite
  again for each layer. Use sorted merging or a bounded target index, and consider
  one final allocation after selecting winners. Preserve last-layer-wins,
  legacy stain aliases, atomic admission and the 64 MiB/4,096-target limits.
  No native merge speedup was measured in this audit.

## Safeguards and validation checked

The source snapshot rejects traversal, Windows path aliases, duplicate paths and
archive links; expanded payloads are bounded. Indexed PNG decompression caps its
output before reconstruction. Source cache keys bind logical content, compiler,
campaign and pinned ROM; cached payload hashes are checked again. Native runtime
packages and graphics records undergo independent length, identity and consumer
checks. Mods supply data, not executable gameplay scripts. Source compiler
launches use quoted argument vectors without `cmd.exe`. Worker progress is locked
and the UI gets its own snapshot. These controls should survive optimization.

Executed successfully:

* 9 source-cache tests, including corruption, invalid changes, concurrency and
  logical identity; 6 browser tests; 16 authoring/transaction regression tests.
* Fresh native UDP loopback transport tests and the separate admission probe.
* `scripts/test-runtime-mod.py`: 49 malformed manifest/package cases plus 7
  inner-consumer cases, identity/checkpoint checks, custom campaign advance/end,
  graphics/legacy texture packages and isolated Windows smoke launches.
* Fresh software renderer benchmark and Vulkan benchmark. The software run
  overlapped some validation work, so it is supplementary rather than the basis
  of the Vulkan timing conclusions above.

Reproduction: `python scripts/audit-pc-modding.py --output
analysis/pc-modding-security-audit.json`. `tests/audit_net_admission.c` is a
standalone Windows loopback probe built against the actual transport source;
compile with the repository include directory and `ws2_32.lib bcrypt.lib`.
The diagnostic script records hashes of the reviewed source files and both
installed packs. Native test/benchmark evidence is in
`analysis/pc-port-audit-validation.json`. Existing Heritage crosshair exclusions
and all installed artwork remain unchanged.

Recommended sequence: isolate malformed sources, bound ZIP metadata allocation,
protect pending handshakes, remove duplicate staging/quadratic path checks, then
move the costly Vulkan surface work onto the GPU. The last step needs visual
regressions and benchmarking, rather than changing visual quality defaults.
