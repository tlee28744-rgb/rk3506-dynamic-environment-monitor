#!/usr/bin/env bash
set -u

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
runtime_dir="$(mktemp -d /tmp/rk3506-e2e.XXXXXX)"
socat_pid=""
app_pid=""

cleanup() {
    if [[ -n "${app_pid}" ]]; then
        kill "${app_pid}" 2>/dev/null || true
        wait "${app_pid}" 2>/dev/null || true
    fi
    if [[ -n "${socat_pid}" ]]; then
        kill "${socat_pid}" 2>/dev/null || true
        wait "${socat_pid}" 2>/dev/null || true
    fi
}
trap cleanup EXIT INT TERM

socat -d -d \
    PTY,raw,echo=0,link="${runtime_dir}/board" \
    PTY,raw,echo=0,link="${runtime_dir}/tester" \
    >"${runtime_dir}/socat.log" 2>&1 &
socat_pid=$!

for _ in $(seq 1 50); do
    if [[ -e "${runtime_dir}/board" && -e "${runtime_dir}/tester" ]]; then
        break
    fi
    sleep 0.1
done

if [[ ! -e "${runtime_dir}/board" || ! -e "${runtime_dir}/tester" ]]; then
    echo "virtual serial creation failed" >&2
    cat "${runtime_dir}/socat.log" >&2
    exit 1
fi

timeout 5s "${project_dir}/build-linux/board/rk3506_app" \
    --config "${project_dir}/config/config.ini" \
    --serial "${runtime_dir}/board" \
    --mock >"${runtime_dir}/app.log" 2>&1 &
app_pid=$!

timeout 4s python3 -u "${project_dir}/tests/protocol_test.py" \
    --serial "${runtime_dir}/tester" \
    --command backlight --value 1 \
    --drop-device-acks 2 \
    >"${runtime_dir}/test.log" 2>&1
test_result=$?

wait "${app_pid}" 2>/dev/null || true
app_pid=""

echo "=== protocol receiver ==="
cat "${runtime_dir}/test.log"
echo "=== board application ==="
cat "${runtime_dir}/app.log"

# timeout returns 124 after the planned observation window.
if [[ ${test_result} -ne 0 && ${test_result} -ne 124 ]]; then
    exit "${test_result}"
fi

device_count=$(grep -c 'id=0x01' "${runtime_dir}/test.log" || true)
environment_count=$(grep -c 'id=0x21' "${runtime_dir}/test.log" || true)
if [[ ${device_count} -lt 4 || ${environment_count} -lt 2 ]]; then
    echo "insufficient frames: device=${device_count} environment=${environment_count}" >&2
    exit 1
fi
if ! grep -q 'ACK func=0x01 success=True' "${runtime_dir}/test.log"; then
    echo "missing successful backlight ACK" >&2
    exit 1
fi
if ! grep -q 'control executed func=0x01 value=1 mock=1' "${runtime_dir}/app.log"; then
    echo "board did not execute backlight command" >&2
    exit 1
fi
if [[ $(grep -c 'device ACK timeout; retransmit seq=1' "${runtime_dir}/app.log" || true) -lt 2 ]]; then
    echo "device ACK retransmission was not observed twice" >&2
    exit 1
fi

echo "virtual_serial_e2e: PASS device=${device_count} environment=${environment_count} control_ack=1"
