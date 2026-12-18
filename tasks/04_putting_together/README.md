# Exercise 4: putting it together

In exercises 1–3 you wrote every transfer, job and wait by hand with mglib. **mgc** ("magic") is a
Python-syntax language that describes the same programs much more briefly: which L2 blocks go into
which L1 buffers, which jobs run on them, and how the iterations of a loop overlap
(`pipeline()`). Its compiler, `mgc/mgcc.py`, generates the mglib C code: L1 layout, addresses,
buffer rotation, events and waits. The language is documented in `magia-sdk/mgc/README.md`; the
SDK's kernels written in mgc are in `magia-sdk/kernels/mgc_kernels/`, their tests in
`magia-sdk/tests/magia/mgc/`.

A `.mgc` file is never executed: it is parsed and compiled to C, which you then build as usual.
Inside the container, mgc runs with the Python of the SDK, `magia-sdk/gvsoc_venv/bin/python`.
Barriers between tiles are written `sync(ROW)`, `sync(COL)` or `sync(GLOBAL)` in mgc, which
implements them for you.

| Part | Mesh | What you do |
|---|---|---|
| 4a | `tiles=2`, `tiles=4`; `tiles=1` | Compare three dataflows for a GEMM on the mesh; write the kernel of 3.2 in mgc |
| 4b | `tiles=2`, `tiles=4` | Complete a Flash-Attention kernel in mgc; compare four attention kernels |

## Files

- `stream_gemm/`: the test of 4a, part B (`test_stream_gemm`). You write `stream_gemm.mgc`;
  `src/stream_gemm.c` is generated from it, `src/main.c` times and checks it, `gen_golden.py`
  writes the data (`include/test.h`).
- `flat_attn/`: the test of 4b, part A (`test_flat_attn`). You complete `flat_attn_naive.mgc`;
  `src/mgc_flat_attn_naive.c`, `include/mgc_flat_attn_naive.h` and `src/test.c` are generated from
  it. The data and the Spatz kernels are the SDK's (see `flat_attn/CMakeLists.txt`).

Never edit the generated files: change the `.mgc` and compile it again.

## Measuring with `mgc_sweep.py`

`magia-sdk/mgc/scripts/mgc_sweep.py` builds and runs SDK tests of `tests/magia/mgc` over a set of
configurations (tests, mesh sizes, problem sizes), and reports for each one the cycles, the
MAC/cycle and the share of the time during which RedMulE, the iDMA and Spatz were busy, averaged
over the tiles. For example:

```sh
magia-sdk/gvsoc_venv/bin/python magia-sdk/mgc/scripts/mgc_sweep.py \
    --tests mm_os_mgc mm_is_mgc mm_ws_mgc --tiles 2 4 --out $PWD/gvsoc_work/sweep_4a --jobs 4
```

- The table is printed at the end and saved in the `--out` folder as `summary.log` and
  `results.csv` (one row per run, for a spreadsheet or numpy). `runs/<id>/per_tile.txt` has the
  same percentages for each tile.
- `--jobs` runs that many simulations at once: use at most your number of CPU cores (`nproc`).
- `--timeout 900` kills a simulation that runs longer than 900 s.
- `empty` is the time during which none of the engines is busy: the CV32 alone, or asleep waiting.
- Each run keeps a small Perfetto trace, `runs/<id>/trace.perfetto-trace`, with only the busy
  tracks of each tile: `redmule.busy`, `snitch-spatz.spatz_busy` (Spatz running a task),
  `idma-axi2obi.be.busy` / `idma-obi2axi.be.busy` (iDMA loads / stores) and `cv32-core.busy`. Open
  it at <https://ui.perfetto.dev> as in exercise 1.
- When a test is swept to sizes other than its own, the script generates new input and golden data.
- Run `mgc_sweep.py --help` for all the options.

## 4a: dataflows and mgc

### Part A: three dataflows

`mm_os`, `mm_is` and `mm_ws` compute the same GEMM, `Y = X @ W`, with M = 128, N = 512, K = 128
(Y is M x K), on the whole mesh, with three different **dataflows**: which operand stays in each
tile's L1 while the others move.

- **output-stationary** (`mm_os`): each tile owns a block of `Y` and keeps it in L1, while the
  blocks of `X` and `W` it needs stream in from L2;
- **input-stationary** (`mm_is`): each tile keeps a block of `X`;
- **weight-stationary** (`mm_ws`): each tile keeps a block of `W`.

Read the three `.mgc` files in `magia-sdk/kernels/mgc_kernels/mm_*/`, then run the sweep above. Only
`mm_os` can be run at other sizes (the other two have no data generator); run it for a few values
of M on both meshes, e.g.:

```sh
magia-sdk/gvsoc_venv/bin/python magia-sdk/mgc/scripts/mgc_sweep.py \
    --tests mm_os_mgc --tiles 2 4 --M 64 256 --out $PWD/gvsoc_work/sweep_4a_os --jobs 4
```

Both sweeps take about a minute.

### Part B: exercise 3.2 in mgc

`stream_gemm/stream_gemm.mgc` is the kernel of exercise 3.2: `Y = X @ W` on one tile, `W` loaded
once into L1, `X` and `Y` streamed through L1 in blocks of R = 32 rows. Write the software pipeline
in its STUDENT CODE region (`pipeline()` and `stage()`, see `magia-sdk/mgc/README.md` and the
`mm_*` kernels). Compile it, then build and run it on a single tile:

```sh
D=tasks/04_putting_together/stream_gemm
magia-sdk/gvsoc_venv/bin/python magia-sdk/mgc/mgcc.py $D/stream_gemm.mgc \
    --header $D/include/test.h -o $D/src/stream_gemm.c
make -C magia-sdk build tiles=1 test=test_stream_gemm \
     test_path=$PWD/tasks/04_putting_together TEST_BUILD_BINARY_DIR=$PWD/magia-sdk/build/tasks
make -C magia-sdk run tiles=1 test=test_stream_gemm platform=gvsoc
```

