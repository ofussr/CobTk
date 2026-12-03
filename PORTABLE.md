# Portable Windows bundle (experimental)

Target: Windows 10/11 x64, native UCRT64 executables built against the same
MSYS2 toolchain. The build host needs MSYS2. The goal is to remove this
requirement on the target machine for the bundled examples.

From the repository root, build and test before packaging:

```bash
bash build.sh &&
bash tests/run-core.sh &&
bash tests/run-cobol.sh &&
bash package.sh && bash tests/run-portable.sh
```

Layout:

```text
CobTk-win64/
    .cobtk-portable
    bin/                 # demo, widgets, nested, core-api and imported DLLs
    lib/                 # matching Tcl/Tk scripts and standard modules
    licenses/            # CobTk license and available package notices
    share/gnucobol/config/runtime.cfg  # if present in toolchain
    PACKAGES.txt         # exact package versions
    portable-smoke.ps1
    README.md
```

Double-click `bin/nested.exe` (or the other demos) in Explorer. Move or archive
the whole folder; do not move the executable by itself. A console window may
still appear because the examples are console-subsystem executables.

The source archive includes LICENSE, build.sh and all examples. The packager
checks required project files and executable inputs before staging a new bundle.
A failed packaging attempt leaves the previous complete bundle untouched and
cleans only its own temporary staging directory.

The script scans ordinary PE imports recursively. It deliberately omits Windows
system DLLs and API-set DLLs, rejects MSYS/Cygwin dependencies and stops on an
unresolved import. It does not discover arbitrary DLLs loaded dynamically by
application code, nor package extra Tcl extensions, database modules or data
files used by custom applications. The optional GnuCOBOL runtime configuration
is provided for applications that explicitly select it (COB_RUNTIME_CONFIG);
the bundled demos do not require a custom runtime configuration.

The smoke test copies the directory to a temporary path with spaces, removes
MSYS2 from PATH, clears common Tcl/Tk/GnuCOBOL override variables, runs the
bundled integration test from a different working directory and checks its
exit status and PASS message. It does not change system PATH. To complete
validation, also test the entire folder on a clean Windows x64 machine or VM
without MSYS2. The packaging and Windows-only bootstrap have not yet been
executed on a Windows machine at the time of this revision.

## Redistribution

The bundle is for local testing. The license of CobTk does not replace the
licenses of GnuCOBOL, Tcl/Tk or other copied components. The script records
package versions and copies available license files from MSYS2; this alone
may not fulfill all obligations for distributing binaries. Before public
binary distribution, review every package in PACKAGES.txt and provide required
notices and corresponding source or source offers as applicable. Do not commit
`build/` or `dist/` to the source repository.
