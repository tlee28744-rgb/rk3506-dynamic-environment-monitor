#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
runtime_dir="${TMPDIR:-/tmp}/rk3506-monitor-${USER}"
serial_device="${1:-${runtime_dir}/board-tty}"

exec "${project_dir}/build-linux/board/rk3506_app" \
    --config "${project_dir}/config/config.ini" \
    --serial "${serial_device}" \
    --mock
