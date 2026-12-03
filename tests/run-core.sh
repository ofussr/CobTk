#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
cc=${CC:-gcc}
"$cc" -std=c99 -Wall -Wextra -Wpedantic -g $(pkg-config --cflags tk) tests/core.c $(pkg-config --libs tk) -o build/core-test
if [[ -z "${DISPLAY:-}" && "$(uname -s)" == Linux* ]] && command -v xvfb-run >/dev/null; then
    xvfb-run -a ./build/core-test
else
    ./build/core-test
fi
