#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT_DIR="${SCRIPT_DIR}/.."
"${SCRIPT_DIR}/build.sh"
mkdir -p "${ROOT_DIR}/dist"
"${ROOT_DIR}/build/packctl/packctl" build --in "${ROOT_DIR}/samples/docs" --out "${ROOT_DIR}/dist/wiki.pack"
"${ROOT_DIR}/build/packctl/packctl" verify --file "${ROOT_DIR}/dist/wiki.pack"
sudo "${ROOT_DIR}/build/packctl/packctl" mount --file "${ROOT_DIR}/dist/wiki.pack" --target "/mnt/wiki"
