; Open303 oscillator, not a generic saw/square approximation.
; R0 -> Y state: phase low/high, increment low/high, table pointer,
;               output low/high (Q40).
; Table: 2048 + one wrap sample, signed Q21, square gain 0.5 included.
; Phase: unsigned 48-bit, one full period = 2^48.
; Clobbers A/B/X0/Y0/R1. Bare native convention, not C ABI.
        org p:$6400
oscillator_sample
        move y:(r0+1),a
        nop
        move a1,b
        move y:(r0),a0
        asr #13,b,b
        and #>$7ff,b
        nop
        move b1,x0
        asr #14,a,a
        nop
        move a0,b
        and #>$7fffff,b
        nop
        move b1,y0
        move y:(r0+4),a
        add x0,a
        nop
        move a1,r1
        nop
        nop
        nop
        move y:(r1)+,a
        move y:(r1),b
        sub a,b
        nop
        move b1,x0
        mpy x0,y0,b
        add b,a
        asr #5,a,a
        nop
        move a0,y:(r0+5)
        move a1,y:(r0+6)
        move y:(r0+1),a
        move y:(r0),a0
        move y:(r0+3),b
        move y:(r0+2),b0
        add b,a
        nop
        move a0,y:(r0)
        move a1,y:(r0+1)
        rts
        end
