// Exercise 1.4: several tiles reading from L2 at the same time.
//
// In each scenario a group of tiles starts, after a barrier, an iDMA transfer of LEN bytes from
// L2 (each tile from its own part of an L2 array) into its L1. At the end, tile 0 prints the
// cycles of each tile and the aggregate bandwidth of the group (all bytes moved / cycles of the
// slowest tile). It prints only at the end: printing between scenarios delays tile 0's next
// transfer by hundreds of cycles.
//
// The tiles of a row share one L2 port. Which of them is served first depends on a few cycles of
// difference in when each one starts (the barrier does not release all tiles on the same cycle),
// so the cycles of the single tiles of a row can change from run to run. The slowest tile of a row
// and the aggregate bandwidth do not.
//   A) tile 0 alone          B) row 0 (tiles 0..3)
//   C) column 0 (0,4,8,12)   D) all the tiles
//
// Run:  make -C magia-sdk run tiles=4 test=test_ex1_4_contention platform=gvsoc

#include "mem_profile.h"

#define LEN 32768

static uint8_t l2_src[N_TILES][LEN] __attribute__((aligned(64)));
static volatile uint32_t cycles[4][N_TILES];

// The measured functions are noinline so that they show up by name in the Perfetto trace.
static __attribute__((noinline)) uint32_t idma_in(uint32_t l2, uint32_t l1, uint32_t len)
{
    mg_event_t evt;
    uint32_t t0 = perf_get_cycles();
    mg_idma_memcpy_1d(WAIT_MODE, L2_TO_L1, l2, l1, len, &evt, NULL);
    mg_idma_wait(L2_TO_L1, WAIT_MODE, &evt);
    return perf_get_cycles() - t0;
}

/** Whether tile (x, y) takes part in scenario s. */
static int in_scenario(uint32_t s, uint32_t x, uint32_t y)
{
    // ---- STUDENT CODE BEGIN (1.4) ----
    switch (s) {
        case 0: return x == 0 && y == 0; // A) tile 0 alone
        case 1: return y == 0;           // B) row 0
        case 2: return x == 0;           // C) column 0
        default: return 1;               // D) all the tiles
    }
    // ---- STUDENT CODE END ----
}

int main(void)
{
    mem_profile_init();
    uint32_t me = get_hartid();
    uint32_t x = GET_X_ID(me), y = GET_Y_ID(me);
    uint32_t l1 = get_l1_base(me);
    static const char *names[] = {"A) tile 0 alone", "B) row 0", "C) column 0", "D) all tiles"};

    for (uint32_t s = 0; s < 4; s++) {
        // Each scenario runs twice and only the second run is kept. In the first one the tiles
        // also refill their instruction cache from L2 (tile 0 more than the others, since it
        // ran printf in between), which delays the start of their transfer.
        for (int rep = 0; rep < 2; rep++) {
            publish(&cycles[s][me], 0);
            barrier();
            if (in_scenario(s, x, y))
                publish(&cycles[s][me], idma_in((uint32_t)l2_src[me], l1, LEN));
            barrier();
        }
    }

    if (me == 0) {
        for (uint32_t s = 0; s < 4; s++) {
            uint32_t n = 0, worst = 0;
            for (uint32_t t = 0; t < N_TILES; t++) {
                if (cycles[s][t]) {
                    n++;
                    worst = cycles[s][t] > worst ? cycles[s][t] : worst;
                }
            }
            printf("Ex 1.4 %s: %d tiles x %d B, aggregate ", names[s], n, LEN);
            print_bpc(n * LEN, worst);
            printf(" B/cycle\n");
            print_grid("  cycles per tile (0 = not taking part):", cycles[s]);
        }
        printf("Number of errors: 0\n");
    }
    barrier();
    return 0;
}
