#!/usr/bin/env bash
# Assemble a relocatable UCRT64 application directory from existing executables.
set -euo pipefail
cd "$(dirname "$0")"
fail() { printf 'ERROR: %s\n' "$*" >&2; exit 1; }
# Check project inputs before touching the distribution directory.
for required in LICENSE PORTABLE.md tests/portable-smoke.ps1; do
    [[ -s $required ]] || fail "Missing project file: $required (extract the full CobTk source archive)."
done
dest=dist/CobTk-win64
if [[ -e $dest || -L $dest ]]; then
    [[ ! -L $dest && -d $dest && -f $dest/.cobtk-portable ]] || fail "Refusing to overwrite unrelated $dest"
fi
[[ ${MSYSTEM:-} == UCRT64 && ${MINGW_PREFIX:-} == /ucrt64 ]] || fail 'Use MSYS2 UCRT64.'
for cmd in objdump pacman pkg-config cygpath awk; do
    command -v "$cmd" >/dev/null || fail "Required tool missing: $cmd"
done
prefix=$MINGW_PREFIX
winroot=$(cygpath -u "${SYSTEMROOT:-${SystemRoot:-C:\Windows}}")
system32="$winroot/System32"
[[ -d $system32 ]] || fail "Cannot find Windows System32: $system32"
if (( $# == 0 )); then
    set -- build/demo.exe build/widgets.exe build/nested.exe build/core-api.exe
fi
for exe in "$@"; do
    [[ -f $exe && ${exe,,} == *.exe ]] || fail "Build executable first: $exe"
done
# Tcl/Tk script libraries must match the linked toolchain's major/minor versions.
tcl_ver=$(pkg-config --modversion tcl | awk -F. '{print $1 "." $2}')
tk_ver=$(pkg-config --modversion tk | awk -F. '{print $1 "." $2}')
[[ -f $prefix/lib/tcl$tcl_ver/init.tcl ]] || fail "Missing Tcl $tcl_ver scripts"
[[ -f $prefix/lib/tk$tk_ver/tk.tcl ]] || fail "Missing Tk $tk_ver scripts"
mkdir -p dist
stage=$(mktemp -d dist/.cobtk-win64.XXXXXX)
cleanup() {
    local rc=$?
    if (( rc != 0 )); then
        printf 'ERROR: Packaging failed (exit %s); no new bundle was installed. Removing temporary staging directory only.\n' "$rc" >&2
    fi
    rm -rf -- "$stage"
    return "$rc"
}
trap cleanup EXIT
mkdir -p "$stage/bin" "$stage/lib" "$stage/licenses"
touch "$stage/.cobtk-portable"
cp -RL "$prefix/lib/tcl$tcl_ver" "$prefix/lib/tk$tk_ver" "$stage/lib/"
# Tcl 8.x ships additional standard .tm modules here.
[[ ! -d $prefix/lib/tcl8 ]] || cp -RL "$prefix/lib/tcl8" "$stage/lib/"
# Keep the optional GnuCOBOL runtime configuration for applications that need it.
if [[ -f $prefix/share/gnucobol/config/runtime.cfg ]]; then
    mkdir -p "$stage/share/gnucobol/config"
    cp "$prefix/share/gnucobol/config/runtime.cfg" "$stage/share/gnucobol/config/"
fi
cp LICENSE "$stage/licenses/CobTk-MIT.txt"
declare -A seen=() owners=()
queue=()
remember_owner() {
    local package
    package=$(pacman -Qoq "$1") || fail "Cannot identify package for $1"
    [[ -n $package ]] || fail "Cannot identify package for $1"
    owners["$package"]=1
}
remember_owner "$prefix/lib/tcl$tcl_ver/init.tcl"
remember_owner "$prefix/lib/tk$tk_ver/tk.tcl"
for exe in "$@"; do
    name=${exe##*/}; key=${name,,}
    [[ ! ${seen[$key]+yes} ]] || fail "Duplicate executable name: $name"
    cp "$exe" "$stage/bin/$name"
    seen["$key"]=1
    queue+=("$stage/bin/$name")
done
# Include any native extensions inside the copied script libraries in the scan.
while IFS= read -r -d '' dll; do queue+=("$dll"); done < <(find "$stage/lib" -type f -iname '*.dll' -print0)
# Follow the PE import table recursively; copy no OS DLLs and no MSYS runtime.
for ((i=0; i<${#queue[@]}; i++)); do
    binary=${queue[i]}
    imports=$(objdump -p "$binary") || fail "Cannot inspect PE file: $binary"
    while IFS= read -r dll; do
        [[ -n $dll ]] || continue
        key=${dll,,}
        [[ $dll != */* && $dll != *\\* && $key == *.dll ]] || fail "Invalid import name: $dll"
        [[ $key != msys-*.dll && $key != cygwin1.dll ]] || fail "Not a native UCRT64 binary: $dll"
        [[ ! ${seen[$key]+yes} ]] || continue
        case "$key" in api-ms-win-*.dll|ext-ms-win-*.dll) continue;; esac
        [[ ! -f $system32/$dll ]] || continue
        source="$prefix/bin/$dll"
        [[ -f $source ]] || fail "Unresolved dependency $dll (imported by ${binary##*/})"
        cp "$source" "$stage/bin/$dll"
        remember_owner "$source"
        seen["$key"]=1
        queue+=("$stage/bin/$dll")
        printf 'Bundled %s\n' "$dll"
    done < <(printf '%s\n' "$imports" | awk '/DLL Name:/ {sub(/^.*DLL Name:[[:space:]]*/, ""); sub(/\r$/, ""); print}')
done
# Keep package identities and all installed license files for copied dependencies.
# This inventory is not a substitute for fulfilling source-distribution obligations.
{
    printf '# MSYS2 UCRT64 package versions\n'
    for package in "${!owners[@]}"; do pacman -Q "$package"; done | sort
} > "$stage/PACKAGES.txt"
for package in "${!owners[@]}"; do
    listing=$(pacman -Qlq "$package") || fail "Cannot list files of $package"
    while IFS= read -r path; do
        [[ $path == "$prefix/share/licenses/"* && -f $path ]] || continue
        relative=${path#"$prefix/share/licenses/"}
        mkdir -p "$stage/licenses/$package/$(dirname "$relative")"
        cp -L "$path" "$stage/licenses/$package/$relative"
    done <<< "$listing"
done
cp PORTABLE.md "$stage/README.md"
cp tests/portable-smoke.ps1 "$stage/portable-smoke.ps1"
# Replace only our own previous output, never a partial bundle on failure.
if [[ -e $dest || -L $dest ]]; then
    [[ ! -L $dest && -d $dest && -f $dest/.cobtk-portable ]] || fail "Refusing to overwrite unrelated $dest"
    backup=$(mktemp -d dist/.cobtk-old.XXXXXX)
    rmdir "$backup"
    mv "$dest" "$backup"
    if ! mv "$stage" "$dest"; then mv "$backup" "$dest"; fail 'Cannot install staged bundle'; fi
    rm -rf -- "$backup"
else
    mv "$stage" "$dest"
fi
trap - EXIT
printf '\nPortable folder: %s\n' "$dest"
printf 'Run: bash tests/run-portable.sh\n'
