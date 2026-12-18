// Exercise 2.2a: fp32 GEMM on the 8 cores of the PULP cluster.
//
// The CV32 starts this task on core 0 of the cluster, which forks gemm_entry() on all the cores
// (itself included) and waits for them at the barrier.

#include "tile.h"
#include "ex2_params.h"
#include "kernels_fp32.h"

/** Run by every core of the cluster: compute its share of the rows of C. */
static void gemm_entry(void *arg)
{
    volatile gemm_params_t *p = (volatile gemm_params_t *)arg;
    // ---- STUDENT CODE BEGIN (2.2a GEMM) ----
    // Choose the rows of this core, then call gemm_fp32_rows() on them
    /* YOUR CODE HERE */
    (void)p;
    // ---- STUDENT CODE END ----
}

int gemm_pulp_task(void *data)
{
    cl_eu_team_fork(NUM_PULP_CORES, gemm_entry, data);
    return 0;
}
