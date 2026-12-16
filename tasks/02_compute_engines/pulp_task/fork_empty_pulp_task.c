// Exercise 2.1: core 0 of the cluster forks a function that does nothing on all the 8 cores, and
// waits for them at the barrier.

#include "tile.h"

static void nothing(void *arg)
{
}

int fork_empty_pulp_task(void *data)
{
    cl_eu_team_fork(NUM_PULP_CORES, nothing, data);
    return 0;
}
