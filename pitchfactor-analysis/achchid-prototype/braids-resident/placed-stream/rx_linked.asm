; Native foreground RX bridge, no C calls, no long DO.
; Entry P20600; caller supplies normal 24-bit mode and linear native M7 stack.
; $30255 is a 256-word Y ring; $30254/$30253 are monotonic24 Y counters.
; $30252 is a Y word acknowledged by the consumer before calling again.
; Preserves R2/M2/R5/R6/R7. Clobbers A/B/X0/R0/R1/CCR.
; X2170=R2,2171=M2,2172=R5,2173=stock receive word. Not reentrant.
        org p:$85f
resident_midi_driver
        move y:>$418252,a
        tst a
        jne >driver_return
        move r2,x:>$550
        move m2,x:>$551
        move r5,x:>$552
        jsr >$400664
        tst a
        jne >driver_fault
        move #>32,r5
driver_loop
        move y:>$418254,a
        move y:>$418253,b
        sub b,a
        nop
        move a1,x0
        move x0,a
        cmp #>256,a
        jge >driver_fault
        move #>$553,r0
        jsr >$40064d
        tst a
        jeq >driver_restore
        move y:>$418254,a
        and #>255,a
        add #>$418255,a
        nop
        move a1,r1
        move x:>$553,x0
        nop
        move x0,y:(r1)
        move y:>$418254,a
        add #>1,a
        nop
        move a1,y:>$418254
        move r5,a
        sub #>1,a
        nop
        move a1,r5
        tst a
        jne >driver_loop
        jmp >driver_restore
driver_fault
        move #>1,a
        nop
        move a1,y:>$418252
        move x:>$d9,a
        move a1,x:>$da
driver_restore
        move x:>$552,r5
        move x:>$551,m2
        move x:>$550,r2
driver_return
        rts
        end
