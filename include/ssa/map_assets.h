#ifndef SSA_MAP_ASSETS_H
#define SSA_MAP_ASSETS_H
#include <stddef.h>
#include <stdint.h>

/* Host-owned decoded map. All offsets remain relative to data; no GBA pointers.
 * Initialize to zero before loading and free before reusing a populated object.
 * Texture bindings, BSP parent links and entity allocation are not initialized. */
typedef struct SsaMapAssets {
    uint8_t *data;
    size_t size;
    uint16_t thing_count, texture_count, sector_count, node_count, leaf_count;
    uint16_t segment_count, side_count, line_count, vertex_count;
    uint16_t masked_portals; /* Full-height blocking masked portal middles. */
    uint16_t sector_tree; /* Admitted sector-tree-v1: hierarchy of sector boundary boxes. */
    uint16_t wide_coordinates; /* wide-coordinates-v1: +/-32000, 256-unit grid. */
    int16_t *sector_bounds; /* Owned per-leaf xmin,ymin,xmax,ymax, installed after admission. */
    uint32_t things, textures, sectors, nodes, leaves, segments, sides, lines;
    uint32_t vertices, reject, blockmap, rom_offset;
    uint32_t *block_offsets; /* Derived sector collision grid, never serialized. */
    uint16_t *block_lines;
} SsaMapAssets;

/* GBA type-0x10 LZ77, with explicit input/output bounds. Output may be partially
 * written on failure. consumed is optional and set only on success. */
int ssa_lz77_decode(const uint8_t *src, size_t src_size, uint8_t *dst,
                    size_t dst_capacity, size_t *consumed);
/* AENP ROM resource table, levels 0..15. ROM identity is the caller's concern.
 * Returns zero on invalid/truncated data or allocation failure. Does not alter
 * out on failure. Successful loading computes original line collision fields. */
int ssa_map_assets_load(SsaMapAssets *out, const uint8_t *rom,
                        size_t rom_size, unsigned level);
void ssa_map_assets_free(SsaMapAssets *map);
/* Copy and validate uncompressed WOD0 before preparing collision fields.
 * No ROM pointer relocation. Additional runtime-profile admission is separate. */
int ssa_map_assets_load_wod(SsaMapAssets *,const void *,size_t);
int ssa_map_assets_sector_bounds(SsaMapAssets *);
/* Wide grids use signed 64-bit differences before division; floor, not truncation. */
static inline int ssa_map_wide_block(int64_t coordinate,int32_t origin) {
    int64_t d=coordinate-origin,unit=INT64_C(256)*65536;
    return (int)(d>=0?d/unit:-((-d+unit-1)/unit));
}
#endif
