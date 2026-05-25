#!/usr/bin/env bash
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${ROOT_DIR}/ecg_kv260_source_package.tar.gz"

tar \
  --exclude='./build' \
  --exclude='./build-kv260' \
  --exclude='./.git' \
  -czf "${OUT}" \
  -C "${ROOT_DIR}" .

echo "[OK] Created ${OUT}"
