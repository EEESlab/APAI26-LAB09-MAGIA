# Exercise 1: memory hierarchy

Each file in `src/` is a separate test: `src/ex1_1_core_vs_idma.c` builds `test_ex1_1_core_vs_idma`,
and so on. `include/mem_profile.h` has the helpers they share (barrier, printing, mesh layout).

From the repo folder, inside the container, build and run one test on the 4x4 mesh:

```sh
make -C magia-sdk build tiles=4 test=test_ex1_1_core_vs_idma \
     test_path=$PWD/tasks/01_memory_hierarchy TEST_BUILD_BINARY_DIR=$PWD/magia-sdk/build/tasks
make -C magia-sdk run tiles=4 test=test_ex1_1_core_vs_idma platform=gvsoc
```

`test_path` makes the SDK build the tests of this folder instead of its own. Rebuild after every
change to the sources.

| Test | What it measures |
|---|---|
| `test_ex1_1_core_vs_idma` | CV32 core copy (L1 -> L1, L2 -> L1) vs. iDMA (L2 -> L1), tile 0 |
| `test_ex1_2_distance` | L2 load latency and iDMA time (32 KiB) of every tile, one tile at a time |
| `test_ex1_3_size_sweep` | iDMA time vs. transfer size; blocking vs. queued 1D transfers of a strided block |
| `test_ex1_4_contention` | Several tiles reading L2 at once: one tile, a row, a column, all |

## Perfetto analyses

Exercises 1.1, 1.3 and 1.4 each end with one question that you answer from the waveform of the
test. After building the test, run it with `run_profiling` instead of `run`, giving each test its
own output folder:

```sh
make -C magia-sdk run_profiling tiles=4 test=test_ex1_1_core_vs_idma GVSOC_WORK_DIR=$PWD/gvsoc_work/ex1_1
```

Then open `gvsoc_work/ex1_1/trace.perfetto-trace` at <https://ui.perfetto.dev> (Open trace file).
The printed results are the same as with `run`. How to read the trace:

- Each tile is a group `magia-tile N`. Inside it, the tracks used here are:
  - `cv32-core.function`: the function the tile's CV32 core is running. It shows only the innermost
    function: while `idma_copy` is inside `mg_idma_memcpy_1d`, the track shows `mg_idma_memcpy_1d`.
  - `idma-axi2obi.be.busy`: the iDMA channel that brings data into this tile's L1 (from L2 or from
    another tile) is moving data.
  - `idma-axi2obi.me.queue`: how many transfers are waiting in that channel.
- The clock is 200 MHz, so **1 cycle = 5 ns**. Click a slice to see its start and duration, or drag
  over an area to measure an interval. Pin the tracks you need so they stay at the top.
- Each measurement appears 5 times in a row: 1 warm-up run and 4 measured runs (`MIN_CYCLES`).

### 1.1: where do the cycles of an iDMA transfer go?

Zoom into the last 5 `idma_copy` calls of tile 0 (the 4 KiB transfers) and take one of them.
Measure (a) the cycles from the start of `idma_copy` to the start of `be.busy`, (b) how long
`be.busy` lasts, and (c) the cycles from the end of `be.busy` until `idma_copy` returns. Compare
(a) + (b) + (c) with the cycles printed by the test (the slices also include a few instructions
before the first and after the last `perf_get_cycles()`, so expect a difference of ~20 cycles). Repeat for one of the 256 B transfers.
In each case, for what fraction of the measured time does the iDMA actually move data? What limits
the B/cycle of small transfers?

### 1.3: why does queuing the rows help so little?

In Part B, look at one measured run of `block_1d_blocking` and one of `block_1d_queued` for
256 rows of 32 B (the first `block_1d_*` calls) and for 4 rows of 2048 B (the last ones). For each,
measure how long a `be.busy` slice lasts and how many cycles pass between the starts of two
consecutive slices, and look at `me.queue`. What is the bottleneck when the rows are short? Why does
queuing save so little even for 2048 B rows? How would you have to move the block to keep the iDMA
busy most of the time?

### 1.4: how is a row's L2 port shared?

Each scenario runs twice; use the second run. Pin `be.busy` of tiles 0, 1, 2, 3 and of tiles 4, 8,
12. In scenario B (row 0) and in scenario C (column 0): do the transfers start together? Do they
finish together? From the start and end times, how many bytes per cycle reach row 0 while its four
tiles are transferring, and how many reach column 0? Use this to explain the cycles per tile and
the aggregate bandwidth printed for B and C.
