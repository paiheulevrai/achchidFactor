; Two exact internally oversampled/folded Braids subsamples per C call.
; A1=phase pointer, B10=half_increment; extra args on Y software stack.
; Returns canonical int24 in A1/A0=0. Preserves B/X/Y, R0..3/N2/M0..2.
; All other AGU registers untouched. Fifteen stack words; M6 must be linear.
        opt noidw
        section ach_sine_kernel
        org p:
save macro
        move r0,y:(r6)+
        move r1,y:(r6)+
        move r2,y:(r6)+
        move r3,y:(r6)+
        move n2,y:(r6)+
        move m0,y:(r6)+
        move m1,y:(r6)+
        move m2,y:(r6)+
        move x0,y:(r6)+
        move x1,y:(r6)+
        move y0,y:(r6)+
        move y1,y:(r6)+
        move b0,y:(r6)+
        move b1,y:(r6)+
        move b2,y:(r6)
        move a1,r0
        move #>$ffffff,m0
        move #>$ffffff,m1
        move #>$ffffff,m2
        move #0,r3
        endm
restore macro
        move r3,a
        move y:(r6)-,b2
        move y:(r6)-,b1
        move y:(r6)-,b0
        move y:(r6)-,y1
        move y:(r6)-,y0
        move y:(r6)-,x1
        move y:(r6)-,x0
        move y:(r6)-,m2
        move y:(r6)-,m1
        move y:(r6)-,m0
        move y:(r6)-,n2
        move y:(r6)-,r3
        move y:(r6)-,r2
        move y:(r6)-,r1
        move y:(r6),r0
        tst a
        rts
        endm
render_one macro triangle
        move y:(r0+1),a
        move y:(r0),a0
        move y:(r6-2),x0
        move y:(r6-1),x1
        add x,a
        and #>$ff,a
        nop
        move a0,y:(r0)
        move a1,y:(r0+1)
        if triangle
        asl #8,a,a
        nop
        move a1,a
        move #0,b
        move #>-1,y0
        btst #15,a1
        tcs y0,b
        asl a
        move b1,y0
        eor y0,a
        and #>$ffff,a
        add #>-32768,a
        move y:(r6-15),x1
        move a1,y0
        else
        move a1,n2
        extractu #$010008,a,b
        move y:(r6-16),r2
        move b0,x0
        nop
        nop
        move (r2)+n2
        move y:(r2)+,y0
        move y:(r2),b
        sub y0,b
        nop
        move b1,y1
        mpy x0,y1,b
        asl #7,b,b
        move #0,b0
        add y0,b
        move y:(r6-15),x1
        move b1,y0
        endif
        ; Signed16 waveform * gain, floor >>15, then exact signed16 wrap.
        mpy x1,y0,b
        asl #8,b,b
        extract #$010018,b,b
        if triangle
        move y:(r6-16),r2
        else
        move y:(r6-17),r2
        endif
        move b0,b
        add #>32768,b
        nop
        move b1,a
        asr #8,a,a
        and #>$ff,b
        move a1,n2
        move b1,x0
        move (r2)+n2
        move y:(r2)+,y0
        move y:(r2),b
        sub y0,b
        nop
        move b1,y1
        mpy x0,y1,b
        asl #15,b,b
        move #0,b0
        add y0,b
        asr b
        move r3,a
        move b1,x0
        add x0,a
        nop
        move a1,r3
        endm

        global Fach_sine_fold_sample
Fach_sine_fold_sample
        save
        render_one 0
        render_one 0
        restore

        global Fach_tri_fold_sample
Fach_tri_fold_sample
        save
        render_one 1
        render_one 1
        restore
        endsec
