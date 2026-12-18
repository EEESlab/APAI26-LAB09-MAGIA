// Exercise 2.1: the cost of starting work on each engine.
//
// The CV32 starts a job that does (almost) nothing on each engine and measures the cycles until it
// knows the job has finished:
//   a) CV32:    a call to an empty function
//   b) RedMulE: an 8 x 8 x 8 fp16 matrix multiplication (512 MACs)
//   c) Spatz:   an empty task
//   d) PULP:    an empty task, run by core 0 of the cluster only
//   e) PULP:    a task in which core 0 forks an empty function on all the 8 cores
// It also measures the one-time cost of turning Spatz and the PULP cluster on (boot).
//
// Run:  make -C magia-sdk run tiles=1 test=test_ex2_1_offload platform=gvsoc

#include "engines.h"
#include "ex2_params.h"
#include "ex2_pulp_task_bin.h"
#include "ex2_spatz_task_bin.h"

#define TINY 8

// L1 layout: parameter block of the PULP tasks, then the RedMulE operands
#define PARAMS (L1)
#define X      (L1 + 0x100)
#define W      (X + TINY * TINY * 2)
#define Y      (W + TINY * TINY * 2)

// noinline: otherwise the compiler removes the call, and a) measures nothing.
static __attribute__((noinline)) uint32_t nothing(uint32_t x)
{
    asm volatile("");
    return x;
}

/** a) */
static MEASURED uint32_t cv32_call(void)
{
    uint32_t t0 = perf_get_cycles();
    nothing(0);
    return perf_get_cycles() - t0;
}

/** b) */
static MEASURED uint32_t redmule_tiny(void)
{
    mg_event_t evt;
    uint32_t t0 = perf_get_cycles();
    mg_redmule_matmul(WAIT_MODE, X, W, Y, TINY, TINY, TINY, &evt, NULL);
    mg_redmule_wait(WAIT_MODE, &evt);
    return perf_get_cycles() - t0;
}

/** c) */
static MEASURED uint32_t spatz_empty(void)
{
    uint32_t t0 = perf_get_cycles();
    spatz_run_task(EMPTY_SPATZ_TASK);
    eu_spatz_wait(WAIT_MODE);
    return perf_get_cycles() - t0;
}

/** d) and e): run `task` on the PULP cluster, passing it PARAMS; return the cycles. */
static MEASURED uint32_t pulp_run(uint32_t task)
{
    // ---- STUDENT CODE BEGIN (2.1) ----
    // Start `task` with its parameters (PARAMS), wait for it with WAIT_MODE, and time both together
    /* YOUR CODE HERE */
    return 0; // replace 0 with the measured cycles
    // ---- STUDENT CODE END ----
}

int main(void)
{
    engines_init();
    uint32_t boot_spatz = spatz_boot(SPATZ_BINARY_START);
    uint32_t boot_pulp  = pulp_boot(PULP_BINARY_START);

    uint32_t c[5];
    c[0] = MIN_CYCLES(cv32_call());
    c[1] = MIN_CYCLES(redmule_tiny());
    c[2] = MIN_CYCLES(spatz_empty());
    c[3] = MIN_CYCLES(pulp_run(EMPTY_PULP_TASK));
    c[4] = MIN_CYCLES(pulp_run(FORK_EMPTY_PULP_TASK));

    static const char *names[] = {"a) CV32 function call", "b) RedMulE 8x8x8 job",
                                  "c) Spatz empty task", "d) PULP empty task (core 0)",
                                  "e) PULP fork on 8 cores"};
    printf("Ex 2.1: cycles to start a job and see it finish\n");
    for (int i = 0; i < 5; i++)
        printf("  %-30s %6d\n", names[i], c[i]);
    printf("  boot (once): Spatz %d, PULP cluster %d\n", boot_spatz, boot_pulp);
    printf("Number of errors: 0\n");
    return 0;
}
