/* SPDX-License-Identifier: MIT */
#ifndef THREE_GPU_PATHTRACER_RATTLE_H
#define THREE_GPU_PATHTRACER_RATTLE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Exact Euclidean modular wrap into [0, size) for 1 <= size <= 4096 and -32768 <= coord <= 32767. */
size_t rattle_torus_wrap_mod(int32_t coord, size_t size);

/* Proved column-major baseline toroidal 2D Gaussian splat (Regime B, 0 ULP).
 * Preconditions checked inside bridge: 1 <= size <= 4096, 2*radius + 1 <= size, x < size, y < size,
 * score_len >= size*size, lut_len >= (2*radius+1)^2. */
void rattle_update_score_base(
    float *score_ptr, size_t score_len,
    const float *lut_ptr, size_t lut_len,
    size_t size, size_t radius, size_t x, size_t y, float mult);

/* Proved row-major + 2-segment X-split + AVX2 f32x8 optimized toroidal splat (Regime B, 0 ULP). */
void rattle_update_score_opt(
    float *score_ptr, size_t score_len,
    const float *lut_ptr, size_t lut_len,
    size_t size, size_t radius, size_t x, size_t y, float mult);

/* Proved flat 0..size*size leftmost-minimum void search (Regime B). */
int32_t rattle_find_void_base(
    const float *score_ptr, size_t score_len,
    const uint8_t *pattern_ptr, size_t pattern_len,
    size_t size);

/* Proved cached per-row leftmost-minimum void search (cold + warm pass, Regime B). */
int32_t rattle_find_void_opt(
    const float *score_ptr, size_t score_len,
    const uint8_t *pattern_ptr, size_t pattern_len,
    float *row_min_score_ptr, size_t row_min_score_len,
    int32_t *row_min_idx_ptr, size_t row_min_idx_len,
    uint8_t *row_dirty_ptr, size_t row_dirty_len,
    size_t size);

#ifdef __cplusplus
}
#endif

#endif /* THREE_GPU_PATHTRACER_RATTLE_H */
