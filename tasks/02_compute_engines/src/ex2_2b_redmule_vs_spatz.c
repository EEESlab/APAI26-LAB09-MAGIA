// Exercise 2.2b: RedMulE vs. Spatz, fp16 GEMM.
//
//   Y[S x S] = X[S x S] @ W[S x S] for S = 16, 32, 64, 128
//
// RedMulE computes it as one job (mg_redmule_matmul). Spatz runs the fp16 GEMM of the SDK
// (tests/spatz_on_magia/onnx_gemm, ONNX semantics Y = alpha A @ B + beta C, here with alpha = 1
// and beta = 0). Each time includes starting the job or task and waiting for it (2.1).
//
// Check: X and W hold small integers, so the products are exact in fp16 and both results must
// equal an integer GEMM computed by the CV32.
//
// Run:  make -C magia-sdk run tiles=1 test=test_ex2_2b_redmule_vs_spatz platform=gvsoc

#include "engines.h"
#include "onnx_gemm_params.h"
#include "ex2_spatz_task_bin.h"

#define MAX_S 128

// L1 layout (fp16 matrices)
#define PARAMS  (L1)
#define ALPHA   (L1 + 0x80)
#define BETA    (L1 + 0x84)
#define X       (L1 + 0x100)
#define W       (X + MAX_S * MAX_S * 2)
#define Y_RM    (W + MAX_S * MAX_S * 2)
#define Y_SP    (Y_RM + MAX_S * MAX_S * 2)

#define FP16(addr, i) (((volatile uint16_t *)(addr))[i])

static const uint32_t sizes[] = {16, 32, 64, 128};
#define N_SIZES (sizeof(sizes) / sizeof(sizes[0]))

/** Y_RM = X @ W on RedMulE, all s x s; return the cycles. */
static MEASURED uint32_t gemm_on_redmule(uint32_t s)
{
    // ---- STUDENT CODE BEGIN (2.2b) ----
    mg_event_t evt;
    uint32_t t0 = perf_get_cycles();
    mg_redmule_matmul(WAIT_MODE, X, W, Y_RM, s, s, s, &evt, NULL);
    mg_redmule_wait(WAIT_MODE, &evt);
    return perf_get_cycles() - t0;
    // ---- STUDENT CODE END ----
}

/** Y_SP = X @ W on Spatz, all s x s; return the cycles. */
static MEASURED uint32_t gemm_on_spatz(uint32_t s)
{
    volatile onnx_gemm_params_t *p = (volatile onnx_gemm_params_t *)PARAMS;
    uint32_t t0                    = perf_get_cycles();
    p->addr_alpha                  = ALPHA;
    p->addr_beta                   = BETA;
    p->addr_A                      = X;
    p->addr_B                      = W;
    p->addr_C                      = Y_SP; // not read, since beta = 0
    p->addr_Y                      = Y_SP;
    p->transA                      = false;
    p->transB                      = false;
    p->M                           = s;
    p->N                           = s;
    p->K                           = s;
    spatz_run_task_with_params(ONNX_GEMM_TASK, PARAMS);
    eu_spatz_wait(WAIT_MODE);
    return perf_get_cycles() - t0;
}

/** Number of elements of the two s x s results that differ from the integer GEMM. */
static uint32_t check(uint32_t s, const int8_t *xi, const int8_t *wi)
{
    uint32_t errors = 0;
    for (uint32_t i = 0; i < s; i++) {
        for (uint32_t j = 0; j < s; j++) {
            int32_t acc = 0;
            for (uint32_t l = 0; l < s; l++)
                acc += xi[i * s + l] * wi[l * s + j];
            uint16_t gold = fp16_of_int(acc);
            errors += FP16(Y_RM, i * s + j) != gold;
            errors += FP16(Y_SP, i * s + j) != gold;
        }
    }
    return errors;
}

static int8_t xi[MAX_S * MAX_S], wi[MAX_S * MAX_S]; // integer copies of X and W, in L2

int main(void)
{
    engines_init();
    spatz_boot(SPATZ_BINARY_START);
    uint32_t errors = 0;

    FP16(ALPHA, 0) = fp16_of_int(1);
    FP16(BETA, 0)  = fp16_of_int(0);

    uint32_t c[N_SIZES][2];
    for (uint32_t i = 0; i < N_SIZES; i++) {
        uint32_t s = sizes[i];
        // Inputs: integers in [-2, 2], laid out as s x s matrices
        for (uint32_t e = 0; e < s * s; e++) {
            xi[e] = (int8_t)((e * 7) % 5) - 2;
            wi[e] = (int8_t)((e * 3 + 1) % 5) - 2;
            FP16(X, e) = fp16_of_int(xi[e]);
            FP16(W, e) = fp16_of_int(wi[e]);
        }
        c[i][0] = MIN_CYCLES(gemm_on_redmule(s));
        c[i][1] = MIN_CYCLES(gemm_on_spatz(s));
        errors += check(s, xi, wi);
    }

    printf("Ex 2.2b GEMM fp16 (S x S x S):\n");
    printf("     S  RedMulE cyc  MAC/cyc   Spatz cyc  MAC/cyc   RedMulE speedup\n");
    for (uint32_t i = 0; i < N_SIZES; i++) {
        uint32_t s = sizes[i], macs = s * s * s;
        printf("  %4d   %10d   ", s, c[i][0]);
        print_mpc(macs, c[i][0]);
        printf("  %10d   ", c[i][1]);
        print_mpc(macs, c[i][1]);
        printf("     ");
        print_x100(100 * c[i][1] / c[i][0]);
        printf("\n");
    }
    printf("Number of errors: %d\n", errors);
    return errors;
}
