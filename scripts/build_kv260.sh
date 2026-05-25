#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build-kv260"

if [[ "${1:-}" == "--install-deps" ]]; then
  sudo apt-get update
  sudo apt-get install -y build-essential cmake qtbase5-dev libqt5serialport5-dev libqt5printsupport5
fi

if ! ldconfig -p 2>/dev/null | grep -q "libvart-runner"; then
  echo "[WARN] libvart-runner was not found by ldconfig."
  echo "       Install/activate Vitis AI Runtime on the KV260 before building with DPU support."
fi

cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -DECG_ENABLE_VITIS_AI=ON
cmake --build "${BUILD_DIR}" -j"$(nproc)"

cat <<MSG

[OK] KV260/DPU build complete.
Run:
  ${BUILD_DIR}/ECGWSL

If the DPU model is in another location, set:
  export ECG_XMODEL_PATH=/path/to/ecg_1dcnn_2d_dpu.xmodel
MSG
