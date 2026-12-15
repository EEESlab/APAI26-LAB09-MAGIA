// Exercise 1.3: transfer size, latency and bandwidth.
//
// Part A: the nearest (x=0) and the farthest (x=MESH_X_TILES-1) tile of row 0 take turns to move
//         256 B ... 64 KiB from L2 to their L1 with the iDMA. Fit cycles = setup + bytes / BW.
// Part B: tile 0 copies a block of 8 KiB = R rows x L bytes out of a matrix in L2 (rows
//         ROW_PITCH bytes apart) into a dense block in its L1, in three ways:
//           1) R separate 1D transfers, waiting for each one before starting the next
//           2) R separate 1D transfers issued back to back, waiting only for the last one
//           3) one 2D transfer
//
// Run:  make -C magia-sdk run tiles=4 test=test_ex1_3_size_sweep platform=gvsoc

#include "mem_profile.h"

#define MIN_LEN   256
#define MAX_LEN   65536
#define N_SIZES   9 // 256 B ... 64 KiB, doubling
#define BLOCK     8192
#define ROW_PITCH 4096
#define MAX_ROWS  256

static uint8_t l2_src[MAX_LEN] __attribute__((aligned(64)));
static uint8_t l2_matrix[MAX_ROWS * ROW_PITCH] __attribute__((aligned(64)));
static volatile uint32_t sweep_cycles[2][N_SIZES];

static uint32_t idma_in(uint32_t l2, uint32_t l1, uint32_t len)
{
    mg_event_t evt;
    uint32_t t0 = perf_get_cycles();
    mg_idma_memcpy_1d(WAIT_MODE, L2_TO_L1, l2, l1, len, &evt, NULL);
    mg_idma_wait(L2_TO_L1, WAIT_MODE, &evt);
    return perf_get_cycles() - t0;
}

/** 1) rows 1D transfers of len bytes, each waited before the next. */
static uint32_t block_1d_blocking(uint32_t l2, uint32_t l1, uint32_t len, uint32_t rows)
{
    // ---- STUDENT CODE BEGIN (1.3a) ----
    mg_event_t evt;
    uint32_t t0 = perf_get_cycles();
    for (uint32_t r = 0; r < rows; r++) {
        mg_idma_memcpy_1d(WAIT_MODE, L2_TO_L1, l2 + r * ROW_PITCH, l1 + r * len, len, &evt, NULL);
        mg_idma_wait(L2_TO_L1, WAIT_MODE, &evt);
    }
    return perf_get_cycles() - t0;
    // ---- STUDENT CODE END ----
}

/** 2) rows 1D transfers issued back to back; transfers complete in order, so waiting for the
 *  last one is enough. */
static uint32_t block_1d_queued(uint32_t l2, uint32_t l1, uint32_t len, uint32_t rows)
{
    // ---- STUDENT CODE BEGIN (1.3b) ----
    mg_event_t evt;
    uint32_t t0 = perf_get_cycles();
    for (uint32_t r = 0; r < rows; r++)
        mg_idma_memcpy_1d(WAIT_MODE, L2_TO_L1, l2 + r * ROW_PITCH, l1 + r * len, len, &evt, NULL);
    mg_idma_wait(L2_TO_L1, WAIT_MODE, &evt);
    return perf_get_cycles() - t0;
    // ---- STUDENT CODE END ----
}

/** 3) one 2D transfer: rows rows of len bytes, ROW_PITCH bytes apart in L2, dense in L1. */
static uint32_t block_2d(uint32_t l2, uint32_t l1, uint32_t len, uint32_t rows)
{
    // ---- STUDENT CODE BEGIN (1.3c) ----
    mg_event_t evt;
    uint32_t t0 = perf_get_cycles();
    mg_idma_memcpy_2d(WAIT_MODE, L2_TO_L1, l2, l1, len, ROW_PITCH, rows, &evt, NULL);
    mg_idma_wait(L2_TO_L1, WAIT_MODE, &evt);
    return perf_get_cycles() - t0;
    // ---- STUDENT CODE END ----
}

int main(void)
{
    mem_profile_init();
    uint32_t me      = get_hartid();
    uint32_t l1      = get_l1_base(me);
    uint32_t tiles[2] = {0, MESH_X_TILES - 1}; // nearest and farthest tile of row 0

    // Part A
    for (uint32_t t = 0; t < 2; t++) {
        if (me == tiles[t]) {
            for (uint32_t s = 0; s < N_SIZES; s++) {
                idma_in((uint32_t)l2_src, l1, MIN_LEN << s); // warm-up pass over all the sizes
            for (uint32_t s = 0; s < N_SIZES; s++)
                publish(&sweep_cycles[t][s], MIN_CYCLES(idma_in((uint32_t)l2_src, l1, MIN_LEN << s)));
            }
        }
        barrier();
    }

    if (me == 0) {
        printf("Ex 1.3 A: iDMA L2 -> L1, tile %d (x=0) vs tile %d (x=%d)\n",
               tiles[0], tiles[1], MESH_X_TILES - 1);
        printf("    bytes   cycles x=0   B/cycle   cycles x=%d   B/cycle\n", MESH_X_TILES - 1);
        for (uint32_t s = 0; s < N_SIZES; s++) {
            uint32_t len = MIN_LEN << s;
            printf("  %7d      %7d     ", len, sweep_cycles[0][s]);
            print_bpc(len, sweep_cycles[0][s]);
            printf("      %7d     ", sweep_cycles[1][s]);
            print_bpc(len, sweep_cycles[1][s]);
            printf("\n");
        }

        // Part B
        static const uint32_t row_lens[] = {32, 128, 512, 2048};
        printf("Ex 1.3 B: %d B block = R rows x L bytes, rows %d B apart in L2\n", BLOCK, ROW_PITCH);
        printf("     R      L   1D blocking   1D queued      2D\n");
        for (uint32_t i = 0; i < sizeof(row_lens) / sizeof(row_lens[0]); i++) {
            uint32_t len = row_lens[i], rows = BLOCK / len, c[3];
            c[0] = MIN_CYCLES(block_1d_blocking((uint32_t)l2_matrix, l1, len, rows));
            c[1] = MIN_CYCLES(block_1d_queued((uint32_t)l2_matrix, l1, len, rows));
            c[2] = MIN_CYCLES(block_2d((uint32_t)l2_matrix, l1, len, rows));
            printf("  %4d   %4d       %7d     %7d   %7d\n", rows, len, c[0], c[1], c[2]);
        }
        printf("Number of errors: 0\n");
    }
    barrier();
    return 0;
}
