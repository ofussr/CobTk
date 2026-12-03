# CobTk architecture

CobTk is a thin interoperability layer, not a GUI renderer. Tk and ttk own
widget drawing, geometry, event dispatch and native window integration.

## Layers

1. GnuCOBOL application: public `CTK-*` calls and copybook constants.
2. COBOL facade (`src/cobtk-api.cob`): stable call signatures, explicit ABI,
   conversion of creation results into status and output handle.
3. C bridge (`src/cobtk.c`): one Tcl interpreter, active widget registry,
   command events, text/state operations and diagnostics.
4. Tcl/Tk: native windows, thematic widgets, layout and event loop.

The bridge uses Tcl object commands rather than concatenating application text
into Tcl scripts. The Windows portable bootstrap is a fixed internal Tcl script;
it derives resource paths from the executable, not caller text.

## Widget registry and hierarchy

Root ID 0 is reserved as a parent. Active widget records hold an integer ID,
widget type and Tk path. A dynamically resized sorted array is searched by
binary search. IDs increase monotonically across initialization cycles, so stale
handles cannot alias another widget. The array grows with peak simultaneous
widgets; it is bounded by available memory and the signed integer ID range.

Child paths incorporate their parent's path, e.g. `.ctk1.ctk2`. A Frame can
contain other widgets and frames; the four legacy creation functions select
the root implicitly. Tk DestroyNotify removes active records and associated
per-widget variables, including when a parent is destroyed. Shutdown releases
all remaining records and queued events.

## Events

Tk button/checkbutton callbacks invoke `cobtk_emit` with event ID and widget ID.
The bridge stores records in a dynamically allocated singly linked FIFO queue.
The extended API exposes event ID, source ID, type, running flag and status;
the legacy API returns only event ID and running flag. The loop invokes
`Tcl_DoOneEvent(TCL_ALL_EVENTS)` until a queued event exists or Tk closes.
Queued events retain historical source IDs and can outlive widgets. The model
is single-threaded; do not call the runtime from other threads.

## Strings, state and errors

COBOL passes addresses plus explicit lengths, not C strings. Output functions
return required byte counts and never truncate silently. Text is UTF-8; the
caller owns the buffers and must provide correct lengths. Entry and Checkbutton
use dedicated Tcl variables to keep programmatic and GUI state consistent.
Failures save a diagnostic independent of the current Tcl result; success does
not overwrite it. Shutdown clears diagnostics and frees runtime resources.

## Build and portable distribution

The C bridge is linked with the COBOL facade into each executable. Windows
builds use MSYS2 UCRT64 with GCC, GnuCOBOL and Tcl/Tk; `pkg-config` supplies
Tk compile and link options. The source remains in one C module for now.

`package.sh` stages executable files, recursively scans PE imports using
`objdump`, copies non-system runtime DLLs from the same UCRT64 prefix and copies
matching script libraries. It fails on unresolved dependencies. The layout is
`bin/` next to `lib/`, with a `.cobtk-portable` marker in the bundle root. On
Windows, if that marker exists two levels above the executable, the bridge
sets Tcl/Tk library paths before initialization and refuses missing bootstrap
scripts. Without a marker the usual installed-runtime behavior is retained.

The portable smoke test relocates the bundle and launches the integration test
with a restricted Windows-only PATH. This is not a substitute for testing on a
clean Windows installation. The PE import scan does not discover arbitrary
runtime-loaded plugins. See PORTABLE.md for details.

## Future direction

Separate core modules as the API grows; add layout options, toplevel windows,
widgets, general event bindings, styling and themes, dialogs, portable build
support, installed library packaging and CI. The current API is experimental.
