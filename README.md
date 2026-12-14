# APAI26-LAB09-MAGIA

In this lab you program [MAGIA](https://github.com/pulp-platform/MAGIA), a mesh of tiles with matrix
accelerators (RedMulE) and DMA engines, and simulate it with GVSoC. You use the
[MAGIA SDK](https://github.com/pulp-platform/magia-sdk) and mgc, a Python-syntax DSL that generates
the C code for each tile.

## Setup

Everything you need (SDK, compiler, GVSoC simulator, Python environment) is in the
`calindiaconu28/magia-apai26` Docker image. The SDK is in `/app/magia-sdk`.

**With VS Code:** open this folder and choose *Reopen in Container* (Dev Containers extension).

**From a terminal:**

```sh
docker run -it --rm -v "$PWD":/workspace calindiaconu28/magia-apai26:2026-12-14
```

## First step: hello world on a 2x2 mesh

```sh
cd /app/magia-sdk
make build tiles=2 test=test_helloworld
make run tiles=2 test=test_helloworld platform=gvsoc
```

Each of the 4 tiles prints:

```
Hello world! 0xc100bac7
Hello world! -123
```

`tiles=N` selects an NxN mesh: use the same value for `make build` and `make run`. The image has
GVSoC prebuilt for `tiles=1`, `2` and `4`.

## The Docker image

`docker/` holds the files the image is built from, with every component pinned to the commits
validated for this lab. See the comments at the top of `docker/Dockerfile`.
