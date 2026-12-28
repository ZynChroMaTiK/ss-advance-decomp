#ifndef SSA_PREVIEW_DIGEST_H
#define SSA_PREVIEW_DIGEST_H
#include <stddef.h>
#include <stdint.h>
uint32_t ssa_preview_crc32(const uint8_t *,size_t);
void ssa_preview_sha256(const uint8_t *,size_t,uint8_t [32]);
#endif
