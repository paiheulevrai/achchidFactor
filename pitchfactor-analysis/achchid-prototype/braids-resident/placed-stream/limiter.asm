; aChChid output: .85 * audioTanh(input/.85), with the same 1025-node grid.
; R0 -> Y: input Q40 low/high, table base, output Q40 low/high,
; constant Q23 64/(.85*256). Table values are .85*tanh(x), Q23.
; Clobbers A/B/X0/Y0/Y1/R1, leaves output Q40 in A.
        org p:$63a
limiter_sample
        move y:(r0+1),a
        move y:(r0),a0
        move y:(r0+5),x0
        move a0,y0
        move a1,y1
        mpysu x0,y0,b
        asr #24,b,b
        mpy x0,y1,a
        add b,a
        move #>$20000,b
        add b,a
        nop
        move a1,b
        asr #8,b,b
        tst b
        jlt >limiter_negative
        cmp #>$400,b
        jge >limiter_positive
        nop
        move b1,x0
        asr #9,a,a
        nop
        move a0,b
        and #>$7fffff,b
        nop
        move b1,y0
        move y:(r0+2),a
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
        jmp >limiter_done
limiter_negative
        move y:(r0+2),r1
        nop
        nop
        nop
        move y:(r1),a
        jmp >limiter_done
limiter_positive
        move y:(r0+2),a
        add #>$400,a
        nop
        move a1,r1
        nop
        nop
        nop
        move y:(r1),a
limiter_done
        asr #7,a,a
        nop
        move a0,y:(r0+3)
        move a1,y:(r0+4)
        rts
        end
