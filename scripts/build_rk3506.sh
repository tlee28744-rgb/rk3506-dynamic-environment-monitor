#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${project_dir}/build-rk3506"

cmake -S "${project_dir}" -B "${build_dir}" \
    -DCMAKE_TOOLCHAIN_FILE="${project_dir}/cmake/toolchains/rk3506-armhf.cmake" \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_BOARD_APP=ON \
    -DBUILD_QT_APP=OFF \
    -DBUILD_TESTING=OFF

cmake --build "${build_dir}" --parallel
file "${build_dir}/board/rk3506_app"
