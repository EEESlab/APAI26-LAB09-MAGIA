// Exercise 2.1: a task that does nothing, run by core 0 of the cluster only.

#include "tile.h"

int empty_pulp_task(void *data)
{
    return 0;
}
