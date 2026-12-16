# Exercise 2: compute engines

Each tile of MAGIA has four engines that can compute:

| Engine | What it is | Data type here | Started by the CV32 with |
|---|---|---|---|
| CV32 | the control core that runs `main()` | fp32 | (it runs the code itself) |
| PULP cluster | 8 more CV32 cores sharing the tile's L1 | fp32 | a task (`pulp_run_task_with_params`) |
| Spatz | a vector core (RISC-V V extension) | fp16 | a task (`spatz_run_task_with_params`) |
| RedMulE | a matrix-multiplication engine | fp16 | a job (`mg_redmule_matmul`) |

The tests run on a single tile (`tiles=1`), so they simulate in a few seconds.

## Files

- `src/`: one test per file, run by the CV32: `src/ex2_1_offload.c` builds `test_ex2_1_offload`,
  and so on.
- `pulp_task/`: the tasks that run on the PULP cluster, one function per file.
- `spatz_task/`: the tasks that run on Spatz. Every test also includes the fp16 GEMM of the SDK
  (`magia-sdk/tests/spatz_on_magia/onnx_gemm`).
- `include/`: `engines.h` (helpers for the CV32 side), `ex2_params.h` (the parameter blocks passed
  to the PULP tasks), `kernels_fp32.h` (the fp32 GEMM and ReLU, used by both the CV32 and the PULP
  cores).

## Build and run

From the repo folder, inside the container:

```sh
make -C magia-sdk build tiles=1 test=test_ex2_1_offload \
     test_path=$PWD/tasks/02_compute_engines TEST_BUILD_BINARY_DIR=$PWD/magia-sdk/build/tasks
make -C magia-sdk run tiles=1 test=test_ex2_1_offload platform=gvsoc
```

Rebuild after every change, also to the files in `pulp_task/`: they are compiled into the test.

| Test | What it measures |
|---|---|
| `test_ex2_1_offload` | Cycles to start an (almost) empty job on each engine and see it finish |
| `test_ex2_2a_cv32_vs_pulp` | fp32 GEMM and ReLU: CV32 alone vs. the 8 PULP cores |
| `test_ex2_2b_redmule_vs_spatz` | fp16 GEMM: RedMulE vs. Spatz, MAC/cycle against the peak |
| `test_ex2_3_redmule_queue` | Two RedMulE jobs back to back vs. queued |

The code of this exercise is compiled without the CORE-V hardware loops (see `CMakeLists.txt`):
with them, this version of the compiler can produce wrong code after a loop.
