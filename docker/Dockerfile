# MAGIA SDK container for the APAI26 MAGIA lab.
#
# Contents: magia-sdk + mgc, the CV32/Spatz clang toolchain (cv32-toolchain), GVSoC for the
# magia_v4 target (1x1, 2x2 and 4x4 meshes, see GVSOC_TILES), and the Python environment, every
# one pinned to the commits validated on 2026-12-14.
#
# Default: copy a prebuilt cv32-toolchain (same LLVM commit and build script) from a named context:
#   docker buildx build --load --build-context cv32-toolchain=<path/to/magia-sdk>/cv32-toolchain \
#       -t calindiaconu28/magia-apai26:2026-12-14 .
# To build the toolchain from source instead (about 1.5 h, no local files needed):
#   docker buildx build --load --build-arg TOOLCHAIN=source -t calindiaconu28/magia-apai26:2026-12-14 .
#   docker run -it --rm calindiaconu28/magia-apai26:2026-12-14
#   # then: make build tiles=2 test=test_helloworld && make run tiles=2 test=test_helloworld platform=gvsoc

# ---------------------------------------------------------------------------------------------
# Pins
# ---------------------------------------------------------------------------------------------
ARG UBUNTU=ubuntu:24.04
# prebuilt (needs --build-context cv32-toolchain=<dir>) or source
ARG TOOLCHAIN=prebuilt

# ---------------------------------------------------------------------------------------------
# base: what is needed both to build and to use the SDK (make, cmake, GVSoC build deps, Python)
# ---------------------------------------------------------------------------------------------
FROM ${UBUNTU} AS base
ENV DEBIAN_FRONTEND=noninteractive TZ=Europe/Rome
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential git ca-certificates curl wget cmake ninja-build pkg-config \
        python3 python3-venv python3-pip python3-dev \
        libsdl2-dev libsdl2-ttf-dev libsndfile1-dev rsync autoconf automake libtool texinfo \
        vim nano less file \
    && rm -rf /var/lib/apt/lists/*

# ---------------------------------------------------------------------------------------------
# toolchain: LLVM/clang with the CORE-V xcv* and Spatz extensions, compiler-rt and picolibc,
# EEESlab/llvm-project a2b25ab (branch xcv_support) built with scripts/build-cv32-toolchain.sh.
# ---------------------------------------------------------------------------------------------
FROM scratch AS toolchain-prebuilt
COPY --from=cv32-toolchain / /opt/cv32-toolchain

FROM base AS toolchain-source
ARG LLVM_COMMIT=a2b25ab4124f7bb9998a7ee0a1587723550ea8fc
ARG SDK_COMMIT=d93cc88eecbe6234d130f6122e722e51c5001e0d
ARG JOBS=12
ARG LINK_JOBS=2
RUN apt-get update && apt-get install -y --no-install-recommends meson \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /build
# The build script clones the tip of branch xcv_support: pre-clone the pinned commit instead
# (the script skips its own clone when LLVM_SRC exists).
RUN git init -q llvm-project && cd llvm-project \
    && git remote add origin https://github.com/EEESlab/llvm-project.git \
    && git fetch -q --depth 1 origin ${LLVM_COMMIT} && git checkout -q FETCH_HEAD
RUN curl -fsSL https://raw.githubusercontent.com/pulp-platform/magia-sdk/${SDK_COMMIT}/scripts/build-cv32-toolchain.sh \
        -o build-cv32-toolchain.sh && chmod +x build-cv32-toolchain.sh
RUN TOP=/build LLVM_SRC=/build/llvm-project PREFIX=/opt/cv32-toolchain JOBS=${JOBS} LINK_JOBS=${LINK_JOBS} \
        ./build-cv32-toolchain.sh \
    && rm -rf /build

FROM toolchain-${TOOLCHAIN} AS toolchain

# ---------------------------------------------------------------------------------------------
# sdk: magia-sdk + submodules, Python venv, GVSoC
# ---------------------------------------------------------------------------------------------
FROM base AS sdk
ARG SDK_COMMIT=d93cc88eecbe6234d130f6122e722e51c5001e0d
# The SDK pins mgc 2208b7c, which emits eu_redmule_init/eu_idma_init, no longer in the SDK HAL:
# use mgc main 58df00c, which fixes it.
ARG MGC_COMMIT=58df00c5b2d2b7051758261d7d6708e666ec7a75
ARG KERNELS_COMMIT=4e33d4157703caa4637577499c50b05087272233
ARG GVSOC_TILES="1 2 4"
ARG UV_VERSION=0.13.15
WORKDIR /app
RUN git clone -q https://github.com/pulp-platform/magia-sdk.git && cd magia-sdk \
    && git checkout -q ${SDK_COMMIT} \
    && git submodule update -q --init \
    && git -C kernels checkout -q ${KERNELS_COMMIT} \
    && git -C mgc fetch -q origin ${MGC_COMMIT} && git -C mgc checkout -q ${MGC_COMMIT}
WORKDIR /app/magia-sdk
# Python: same packages as `make gvsoc_uv`, at the versions validated (requirements.lock)
COPY requirements.lock /tmp/requirements.lock
RUN python3 -m venv gvsoc_venv \
    && gvsoc_venv/bin/pip install -q uv==${UV_VERSION} \
    && VIRTUAL_ENV=/app/magia-sdk/gvsoc_venv gvsoc_venv/bin/uv pip install -q --no-deps -r /tmp/requirements.lock \
    && VIRTUAL_ENV=/app/magia-sdk/gvsoc_venv gvsoc_venv/bin/uv pip install -q --no-deps . \
    && rm -rf /root/.cache /tmp/requirements.lock
# GVSoC at the commits pinned in scripts/deps.env, built for each mesh size in GVSOC_TILES
RUN . gvsoc_venv/bin/activate && make gvsoc_init \
    && for t in ${GVSOC_TILES}; do make gvsoc tiles=$t || exit 1; done \
    && rm -rf gvsoc/build

# ---------------------------------------------------------------------------------------------
# final image
# ---------------------------------------------------------------------------------------------
FROM base
ARG SDK_COMMIT=d93cc88eecbe6234d130f6122e722e51c5001e0d
COPY --from=sdk /app/magia-sdk /app/magia-sdk
COPY --from=toolchain /opt/cv32-toolchain /app/magia-sdk/cv32-toolchain
# Equivalent of `source gvsoc_venv/bin/activate && source scripts/setup_env.sh`
ENV MAGIA_SDK_HOME=/app/magia-sdk \
    MAGIA_SDK=/app/magia-sdk \
    MAGIA_RTL_DIR=/app \
    VIRTUAL_ENV=/app/magia-sdk/gvsoc_venv \
    PATH=/app/magia-sdk/gvsoc_venv/bin:/app/magia-sdk/cv32-toolchain/bin:/app/magia-sdk/gvsoc/install/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
WORKDIR /app/magia-sdk

# Smoke test: the image is only produced if hello world and an mgc-generated kernel build and pass.
COPY smoke_test.sh /usr/local/bin/magia-smoke-test
RUN chmod +x /usr/local/bin/magia-smoke-test && magia-smoke-test && rm -rf build gvsoc_work

LABEL org.opencontainers.image.title="magia-apai26" \
      org.opencontainers.image.description="MAGIA SDK + mgc + GVSoC + CV32 clang toolchain for the APAI26 MAGIA lab" \
      org.opencontainers.image.source="https://github.com/pulp-platform/magia-sdk" \
      org.opencontainers.image.revision="${SDK_COMMIT}"
CMD ["/bin/bash"]
