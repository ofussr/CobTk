# CobTk

Experimental Tcl/Tk graphical interface binding for GnuCOBOL, licensed under MIT.
CobTk exposes a COBOL API; the application does not need to write Tcl or C.
The current core supports nested containers, a dynamic registry, FIFO command
events and explicit-length UTF-8 strings. The API is not yet frozen.

## Architecture

```text
GnuCOBOL application
    -> COBOL facade (src/cobtk-api.cob + copybooks/cobtk.cpy)
    -> C bridge (src/cobtk.c)
    -> Tcl interpreter / Tk / ttk
    -> native window system
```

Tk draws widgets, manages layout and processes native events. CobTk translates
calls and returns application-defined events to COBOL. See [ARCHITECTURE.md](ARCHITECTURE.md)
and [API.md](API.md).

## Current features

- Root-window title, size and resizability.
- Label, Button, Entry, Checkbutton and nested Frame (ttk).
- Pack and Grid with fixed padding; independent geometry managers per container.
- Text, checked state, enabled state, focus and destruction of widgets/subtrees.
- Dynamic widget registry and FIFO event queue; legacy and extended event calls.
- Explicit-length strings, persistent failure diagnostics and explicit shutdown.

## Build on Windows

Install [MSYS2](https://www.msys2.org/), open **MSYS2 UCRT64** and update it:

```bash
pacman -Syu
```

If prompted to close the terminal, reopen UCRT64 and repeat the update.
Install the required toolchain:

```bash
pacman -S --needed \
    mingw-w64-ucrt-x86_64-gcc \
    mingw-w64-ucrt-x86_64-gnucobol \
    mingw-w64-ucrt-x86_64-tk \
    mingw-w64-ucrt-x86_64-pkgconf \
    mingw-w64-ucrt-x86_64-binutils
```

Verify with `cobc -V`, `gcc --version`, `pkg-config --modversion tk`.
From the repository root:

```bash
bash build.sh &&
bash tests/run-core.sh &&
bash tests/run-cobol.sh
```

`build.sh` builds `demo.exe` and `widgets.exe`; the COBOL test script also
builds `core-api.exe` and `nested.exe`. Run the demonstrations in UCRT64:

```bash
./build/demo.exe
./build/widgets.exe
./build/nested.exe
```

The core tests cover registry, hierarchy, FIFO events, the legacy API, strings,
diagnostics and shutdown. The COBOL integration test exercises the public facade.
Both test suites passed on Windows/MSYS2 UCRT64 for the core before portable
packaging was introduced. Re-run them after applying this revision.

## Run outside MSYS2

After the build and tests above:

```bash
bash package.sh && bash tests/run-portable.sh
```

The first command creates `dist/CobTk-win64/` containing executables, recursively
resolved non-system DLLs, matching Tcl/Tk script libraries, package version
inventory and license notices. The second runs the bundled COBOL integration
test from a relocated directory, with a restricted Windows-only PATH.

Open `dist/CobTk-win64/bin/nested.exe` from Explorer. Keep the entire folder
(including the marker and `lib/`) together when moving it. This is a portable
folder, not a single-file executable or an installer. The packaging changes
still require validation on Windows and a clean Windows machine without MSYS2.
See [PORTABLE.md](PORTABLE.md) for scope and redistribution limitations.

## Example: nested widgets

```cobol
identification division.
program-id. HELLO-COBTK.
data division.
working-storage section.
copy "cobtk.cpy".
01 FRAME-ID   pic s9(9) comp-5.
01 BUTTON-ID  pic s9(9) comp-5.
01 BTN-TEXT   pic x(8) value "Click me".
procedure division.
    call "CTK-INIT" using by reference CTK-STATUS
    if CTK-STATUS not = CTK-OK stop run end-if
    call "CTK-FRAME" using by value CTK-ROOT
        by reference FRAME-ID CTK-STATUS
    if CTK-STATUS not = CTK-OK stop run end-if
    call "CTK-PACK" using by value FRAME-ID
        by reference CTK-STATUS
    call "CTK-BUTTON-IN" using by value FRAME-ID
        by reference BTN-TEXT by value 8 1001
        by reference BUTTON-ID CTK-STATUS
    call "CTK-PACK" using by value BUTTON-ID
        by reference CTK-STATUS
    perform until CTK-RUNNING = CTK-FALSE
        call "CTK-NEXT-EVENT" using by reference CTK-EVENT CTK-RUNNING
        if CTK-RUNNING = CTK-TRUE and CTK-EVENT = 1001
            display "Clicked!"
        end-if
    end-perform
    call "CTK-SHUTDOWN"
    stop run.
```

The complete examples are in `examples/`. Applications should check every
returned status; the short example omits some checks for readability.

## Build your own application

Reuse the environment setup and bridge compilation from `build.sh`. Link the
COBOL facade and bridge with your own application (under UCRT64):

```bash
cobc -x -free -I copybooks path/to/application.cob \
    src/cobtk-api.cob build/cobtk.o $(pkg-config --libs tk) \
    -o build/application.exe
bash package.sh build/application.exe build/core-api.exe
```

The packaging script expects executables built with the same current toolchain.
It does not compile them. The integration test executable is optional for
custom packages but required by `tests/run-portable.sh`.

## Limitations

One interpreter and one GUI thread; one root window; no Toplevel, advanced
widgets, configurable layout, arbitrary keyboard/mouse bindings, timers, themes
API or dialogs yet. Strings are UTF-8 bytes with no automatic code-page conversion.
IDs are never reused in the process and are bounded by the signed integer range.
The bridge is linked directly into the application; there is no installed shared
CobTk library yet. Linux and macOS do not have validated build/distribution paths.

## License

CobTk is MIT-licensed; see [LICENSE](LICENSE). Third-party runtime dependencies
retain their own licenses. Copyright (c) 2026 Mikhail Mirushchenko.
