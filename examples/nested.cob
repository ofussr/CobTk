identification division.
program-id. COBTK-NESTED.
data division.
working-storage section.
copy "cobtk.cpy".
01 OUTER-ID     pic s9(9) comp-5.
01 INNER-ID     pic s9(9) comp-5.
01 BUTTON-ID    pic s9(9) comp-5.
01 LABEL-ID     pic s9(9) comp-5.
01 SOURCE-ID    pic s9(9) comp-5.
01 EVENT-TYPE   pic s9(9) comp-5.
01 CAPTION-TEXT pic x(13) value "Nested button".
01 BEFORE-TEXT  pic x(13) value "Waiting...   ".
01 AFTER-TEXT   pic x(13) value "Event arrived".
procedure division.
    call "CTK-INIT" using by reference CTK-STATUS
    perform require-ok
    call "CTK-FRAME" using by value CTK-ROOT
        by reference OUTER-ID CTK-STATUS
    perform require-ok
    call "CTK-PACK" using by value OUTER-ID
        by reference CTK-STATUS
    perform require-ok
    call "CTK-FRAME" using by value OUTER-ID
        by reference INNER-ID CTK-STATUS
    perform require-ok
    call "CTK-GRID" using by value INNER-ID 0 0
        by reference CTK-STATUS
    perform require-ok
    call "CTK-BUTTON-IN" using by value INNER-ID
        by reference CAPTION-TEXT by value 13 1001
        by reference BUTTON-ID CTK-STATUS
    perform require-ok
    call "CTK-PACK" using by value BUTTON-ID
        by reference CTK-STATUS
    perform require-ok
    call "CTK-LABEL-IN" using by value INNER-ID
        by reference BEFORE-TEXT by value 10
        by reference LABEL-ID CTK-STATUS
    perform require-ok
    call "CTK-PACK" using by value LABEL-ID
        by reference CTK-STATUS
    perform require-ok
    perform until CTK-RUNNING = CTK-FALSE
        call "CTK-NEXT-EVENT-EX" using by reference CTK-EVENT
            SOURCE-ID EVENT-TYPE CTK-RUNNING CTK-STATUS
        perform require-ok
        if CTK-RUNNING = CTK-TRUE and CTK-EVENT = 1001
            and SOURCE-ID = BUTTON-ID and EVENT-TYPE = CTK-EVENT-COMMAND
            call "CTK-SET-TEXT" using by value LABEL-ID
                by reference AFTER-TEXT by value 13
                by reference CTK-STATUS
            perform require-ok
        end-if
    end-perform
    call "CTK-SHUTDOWN"
    stop run.
require-ok.
    if CTK-STATUS not = CTK-OK
        display "CobTk error: " CTK-STATUS
        call "CTK-SHUTDOWN"
        move 1 to return-code
        stop run
    end-if.
end program COBTK-NESTED.
