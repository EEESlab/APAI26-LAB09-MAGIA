// Exercise 2.2a: CV32 vs. the 8 cores of the PULP cluster, fp32.
//
//   GEMM: C[S x S] = A[S x S] @ B[S x S] for S = 16, 32, 64
//   ReLU: out = max(in, 0) on N = 256, 1024, 4096 elements
//
// The CV32 runs the kernels of kernels_fp32.h itself, then starts the same kernels on the PULP
// cluster (gemm_pulp_task, relu_pulp_task), where each of the 8 cores computes a share of the
// output. Each PULP time includes starting the task and waiting for it (2.1).
//
// Checks: A and B hold small integers, so the GEMM is exact in fp32 and both results must equal
// an integer GEMM; both ReLU results must equal max(in, 0).
//
// Run:  make -C magia-sdk run tiles=1 test=test_ex2_2a_cv32_vs_pulp platform=gvsoc

#include "engines.h"
#include "ex2_params.h"
#include "kernels_fp32.h"
#include "ex2_pulp_task_bin.h"

#define MAX_S 64
#define MAX_N 4096

// L1 layout
#define PARAMS  (L1)
#define A       ((float *)(L1 + 0x100))
#define B       (A + MAX_S * MAX_S)
#define C_CV32  (B + MAX_S * MAX_S)
#define C_PULP  (C_CV32 + MAX_S * MAX_S)
#define IN      (C_PULP + MAX_S * MAX_S)
#define OUT_CV  (IN + MAX_N)
#define OUT_PU  (OUT_CV + MAX_N)

static const uint32_t gemm_sizes[] = {16, 32, 64};
static const uint32_t relu_lens[]  = {256, 1024, 4096};

static MEASURED uint32_t cv32_gemm(uint32_t s)
{
    uint32_t t0 = perf_get_cycles();
    gemm_fp32_rows(A, B, C_CV32, 0, s, s, s);
    return perf_get_cycles() - t0;
}

static MEASURED uint32_t pulp_gemm(uint32_t s)
{
    volatile gemm_params_t *p = (volatile gemm_params_t *)PARAMS;
    uint32_t t0               = perf_get_cycles();
    p->a                      = (uint32_t)A;
    p->b                      = (uint32_t)B;
    p->c                      = (uint32_t)C_PULP;
    p->m = p->n = p->k = s;
    pulp_run_task_with_params(GEMM_PULP_TASK, PARAMS);
    eu_pulp_wait(WAIT_MODE);
    return perf_get_cycles() - t0;
}

static MEASURED uint32_t cv32_relu(uint32_t n)
{
    uint32_t t0 = perf_get_cycles();
    relu_fp32_range(IN, OUT_CV, 0, n);
    return perf_get_cycles() - t0;
}

static MEASURED uint32_t pulp_relu(uint32_t n)
{
    volatile act_params_t *p = (volatile act_params_t *)PARAMS;
    uint32_t t0              = perf_get_cycles();
    p->in                    = (uint32_t)IN;
    p->out                   = (uint32_t)OUT_PU;
    p->len                   = n;
    pulp_run_task_with_params(RELU_PULP_TASK, PARAMS);
    eu_pulp_wait(WAIT_MODE);
    return perf_get_cycles() - t0;
}

/** Number of elements of the s x s GEMM results that differ from the integer GEMM. */
static uint32_t check_gemm(uint32_t s)
{
    uint32_t errors = 0;
    for (uint32_t i = 0; i < s; i++) {
        for (uint32_t j = 0; j < s; j++) {
            int32_t acc = 0;
            for (uint32_t l = 0; l < s; l++)
                acc += (int32_t)A[i * s + l] * (int32_t)B[l * s + j];
            errors += C_CV32[i * s + j] != (float)acc;
            errors += C_PULP[i * s + j] != (float)acc;
        }
    }
    return errors;
}

/** Number of elements of the two ReLU results that differ from max(in, 0). */
static uint32_t check_relu(uint32_t n)
{
    uint32_t errors = 0;
    for (uint32_t i = 0; i < n; i++) {
        float gold = IN[i] > 0.0f ? IN[i] : 0.0f;
        errors += OUT_CV[i] != gold;
        errors += OUT_PU[i] != gold;
    }
    return errors;
}

int main(void)
{
    engines_init();
    pulp_boot(PULP_BINARY_START);
    uint32_t errors = 0;

    // Inputs: GEMM operands are integers in [-2, 2]; ReLU inputs span [-4, 4)
    for (uint32_t i = 0; i < MAX_S * MAX_S; i++) {
        A[i] = (float)((int32_t)((i * 7) % 5) - 2);
        B[i] = (float)((int32_t)((i * 3 + 1) % 5) - 2);
    }
    for (uint32_t i = 0; i < MAX_N; i++)
        IN[i] = -4.0f + 8.0f * (float)i / (float)MAX_N;

    uint32_t g[3][2], a[3][2];
    for (int i = 0; i < 3; i++) {
        g[i][0] = MIN_CYCLES(cv32_gemm(gemm_sizes[i]));
        g[i][1] = MIN_CYCLES(pulp_gemm(gemm_sizes[i]));
        errors += check_gemm(gemm_sizes[i]);
    }
    for (int i = 0; i < 3; i++) {
        a[i][0] = MIN_CYCLES(cv32_relu(relu_lens[i]));
        a[i][1] = MIN_CYCLES(pulp_relu(relu_lens[i]));
        errors += check_relu(relu_lens[i]);
    }

    printf("Ex 2.2a GEMM fp32 (S x S x S):\n");
    printf("     S    CV32 cyc  MAC/cyc    PULP cyc  MAC/cyc   speedup\n");
    for (int i = 0; i < 3; i++) {
        uint32_t s = gemm_sizes[i], macs = s * s * s;
        printf("  %4d  %10d    ", s, g[i][0]);
        print_mpc(macs, g[i][0]);
        printf("  %10d    ", g[i][1]);
        print_mpc(macs, g[i][1]);
        printf("     ");
        print_x100(100 * g[i][0] / g[i][1]);
        printf("\n");
    }
    printf("Ex 2.2a ReLU fp32:\n");
    printf("     N    CV32 cyc  cyc/elem    PULP cyc  cyc/elem   speedup\n");
    for (int i = 0; i < 3; i++) {
        uint32_t n = relu_lens[i];
        printf("  %4d  %10d    ", n, a[i][0]);
        print_x100(100 * a[i][0] / n);
        printf("  %10d    ", a[i][1]);
        print_x100(100 * a[i][1] / n);
        printf("     ");
        print_x100(100 * a[i][0] / a[i][1]);
        printf("\n");
    }
    printf("Number of errors: %d\n", errors);
    return errors;
}
