# Reflection row-copy validation

Configure this directory as a standalone Windows CMake project, then build
`ssa_reflection_band_suite` in Release. The ordinary game contains no test hooks.

Run `ssa_reflection_band_matrix.exe orig/SSA.gba` with
`SSA_VULKAN_VALIDATION=1` and
`VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT`.
Every existing effects assertion runs three times: normal row copies, a private
full-copy reference, and row copies after poisoning the entire scratch buffer.
The latter detects unintended consumption of rows outside the copied band.
Reflected godrays must retain a full image copy in all modes. Counters require
both paths and actual payload reduction. No expected pixels are changed.

For an alternating same-process timing comparison, run
`ssa_reflection_band_bench.exe orig/SSA.gba 120 3840 2160 7` without validation.
Modes alternate per frame on the same backend; frame completion is timed and
readback is outside timing. Every pair compares all pixels and the unchanged
gameplay digest. Both shadow settings are tested. This diagnostic includes
per-frame completion/readback and is not normal frontend throughput; also run
the ordinary before/after benchmark before making a performance claim.

`ssa_reflection_band_batch.exe orig/SSA.gba 60 3840 2160 7` keeps normal
CPU/GPU overlap within each timed batch. It alternates six full/band batch pairs
per shadow setting and compares each final image, with completion timed and
readback outside timing. Use this to investigate differences from separate
process runs; retain slower pairs as well as faster ones.

Copy offsets follow the [VkBufferImageCopy specification](https://docs.vulkan.org/refpages/latest/refpages/source/VkBufferImageCopy.html).
Only reflected color rows with no godrays are shortened; main samples, shaders,
barriers and GBA/Software paths are retained.
