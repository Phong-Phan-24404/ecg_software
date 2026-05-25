#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"

if [[ "${1:-}" == "--install-deps" ]]; then
  sudo apt-get update
  sudo apt-get install -y build-essential cmake qtbase5-dev libqt5serialport5-dev libqt5printsupport5
fi

cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -DECG_ENABLE_VITIS_AI=OFF
cmake --build "${BUILD_DIR}" -j"$(nproc)"

cat <<MSG

[OK] WSL/development build complete.
Run:
  ${BUILD_DIR}/ECGWSL

Note: this build uses WSL simulation for the AI classifier.
MSG