`src/main.c` times the generated `stream_gemm()` and checks its result. The data has M = 256,
N = 64 and K = 64, as in 3.2; regenerate it for the other values of K of 3.2, e.g.:

```sh
magia-sdk/gvsoc_venv/bin/python $D/gen_golden.py --k 16
```

and compile, build and run again.

## 4b: attention

### Part A: Flash-Attention in mgc

`flat_attn/flat_attn_naive.mgc` is a copy of the SDK's `flat_attn_naive`: one attention head,
`O = softmax(Q @ Kt / sqrt(P)) @ V`, with sequence length S = 1024 and P = 64, distributed over
the mesh. The rows of `Q` are split over the rows of the mesh and `K`/`V` over its columns;
`K` and `V` are processed in blocks, and the softmax is computed **online**, one block at a time,
as in Flash-Attention: the full S x S matrix of scores is never stored. Three pieces of the online
softmax are missing (the STUDENT CODE regions). Complete them, compile, build and run until every
tile reports 0 errors:

```sh
D=$PWD/tasks/04_putting_together/flat_attn
(cd magia-sdk && gvsoc_venv/bin/python mgc/mgcc.py $D/flat_attn_naive.mgc \
    --header tests/magia/mgc/flat_attn_naive/include/test.h \
    -o $D/src/mgc_flat_attn_naive.c --test $D/src/test.c)
make -C magia-sdk build tiles=2 test=test_flat_attn \
     test_path=$PWD/tasks/04_putting_together TEST_BUILD_BINARY_DIR=$PWD/magia-sdk/build/tasks
make -C magia-sdk run tiles=2 test=test_flat_attn platform=gvsoc
```

The run takes about a minute. The Spatz kernels you can call are those used in the rest of the
file (`spatz_sub`, `spatz_exp`, `spatz_mul`, `spatz_add`, `spatz_rowscale`, ...).

### Part B: four attention kernels

The SDK has the same attention at four stages of optimization, in `magia-sdk/kernels/mgc_kernels/`:

- `unfused_attn`: `Q @ Kt`, the softmax and `@ V` as three separate phases;
- `flat_attn_naive`: Part A;
- `flat_attn_pipe`: the same, with a software pipeline over the K/V blocks;
- `flat_attn_pipeopt4`: further optimized.

Compare them over the sequence length on both meshes:

```sh
magia-sdk/gvsoc_venv/bin/python magia-sdk/mgc/scripts/mgc_sweep.py \
    --tests unfused_attn flat_attn_naive flat_attn_pipe flat_attn_pipeopt4 \
    --tiles 2 4 --S 512 1024 --timeout 900 --out $PWD/gvsoc_work/sweep_4b --jobs 4
```

This takes 10–20 minutes, depending on your number of cores. Then add S = 2048 (`--S 2048`, in a
new `--out` folder): about as long again.

### Reference: a full layer on every engine

`magia-sdk/tests/spatz_pulp_on_magia/nn_is_bench/main.c` runs one fused NN layer (a GEMM on RedMulE
with the input-stationary dataflow, then an activation and a layer norm on Spatz and a softmax on
the PULP cluster) on the whole mesh, overlapping the post-processing with the GEMM by hand. Its
header comment explains the schedule and what limits its gain: read it as an example of what the
kernels of this exercise look like without mgc.

## Questions

### 4a.1: which dataflow, and why?

For each dataflow, which data does a tile load from L2, and how much of it, for the default sizes
on the 2x2 mesh? Use that and the RedMulE and iDMA columns to explain the ranking on 2x2. Going
from 2x2 to 4x4, which dataflow gets closest to the ideal 4x speedup, and why do the others gain
less? From the `mm_os` sweep: how does MAC/cycle change with M on each mesh, and why is the
4x4 mesh worse off at small M?

### 4a.2: what did mgc write for you?

Compare the cycles of `test_stream_gemm` with those of your `queued` variant of 3.2, for the same
K (two or three values). Then read the generated `src/stream_gemm.c` next to your 3.2 code: how
many L1 buffers of `X` and of `Y` does it use, how does it rotate them, and where does it wait for
each job? Which of your three 3.2 variants is it closest to? Name one thing you wrote by hand in
3.2 that the `.mgc` does not mention at all.

### 4b.1: why is the rescaling needed?

Explain, with the formulas, what each of the three pieces you wrote in Part A computes, and why
the result is wrong without them. Why do the three pieces not run for the first K/V block?

### 4b.2: where do the cycles of attention go?

From the sweep of Part B (both meshes, S = 512, 1024 and 2048): rank the four kernels by cycles.
How do cycles and MAC/cycle grow with S, and how does the RedMulE / Spatz / iDMA split change? Why
can `unfused_attn` not be compiled for S = 2048 on the 2x2 mesh, while the three Flash-Attention
kernels can? How much faster is each kernel on 4x4 than on 2x2?

### 4b.3: what does pipelining overlap?

Open the trace of `flat_attn_naive`, `flat_attn_pipe` and `flat_attn_pipeopt4` for S = 1024 on the
2x2 mesh (`runs/<id>/trace.perfetto-trace` of the sweep; the id is in the first column of the
table). On tile 0, look at `redmule.busy` and `snitch-spatz.spatz_busy`. For each kernel: how long
is each engine busy in total, and for how much of that time are both busy at once? (Select an
area with the mouse: Perfetto sums the slices under it.) Take one screenshot per kernel of the same
span of the run that shows the difference. What does `flat_attn_pipeopt4` change, besides the
overlap?
