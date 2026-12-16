// Exercise 2: helpers shared by the compute engine tests (CV32 side). You do not need to change
// this file.
//
// Each tile has four engines that can compute:
//   - the CV32 control core (the core that runs main()), fp32 through its FPU
//   - the PULP cluster: 8 more CV32 cores, fp32, started by the CV32 with a task
//   - Spatz: a vector core (RISC-V V), fp16, started by the CV32 with a task
//   - RedMulE: a matrix-multiplication engine, fp16, started by the CV32 with a job
// The tests run on one tile (tiles=1): only tile 0 exists.

#ifndef ENGINES_H
#define ENGINES_H

#include <stdint.h>
#include "tile.h"
#include "eventunit.h"
#include "redmule.h"
#include "mg_event.h"
#include "mg_redmule.h"
#include "utils/performance_utils.h"

#define WAIT_MODE WFE
#define L1        (get_l1_base(0)) // first byte of this tile's L1 data area

/**
 * Measure `expr` (an expression that returns cycles) N_RUNS + 1 times. The first run warms up the
 * instruction caches and is discarded; the minimum of the others filters out the jitter of single
 * runs.
 *
 * `expr` should be a call to a function marked MEASURED (noinline): the macro writes `expr` twice,
 * and if the function were inlined, the warm-up would run a different copy of the code than the
 * measured runs, which would then still miss in the instruction cache.
 */
#define MEASURED __attribute__((noinline))

#define N_RUNS 4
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

/** Turn on Spatz and wait until it is ready to take tasks; return the cycles it took. */
static inline uint32_t spatz_boot(uint32_t binary_start)
{
    uint32_t t0           = perf_get_cycles();
    mmio32(SPATZ_TASKBIN) = binary_start;
    mmio32(SPATZ_CLK_EN)  = 1;
    while (mmio32(SPATZ_READY) == 0) {
    }
    return perf_get_cycles() - t0;
}

/** Turn on the PULP cluster and wait until its 8 cores are ready; return the cycles it took. */
static inline uint32_t pulp_boot(uint32_t binary_start)
{
    uint32_t t0 = perf_get_cycles();
    pulp_init(binary_start);
    return perf_get_cycles() - t0;
}

/** Initialize the event unit, RedMulE and the cycle counter of this tile. */
static inline void engines_init(void)
{
    eu_init();
    redmule_init();
    perf_init();
}

/** Print value / 100 with two decimals, e.g. print_x100(1234) prints "12.34". */
static inline void print_x100(uint32_t value_x100)
{
    printf("%d.%02d", value_x100 / 100, value_x100 % 100);
}

/** Print macs / cycles with two decimals (macs up to 40 M). */
static inline void print_mpc(uint32_t macs, uint32_t cycles)
{
    print_x100(cycles ? (100 * macs) / cycles : 0);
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
