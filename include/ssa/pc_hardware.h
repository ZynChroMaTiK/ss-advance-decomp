#ifndef SSA_PC_HARDWARE_H
#define SSA_PC_HARDWARE_H
#include <stdint.h>
enum {SSA_PC_AA=1,SSA_PC_AF=2,SSA_PC_AO=4,SSA_PC_MOTION=8};
struct SsaPcRenderer;
struct SsaSurfaceDecals;
struct SsaWaterRender;
/* Prepared near-clipped view geometry. Textures are column-major palette
 * indices, borrowed until end(). A backend never owns gameplay or HUD data.
 * Actor triangles arrive clipped to GBA wall/portal silhouettes, back-to-front
 * in stable source/layer order. Paint them without testing/writing depth;
 * testing floor/ceiling depth would incorrectly cut their artwork. The opt-in
 * depth_test policy is reserved for custom masked maps. */
typedef struct SsaPcVertex {double x,y,z,u,v;} SsaPcVertex;
typedef struct SsaPcMaterial {
    const uint8_t *pixels;unsigned width,height,color,transparent,actor,sky,decals; /* transparent: 1 clamp, 2 repeat */
    unsigned depth_test; /* 1: masked-map depth, 2: coplanar shirt priority. */
    unsigned shadow; /* Texels are multiply strength 0..3, not palette indices. */
    double height_z;
    /* Original wall mip assets; coordinates remain in base-image texels. */
    const uint8_t *mip_pixels[2];
    unsigned mip_width[2],mip_height[2];
    unsigned fade; /* Ordered sprite coverage;0 opaque,255 hidden. */
} SsaPcMaterial;
typedef struct SsaPcSample {float u,v,z,code;} SsaPcSample;
typedef struct SsaPcCompactSample {float z,code;} SsaPcCompactSample;
/* Optional device effects retain the native fixed-point span and double wall
 * plane; these are detached presentation values, never gameplay objects. */
typedef struct SsaPcGodray {
    unsigned x,y,count,upward;int bottom,top;
    int64_t q,vq,uq,dq,dvq,duq;
    double numerator,denominator,step;
} SsaPcGodray;
typedef struct SsaPcReflectionPlane {unsigned key,first,last;} SsaPcReflectionPlane;
/* A row job may only write its assigned rows. Dispatch is synchronous: all
 * callbacks finish before returning, with borrowed inputs still alive. */
typedef void (*SsaPcRows)(void *,unsigned first,unsigned end);
typedef struct SsaPcHardware {
    void *context;
    /* Only [first,end) rows are consumed; preserve full viewport projection. */
    int (*begin)(void *,struct SsaPcRenderer *,const uint32_t palette[256],double focal,unsigned first,unsigned end);
    int (*triangle)(void *,const SsaPcVertex vertices[3],const SsaPcMaterial *);
    /* Samples retain full-width indexing, valid only in begin's row interval,
     * and remain borrowed until the next begin/end on this backend. Shadow
     * coverage is accumulated in pixels bits24..31 without changing RGB,
     * depth or samples; the scene resolves it after decals/reflections. */
    int (*end)(void *,struct SsaPcRenderer *,const SsaPcSample **);
    /* Optional GPU scene effects, before fixed-screen effects and HUD. */
    int (*postprocess)(void *,struct SsaPcRenderer *,double focal);
    void (*rows)(void *,unsigned first,unsigned end,SsaPcRows,void *);
    /* Optional exact-palette surface shading; called after begin. Samples with
     * bit16 set have already been shaded; bit17 requests reflection coverage. */
    int (*surfaces)(void *,const struct SsaSurfaceDecals *,const struct SsaWaterRender *);
    /* Optional reflected-view finish and RGB composition. 0 leaves the active
     * pass untouched for end()/CPU fallback; 1 finishes it and updates statistics
     * plus matching output rows. Reflection pixels/depth remain GPU-private:
     * the scene must not read that scratch after success. -1 is failure.
     * No indexed output, resampling or CPU overlays may follow this shortcut. */
    int (*reflection)(void *,struct SsaPcRenderer *,const struct SsaWaterRender *,
        uint32_t *output,unsigned key,unsigned shadows,unsigned decals);
    /* Scope optional retained main-view color around reflection passes. NULL
     * releases the borrowed source; standalone reflect() never assumes it. */
    void (*reflection_source)(void *,struct SsaPcRenderer *);
    /* Optional finish with depth/code only, when UVs are unnecessary or all
     * surfaces were shaded on-device. 0 preserves the active pass for end().
     * Returned rows use full-width indexing and the same borrowing lifetime. */
    int (*end_compact)(void *,struct SsaPcRenderer *,unsigned no_cpu_surfaces,const SsaPcCompactSample **);
    /* Optional flat backdrop after begin: exact CPU-selected column/row axes
     * and 180 borrowed indexed rows of 640 pixels. 1 replaces the initial RGB
     * upload, 0 requests the ordinary CPU fill, -1 fails the frame. */
    int (*background)(void *,struct SsaPcRenderer *,const uint32_t *columns,
        const uint32_t *rows,const uint8_t *const art[180]);
    /* Optional RGB-only finish when no later CPU stage consumes depth or
     * reflection coverage. Surface fallback may return 0 without ending. */
    int (*end_color)(void *,struct SsaPcRenderer *,unsigned no_cpu_surfaces);
    /* Optional deferred GPU-only scene. Accepted only with no later CPU scene
     * consumers. Queue clipped overlay rectangles in painter order, then finish.
     * mode 0 overwrites, 1 darkens, 2..257 blends with alpha mode-2, 258 applies
     * green tint: color1 selects NETRICSA (including scoreboards), color0 legacy. */
    int (*defer)(void *,struct SsaPcRenderer *,unsigned no_cpu_surfaces);
    int (*overlay_rect)(void *,struct SsaPcRenderer *,unsigned,unsigned,unsigned,unsigned,uint32_t,unsigned);
    int (*finish)(void *,struct SsaPcRenderer *);
    /* Materialize the completed GPU frame for screenshots/CPU overlays. */
    int (*readback)(void *,struct SsaPcRenderer *);
    /* All-or-nothing capability check before opting into device-only effects. */
    int (*effects_supported)(void *,const struct SsaPcRenderer *);
    int (*godray)(void *,struct SsaPcRenderer *,const SsaPcGodray *,const uint16_t *,const uint8_t *);
    /* Preserve main RGB/samples on-device and return only visible plane bounds.
     * camera = eye Z, pitch cosine, pitch sine, focal distance. Planes remain
     * borrowed until resume; no main/reflection CPU pixels may be consumed. */
    int (*water_store)(void *,struct SsaPcRenderer *,const struct SsaWaterRender *,const double camera[4],const SsaPcReflectionPlane **,unsigned *);
    int (*water_reflect)(void *,struct SsaPcRenderer *,unsigned key);
    int (*effects_resume)(void *,struct SsaPcRenderer *);
} SsaPcHardware;
#endif
