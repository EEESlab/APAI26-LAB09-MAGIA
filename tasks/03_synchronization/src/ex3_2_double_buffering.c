// Exercise 3.2: double buffering of iDMA and RedMulE on one tile.
//
// Y[M x K] = X[M x N] @ W[N x K] in fp16. W stays in L1 for the whole kernel; X and Y live in L2
// and go through L1 in blocks of R rows. For every block b:
//   load    X block b   (R x N, L2 -> L1, iDMA)
//   compute Y block b = X block b @ W   (RedMulE)
//   store   Y block b   (R x K, L1 -> L2, iDMA)
//
//   sequential(): one block at a time, waiting for each step before the next (given); it also
//                 records the cycles spent in each step
//   double_buf(): two L1 buffers for X and two for Y, so that the load of block b + 1 and the store
//                 of block b - 1 run while RedMulE computes block b (you write the waits)
//   queued():     like double_buf(), but RedMulE job b + 1 is also queued while job b runs
//                 (exercise 2.3), so that RedMulE does not wait for the core to program it
//
// Run:  make -C magia-sdk run tiles=1 test=test_ex3_2_double_buffering platform=gvsoc

#include "sync_common.h"

#define M     256 // rows of X and Y
#define N     64  // columns of X, rows of W
#define K_MAX 128 // largest number of columns of W and Y
#define R     32  // rows per block
#define NB    (M / R)

static const uint32_t ks[] = {16, 32, 64, 128};
#define N_K (sizeof(ks) / sizeof(ks[0]))

// L2 (fp16 bit patterns)
static uint16_t x_l2[M * N] __attribute__((aligned(64)));
static uint16_t w_l2[N * K_MAX] __attribute__((aligned(64)));
static uint16_t y_l2[M * K_MAX] __attribute__((aligned(64)));
static int8_t xi[M * N]; // the same values as small integers, for the check
static int8_t wi[N * K_MAX];

// L1 layout: W, two X buffers, two Y buffers, and a block of NaNs used to clear Y
#define W_L1        (L1)
#define XB(i)       (W_L1 + N * K_MAX * 2 + (i) * R * N * 2)
#define YB(i)       (XB(2) + (i) * R * K_MAX * 2)
#define NAN_BLK     (YB(2))
#define X_BLK(b)    ((uint32_t)&x_l2[(b) * R * N])
#define Y_BLK(b, k) ((uint32_t)&y_l2[(b) * R * (k)])

// Cycles spent by sequential() in each step, summed over the blocks
static uint32_t t_load, t_compute, t_store;

/** One block at a time: load, compute, store, each waited before the next. */
static MEASURED uint32_t sequential(uint32_t k)
{
    mg_event_t ld, rm, st;
    t_load = t_compute = t_store = 0;
    uint32_t t0                  = perf_get_cycles();
    for (uint32_t b = 0; b < NB; b++) {
        uint32_t t = perf_get_cycles();
        mg_idma_memcpy_1d(WFE, L2_TO_L1, X_BLK(b), XB(0), R * N * 2, &ld, NULL);
        mg_idma_wait(L2_TO_L1, WFE, &ld);
        uint32_t t1 = perf_get_cycles();
        mg_redmule_matmul(WFE, XB(0), W_L1, YB(0), R, N, k, &rm, NULL);
        mg_redmule_wait(WFE, &rm);
        uint32_t t2 = perf_get_cycles();
        mg_idma_memcpy_1d(WFE, L1_TO_L2, Y_BLK(b, k), YB(0), R * k * 2, &st, NULL);
        mg_idma_wait(L1_TO_L2, WFE, &st);
        uint32_t t3 = perf_get_cycles();
        t_load += t1 - t;
        t_compute += t2 - t1;
        t_store += t3 - t2;
    }
    return perf_get_cycles() - t0;
}

