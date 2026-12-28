# Isolated Vulkan GPU timings

This diagnostic compiles the current production backend into a separate
executable and intercepts its private Vulkan calls. The ordinary game does not
compile or link the instrumentation. GBA and Software are unaffected.

Build with the same Windows toolchain and Vulkan SDK as the main project:

```powershell
cmake -S tests/vulkan_profile -B build/vulkan-profile -A x64 -DBUILD_TESTING=OFF
cmake --build build/vulkan-profile --config Release --target ssa_vulkan_profile
python scripts/profile-vulkan.py --native build/vulkan-profile/Release/ssa_vulkan_profile.exe --evidence-dir build/vulkan-profile/results
```

The reference defaults to the ordinary `ssa_vulkan_bench.exe` in the main Release
build. Evidence directories must be new. The runner compares all eight final
image hashes, verifies pass counts and non-overlapping GPU ranges, alternates
run order, and records available NVIDIA clock/power/utilization telemetry.
For a quick synchronization check use `--validation --resolutions 321x217
--frames 4 --repeat 1`; its timings are not performance evidence.

The GPU query pool is reset in the render command buffer and read only after its
fence completes. Timestamp width and period come from the selected queue/device.
The diagnostic rejects unsupported timestamps, uncollected work, presentation
command buffers, capacity exhaustion and simultaneous renderer instances.
The query pool is drained and destroyed before the backend is closed.

Explicit execution barriers isolate each scene, compute or transfer range.
This changes GPU overlap and adds diagnostic work: use these ranges to identify
expensive operations, then use **uninstrumented paired measurements** for speed
claims. The `total` range includes the other groups; do not sum it with them.
Query collection adds CPU overhead to the benchmark's wall-clock wait figure.
GPU ranges are not physical scanout timings or hardware occupancy measurements.
The runner limits effect masks to 0..7 because camera motion blur depends on
wall-clock intervals and cannot be compared by exact hashes across runs.

API semantics: [Vulkan timestamp queries](https://docs.vulkan.org/samples/latest/samples/api/timestamp_queries/README.html),
[timestamp valid bits](https://docs.vulkan.org/refpages/latest/refpages/source/VkQueueFamilyProperties.html),
and [query result retrieval](https://docs.vulkan.org/refpages/latest/refpages/source/vkGetQueryPoolResults.html).
