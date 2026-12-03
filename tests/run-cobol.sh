#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ -n "${MINGW_PREFIX:-}" ]] && command -v cygpath >/dev/null; then
    export COB_CONFIG_DIR="$(cygpath -w "$MINGW_PREFIX/share/gnucobol/config")"
    export COB_COPY_DIR="$(cygpath -w "$MINGW_PREFIX/share/gnucobol/copy")"
    export COB_LIBRARY_PATH="$(cygpath -w "$MINGW_PREFIX/lib/gnucobol")"
fi
mkdir -p build
${CC:-gcc} -std=c99 -Wall -Wextra -O2 -c src/cobtk.c -o build/cobtk.o $(pkg-config --cflags tk)
ext=""
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*|UCRT*) ext=.exe;; esac
for target in tests/core-api examples/nested; do
    cobc -x -free -I copybooks "$target.cob" src/cobtk-api.cob build/cobtk.o $(pkg-config --libs tk) -o "build/${target##*/}$ext"
done
if [[ -z "${DISPLAY:-}" && "$(uname -s)" == Linux* ]] && command -v xvfb-run >/dev/null; then
    xvfb-run -a "./build/core-api$ext"
else
    "./build/core-api$ext"
fi
printf 'Interactive example: ./build/nested%s\n' "$ext"
