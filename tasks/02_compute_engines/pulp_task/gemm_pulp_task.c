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
    uint32_t id    = cl_core_id();
    uint32_t chunk = (p->m + NUM_PULP_CORES - 1) / NUM_PULP_CORES;
    uint32_t r0    = id * chunk;
    uint32_t r1    = r0 + chunk < p->m ? r0 + chunk : p->m;
    if (r0 < r1)
        gemm_fp32_rows((const float *)p->a, (const float *)p->b, (float *)p->c, r0, r1, p->n,
                       p->k);
    // ---- STUDENT CODE END ----
}

int gemm_pulp_task(void *data)
{
    cl_eu_team_fork(NUM_PULP_CORES, gemm_entry, data);
    return 0;
}
