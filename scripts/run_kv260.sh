#!/usr/bin/env bash
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
APP="${ROOT_DIR}/build-kv260/ECGWSL"

if [[ ! -x "${APP}" ]]; then
  echo "[ERROR] KV260 build not found. Run scripts/build_kv260.sh first."
  exit 1
fi

if [[ -z "${ECG_XMODEL_PATH:-}" ]]; then
  export ECG_XMODEL_PATH="${ROOT_DIR}/models/ecg_1dcnn_2d_dpu.xmodel"
fi

exec "${APP}"
