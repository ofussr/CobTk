# Core alpha development note

The first local core trial introduced the dynamic widget registry, nested Frame
containers, FIFO command events, persistent error diagnostics, explicit-length
strings, Tcl-backed entry/checkbutton values and tests. The original public
signatures remain compatible. The core C test and COBOL integration test passed
on Windows/MSYS2 UCRT64 during the user validation of the first archive.

The subsequent portable-packaging revision adds a Windows-only resource-path
bootstrap, `package.sh`, a relocated smoke test and updated documentation.
Repeat both original tests before testing the bundle. This revision has not
been compiled or run under Windows by the authoring environment.

For current behavior, use README.md, API.md, ARCHITECTURE.md and PORTABLE.md.

The corrected full source archive restores LICENSE, build.sh and both original
examples verbatim from the repository. Packaging now checks required project
files before creating its temporary directory and reports staging failures.
The C and COBOL implementation is unchanged from the portable-packaging trial.
