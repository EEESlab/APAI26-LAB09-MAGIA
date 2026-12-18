// Exercise 2.2a: fp32 ReLU on the 8 cores of the PULP cluster.

#include "tile.h"
#include "ex2_params.h"
#include "kernels_fp32.h"

/** Run by every core of the cluster: compute its share of the elements. */
static void relu_entry(void *arg)
{
    volatile act_params_t *p = (volatile act_params_t *)arg;
    // ---- STUDENT CODE BEGIN (2.2a ReLU) ----
    // Choose the elements of this core, then call relu_fp32_range() on them
    /* YOUR CODE HERE */
    (void)p;
    // ---- STUDENT CODE END ----
}

int relu_pulp_task(void *data)
{
    cl_eu_team_fork(NUM_PULP_CORES, relu_entry, data);
    return 0;
}
