// Exercise 1: helpers shared by the memory hierarchy tests. You do not need to change this file.
//
// Mesh layout (4x4): tile id = y * MESH_X_TILES + x. The L2 is attached to the left edge of the
// NoC, with one port per row: a tile at column x is x + 1 hops away from it.
//
//         x=0   x=1   x=2   x=3
//   L2 -- [ 0 ] [ 1 ] [ 2 ] [ 3 ]   y=0
//   L2 -- [ 4 ] [ 5 ] [ 6 ] [ 7 ]   y=1
//   L2 -- [ 8 ] [ 9 ] [10 ] [11 ]   y=2
//   L2 -- [12 ] [13 ] [14 ] [15 ]   y=3

#ifndef MEM_PROFILE_H
#define MEM_PROFILE_H

#include <stdint.h>
#include "tile.h"
#include "fsync.h"
#include "eventunit.h"
#include "mg_event.h"
#include "mg_idma.h"
#include "utils/performance_utils.h"

#define WAIT_MODE WFE
#define N_TILES   (MESH_X_TILES * MESH_Y_TILES)

// iDMA directions (the `dir` argument of the mg_idma_* calls)
#define L2_TO_L1 0 // AXI (L2 or another tile's L1) -> this tile's L1
#define L1_TO_L2 1 // this tile's L1 -> AXI (L2 or another tile's L1)

/** Initialize the iDMA, FractalSync, event unit and cycle counter of this tile. */
static inline void mem_profile_init(void)
{
    idma_init();
    fsync_init();
    eu_init();
    perf_init();
}

/**
 * Measure `expr` (an expression that returns cycles) N_RUNS + 1 times. The first run warms up the
 * instruction cache and is discarded; the minimum of the others filters out the jitter of single
 * runs (up to a few tens of cycles on short transfers).
 */
#define N_RUNS 4
#define MIN_CYCLES(expr)                                                                           \
    ({                                                                                             \
        uint32_t _min = (expr); /* warm-up run, discarded */                                       \
        _min          = 0xFFFFFFFFu;                                                               \
        for (int _r = 0; _r < N_RUNS; _r++) {                                                      \
            uint32_t _c = (expr);                                                                  \
            _min        = _c < _min ? _c : _min;                                                   \
        }                                                                                          \
        _min;                                                                                      \
    })

/** Wait until every tile of the mesh reaches this point. */
static inline void barrier(void)
{
    fsync_sync_global();
    eu_fsync_wait(WAIT_MODE);
}

/** Base address of the L1 of tile (x, y). */
static inline uint32_t l1_of(uint32_t x, uint32_t y)
{
    return get_l1_base(y * MESH_X_TILES + x);
}

/**
 * Store a result where tile 0 can read it (an array in L2), and read it back: the load returns
 * only once the store has reached L2, so the value is there before the next barrier.
 */
static inline void publish(volatile uint32_t *slot, uint32_t value)
{
    *slot = value;
    (void)*slot;
}

/** Print value / 100 with two decimals, e.g. print_x100(1234) prints "12.34". */
static inline void print_x100(uint32_t value_x100)
{
    printf("%d.%02d", value_x100 / 100, value_x100 % 100);
}

/** Print bytes / cycles (bytes per cycle) with two decimals (bytes up to 40 MB). */
static inline void print_bpc(uint32_t bytes, uint32_t cycles)
{
    print_x100(cycles ? (100 * bytes) / cycles : 0);
}

/** Print one value per tile, as a grid laid out like the mesh. */
static inline void print_grid(const char *title, volatile uint32_t *per_tile)
{
    printf("%s\n", title);
    printf("        ");
    for (uint32_t x = 0; x < MESH_X_TILES; x++)
        printf("   x=%d  ", x);
    printf("\n");
    for (uint32_t y = 0; y < MESH_Y_TILES; y++) {
        printf("  y=%d   ", y);
        for (uint32_t x = 0; x < MESH_X_TILES; x++)
            printf("%7d  ", per_tile[y * MESH_X_TILES + x]);
        printf("\n");
    }
}

#endif
