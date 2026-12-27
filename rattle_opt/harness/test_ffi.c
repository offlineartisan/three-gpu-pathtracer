/* SPDX-License-Identifier: MIT */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../include/three_gpu_pathtracer_rattle.h"

static uint32_t f32_bits(float v) {
    uint32_t b;
    memcpy(&b, &v, sizeof(b));
    return b;
}

static uint32_t rng_state = 12345u;
static uint32_t next_u32(void) {
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static void build_lut(float *lut, size_t radius, double sigma) {
    size_t lw = 2 * radius + 1;
    double sigma2 = sigma * sigma;
    for (int x = -(int)radius; x <= (int)radius; x++) {
        for (int y = -(int)radius; y <= (int)radius; y++) {
            size_t idx = (size_t)((int)radius + y) * lw + (size_t)((int)radius + x);
            double dist2 = (double)(x * x + y * y);
            lut[idx] = (float)exp(-dist2 / (2.0 * sigma2));
        }
    }
}

int main(void) {
    /* 1. Verify torus_wrap_mod including radius >= size negative coords */
    const int32_t coords[] = {-100, -17, -7, -6, -1, 0, 1, 5, 6, 7, 13, 100};
    const size_t sizes[] = {1, 4, 6, 7, 16, 64};
    for (size_t si = 0; si < sizeof(sizes) / sizeof(sizes[0]); si++) {
        size_t sz = sizes[si];
        for (size_t ci = 0; ci < sizeof(coords) / sizeof(coords[0]); ci++) {
            int32_t c = coords[ci];
            int32_t exp_w = ((c % (int32_t)sz) + (int32_t)sz) % (int32_t)sz;
            size_t got = rattle_torus_wrap_mod(c, sz);
            if (got != (size_t)exp_w) {
                fprintf(stderr, "FAIL wrap(%d, %zu): got %zu expected %d\n", c, sz, got, exp_w);
                return 1;
            }
        }
    }

    /* 2. Bit-exact (0 ULP) parity between rattle_update_score_base and rattle_update_score_opt,
     *    plus find_void_base vs find_void_opt across sizes 15, 16, 17, 32, 64, 128. */
    const size_t test_sizes[] = {15, 16, 17, 32, 64, 128};
    const double sigma = 1.5;
    const size_t radius = (size_t)(sqrt(10.0 * 2.0 * sigma * sigma) + 1.0); /* 7 */
    const size_t lw = 2 * radius + 1; /* 15 */
    float *lut = (float *)malloc(lw * lw * sizeof(float));
    build_lut(lut, radius, sigma);

    for (size_t ti = 0; ti < sizeof(test_sizes) / sizeof(test_sizes[0]); ti++) {
        size_t sz = test_sizes[ti];
        size_t n = sz * sz;
        float *sb = (float *)calloc(n, sizeof(float));
        float *so = (float *)calloc(n, sizeof(float));
        uint8_t *pat = (uint8_t *)calloc(n, sizeof(uint8_t));
        float *rms = (float *)calloc(sz, sizeof(float));
        int32_t *rmi = (int32_t *)calloc(sz, sizeof(int32_t));
        uint8_t *rd = (uint8_t *)calloc(sz, sizeof(uint8_t));

        for (size_t k = 0; k < 200; k++) {
            size_t x = next_u32() % sz;
            size_t y = next_u32() % sz;
            float mult = (k & 1) ? 1.0f : -1.0f;
            rattle_update_score_base(sb, n, lut, lw * lw, sz, radius, x, y, mult);
            rattle_update_score_opt(so, n, lut, lw * lw, sz, radius, x, y, mult);
            pat[y * sz + x] = (k & 1) ? 1 : 0;
        }
        for (size_t i = 0; i < n; i++) {
            if (f32_bits(sb[i]) != f32_bits(so[i])) {
                fprintf(stderr, "FAIL bit parity size=%zu idx=%zu: base=0x%08x opt=0x%08x\n",
                        sz, i, f32_bits(sb[i]), f32_bits(so[i]));
                return 1;
            }
        }
        int32_t vb = rattle_find_void_base(sb, n, pat, n, sz);
        int32_t vo = rattle_find_void_opt(so, n, pat, n, rms, sz, rmi, sz, rd, sz, sz);
        if (vb != vo) {
            fprintf(stderr, "FAIL find_void size=%zu: base=%d opt=%d\n", sz, vb, vo);
            return 1;
        }

        free(sb); free(so); free(pat); free(rms); free(rmi); free(rd);
    }

    /* 3. Cross-check FFI benchmark: rattle_update_score_base vs rattle_update_score_opt on 64x64 */
    {
        const size_t sz = 64, n = sz * sz;
        float *sb = (float *)calloc(n, sizeof(float));
        float *so = (float *)calloc(n, sizeof(float));
        /* warmup */
        for (size_t i = 0; i < 4096; i++) {
            rattle_update_score_base(sb, n, lut, lw * lw, sz, radius, i & 63, i >> 6, (i & 1) ? 1.0f : -1.0f);
            rattle_update_score_opt(so, n, lut, lw * lw, sz, radius, i & 63, i >> 6, (i & 1) ? 1.0f : -1.0f);
        }
        double tb = 0.0, to = 0.0;
        const int rounds = 20;
        for (int r = 0; r < rounds; r++) {
            double a = now_ms();
            for (size_t i = 0; i < 4096; i++) {
                rattle_update_score_base(sb, n, lut, lw * lw, sz, radius, i & 63, i >> 6, (i & 1) ? 1.0f : -1.0f);
            }
            tb += now_ms() - a;

            a = now_ms();
            for (size_t i = 0; i < 4096; i++) {
                rattle_update_score_opt(so, n, lut, lw * lw, sz, radius, i & 63, i >> 6, (i & 1) ? 1.0f : -1.0f);
            }
            to += now_ms() - a;
        }
        /* Final bit-parity check after 21*4096 updates */
        for (size_t i = 0; i < n; i++) {
            if (f32_bits(sb[i]) != f32_bits(so[i])) {
                fprintf(stderr, "FAIL post-bench parity idx=%zu\n", i);
                return 1;
            }
        }
        printf("FFI_PARITY_OK: 0 differing bits across all sizes + 86016 updates\n");
        printf("FFI_BENCH_64x64_x4096 (avg of %d): rattle_base=%.3f ms | rattle_opt=%.3f ms (%.2fx)\n",
               rounds, tb / rounds, to / rounds, tb / to);
        free(sb); free(so);
    }

    free(lut);
    return 0;
}
