// Exercise 1.2: how the distance from L2 changes the cost of an access.
//
// The tiles take turns: while one tile measures, all the others wait at a barrier, so every
// measurement sees an idle NoC. Each tile measures
//   - the average cycles of one 32-bit load from L2 by the CV32 core (latency of the narrow NoC)
//   - the cycles of an iDMA L2 -> L1 transfer of LEN bytes
// and tile 0 prints each result as a grid laid out like the mesh.
//
// Run:  make -C magia-sdk run tiles=4 test=test_ex1_2_distance platform=gvsoc

#include "mem_profile.h"

#define N_LOADS 64
#define LEN     32768

static uint32_t l2_src[LEN / 4] __attribute__((aligned(64)));
static volatile uint32_t load_cycles[N_TILES];
static volatile uint32_t idma_cycles[N_TILES];

/** Average cycles of one 32-bit load from src by the CV32 core, over N_LOADS loads. */
static uint32_t load_latency(uint32_t src)
{
    // ---- STUDENT CODE BEGIN (1.2a) ----
    volatile uint32_t *s = (volatile uint32_t *)src;
    uint32_t sum = 0;
    uint32_t t0  = perf_get_cycles();
    for (uint32_t i = 0; i < N_LOADS; i++)
        sum += s[i * 16]; // a different 64-byte line each time
    uint32_t cycles = perf_get_cycles() - t0;
    (void)sum;
    return cycles / N_LOADS;
    // ---- STUDENT CODE END ----
}

/** Cycles of an iDMA transfer of len bytes from L2 to this tile's L1. */
static uint32_t idma_in(uint32_t l2, uint32_t l1, uint32_t len)
{
    mg_event_t evt;
    uint32_t t0 = perf_get_cycles();
    mg_idma_memcpy_1d(WAIT_MODE, L2_TO_L1, l2, l1, len, &evt, NULL);
    mg_idma_wait(L2_TO_L1, WAIT_MODE, &evt);
    return perf_get_cycles() - t0;
}

int main(void)
{
    mem_profile_init();
    uint32_t me = get_hartid();
    uint32_t l1 = get_l1_base(me);

    // ---- STUDENT CODE BEGIN (1.2b) ----
    // One tile at a time: tile `turn` measures, the others wait at the barrier.
    for (uint32_t turn = 0; turn < N_TILES; turn++) {
        if (me == turn) {
            publish(&load_cycles[me], MIN_CYCLES(load_latency((uint32_t)l2_src)));
            publish(&idma_cycles[me], MIN_CYCLES(idma_in((uint32_t)l2_src, l1, LEN)));
        }
        barrier();
    }
    // ---- STUDENT CODE END ----

    if (me == 0) {
        printf("Ex 1.2: distance from L2, one tile at a time\n");
        print_grid("CV32 load from L2, cycles per 32-bit load:", load_cycles);
        print_grid("iDMA L2 -> L1, 32 KiB, cycles:", idma_cycles);
        printf("Number of errors: 0\n");
    }
    barrier();
    return 0;
}
