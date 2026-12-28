# Vulkan reflection composition — 2026-10-27

Follow-up to the [PC port audit repairs](pc-port-audit-repairs.md). Vulkan now
composes eligible water reflections on the GPU in the same queue submission as
the reflected scene. Main-view color stays in a device buffer while reflected
views reuse the render attachments. Reflection color and surface samples remain
on-device through shadow resolution and RGB555 water blending. Only composed
water rows and actor/wall counters return to the CPU.

The compute shader preserves vertical flipping, original palette material color,
half-alpha strength, smooth distance fade, shadow multiplication, main-view
shadow alpha and animated-decal exclusions. Main color is retained only within
the explicit reflection-source scope; standalone reflection calls upload their
destination. Each water-height pass updates the retained color, preserving prior
height results. Transfer/compute barriers and the existing completion fence
protect both readback and buffer reuse. Full native reflection resolution stays
unchanged.

The optional hardware callback returns zero **before consuming the active pass**
when it cannot accelerate the request. CPU godrays, indexed/GBA output, indexed
distance dithering, resampling and device storage/dispatch limits keep the
existing renderer path. Successful GPU composition deliberately does not refresh
the CPU reflection scratch pixels/depth: there are no CPU consumers in that
path. Main-view color/depth and reflection statistics retain their existing
contracts. Switching back to a CPU-overlay path refreshes its required data.

## Measured result

`ssa_vulkan_reflection_bench` compares both paths in one process, alternating
which runs first on every frame. This reduces the influence of changing laptop
power/thermal conditions between separate program launches. Both views use the
same Vulkan rasterizer, camera and animated decals; the reference disables only
the new reflection callbacks. Every compared output pixel hash matched.

RTX4060 Laptop GPU, Release, 1920x1080, 90 frames per implementation per case,
validation and AA/AF/AO/motion blur off:

| Pool fixture | CPU composition mean | GPU composition mean | CPU / GPU median |
| --- | ---: | ---: | ---: |
| Decals and reflections | 21.010 ms | 19.016 ms | 20.958 / 18.647 ms |
| Also sprite shadows | 23.212 ms | 20.346 ms | 22.582 / 19.937 ms |

Total scene readback in these fixtures fell from60.745 to43.790 MiB/frame.
Uploads rose from12.149 to16.389 MiB/frame because the CPU-generated water mask
is uploaded. The reflected pass itself returns4 bytes per processed pixel plus
two counters, replacing20 bytes per pixel of reflected color/surface samples.
These are renderer fixture timings, excluding simulation, audio and presentation;
they are not a promise of game-wide FPS improvement.

## Validation

* Vulkan suite:8,842,776 checks,34 comparison draws,18 sprite-order cases and
  zero validation errors.
* Twelve paired GPU/CPU-composition views: odd/tiny dimensions, palette changes,
  shadows, decals, and AA/AO/AF integration.
* Standalone two-height composition, destination alpha preservation, and explicit
  indexed-distance/godray fallbacks;13 accelerated passes in the focused test.
* Sixteen surface-parity phases, eight with replacement sheets edited in place:
  zero color/mask/depth differences against CPU surface evaluation.
* Software/GBA surface suite:47,886,011 checks,61 draws.
* Real Heritage/Asterion stacking across GBA/software/Vulkan, both layer orders.
* Rebuilt Release game and isolated six-frame Windows launch.

The paired test initially exceeded the Windows test process's stack reserve;
its renderer fixtures now use heap storage. Production scene ownership was not
changed to work around a test-only stack allocation.

See [validation data](vulkan-reflection-composition-validation.json). ROM,
installed mods, normal saves, gameplay and network protocol are unchanged.
No full campaign playthrough is claimed.

## Still CPU-facing

The main view still returns color and surface data for depth, visibility, water
mask generation, HUD and other CPU consumers. Water-height grouping remains on
the CPU. Godray reflections keep CPU composition; optional postprocessing still
uploads the composed view. This change does not introduce asynchronous
presentation or remove fences while those consumers require completed data.
