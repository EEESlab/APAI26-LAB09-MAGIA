// Exercise 3: helpers shared by the synchronization tests. You do not need to change this file.
//
// Mesh layout (4x4): tile id = y * MESH_X_TILES + x. 3.1 and 3.2 run on one tile (tiles=1),
// 3.3 and 3.4 on the 4x4 mesh (tiles=4).

#ifndef SYNC_COMMON_H
#define SYNC_COMMON_H

#include <stdint.h>
#include "tile.h"
#include "idma.h"
#include "redmule.h"
#include "eventunit.h"
#include "mg_event.h"
#include "mg_idma.h"
#include "mg_redmule.h"
#include "utils/performance_utils.h"

#define N_TILES  (MESH_X_TILES * MESH_Y_TILES)
#define L1       (get_l1_base(get_hartid())) // first byte of this tile's L1 data area

// iDMA directions (the `dir` argument of the mg_idma_* calls)
#define L2_TO_L1 0 // AXI (L2 or another tile's L1) -> this tile's L1
#define L1_TO_L2 1 // this tile's L1 -> AXI (L2 or another tile's L1)

//=================================================================================================
// Software barriers between tiles
//
// The tiles have no hardware barrier and no atomic instructions, so a barrier is built from plain
// loads and stores to flags in L1, reached through the NoC. A group of tiles has a master (its
// first tile). Each member counts the barriers it has entered (its "epoch": 1, 2, 3, ...):
//   arrive:  the member writes its epoch into its own slot in the master's L1
//   gather:  the master waits until every slot holds the epoch
//   release: the master writes the epoch into a release word in its own L1
//   wait:    the other members wait until the release word holds the epoch
// Every flag has a single writer, and the waits look for an exact epoch, so no flag ever has to be
// reset (the L1 is not zero at boot: it holds 0x57575757).
//
// The flags of each kind of group live in the last 0x300 bytes of each tile's L1, which the tests
// never use: in the master's area, slot i is at word i and the release word at word 16; in every
// tile's own area, word 32 holds its epoch.
//=================================================================================================

enum { SYNC_ALL, SYNC_ROW, SYNC_COL, SYNC_KINDS }; // the whole mesh, a row, a column

#define SYNC_AREA(tile, kind)                                                                      \
    ((volatile uint32_t *)(get_l1_base(tile) + L1_SIZE + 1 - 0x100 * ((kind) + 1)))
#define SYNC_RELEASE 16
#define SYNC_EPOCH   32

/** Master (first tile) of this tile's group of the given kind. */
static inline uint32_t sync_master(int kind)
{
    uint32_t id = get_hartid();
    if (kind == SYNC_ROW)
        return GET_Y_ID(id) * MESH_X_TILES;
    if (kind == SYNC_COL)
        return GET_X_ID(id);
    return 0;
}

/** Index of this tile in its group of the given kind. */
static inline uint32_t sync_index(int kind)
{
    uint32_t id = get_hartid();
    if (kind == SYNC_ROW)
        return GET_X_ID(id);
    if (kind == SYNC_COL)
        return GET_Y_ID(id);
    return id;
}

/** Number of tiles in a group of the given kind. */
static inline uint32_t sync_size(int kind)
{
    return kind == SYNC_ROW ? MESH_X_TILES : kind == SYNC_COL ? MESH_Y_TILES : N_TILES;
}

/** Arrive at the next barrier of the group: return its epoch. */
static inline uint32_t group_arrive(int kind)
{
    volatile uint32_t *mine   = SYNC_AREA(get_hartid(), kind);
    volatile uint32_t *master = SYNC_AREA(sync_master(kind), kind);
    uint32_t epoch            = mine[SYNC_EPOCH] + 1;
    mine[SYNC_EPOCH]          = epoch;
    master[sync_index(kind)]  = epoch;
    return epoch;
}

/** Master only: wait until every member of the group has arrived at barrier `epoch`. */
static inline void group_gather(int kind, uint32_t epoch)
{
    volatile uint32_t *area = SYNC_AREA(get_hartid(), kind);
    for (uint32_t i = 0; i < sync_size(kind); i++)
        while (area[i] != epoch)
            ;
}

/** Master only: let the members of the group leave barrier `epoch`. */
static inline void group_release(int kind, uint32_t epoch)
{
    SYNC_AREA(get_hartid(), kind)[SYNC_RELEASE] = epoch;
}

/** Members other than the master: wait until the master releases barrier `epoch`. */
static inline void group_wait(int kind, uint32_t epoch)
{
    volatile uint32_t *area = SYNC_AREA(sync_master(kind), kind);
    while (area[SYNC_RELEASE] != epoch)
        ;
}

/** Wait until every tile of this tile's group of the given kind reaches this point. */
static inline void group_barrier(int kind)
{
    uint32_t epoch = group_arrive(kind);
    if (get_hartid() == sync_master(kind)) {
        group_gather(kind, epoch);
        group_release(kind, epoch);
    } else {
        group_wait(kind, epoch);
    }
}

/** Wait until every tile of the mesh reaches this point. */
static inline void barrier(void)
{
    group_barrier(SYNC_ALL);
}

/**
 * Initialize the iDMA, RedMulE, event unit and cycle counter of this tile, and its barrier flags.
 * Each tile writes only the flags that it alone writes later: its epochs, its slots in the
 * masters' areas and, if it is a master, its release words.
 */
static inline void sync_init(void)
{
    idma_init();
    redmule_init();
    eu_init();
    perf_init();
    for (int k = 0; k < SYNC_KINDS; k++) {
        volatile uint32_t *mine   = SYNC_AREA(get_hartid(), k);
        volatile uint32_t *master = SYNC_AREA(sync_master(k), k);
        mine[SYNC_EPOCH]          = 0;
        master[sync_index(k)]     = 0;
        if (get_hartid() == sync_master(k))
            mine[SYNC_RELEASE] = 0;
    }
}

/**
 * Measure `expr` (an expression that returns cycles) N_RUNS + 1 times. The first run warms up the
 * instruction cache and is discarded; the minimum of the others filters out the jitter of single
 * runs.
 *
 * `expr` should be a call to a function marked MEASURED (noinline): the macro writes `expr` twice,
 * and if the function were inlined, the warm-up would run a different copy of the code than the
 * measured runs. noinline also makes the function show up by name in the Perfetto trace.
 */
#define MEASURED __attribute__((noinline))
#define N_RUNS   4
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

/** Store a result where tile 0 can read it (in L2), and read it back so that it has arrived. */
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

/** fp16 bit pattern of a small integer v (|v| < 2048, exact in fp16). */
static inline uint16_t fp16_of_int(int32_t v)
{
    if (v == 0)
        return 0;
    uint16_t sign = v < 0 ? 0x8000 : 0;
    uint32_t a    = v < 0 ? -v : v;
    int32_t e     = 31 - __builtin_clz(a); // a = 1.f * 2^e
    uint32_t mant = (a << (10 - e)) & 0x3FF;
    return sign | ((e + 15) << 10) | mant;
}

#endif
