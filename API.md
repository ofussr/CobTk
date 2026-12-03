# CobTk API reference

Experimental public interface in `src/cobtk-api.cob`. All integer arguments use
`PIC S9(9) COMP-5`. All calls use `CALL "CTK-..." USING ...`. The copybook
`copybooks/cobtk.cpy` declares public constants and common status/event variables.

## Constants

| Constant | Value | Meaning |
| --- | ---: | --- |
| CTK-OK | 0 | Success |
| CTK-ERROR | 1 | Operation failed |
| CTK-BUFFER-TOO-SMALL | 2 | Output capacity too small |
| CTK-FALSE | 0 | False |
| CTK-TRUE | 1 | True |
| CTK-ROOT | 0 | Root-window parent ID |
| CTK-EVENT-COMMAND | 1 | Button/checkbutton command event |

`CTK-STATUS`, `CTK-RUNNING` and `CTK-EVENT` are working-storage variables in the
copybook. V = `BY VALUE`, R = `BY REFERENCE`. Argument order is significant.

## Runtime and window

| Call | Arguments (in order) | Behavior |
| --- | --- | --- |
| CTK-INIT | status R | Initialize the single interpreter and root window. |
| CTK-SHUTDOWN | none | Release the runtime, queued events and registry. |
| CTK-TITLE | text R, byte length V, status R | Set root title. |
| CTK-WINDOW-SIZE | width V, height V, status R | Set positive root dimensions. |
| CTK-RESIZABLE | horizontal V, vertical V, status R | Nonzero flags enable resizing. |

After the root closes, call shutdown before initializing again. Widget handles
from a previous session never become valid again during the same process.

## Widget creation

| Call | Arguments (in order) |
| --- | --- |
| CTK-LABEL | text R, length V, widget ID R, status R |
| CTK-BUTTON | text R, length V, event ID V, widget ID R, status R |
| CTK-ENTRY | text R, length V, widget ID R, status R |
| CTK-CHECKBUTTON | text R, length V, event ID V, widget ID R, status R |
| CTK-FRAME | parent ID V, widget ID R, status R |
| CTK-LABEL-IN | parent ID V, text R, length V, widget ID R, status R |
| CTK-BUTTON-IN | parent ID V, text R, length V, event ID V, widget ID R, status R |
| CTK-ENTRY-IN | parent ID V, text R, length V, widget ID R, status R |
| CTK-CHECKBUTTON-IN | parent ID V, text R, length V, event ID V, widget ID R, status R |

A successful creation returns a positive widget ID; failure returns -1 and
CTK-ERROR. The original four creation calls implicitly use CTK-ROOT. A parent
must be CTK-ROOT or a live Frame. Frame can contain other frames. Entry accepts
zero initial length. Event IDs are application-defined integers including zero.

```cobol
call "CTK-FRAME" using by value CTK-ROOT
    by reference FRAME-ID CTK-STATUS
call "CTK-BUTTON-IN" using by value FRAME-ID
    by reference BUTTON-TEXT by value BUTTON-LENGTH BUTTON-EVENT
    by reference BUTTON-ID CTK-STATUS
```

## Layout

| Call | Arguments (in order) |
| --- | --- |
| CTK-PACK | widget ID V, status R |
| CTK-GRID | widget ID V, row V, column V, status R |

Pack uses fixed padding (12 horizontal, 8 vertical pixels); Grid uses fixed
padding (8 horizontal, 6 vertical pixels) and nonnegative zero-based coordinates.
The geometry manager acts inside the widget's parent. Do not mix Pack and Grid
within the same parent; different containers may use different managers.

## Values and lifetime

| Call | Arguments (in order) |
| --- | --- |
| CTK-SET-TEXT | widget ID V, text R, byte length V, status R |
| CTK-GET-TEXT | widget ID V, output buffer R, capacity V, actual length R, status R |
| CTK-SET-CHECKED | widget ID V, flag V, status R |
| CTK-GET-CHECKED | widget ID V, flag R, status R |
| CTK-SET-ENABLED | widget ID V, flag V, status R |
| CTK-FOCUS | widget ID V, status R |
| CTK-DESTROY | widget ID V, status R |

Text calls support Label, Button, Entry and Checkbutton, not Frame. Entry's
text may be changed programmatically while disabled. Check calls apply only to
Checkbutton; nonzero flags select/enable and reads return 0 or 1. Destroying a
container invalidates its child handles recursively. The root is not an ordinary
widget ID and cannot be passed to widget operations.

## Events

| Call | Arguments (in order) |
| --- | --- |
| CTK-NEXT-EVENT | event ID R, running R |
| CTK-NEXT-EVENT-EX | event ID R, source widget ID R, event type R, running R, status R |

Both block until an event is available or the root closes. The queue is FIFO;
queued events may refer to a destroyed widget and are drained after the root
closes. Extended return: success + running TRUE means a command event was
returned; success + running FALSE means normal termination; error + running
FALSE means the runtime is unavailable or event retrieval failed. The legacy
call exposes no separate status. Only command events are implemented.

```cobol
call "CTK-NEXT-EVENT-EX" using by reference
    CTK-EVENT SOURCE-ID EVENT-TYPE CTK-RUNNING CTK-STATUS
```

## Diagnostics and strings

`CTK-LAST-ERROR`: output buffer R, capacity V, actual length R, status R.
It returns the last recorded failure (including Tcl/Tk initialization failure),
not the interpreter's most recent result. Successful calls preserve that
message; initialization/shutdown clear it. A short buffer returns status 2 and
required length without writing partial text.

All lengths and capacities are byte counts. The caller must pass the real size
of the storage referenced; the C bridge cannot verify the allocation. There is
no fixed 4096-byte facade limit. Negative lengths and invalid buffer combinations
are rejected. Output is neither padded nor NUL-terminated. Supply UTF-8 bytes;
there is no automatic conversion from a COBOL runtime code page.
