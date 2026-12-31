#!/usr/bin/env bash
set -euo pipefail

UI_PORT="${UI_PORT:-/tmp/tty_ui}"
STM_PORT="${STM_PORT:-/tmp/tty_stm32}"
FRAMES="${FRAMES:-10}"
RECOVERY_FRAMES="${RECOVERY_FRAMES:-5}"
INCLUDE_FRAG="${INCLUDE_FRAG:-0}"
IDLE_TIMEOUT="${IDLE_TIMEOUT:-1.5}"

TS="$(date +%Y%m%d_%H%M%S)"
LOG="artifacts/bench/pty_fault_replay_${TS}.log"
mkdir -p artifacts/bench

# Drain stale PTY bytes from prior runs so counts reflect this replay only.
python3 - "$UI_PORT" <<'PY'
import os, select, sys, time
fd = os.open(sys.argv[1], os.O_RDONLY | os.O_NONBLOCK)
try:
    deadline = time.monotonic() + 0.3
    while time.monotonic() < deadline:
        r, _, _ = select.select([fd], [], [], 0.05)
        if not r:
            break
        try:
            data = os.read(fd, 4096)
            if not data:
                break
        except BlockingIOError:
            break
finally:
    os.close(fd)
PY

READER_ARGS=(
  --port "$UI_PORT"
  --expected-frames "$FRAMES"
  --recovery-frames "$RECOVERY_FRAMES"
  --idle-timeout "$IDLE_TIMEOUT"
  --out "$LOG"
)
if [[ "$INCLUDE_FRAG" -eq 1 ]]; then
  READER_ARGS+=(--include-frag)
fi

python3 scripts/assert_pty_ui.py "${READER_ARGS[@]}" &
READER_PID=$!

sleep 0.2
set +e
python3 scripts/replay_uart_faults.py --port "$STM_PORT" --frames "$FRAMES"
REPLAY_RC=$?
wait "$READER_PID"
READER_RC=$?
set -e

{
  echo "replay_exit_code=${REPLAY_RC}"
  echo "reader_exit_code=${READER_RC}"
} >> "$LOG"

cat "$LOG"

if [[ "$REPLAY_RC" -ne 0 || "$READER_RC" -ne 0 ]]; then
  exit 1
fi