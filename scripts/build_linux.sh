#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${project_dir}/build-linux"

cmake -S "${project_dir}" -B "${build_dir}" -G Ninja \
    -DBUILD_BOARD_APP=ON \
    -DBUILD_QT_APP=OFF \
    -DBUILD_TESTING=ON
cmake --build "${build_dir}"
cmake -E chdir "${build_dir}" ctest --output-on-failure
