#!/bin/sh
# Apple silicon, native STEP build. All dependencies stay in the project.
set -eu
cd "$(dirname "$0")/.."
if [ "$(uname -s)" != Darwin ] || [ "$(uname -m)" != arm64 ]; then
    printf '%s\n' 'This helper targets native Apple silicon. See README.md for the general CMake build.' >&2
    exit 2
fi
if ! command -v cmake >/dev/null && [ -x /opt/homebrew/opt/cmake/bin/cmake ]; then
    PATH="/opt/homebrew/opt/cmake/bin:$PATH"
    export PATH
fi
command -v cmake >/dev/null || { echo 'CMake 3.24 or later is required.' >&2; exit 2; }
if [ ! -f .deps/cad/lib/cmake/opencascade/OpenCASCADEConfig.cmake ]; then
    mkdir -p .deps
    archive=$(mktemp "$PWD/.deps/micromamba.XXXXXX")
    trap 'rm -f "$archive"' EXIT
    curl --fail --show-error --location --retry 2 \
      https://conda.anaconda.org/conda-forge/osx-arm64/micromamba-2.10.0-1.tar.bz2 -o "$archive"
    digest=$(shasum -a 256 "$archive" | cut -d' ' -f1)
    test "$digest" = 9288bb5412a65b1f71ee0651292750fe53c91bd49561707a5d4d164d6afdeb6f || {
        echo 'Unexpected micromamba digest.' >&2
        exit 1
    }
    tar -xjf "$archive" -C .deps bin/micromamba
    .deps/bin/micromamba --no-rc --root-prefix "$PWD/.deps/mamba" create -y \
      --prefix "$PWD/.deps/cad" -c conda-forge 'occt=7.9.3=novtk_h1713e6e_103'
fi
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DP2_STEP=ON
cmake --build build --parallel "${JOBS:-6}"
ctest --test-dir build --output-on-failure
