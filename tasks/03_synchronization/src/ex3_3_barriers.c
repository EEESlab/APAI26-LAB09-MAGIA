// Exercise 3.3: the cost of a software barrier on the 4x4 mesh.
//
// The barrier of include/sync_common.h is centralized: every tile of a group reports to the
// group's master, which then releases them all.
//   a) centralized barrier of a row (4 tiles), of a column (4 tiles) and of the mesh (16 tiles)
//   b) two-level barrier of the mesh (you write it): the tiles of each row first meet at the
//      first tile of their row; these 4 tiles (column 0) meet at tile 0; then each releases its row
//
// Each tile runs N_ITER barriers in a row and measures the average; tile 0 prints the slowest
// tile. Then the test checks that both mesh barriers really wait for every tile.
//
// Run:  make -C magia-sdk run tiles=4 test=test_ex3_3_barriers platform=gvsoc

#include "sync_common.h"

#define N_ITER 16

static volatile uint32_t cycles_of[N_TILES];

static void row_barrier(void)
{
    group_barrier(SYNC_ROW);
}

static void col_barrier(void)
{
    group_barrier(SYNC_COL);
}

/**
 * b) Two-level barrier of the whole mesh, built from the group_* functions of sync_common.h.
 * The first tile of each row (x = 0) is the master of its row, and the 4 of them form column 0,
 * whose master is tile 0.
 */
static void two_level_barrier(void)
{
    // ---- STUDENT CODE BEGIN (3.3b) ----
    uint32_t epoch = group_arrive(SYNC_ROW);
    if (GET_X_ID(get_hartid()) == 0) {
        group_gather(SYNC_ROW, epoch); // my whole row has arrived
        group_barrier(SYNC_COL);       // so have all the rows
        group_release(SYNC_ROW, epoch);
    } else {
        group_wait(SYNC_ROW, epoch);
    }
    // ---- STUDENT CODE END ----
}

/** Average cycles of N_ITER calls of barrier_fn() on this tile. */
static MEASURED uint32_t measure(void (*barrier_fn)(void))
{
    barrier_fn(); // start aligned with the other tiles of the group
    uint32_t t0 = perf_get_cycles();
    for (int i = 0; i < N_ITER; i++)
        barrier_fn();
    return (perf_get_cycles() - t0) / N_ITER;
}

/** Measure on all tiles and print the slowest one. */
static void report(const char *name, void (*barrier_fn)(void))
{
    uint32_t id = get_hartid();
    publish(&cycles_of[id], MIN_CYCLES(measure(barrier_fn)));
    barrier();
    if (id == 0) {
        uint32_t max = 0;
        for (int i = 0; i < N_TILES; i++)
            max = cycles_of[i] > max ? cycles_of[i] : max;
        printf("  %-28s %6d\n", name, max);
    }
    barrier();
}

/**
 * Errors of a mesh barrier: every tile writes its id into a slot of tile 0's L1, waits at the
 * barrier, then reads all the slots. The tiles arrive in a different order in each round.
 */
static uint32_t check(void (*barrier_fn)(void))
{
    uint32_t id = get_hartid(), errors = 0;
    volatile uint32_t *slot = (volatile uint32_t *)get_l1_base(0);
    for (uint32_t round = 1; round <= 4; round++) {
        wait_nop(50 * ((id * 7 + round * 3) % N_TILES));
        slot[id] = round * 100 + id;
        (void)slot[id]; // the load returns once the store has reached tile 0
        barrier_fn();
        for (uint32_t i = 0; i < N_TILES; i++)
            errors += slot[i] != round * 100 + i;
        barrier_fn(); // nobody writes the next round before everybody has checked this one
    }
    return errors;
}

int main(void)
{
    sync_init();
    uint32_t id = get_hartid();
    barrier();

    if (id == 0)
        printf("Ex 3.3: cycles per barrier (slowest tile, average of %d in a row)\n", N_ITER);
    report("a) row (4 tiles)", row_barrier);
    report("a) column (4 tiles)", col_barrier);
    report("a) mesh (16 tiles)", barrier);
    report("b) mesh, two levels", two_level_barrier);

    uint32_t errors = check(barrier) + check(two_level_barrier);
    publish(&cycles_of[id], errors);
    barrier();
    if (id == 0) {
        uint32_t total = 0;
        for (int i = 0; i < N_TILES; i++)
            total += cycles_of[i];
        printf("Number of errors: %d\n", total);
        return total;
    }
    return 0;
}
