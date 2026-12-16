// Exercise 2.3: RedMulE job queue.
//
// Two independent fp16 GEMMs, Y1 = X @ W1 and Y2 = X @ W2 (all S x S), on RedMulE:
//   a) back to back: start job 1, wait for it, then start job 2 and wait for it
//   b) queued:       start job 1 and job 2, then wait for both
// RedMulE holds up to 2 jobs: while it computes job 1, job 2 is already programmed and waiting,
// so it starts as soon as job 1 ends.
//
// Check: both results must equal an integer GEMM computed by the CV32.
//
// Run:  make -C magia-sdk run tiles=1 test=test_ex2_3_redmule_queue platform=gvsoc

#include "engines.h"

#define MAX_S 64

// L1 layout (fp16 matrices)
#define X  (L1 + 0x100)
#define W1 (X + MAX_S * MAX_S * 2)
#define W2 (W1 + MAX_S * MAX_S * 2)
#define Y1 (W2 + MAX_S * MAX_S * 2)
#define Y2 (Y1 + MAX_S * MAX_S * 2)

#define FP16(addr, i) (((volatile uint16_t *)(addr))[i])

static const uint32_t sizes[] = {16, 32, 64};
#define N_SIZES (sizeof(sizes) / sizeof(sizes[0]))

/** a) */
static MEASURED uint32_t back_to_back(uint32_t s)
{
    mg_event_t evt1, evt2;
    uint32_t t0 = perf_get_cycles();
    mg_redmule_matmul(WAIT_MODE, X, W1, Y1, s, s, s, &evt1, NULL);
    mg_redmule_wait(WAIT_MODE, &evt1);
    mg_redmule_matmul(WAIT_MODE, X, W2, Y2, s, s, s, &evt2, NULL);
    mg_redmule_wait(WAIT_MODE, &evt2);
    return perf_get_cycles() - t0;
}

/** b) */
static MEASURED uint32_t queued(uint32_t s)
{
    // ---- STUDENT CODE BEGIN (2.3) ----
    mg_event_t evt1, evt2;
    uint32_t t0 = perf_get_cycles();
    mg_redmule_matmul(WAIT_MODE, X, W1, Y1, s, s, s, &evt1, NULL);
    mg_redmule_matmul(WAIT_MODE, X, W2, Y2, s, s, s, &evt2, NULL);
    mg_redmule_wait(WAIT_MODE, &evt1);
    mg_redmule_wait(WAIT_MODE, &evt2);
    return perf_get_cycles() - t0;
    // ---- STUDENT CODE END ----
}

static int8_t xi[MAX_S * MAX_S], w1i[MAX_S * MAX_S], w2i[MAX_S * MAX_S]; // integer copies, in L2

/** Number of elements of Y1 and Y2 (s x s) that differ from the integer GEMMs. */
static uint32_t check(uint32_t s)
{
    uint32_t errors = 0;
    for (uint32_t i = 0; i < s; i++) {
        for (uint32_t j = 0; j < s; j++) {
            int32_t acc1 = 0, acc2 = 0;
            for (uint32_t l = 0; l < s; l++) {
                acc1 += xi[i * s + l] * w1i[l * s + j];
                acc2 += xi[i * s + l] * w2i[l * s + j];
            }
            errors += FP16(Y1, i * s + j) != fp16_of_int(acc1);
            errors += FP16(Y2, i * s + j) != fp16_of_int(acc2);
        }
    }
    return errors;
}

int main(void)
{
    engines_init();
    uint32_t errors = 0;

    uint32_t c[N_SIZES][2];
    for (uint32_t i = 0; i < N_SIZES; i++) {
        uint32_t s = sizes[i];
        // Inputs: integers in [-2, 2], laid out as s x s matrices
        for (uint32_t e = 0; e < s * s; e++) {
            xi[e]       = (int8_t)((e * 7) % 5) - 2;
            w1i[e]      = (int8_t)((e * 3 + 1) % 5) - 2;
            w2i[e]      = (int8_t)((e * 11 + 2) % 5) - 2;
            FP16(X, e)  = fp16_of_int(xi[e]);
            FP16(W1, e) = fp16_of_int(w1i[e]);
            FP16(W2, e) = fp16_of_int(w2i[e]);
        }
        c[i][0] = MIN_CYCLES(back_to_back(s));
        errors += check(s);
        for (uint32_t e = 0; e < s * s; e++)
            FP16(Y1, e) = FP16(Y2, e) = 0; // so that the check of b) does not see the results of a)
        c[i][1] = MIN_CYCLES(queued(s));
        errors += check(s);
    }

    printf("Ex 2.3 two RedMulE GEMMs (S x S x S each):\n");
    printf("     S   back to back      queued   saved\n");
    for (uint32_t i = 0; i < N_SIZES; i++)
        printf("  %4d     %10d  %10d  %6d\n", sizes[i], c[i][0], c[i][1], c[i][0] - c[i][1]);
    printf("Number of errors: %d\n", errors);
    return errors;
}
