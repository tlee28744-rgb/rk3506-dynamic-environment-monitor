#!/usr/bin/env bash
set -euo pipefail

runtime_dir="${TMPDIR:-/tmp}/rk3506-monitor-${USER}"
mkdir -p "${runtime_dir}"

board_link="${runtime_dir}/board-tty"
tester_link="${runtime_dir}/tester-tty"
rm -f -- "${board_link}" "${tester_link}"

echo "Creating virtual serial pair:"
echo "  board:  ${board_link}"
echo "  tester: ${tester_link}"
echo "Keep this process running; press Ctrl+C to stop."

exec socat -d -d \
    PTY,raw,echo=0,link="${board_link}" \
    PTY,raw,echo=0,link="${tester_link}"
