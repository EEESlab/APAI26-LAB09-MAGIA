# Exercise 3: synchronization

The CV32 of a tile synchronizes with two kinds of partner:

- **the engines of its own tile** (iDMA, RedMulE, ...), through the **event unit**: an engine
  signals an event when a job finishes, and the core waits for it either by sleeping
  (`WFE`, wait for event) or by reading the event unit in a loop (`POLLING`). The `mg_*` calls of
  mglib wrap this: each job gets an `mg_event_t`, and `mg_idma_wait()` / `mg_redmule_wait()` wait
  for it and then run its callback, if it has one.
- **the other tiles**, through **software barriers**: there is no barrier in hardware, and the
  cores have no atomic instructions in this simulator, so the tiles synchronize by writing and
  polling flags in L1 through the NoC. `include/sync_common.h` implements a barrier for a row, a
  column or the whole mesh (`group_barrier()`, `barrier()`); 3.3 explains how it works.

| Test | Mesh | What it measures |
|---|---|---|
| `test_ex3_1_wait_modes` | `tiles=1` | WFE vs. POLLING, and when the callbacks of `mg_event_t` run |
| `test_ex3_2_double_buffering` | `tiles=1` | A GEMM streamed through L1: sequential vs. double-buffered vs. queued |
| `test_ex3_3_barriers` | `tiles=4` | Cycles per barrier: row, column and mesh, centralized vs. two levels |
| `test_ex3_4_break_it` | `tiles=4` | A producer/consumer pipeline along the rows, with a barrier removed |

## Files

- `src/`: one test per file: `src/ex3_1_wait_modes.c` builds `test_ex3_1_wait_modes`, and so on.
- `include/sync_common.h`: helpers shared by the tests (initialization, `MIN_CYCLES`, the barriers
  between tiles, ...).

## Build and run

From the repo folder, inside the container. Use the mesh size of the table above (`tiles=1` or
`tiles=4`) in both commands:

```sh
make -C magia-sdk build tiles=1 test=test_ex3_1_wait_modes \
     test_path=$PWD/tasks/03_synchronization TEST_BUILD_BINARY_DIR=$PWD/magia-sdk/build/tasks
make -C magia-sdk run tiles=1 test=test_ex3_1_wait_modes platform=gvsoc
```

The code of this exercise is compiled without the CORE-V hardware loops (see `CMakeLists.txt`):
with them, this version of the compiler can produce wrong code after a loop.

## Perfetto analyses

Exercises 3.1, 3.2 and 3.3 each end with a question that you answer from the waveform of the
test, as in exercise 1. After building the test, run it with `run_profiling` instead of `run`:

```sh
make -C magia-sdk run_profiling tiles=1 test=test_ex3_1_wait_modes GVSOC_WORK_DIR=$PWD/gvsoc_work/ex3_1
```

and open `gvsoc_work/ex3_1/trace.perfetto-trace` at <https://ui.perfetto.dev>. Besides the tracks
of exercise 1, these are used here (inside each `magia-tile N`; 3.1 and 3.2 have only tile 0):

- `cv32-core.busy`: the CV32 is executing instructions. It is idle while it sleeps in a WFE wait.
  The converter draws a busy slice only once the core goes to sleep: a core that never sleeps (as
  in 3.3) shows an empty track.
- `redmule.busy`: RedMulE is computing a job.
- `idma-axi2obi.be.busy` / `idma-obi2axi.be.busy`: the iDMA channel into L1 (loads) / out of L1
  (stores) is moving data.
- `cv32-core.pc`: the address of each instruction that the CV32 executes.

As before, each measurement appears 5 times in a row (1 warm-up and 4 measured runs).

### 3.1: what does WFE do that the cycle counts do not show?

Take one measured run of `idma_wait_in` and one of `redmule_wait_in` with `WFE`, and one of each
with `POLLING` (WFE runs come first). For each, compare `cv32-core.busy` with the time during
which the engine is busy. What does the core do while it waits in each mode? The simulator does not
estimate power: what would you expect to see on the chip's power consumption?

### 3.2: where does RedMulE wait?

For K = 16, take the last measured run of `sequential`, of `double_buf` and of `queued`. For each,
measure how long one `redmule.busy` slice lasts and the gap between two consecutive ones. During a
gap, what is the core doing (`cv32-core.function`) and what are the iDMA channels doing? Compare the
time the iDMA spends moving data with the "load" and "store" columns printed by the test. What is
the real bottleneck of `double_buf`, and how does `queued` remove it?

### 3.3: how does a barrier release the tiles?

Pick one of the barriers in the middle of a measured run of `measure` with `barrier` (the third
measurement, "mesh (16 tiles)"), and pin `cv32-core.function` of all 16 tiles. For each tile, note
when it enters and when it leaves `barrier`. How long after the last tile enters does tile 0 leave?
How much later do the other tiles leave? Look at `cv32-core.pc` during the barrier: what is the
core doing while it waits, and what does that mean compared with the WFE waits of 3.1? Then do the
same for one `two_level_barrier`: where do the extra cycles go, and with how many tiles would a
two-level barrier start to pay off?