/**
 * Two buffers for X (XB(0), XB(1)) and two for Y (YB(0), YB(1)): block b uses XB(b % 2) and
 * YB(b % 2). Before starting each step, wait for whatever must be finished for it to be correct,
 * and for nothing else.
 */
static MEASURED uint32_t double_buf(uint32_t k)
{
    mg_event_t ld[2], st[2], rm;
    uint32_t t0 = perf_get_cycles();
    mg_idma_memcpy_1d(WFE, L2_TO_L1, X_BLK(0), XB(0), R * N * 2, &ld[0], NULL);
    for (uint32_t b = 0; b < NB; b++) {
        uint32_t cur = b % 2, nxt = 1 - cur;

        // ---- STUDENT CODE BEGIN (3.2 before the compute) ----
        mg_idma_wait(L2_TO_L1, WFE, &ld[cur]); // X block b must be in L1
        if (b >= 2)
            mg_idma_wait(L1_TO_L2, WFE, &st[cur]); // YB(cur) holds block b - 2 until it is stored
        // ---- STUDENT CODE END ----

        mg_redmule_matmul(WFE, XB(cur), W_L1, YB(cur), R, N, k, &rm, NULL);

        // Prefetch the next X block into the other buffer while RedMulE runs. Its previous content
        // (block b - 1) was read by the RedMulE job of the previous iteration, already waited for.
        if (b + 1 < NB)
            mg_idma_memcpy_1d(WFE, L2_TO_L1, X_BLK(b + 1), XB(nxt), R * N * 2, &ld[nxt], NULL);

        // ---- STUDENT CODE BEGIN (3.2 before the store) ----
        mg_redmule_wait(WFE, &rm); // Y block b must be complete
        // ---- STUDENT CODE END ----

        mg_idma_memcpy_1d(WFE, L1_TO_L2, Y_BLK(b, k), YB(cur), R * k * 2, &st[cur], NULL);
    }
    // ---- STUDENT CODE BEGIN (3.2 at the end) ----
    mg_idma_wait(L1_TO_L2, WFE, &st[(NB - 2) % 2]); // the last two stores
    mg_idma_wait(L1_TO_L2, WFE, &st[(NB - 1) % 2]);
    // ---- STUDENT CODE END ----
    return perf_get_cycles() - t0;
}

/**
 * Like double_buf(), but RedMulE job b + 1 is queued (exercise 2.3) as soon as its inputs are
 * ready, while job b is still running, so that RedMulE never waits for the core to program it.
 */
static MEASURED uint32_t queued(uint32_t k)
{
    mg_event_t ld[2], st[2], rm[2];
    uint32_t t0 = perf_get_cycles();
    mg_idma_memcpy_1d(WFE, L2_TO_L1, X_BLK(0), XB(0), R * N * 2, &ld[0], NULL);
    mg_idma_memcpy_1d(WFE, L2_TO_L1, X_BLK(1), XB(1), R * N * 2, &ld[1], NULL);
    mg_idma_wait(L2_TO_L1, WFE, &ld[0]);
    mg_redmule_matmul(WFE, XB(0), W_L1, YB(0), R, N, k, &rm[0], NULL);
    for (uint32_t b = 0; b < NB; b++) {
        uint32_t cur = b % 2, nxt = 1 - cur;
        // RedMulE is computing block b from XB(cur) into YB(cur)
        // ---- STUDENT CODE BEGIN (3.2 queued) ----
        if (b + 1 < NB) {
            mg_idma_wait(L2_TO_L1, WFE, &ld[nxt]); // X block b + 1 in XB(nxt)
            if (b >= 1)
                mg_idma_wait(L1_TO_L2, WFE, &st[nxt]); // YB(nxt) free: block b - 1 stored
            mg_redmule_matmul(WFE, XB(nxt), W_L1, YB(nxt), R, N, k, &rm[nxt], NULL);
        }
        mg_redmule_wait(WFE, &rm[cur]); // Y block b complete, XB(cur) no longer read
        mg_idma_memcpy_1d(WFE, L1_TO_L2, Y_BLK(b, k), YB(cur), R * k * 2, &st[cur], NULL);
        if (b + 2 < NB)
            mg_idma_memcpy_1d(WFE, L2_TO_L1, X_BLK(b + 2), XB(cur), R * N * 2, &ld[cur], NULL);
        // ---- STUDENT CODE END ----
    }
    mg_idma_wait(L1_TO_L2, WFE, &st[(NB - 2) % 2]);
    mg_idma_wait(L1_TO_L2, WFE, &st[(NB - 1) % 2]);
    return perf_get_cycles() - t0;
}

