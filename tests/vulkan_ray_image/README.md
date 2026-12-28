# Direct godray attachment checks

Build this directory as an isolated Release CMake project with the Vulkan SDK.
Run `ssa_vulkan_ray_image.exe orig/SSA.gba` with `SSA_VULKAN_VALIDATION=1`
and `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT`.
It retains all assertions from
`test_vulkan_effects.c` in four capability modes: native, missing storage format
support, unsupported combined image usage, and insufficient supported extent.

Each mode compares 337 captured images across seven scenes, odd sizes, water,
reflected godrays, shadows, postprocessing, resize, presentation and interrupted
main-view capture. Dispatch hooks require current plain/reflected image reads
in native mode, retained buffer reads after water, and copied-buffer fallback
in the three injected modes. No hook enters the ordinary game.

Hidden windows and local GPU comparisons do not establish physical scanout,
other vendors' performance, or a full-engine sanitizer result.
