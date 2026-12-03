identification division.
program-id. COBTK-CORE-TEST.
data division.
working-storage section.
copy "cobtk.cpy".
01 FRAME-ID       pic s9(9) comp-5.
01 NESTED-ID      pic s9(9) comp-5.
01 ENTRY-ID       pic s9(9) comp-5.
01 CHECK-ID       pic s9(9) comp-5.
01 BAD-ID         pic s9(9) comp-5.
01 VALUE-OUT      pic s9(9) comp-5.
01 OUT-LENGTH     pic s9(9) comp-5.
01 TEXT-IN        pic x(12) value "Hello COBOL!".
01 TEXT-OUT       pic x(32) value spaces.
01 CHECK-TEXT     pic x(5) value "Check".
01 ERROR-TEXT     pic x(512) value spaces.
01 ERROR-LENGTH   pic s9(9) comp-5.
01 ERROR-STATUS   pic s9(9) comp-5.
procedure division.
main-procedure.
    call "CTK-INIT" using by reference CTK-STATUS
    perform require-ok
    call "CTK-FRAME" using by value CTK-ROOT
        by reference FRAME-ID CTK-STATUS
    perform require-ok
    call "CTK-PACK" using by value FRAME-ID
        by reference CTK-STATUS
    perform require-ok
    call "CTK-FRAME" using by value FRAME-ID
        by reference NESTED-ID CTK-STATUS
    perform require-ok
    call "CTK-PACK" using by value NESTED-ID
        by reference CTK-STATUS
    perform require-ok
    call "CTK-ENTRY-IN" using by value NESTED-ID
        by reference TEXT-IN by value 12
        by reference ENTRY-ID CTK-STATUS
    perform require-ok
    call "CTK-PACK" using by value ENTRY-ID
        by reference CTK-STATUS
    perform require-ok
    call "CTK-CHECKBUTTON-IN" using by value NESTED-ID
        by reference CHECK-TEXT by value 5 1001
        by reference CHECK-ID CTK-STATUS
    perform require-ok
    call "CTK-PACK" using by value CHECK-ID
        by reference CTK-STATUS
    perform require-ok
    call "CTK-GET-TEXT" using by value ENTRY-ID
        by reference TEXT-OUT by value 32
        by reference OUT-LENGTH CTK-STATUS
    perform require-ok
    if OUT-LENGTH not = 12 or TEXT-OUT(1:12) not = TEXT-IN
        display "FAIL: string round trip"
        perform fail-test
    end-if
    call "CTK-GET-TEXT" using by value ENTRY-ID
        by reference TEXT-OUT by value 2
        by reference OUT-LENGTH CTK-STATUS
    if CTK-STATUS not = CTK-BUFFER-TOO-SMALL or OUT-LENGTH not = 12
        display "FAIL: short buffer"
        perform fail-test
    end-if
    call "CTK-SET-CHECKED" using by value CHECK-ID CTK-TRUE
        by reference CTK-STATUS
    perform require-ok
    call "CTK-GET-CHECKED" using by value CHECK-ID
        by reference VALUE-OUT CTK-STATUS
    perform require-ok
    if VALUE-OUT not = CTK-TRUE
        display "FAIL: checkbutton state"
        perform fail-test
    end-if
    call "CTK-FRAME" using by value ENTRY-ID
        by reference BAD-ID CTK-STATUS
    if CTK-STATUS not = CTK-ERROR or BAD-ID not = -1
        display "FAIL: non-container parent"
        perform fail-test
    end-if
    call "CTK-DESTROY" using by value FRAME-ID
        by reference CTK-STATUS
    perform require-ok
    call "CTK-GET-TEXT" using by value ENTRY-ID
        by reference TEXT-OUT by value 32
        by reference OUT-LENGTH CTK-STATUS
    if CTK-STATUS not = CTK-ERROR
        display "FAIL: stale child handle"
        perform fail-test
    end-if
    call "CTK-SHUTDOWN"
    display "PASS: COBOL facade, nested widgets, strings and state"
    move 0 to return-code
    stop run.
require-ok.
    if CTK-STATUS not = CTK-OK
        display "FAIL: CTK-STATUS = " CTK-STATUS
        perform fail-test
    end-if.
fail-test.
    call "CTK-LAST-ERROR" using by reference ERROR-TEXT
        by value 512 by reference ERROR-LENGTH ERROR-STATUS
    if ERROR-STATUS = CTK-OK and ERROR-LENGTH > 0
        display ERROR-TEXT(1:ERROR-LENGTH)
    end-if
    call "CTK-SHUTDOWN"
    move 1 to return-code
    stop run.
end program COBTK-CORE-TEST.
