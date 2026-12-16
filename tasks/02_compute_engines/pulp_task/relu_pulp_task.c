// Exercise 2.2a: fp32 ReLU on the 8 cores of the PULP cluster.

#include "tile.h"
#include "ex2_params.h"
#include "kernels_fp32.h"

/** Run by every core of the cluster: compute its share of the elements. */
static void relu_entry(void *arg)
{
    volatile act_params_t *p = (volatile act_params_t *)arg;
    // ---- STUDENT CODE BEGIN (2.2a ReLU) ----
    uint32_t id    = cl_core_id();
    uint32_t chunk = (p->len + NUM_PULP_CORES - 1) / NUM_PULP_CORES;
    uint32_t i0    = id * chunk;
    uint32_t i1    = i0 + chunk < p->len ? i0 + chunk : p->len;
    if (i0 < i1)
        relu_fp32_range((const float *)p->in, (float *)p->out, i0, i1);
    // ---- STUDENT CODE END ----
}

int relu_pulp_task(void *data)
{
    cl_eu_team_fork(NUM_PULP_CORES, relu_entry, data);
    return 0;
}
