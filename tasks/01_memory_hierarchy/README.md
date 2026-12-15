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
change to the sources. For a waveform, replace `run ... platform=gvsoc` with
`run_profiling ... GVSOC_WORK_DIR=$PWD/gvsoc_work` (see the main README).

| Test | What it measures |
|---|---|
| `test_ex1_1_core_vs_idma` | CV32 core copy (L1 -> L1, L2 -> L1) vs. iDMA (L2 -> L1), tile 0 |
| `test_ex1_2_distance` | L2 load latency and iDMA time (32 KiB) of every tile, one tile at a time |
| `test_ex1_3_size_sweep` | iDMA time vs. transfer size; 1D vs. 2D transfers of a strided block |
| `test_ex1_4_remote_l1` | Tile 0 reading its own L1, L2 and the L1 of other tiles |
| `test_ex1_5_contention` | Several tiles reading L2 at once: one tile, a row, a column, all |
