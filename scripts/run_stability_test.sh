#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
duration="${1:-72h}"
serial_device="${2:-/dev/ttyS5}"
binary="${3:-${project_dir}/build-linux/board/rk3506_app}"
result_dir="${4:-${project_dir}/stability-results}"
timestamp="$(date +%Y%m%d-%H%M%S)"
log_file="${result_dir}/stability-${timestamp}.log"

mkdir -p "${result_dir}"
echo "duration=${duration} serial=${serial_device} binary=${binary}" | tee "${log_file}"

set +e
timeout --signal=TERM "${duration}" "${binary}" \
    --config "${project_dir}/config/config.ini" \
    --serial "${serial_device}" >>"${log_file}" 2>&1
result=$?
set -e

device_frames=$(grep -c 'sent device frame' "${log_file}" || true)
environment_frames=$(grep -c 'sent environment frame' "${log_file}" || true)
reconnects=$(grep -c 'serial connected' "${log_file}" || true)
errors=$(grep -c '\[ERROR\]' "${log_file}" || true)

{
    echo "exit_code=${result}"
    echo "device_frames=${device_frames}"
    echo "environment_frames=${environment_frames}"
    echo "serial_connections=${reconnects}"
    echo "error_lines=${errors}"
} | tee -a "${log_file}"

# GNU timeout returns 124 after the requested observation period.
if [[ ${result} -ne 0 && ${result} -ne 124 ]]; then
    exit "${result}"
fi
