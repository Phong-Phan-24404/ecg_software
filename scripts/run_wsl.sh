#!/usr/bin/env bash
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
APP="${ROOT_DIR}/build/ECGWSL"

if [[ ! -x "${APP}" ]]; then
  "${ROOT_DIR}/scripts/build_wsl.sh"
fi

exec "${APP}"
