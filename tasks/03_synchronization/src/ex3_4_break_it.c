// Exercise 3.4: break it, then explain why.
//
// A pipeline along each row of the mesh, for N_ROUNDS rounds. In every round, every tile:
//   1. produces a block of BLK words in its own L1 (OUT), after a computation whose length changes
//      from tile to tile and from round to round (as in a real kernel, the tiles are not in step)
//   2. copies with the iDMA the block of its left neighbour (from the neighbour's OUT into its own
//      IN) and checks it
// Tile x = 0 has no left neighbour and only produces. Two barriers per round keep the tiles of a
// row in step: "data ready" (between 1 and 2) and "done reading" (after 2).
//
// pipeline() runs the rounds three times: with both barriers, without "data ready", and without
// "done reading". Tile 0 prints the number of wrong words seen by the consumers in each case.
//
// Run:  make -C magia-sdk run tiles=4 test=test_ex3_4_break_it platform=gvsoc

#include "sync_common.h"

#define BLK      256 // words per block (1 KiB)
#define N_ROUNDS 8
#define WORK     200 // nops per unit of computation

#define OUT      ((volatile uint32_t *)(L1))
#define IN       ((volatile uint32_t *)(L1 + BLK * 4))

enum { BOTH, NO_DATA_READY, NO_DONE_READING };
static const char *const variant_name[] = {
    "both barriers", "without \"data ready\"", "without \"done reading\""};

static volatile uint32_t errors_of[N_TILES];

/** Word i of the block that tile `id` produces in round `r`. */
static inline uint32_t value(uint32_t r, uint32_t id, uint32_t i)
{
    return (r << 16) | (id << 8) | (i & 0xFF);
}

/** Barrier of the 4 tiles of this tile's row. */
static void row_barrier(void)
{
    group_barrier(SYNC_ROW);
}

/** Run the pipeline; return the number of wrong words that this tile received. */
static uint32_t pipeline(int variant)
{
    uint32_t id = get_hartid(), x = GET_X_ID(id);
    uint32_t left   = id - 1; // only used when x > 0
    uint32_t errors = 0;

    for (uint32_t r = 1; r <= N_ROUNDS; r++) {
        // 1. Compute, then produce this round's block
        wait_nop(WORK * ((r * 3 + id) % 4));
        for (uint32_t i = 0; i < BLK; i++)
            OUT[i] = value(r, id, i);

        // ---- STUDENT CODE BEGIN (3.4 data ready) ----
        // Barrier of the row, skipped in the variant NO_DATA_READY
        /* YOUR CODE HERE */
        // ---- STUDENT CODE END ----

        // 2. Copy the left neighbour's block and check it
        if (x > 0) {
            mg_event_t ev;
            mg_idma_memcpy_1d(WFE, L2_TO_L1, get_l1_base(left), (uint32_t)IN, BLK * 4, &ev, NULL);
            mg_idma_wait(L2_TO_L1, WFE, &ev);
            for (uint32_t i = 0; i < BLK; i++)
                errors += IN[i] != value(r, left, i);
        }

        // ---- STUDENT CODE BEGIN (3.4 done reading) ----
        // Barrier of the row, skipped in the variant NO_DONE_READING
        /* YOUR CODE HERE */
        // ---- STUDENT CODE END ----
    }
    return errors;
}

int main(void)
{
    sync_init();
    uint32_t id               = get_hartid();
    uint32_t errors_with_both = 0;

    if (id == 0)
        printf("Ex 3.4: wrong words received, all tiles, %d rounds of %d words\n", N_ROUNDS, BLK);
    for (int v = 0; v < 3; v++) {
        for (uint32_t i = 0; i < BLK; i++)
            OUT[i] = IN[i] = 0;
        barrier();
        publish(&errors_of[id], pipeline(v));
        barrier();
        if (id == 0) {
            uint32_t total = 0;
            printf("  %-26s", variant_name[v]);
            for (int i = 0; i < N_TILES; i++) {
                total += errors_of[i];
                printf(" %4d", errors_of[i]);
            }
            printf("   total %d\n", total);
            if (v == BOTH)
                errors_with_both = total;
        }
    }

    // The test passes if the version with both barriers is correct
    if (id == 0) {
        printf("Number of errors: %d\n", errors_with_both);
        return errors_with_both;
    }
    return 0;
}
