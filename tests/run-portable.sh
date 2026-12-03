#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
[[ ${MSYSTEM:-} == UCRT64 ]] || { echo 'Use MSYS2 UCRT64.' >&2; exit 1; }
script=dist/CobTk-win64/portable-smoke.ps1
[[ -f $script ]] || { echo 'Run bash package.sh first.' >&2; exit 1; }
MSYS2_ARG_CONV_EXCL='*' powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$(cygpath -w "$script")"
