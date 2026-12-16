// Exercise 2: fp32 kernels shared by the CV32 and the PULP cluster cores. You do not need to change
// this file.
//
// The two kinds of core are the same CV32E40P, with an FPU that works on the integer registers
// (Zfinx), so the same code runs on both. Each function works on a range of the output, so that
// several cores can share one call by taking different ranges.

#ifndef KERNELS_FP32_H
#define KERNELS_FP32_H

#include <stdint.h>

/** Rows [r0, r1) of C[m x k] = A[m x n] @ B[n x k], row-major. */
static inline void gemm_fp32_rows(const float *a, const float *b, float *c, uint32_t r0,
                                  uint32_t r1, uint32_t n, uint32_t k)
{
    for (uint32_t i = r0; i < r1; i++) {
        for (uint32_t j = 0; j < k; j++) {
            float acc = 0.0f;
            for (uint32_t l = 0; l < n; l++)
                acc += a[i * n + l] * b[l * k + j];
            c[i * k + j] = acc;
        }
    }
}

/** Elements [i0, i1) of out = relu(in) = max(in, 0). */
static inline void relu_fp32_range(const float *in, float *out, uint32_t i0, uint32_t i1)
{
    for (uint32_t i = i0; i < i1; i++)
        out[i] = in[i] > 0.0f ? in[i] : 0.0f;
}

#endif
