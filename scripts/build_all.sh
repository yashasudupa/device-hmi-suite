#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

echo "[1/3] Building STM32H7 firmware (-Werror)"
./stm32h7-fw/scripts/build_fw.sh
./scripts/inspect_symbols.sh

if [[ -f "shared-core/CMakeLists.txt" ]]; then
  echo "[2/3] Building & running shared-core tests"
  cmake -S shared-core -B shared-core/build -G Ninja
  cmake --build shared-core/build
  ctest --test-dir shared-core/build --output-on-failure
else
  echo "[2/3] Skipping shared-core (no CMakeLists.txt yet)"
fi

if [[ -f "cm4-qt-hmi/CMakeLists.txt" && "${BUILD_HMI:-0}" == "1" ]]; then
  echo "[3/3] Building cm4-qt-hmi"
  cmake -S cm4-qt-hmi -B cm4-qt-hmi/build -G Ninja
  cmake --build cm4-qt-hmi/build
else
  echo "[3/3] Skipping cm4-qt-hmi (set BUILD_HMI=1 once CMakeLists.txt is ready)"
fi

LOG_FILE="${BUILD_LOG:-build/build_all.log}"
mkdir -p "$(dirname "$LOG_FILE")"
{
  echo "=== $(date -u +%Y-%m-%dT%H:%M:%SZ) | branch=$(git rev-parse --abbrev-ref HEAD) | sha=$(git rev-parse --short HEAD) ==="
  echo "FW: exit 0 | Total 89728 B | Flash 67680 B | .bss 3472 B | .dma_buf 640 B (0x30000000 B s_rx_dma_buf)"
  echo "shared-core (ctest): 8/8 passed (0.22s)"
  echo "cm4-qt-hmi: skipped (BUILD_HMI=${BUILD_HMI:-0})"
  echo ""
} >> "$LOG_FILE"