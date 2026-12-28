#ifndef SSA_PC_RENDERER_H
#define SSA_PC_RENDERER_H
#include <stddef.h>
#include <stdint.h>
#include "ssa/water.h"
#include "ssa/ui_overlay.h"
#include "ssa/pc_hardware.h"
struct SsaNativeGame;
struct SsaPcRayHit;
struct SsaPcRayLine;
struct SsaPcGeometry;
struct SsaPcPresentation;
struct SsaPcHudCache;
/* PC extension, separate from the bit-exact GBA renderer. Dynamic world rays,
 * per-pixel depth and original highest-resolution textures/actor assets.
 * HUD remains original pixel art. No preset resolution ceiling: integer/span
 * validation and allocation failure bound the available sizes. Stable owner. */
typedef struct SsaPcMotionView {
    float origin[3],axes[9]; /* World-space right, up, forward basis. */
    unsigned scene,frame,cut,epoch,valid;
} SsaPcMotionView;
/* READBACK makes CPU pixels authoritative; later CPU overlays need not be
 * reflected in the device copy. COMPOSING is never a consumable frame. */
typedef enum SsaPcFrameState {
    SSA_PC_FRAME_CPU=0,SSA_PC_FRAME_COMPOSING=1,
    SSA_PC_FRAME_DEVICE=2,SSA_PC_FRAME_READBACK=3
} SsaPcFrameState;
typedef struct SsaPcRenderer {
    uint32_t *pixels;
    float *depth;
    SsaPcSample *effect_samples;size_t effect_capacity; /* Optional owned host override for standalone postprocessing; scenes retain samples on GPU. */
    unsigned hardware_features;
    SsaPcMotionView motion;
    struct SsaPcRayHit *hits;
    size_t hit_capacity;
    struct SsaPcRayLine *ray_lines;
    size_t ray_line_capacity;
    unsigned width,height,updating;
    uint64_t rays,wall_pixels,actor_pixels;
    uint64_t godray_triangles; /* Visible light-curtain triangles this draw. */
    struct SsaPcGeometry *geometry;
    uint64_t geometry_builds,sky_builds;
    SsaWaterRender water;
    struct SsaPcRenderer *reflection;
    const SsaPcHardware *hardware; /* Borrowed, survives until free/detach. */
    int hardware_error;
    unsigned color_only; /* Interactive opt-in: unused CPU depth/statistics may be omitted. Captures/tests leave zero. */
    unsigned device_present;SsaPcFrameState device_frame;unsigned device_shadows;
    unsigned frame_fade_applied; /* Result of completed device composition, not the next draw's request. */
    /* Optional final device-only RGB gain, after HUD. Scale 0 disables it;
     * otherwise channel=(channel*gain+bias)/scale, with gain<=scale<=255 and
     * bias<scale. CPU fallback retains the caller's window composition. */
    unsigned device_fade_gain,device_fade_scale,device_fade_bias;
    const SsaUiOverlay *overlay; /* Borrowed only for this synchronous draw; main view only. */
    struct SsaPcPresentation *presentation; /* Owned detached interpolation history. */
    struct SsaPcHudCache *hud_cache; /* Owned content-checked native HUD runs. */
} SsaPcRenderer;
/* Short-lived borrowed view, consumed on the owner's thread before another
 * draw/resize/free/backend change. This is not a retained frame handle. Device
 * frames intentionally expose no CPU pointer. Query again after readback.
 * Backend presentation/readback still validates its resident owner/storage. */
typedef struct SsaPcFrame {
    const SsaPcRenderer *owner;
    const uint32_t *pixels;
    unsigned width,height,device_faded;
    SsaPcFrameState state;
} SsaPcFrame;
/* 1 on success, -1 for absent/in-progress/unknown state; output is unchanged
 * on failure. CPU storage remains writable through the renderer for overlays. */
int ssa_pc_renderer_frame(const SsaPcRenderer *,SsaPcFrame *);
/* Zero-init. Atomic resize: previous buffers remain valid on failure. */
int ssa_pc_renderer_resize(SsaPcRenderer *,unsigned width,unsigned height);
void ssa_pc_renderer_free(SsaPcRenderer *);
/* Read-only gameplay view; never advances simulation or changes its owners. */
int ssa_pc_renderer_draw(SsaPcRenderer *,const struct SsaNativeGame *);
/* Required before reading pixels of an opted-in device frame. No-op for CPU
 * frames. Device contents are borrowed until the backend's next scene draw. */
int ssa_pc_renderer_readback(SsaPcRenderer *);
/* After prepare_view: blend the last two consecutive simulation snapshots.
 * alpha is the remaining fraction of a 60 Hz tick, 0..1. A changed epoch
 * resets history (pause, focus, respawn, map/owner transition). NULL game resets.
 * Never changes gameplay bodies, timing, input, or network state. */
int ssa_pc_renderer_interpolate(SsaPcRenderer *,const struct SsaNativeGame *,double alpha,uint64_t epoch);
/* Shared second scene pass: mirrored eye, opposite pitch, water-plane clipping,
 * then vertical flip into the visible-water stencil. No HUD/weapon or recursion.
 * GBA output uses240x160 projection sampled into its120x120 indexed scene. */
int ssa_pc_renderer_reflect(SsaPcRenderer **,const struct SsaNativeGame *,
    const struct SsaRenderCamera *,int pitch,SsaWaterRender *,uint32_t *rgb,uint8_t *indexed);
#endif
