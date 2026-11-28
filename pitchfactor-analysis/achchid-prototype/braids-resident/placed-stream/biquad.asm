; Exact Q40/Q46 biquad with long-memory coefficient/state pairs.
; R0 -> L base; input A10 Q40; result B10 Q40, also L:base+10.
; L0..4 b0,b1,b2,a1,a2 Q46; L5 input, L6 x1,L7 x2,L8 y1,L9 y2,
; L10 output, all Q40. L means X=high24, Y=low24.
; Clobbers A/B/X/Y/R0/R1; M0/M1 must be linear. Not the C ABI.
; Product is exactly 2*floor(signal*coefficient/2^47), as biquad_native.asm.
mul_xy macro
        mpyuu x0,y0,a
        asr #24,a,a
        macsu x1,y0,a
        macsu y1,x0,a
        asr #24,a,a
        mac x1,y1,a
        asl #1,a,a
        endm
term_next macro
        mpyuu x0,y0,a
        asr #24,a,a
        macsu x1,y0,a
        macsu y1,x0,a
        asr #24,a,a
        mac x1,y1,a l:(r1)+,y
        asl #1,a,a
        add a,b l:(r0)+,x
        endm
setup macro
        lua (r0+5),r1
        nop
        nop
        nop
        move a10,l:(r1)
        endm
        org p:$498
biquad_sample
        setup
        clr b
        move l:(r0)+,x
        move l:(r1)+,y
        term_next
        term_next
        term_next
        term_next
        mul_xy
        add a,b
        nop
        move b10,l:(r1)
        lua (r0+3),r1
        move l:(r0)+,a
        move l:(r0)+,x
        move x,l:(r0)-
        move a10,l:(r0)
        move l:(r1)+,a
        move a10,l:(r1)-
        move b10,l:(r1)
        rts

onepole_finish macro
        ; x1 was replaced before the products. R1 is base+9.
        move (r1)-
        move b10,l:(r1)+
        move (r1)+
        move b10,l:(r1)
        rts
        endm
        org p:$4d3
highpass_sample
        setup
        move (r1)+
        move l:(r0)+,x
        move l:(r1),b
        move a10,l:(r1)
        sub b,a
        nop
        move a0,y0
        move a1,y1
        mul_xy
        lua (r0+2),r0
        lua (r1+2),r1
        move a1,b
        move a0,b0
        move l:(r0)+,x
        move l:(r1)+,y
        mul_xy
        add a,b
        onepole_finish
        org p:$4fa
allpass_sample
        setup
        move a0,y0
        move a1,y1
        move l:(r0)+,x
        mul_xy
        move (r1)+
        lua (r0+2),r0
        nop
        move l:(r1),b
        move y,l:(r1)
        add a,b
        lua (r1+2),r1
        move l:(r0)+,x
        nop
        nop
        move l:(r1)+,y
        mul_xy
        add a,b
        onepole_finish
        end
