# Direct attachment postprocessing acceptance

This isolated Windows fixture runs the unchanged composition matrix four times:
native storage-image support, missing format support, rejected combined image
usage and insufficient image extent. Private Vulkan dispatch interception forces
the latter three without changing the game or exposing a runtime setting.

The native mode must bind the image post pipeline. All fallback modes must avoid
it and copy samples into the original buffer. Every mode retains the original
pixel, motion, HUD, resize, screen-effect and gameplay checksum assertions.
Run with Vulkan synchronization validation enabled. Native support is required
for this acceptance fixture; unsupported hardware fails its native-mode assertion.

```powershell
cmake -S tests/vulkan_post_image -B build/vulkan-post-image -A x64 -DBUILD_TESTING=OFF
cmake --build build/vulkan-post-image --config Release --target ssa_vulkan_post_image
$env:SSA_VULKAN_VALIDATION='1'
$env:VK_LAYER_ENABLES='VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT'
build/vulkan-post-image/Release/ssa_vulkan_post_image.exe orig/SSA.gba
```

The profile diagnostic project also exposes `image-check/ssa_vulkan_post_image`
so both isolated diagnostics can share one engine build. Ordinary game builds
include neither fixture nor capability injection.
