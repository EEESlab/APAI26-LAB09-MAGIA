// Exercise 3.1: waiting for an engine.
//
//   a) an iDMA transfer of 4 KiB (L2 -> L1) and b) a RedMulE job of 32 x 32 x 32, each waited for
//      with WFE (the core sleeps until the event unit wakes it up) and with POLLING (the core keeps
//      reading the event unit until the event is there)
//   c) four 4 KiB iDMA transfers started back to back, each with an event whose callback records
//      the cycle at which it runs; the core then waits for them in order (0, 1, 2, 3) and in
//      reverse order (3, 2, 1, 0)
//
// Run:  make -C magia-sdk run tiles=1 test=test_ex3_1_wait_modes platform=gvsoc

#include "sync_common.h"

#define LEN    4096
#define S      32
#define N_XFER 4

static uint8_t l2_src[N_XFER][LEN] __attribute__((aligned(64)));

// L1 layout
#define DST (L1)                // N_XFER x LEN bytes
#define X   (L1 + N_XFER * LEN) // RedMulE operands, S x S fp16 each
#define W   (X + S * S * 2)
#define Y   (W + S * S * 2)

/** a) */
static MEASURED uint32_t idma_wait_in(eu_wait_mode_t mode)
{
    mg_event_t evt;
    uint32_t t0 = perf_get_cycles();
    mg_idma_memcpy_1d(mode, L2_TO_L1, (uint32_t)l2_src[0], DST, LEN, &evt, NULL);
    // ---- STUDENT CODE BEGIN (3.1a) ----
    // Wait for the transfer, in the given mode
    /* YOUR CODE HERE */
    // ---- STUDENT CODE END ----
    return perf_get_cycles() - t0;
}

/** b) */
static MEASURED uint32_t redmule_wait_in(eu_wait_mode_t mode)
{
    mg_event_t evt;
    uint32_t t0 = perf_get_cycles();
    mg_redmule_matmul(mode, X, W, Y, S, S, S, &evt, NULL);
    // ---- STUDENT CODE BEGIN (3.1b) ----
    // Wait for the job, in the given mode
    /* YOUR CODE HERE */
    // ---- STUDENT CODE END ----
    return perf_get_cycles() - t0;
}

/** c) */
static uint32_t t_start;       // cycle at which the transfers were started
static uint32_t stamp[N_XFER]; // cycle (from t_start) at which the callback of each one ran
static uint32_t n_done;        // number of callbacks run so far

/** Callback of the transfers of c): record when it runs. */
static void on_done(mg_event_t *evt)
{
    // ---- STUDENT CODE BEGIN (3.1c callback) ----
    // Record in stamp[] the cycle, counted from t_start, and update n_done
    /* YOUR CODE HERE */
    // ---- STUDENT CODE END ----
}

/** c): start the N_XFER transfers, then wait for them in order or in reverse order. */
static MEASURED uint32_t callbacks(int reverse)
{
    mg_event_t evt[N_XFER];
    n_done  = 0;
    t_start = perf_get_cycles();
    for (int i = 0; i < N_XFER; i++)
        mg_idma_memcpy_1d(WFE, L2_TO_L1, (uint32_t)l2_src[i], DST + i * LEN, LEN, &evt[i], on_done);
    // ---- STUDENT CODE BEGIN (3.1c waits) ----
    // Wait for all the transfers, in order or (if reverse is set) in reverse order
    /* YOUR CODE HERE */
    // ---- STUDENT CODE END ----
    return perf_get_cycles() - t_start;
}

int main(void)
{
    sync_init();
    uint32_t errors = 0;

    for (int i = 0; i < N_XFER; i++)
        for (int j = 0; j < LEN; j++)
            l2_src[i][j] = (uint8_t)(i * 37 + j);

    uint32_t c[2][2];
    c[0][0] = MIN_CYCLES(idma_wait_in(WFE));
    c[0][1] = MIN_CYCLES(idma_wait_in(POLLING));
    c[1][0] = MIN_CYCLES(redmule_wait_in(WFE));
    c[1][1] = MIN_CYCLES(redmule_wait_in(POLLING));

    printf("Ex 3.1 a, b: cycles from start to the end of the wait\n");
    printf("                          WFE   POLLING\n");
    printf("  a) iDMA 4 KiB       %7d   %7d\n", c[0][0], c[0][1]);
    printf("  b) RedMulE %dx%dx%d %7d   %7d\n", S, S, S, c[1][0], c[1][1]);

    printf("Ex 3.1 c: 4 transfers of 4 KiB, cycle at which each callback ran\n");
    for (int reverse = 0; reverse < 2; reverse++) {
        uint32_t total = MIN_CYCLES(callbacks(reverse));
        printf("  waiting %s:", reverse ? "in reverse order" : "in order        ");
        for (int i = 0; i < N_XFER; i++)
            printf(" %5d", stamp[i]);
        printf("   (total %d)\n", total);
        errors += n_done != N_XFER;
    }

    // Check the data of the last run of c)
    for (int i = 0; i < N_XFER; i++)
        for (int j = 0; j < LEN; j++)
            errors += ((volatile uint8_t *)DST)[i * LEN + j] != (uint8_t)(i * 37 + j);

    printf("Number of errors: %d\n", errors);
    return errors;
}
