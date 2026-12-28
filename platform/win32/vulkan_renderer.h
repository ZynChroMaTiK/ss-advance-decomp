#ifndef SSA_VULKAN_RENDERER_H
#define SSA_VULKAN_RENDERER_H
#include "ssa/pc_renderer.h"
typedef struct SsaVulkanRenderer SsaVulkanRenderer;
/* Cumulative wall-clock stages, for the isolated performance diagnostic.
 * Wait includes queue submission/synchronization, not just GPU execution. */
typedef struct SsaVulkanTiming {
    double prepare,wait,readback,effects;unsigned passes,post_passes,reflection_passes,compact_passes,color_passes;
    uint64_t scene_readback_bytes,scene_upload_bytes;
    uint64_t overlay_upload_bytes,materialize_bytes,present_upload_bytes,resident_frames;
    uint64_t effects_metadata_bytes,device_reflections,device_godray_spans,device_reflection_rays;
    uint64_t deferred_submissions,deferred_presents,overlapping_prepares,fence_waits;
} SsaVulkanTiming;
SsaVulkanTiming ssa_vulkan_timing(const SsaVulkanRenderer *);
/* Optional runtime-loaded Vulkan1.0; failure leaves both legacy modes usable.
 * Owned by the frontend, not a level. All calls are on its render thread. */
SsaVulkanRenderer *ssa_vulkan_open(void);
void ssa_vulkan_close(SsaVulkanRenderer *);
const SsaPcHardware *ssa_vulkan_backend(SsaVulkanRenderer *);
const char *ssa_vulkan_device(const SsaVulkanRenderer *);
unsigned ssa_vulkan_validation_errors(const SsaVulkanRenderer *);
/* Complete queued device rendering/presentation before observing completion
 * or ending a benchmark interval. Capture/readback already does this itself. */
int ssa_vulkan_flush(SsaVulkanRenderer *);
/* Optional Win32 swapchain for the completed RGB/HUD frame. 1 presented,
 * 0 requests GDI fallback. Window is HWND; offscreen clients need no window.
 * Reset before GDI overlays or window destruction. Same serialized owner. */
int ssa_vulkan_present(SsaVulkanRenderer *,void *window,const uint32_t *,unsigned width,unsigned height,unsigned vsync);
int ssa_vulkan_present_device(SsaVulkanRenderer *,void *window,SsaPcRenderer *,unsigned vsync);
unsigned ssa_vulkan_present_available(const SsaVulkanRenderer *);
void ssa_vulkan_present_reset(SsaVulkanRenderer *);
#endif
