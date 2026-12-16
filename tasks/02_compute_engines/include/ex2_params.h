// Exercise 2: parameter blocks passed from the CV32 to the PULP cluster. You do not need to change
// this file.
//
// The CV32 writes a parameter block into L1 and passes its address to the task, which reads it
// back (pulp_run_task_with_params()).

#ifndef EX2_PARAMS_H
#define EX2_PARAMS_H

#include <stdint.h>

/** C[m x k] = A[m x n] @ B[n x k], fp32, row-major, all in L1. */
typedef struct {
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t m;
    uint32_t n;
    uint32_t k;
} gemm_params_t;

/** out[i] = relu(in[i]) for i < len, fp32, in L1. */
typedef struct {
    uint32_t in;
    uint32_t out;
    uint32_t len;
} act_params_t;

#endif
