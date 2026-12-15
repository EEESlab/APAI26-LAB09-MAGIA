# APAI26-LAB09-MAGIA

In this lab you program [MAGIA](https://github.com/pulp-platform/MAGIA), a mesh of tiles with matrix
accelerators (RedMulE) and DMA engines, and simulate it with GVSoC. You use the
[MAGIA SDK](https://github.com/pulp-platform/magia-sdk) and mgc, a Python-syntax DSL that generates
the C code for each tile.

## Setup

Everything you need (SDK, compiler, GVSoC simulator, Python environment) is in the
`calindiaconu28/magia-apai26` Docker image. The SDK is in `/app/magia-sdk`.

**With VS Code:** open this folder (`code .`) and choose *Reopen in Container* (Dev Containers
extension). The SDK then shows up in the workspace as `magia-sdk/`, a symlink to `/app/magia-sdk`.
Your edits inside `magia-sdk/` stay in the container: *Rebuild Container* discards them.

**From a terminal:**

```sh
docker run -it --rm -v "$PWD":/workspace calindiaconu28/magia-apai26:2026-12-14
```

## First step: hello world on a 2x2 mesh

From the repo folder, inside the container:

```sh
tasks/00_hello_world/run.sh
```

It builds the SDK's `test_helloworld`, runs it in GVSoC and checks that each of the 4 tiles prints:

```
Hello world! 0xc100bac7
Hello world! -123
```

From the repo folder, the script runs these two commands (`-C` runs `make` in the SDK folder, so you
don't need to `cd` there):

```sh
make -C magia-sdk build tiles=2 test=test_helloworld
make -C magia-sdk run tiles=2 test=test_helloworld platform=gvsoc
```

`tiles=N` selects an NxN mesh: use the same value for `make build` and `make run`
(`run.sh N` does both). The image has GVSoC prebuilt for `tiles=1`, `2` and `4`.

## The Docker image

`docker/` holds the files the image is built from, with every component pinned to the commits
validated for this lab. See the comments at the top of `docker/Dockerfile`.
