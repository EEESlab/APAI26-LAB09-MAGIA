// Exercise 1.4: the L1 of other tiles vs. L2.
//
// Tile 0 reads from its own L1, from L2 and from the L1 of other tiles at increasing distance,
// with the CV32 core (average cycles per 32-bit load) and with the iDMA (LEN bytes into its own
// L1). The other tiles only wait at the final barrier: their L1 is read
// while their core sleeps.
//
// Run:  make -C magia-sdk run tiles=4 test=test_ex1_4_remote_l1 platform=gvsoc

#include "mem_profile.h"

#define N_LOADS 64
#define LEN     32768
#define L1_DST_OFFSET 0x40000 // destination of the iDMA in tile 0's L1, away from the source

static uint32_t l2_src[LEN / 4] __attribute__((aligned(64)));

static uint32_t load_latency(uint32_t src)
{
    volatile uint32_t *s = (volatile uint32_t *)src;
    uint32_t sum = 0;
    uint32_t t0  = perf_get_cycles();
    for (uint32_t i = 0; i < N_LOADS; i++)
        sum += s[i * 16];
    uint32_t cycles = perf_get_cycles() - t0;
    (void)sum;
    return cycles / N_LOADS;
}

static uint32_t idma_in(uint32_t src, uint32_t l1, uint32_t len)
{
    mg_event_t evt;
    uint32_t t0 = perf_get_cycles();
    mg_idma_memcpy_1d(WAIT_MODE, L2_TO_L1, src, l1, len, &evt, NULL);
    mg_idma_wait(L2_TO_L1, WAIT_MODE, &evt);
    return perf_get_cycles() - t0;
}

/** Measure one source and print a row of the table (tile < 0: name only). */
static void measure(const char *name, int tile, int hops, uint32_t src, int with_idma)
{
    uint32_t dst = get_l1_base(0) + L1_DST_OFFSET;
    uint32_t load = MIN_CYCLES(load_latency(src));
    uint32_t idma = with_idma ? MIN_CYCLES(idma_in(src, dst, LEN)) : 0;
    if (tile < 0)
        printf("  %-16s", name);
    else
        printf("  %s %-5d", name, tile);
    printf(" %4d   %9d", hops, load);
    if (with_idma)
        printf("   %11d\n", idma);
    else
        printf("             -\n");
}

int main(void)
{
    mem_profile_init();

    if (get_hartid() == 0) {
        printf("Ex 1.4: tile 0 reads from ...\n");
        printf("  source           hops   load cyc   iDMA 32 KiB\n");
        // Its own L1: core loads only (the iDMA copies from an AXI address into this L1)
        measure("own L1", -1, 0, get_l1_base(0), 0);
        measure("L2", -1, 1, (uint32_t)l2_src, 1);

        // ---- STUDENT CODE BEGIN (1.4) ----
        // The L1 of tiles (x, y) at increasing distance from tile 0 (x + y hops on the mesh)
        static const uint32_t xy[][2] = {{1, 0}, {0, 1}, {1, 1}, {2, 0}, {3, 0}, {3, 3}};
        for (uint32_t i = 0; i < sizeof(xy) / sizeof(xy[0]); i++) {
            uint32_t x = xy[i][0], y = xy[i][1];
            if (x >= MESH_X_TILES || y >= MESH_Y_TILES)
                continue;
            measure("L1 of tile", y * MESH_X_TILES + x, x + y, l1_of(x, y), 1);
        }
        // ---- STUDENT CODE END ----
        printf("Number of errors: 0\n");
    }

    barrier();
    return 0;
}
