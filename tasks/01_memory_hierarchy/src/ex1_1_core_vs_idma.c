// Exercise 1.1: copying data with the CV32 core vs. with the iDMA.
//
// Tile 0 copies LEN bytes into its own L1 in three ways and measures the cycles of each:
//   a) CV32 core, L1 -> L1 : 32-bit loads and stores, both in its own L1
//   b) CV32 core, L2 -> L1 : 32-bit loads from L2 (over the narrow NoC), stores to L1
//   c) iDMA,      L2 -> L1 : one 1D transfer (over the wide NoC)
// The other tiles only wait at the final barrier.
//
// Run:  make -C magia-sdk run tiles=4 test=test_ex1_1_core_vs_idma platform=gvsoc

#include "mem_profile.h"

#define MAX_LEN 4096
static const uint32_t lens[] = {256, MAX_LEN};
#define N_LENS (sizeof(lens) / sizeof(lens[0]))

static uint32_t l2_src[MAX_LEN / 4] __attribute__((aligned(64)));

/** Check that dst holds the pattern written into l2_src; return the number of wrong words. */
static uint32_t check(volatile uint32_t *dst, uint32_t len)
{
    uint32_t errors = 0;
    for (uint32_t i = 0; i < len / 4; i++)
        errors += dst[i] != (0xC0DE0000u | i);
    return errors;
}

// The measured functions are noinline so that they show up by name in the Perfetto trace.
/** a) and b): copy len bytes from src to dst with the CV32 core, return the cycles. */
static __attribute__((noinline)) uint32_t core_copy(uint32_t src, uint32_t dst, uint32_t len)
{
    // ---- STUDENT CODE BEGIN (1.1a) ----
    // Copy the len bytes 32 bits at a time and time the copy with perf_get_cycles()
    /* YOUR CODE HERE */
    return 0; // replace 0 with the measured cycles
    // ---- STUDENT CODE END ----
}

/** c): copy len bytes from L2 to this tile's L1 with the iDMA, return the cycles. */
static __attribute__((noinline)) uint32_t idma_copy(uint32_t l2, uint32_t l1, uint32_t len)
{
    // ---- STUDENT CODE BEGIN (1.1b) ----
    // Start one 1D transfer, wait for it, and time both together
    /* YOUR CODE HERE */
    return 0; // replace 0 with the measured cycles
    // ---- STUDENT CODE END ----
}

int main(void)
{
    mem_profile_init();
    uint32_t errors = 0;

    if (get_hartid() == 0) {
        uint32_t l1_src = get_l1_base(0);           // source of a), in this tile's L1
        uint32_t l1_dst = get_l1_base(0) + MAX_LEN; // destination of a), b) and c)
        for (uint32_t i = 0; i < MAX_LEN / 4; i++) {
            l2_src[i]                         = 0xC0DE0000u | i;
            ((volatile uint32_t *)l1_src)[i] = 0xC0DE0000u | i;
        }

        printf("Ex 1.1: copy LEN bytes into the L1 of tile 0\n");
        printf("  LEN    path                cycles   B/cycle\n");
        for (uint32_t n = 0; n < N_LENS; n++) {
            uint32_t len = lens[n];
            uint32_t cyc[3];
            // MIN_CYCLES (mem_profile.h): a warm-up run, then the minimum of N_RUNS runs
            cyc[0] = MIN_CYCLES(core_copy(l1_src, l1_dst, len));
            errors += check((volatile uint32_t *)l1_dst, len);
            cyc[1] = MIN_CYCLES(core_copy((uint32_t)l2_src, l1_dst, len));
            errors += check((volatile uint32_t *)l1_dst, len);
            cyc[2] = MIN_CYCLES(idma_copy((uint32_t)l2_src, l1_dst, len));
            errors += check((volatile uint32_t *)l1_dst, len);

            const char *names[3] = {"a) core L1 -> L1", "b) core L2 -> L1", "c) iDMA L2 -> L1"};
            for (int p = 0; p < 3; p++) {
                printf("  %4d   %s    %7d   ", len, names[p], cyc[p]);
                print_bpc(len, cyc[p]);
                printf("\n");
            }
        }
        printf("Number of errors: %d\n", errors);
    }

    barrier();
    return errors;
}