/** Errors in a sample of Y (one row and 8 columns per block) against an integer GEMM. */
static uint32_t check(uint32_t k)
{
    uint32_t errors = 0;
    for (uint32_t b = 0; b < NB; b++) {
        uint32_t i = b * R + (b * 5 + 3) % R;
        for (uint32_t j = b % 2; j < k; j += k / 8) {
            int32_t acc = 0;
            for (uint32_t l = 0; l < N; l++)
                acc += xi[i * N + l] * wi[l * k + j];
            errors += ((volatile uint16_t *)y_l2)[i * k + j] != fp16_of_int(acc);
        }
    }
    return errors;
}

/** Fill Y in L2 with NaN, a value that the kernel never produces (with the iDMA, to save time). */
static void clear_y(void)
{
    mg_event_t ev;
    for (uint32_t b = 0; b < M * K_MAX / (R * K_MAX); b++) {
        mg_idma_memcpy_1d(
            WFE, L1_TO_L2, (uint32_t)&y_l2[b * R * K_MAX], NAN_BLK, R * K_MAX * 2, &ev, NULL);
        mg_idma_wait(L1_TO_L2, WFE, &ev);
    }
}

int main(void)
{
    sync_init();
    uint32_t errors = 0;

    for (uint32_t i = 0; i < M * N; i++) {
        xi[i]   = (int8_t)((i * 3 + i / N) % 7) - 3; // -3 .. 3: every result is exact in fp16
        x_l2[i] = fp16_of_int(xi[i]);
    }
    for (uint32_t i = 0; i < R * K_MAX; i++)
        ((volatile uint16_t *)NAN_BLK)[i] = 0x7E00;

    printf(
        "Ex 3.2 Y[%d x K] = X[%d x %d] @ W[%d x K], blocks of %d rows, cycles:\n", M, M, N, N, R);
    printf("                sequential, by step                         double buffer        "
           "queued\n");
    printf("     K      load   compute     store      total       cycles  speedup     cycles  "
           "speedup\n");
    for (uint32_t t = 0; t < N_K; t++) {
        uint32_t k = ks[t];
        // W [N x k] for this K, copied once into L1
        for (uint32_t i = 0; i < N * k; i++) {
            wi[i]   = (int8_t)((i * 5 + t) % 5) - 2; // -2 .. 2
            w_l2[i] = fp16_of_int(wi[i]);
        }
        mg_event_t ev;
        mg_idma_memcpy_1d(WFE, L2_TO_L1, (uint32_t)w_l2, W_L1, N * k * 2, &ev, NULL);
        mg_idma_wait(L2_TO_L1, WFE, &ev);

        clear_y();
        uint32_t c_seq = MIN_CYCLES(sequential(k));
        errors += check(k);
        clear_y();
        uint32_t c_dbl = MIN_CYCLES(double_buf(k));
        errors += check(k);
        clear_y();
        uint32_t c_q = MIN_CYCLES(queued(k));
        errors += check(k);

        printf(
            "  %4d  %8d  %8d  %8d   %8d     %8d     ", k, t_load, t_compute, t_store, c_seq, c_dbl);
        print_x100(100 * c_seq / c_dbl);
        printf("   %8d     ", c_q);
        print_x100(100 * c_seq / c_q);
        printf("\n");
    }

    printf("Number of errors: %d\n", errors);
    return errors;
}
