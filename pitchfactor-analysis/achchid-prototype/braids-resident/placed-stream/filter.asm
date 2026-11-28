; Same Q40/Q23 TB_303 integer recurrence as filter_native.asm, with L states.
; R0 -> Y coefficients (unchanged). L:3000..300A are fixed probe state addresses.
; State offset mapping: old Y pairs 6+2*j -> L:3000+j, X=high/Y=low.
; No C ABI. Clobbers A/B/X0/Y0/Y1. Products preserve B via MPYsu/ASR/MAC.
; ALU + L moves consume the old register operand before replacing it.
; Independent coefficient/state loads fill accumulator-to-data move delays.
; 124 model cycles including JSR/RTS; identical integer states/output to baseline.
load_a macro offset
        move l:>$350+(offset-6)/2,a
        endm
load_b macro offset
        move l:>$350+(offset-6)/2,b
        endm
store_a macro offset
        nop
        move a10,l:>$350+(offset-6)/2
        endm
multiply macro
        move a0,y0
        move a1,y1
        mpysu x0,y0,a
        asr #24,a,a
        mac x0,y1,a
        endm
mul_q23 macro offset
        move y:(r0+offset),x0
        multiply
        endm
        org p:$400
filter_sample
        load_a 16
        mul_q23 1
        asl #6,a,a
        move y:(r0+3),x0
        move a10,l:>$357
        multiply
        clr b
        add a,b l:>$350,a
        mul_q23 4
        add a,b l:>$351,a
        mul_q23 5
        add a,b l:>$357,a
        nop
        move b10,l:>$351
        move a10,l:>$350
        load_a 18
        sub b,a l:>$352,b
        sub b,a l:>$353,b
        add b,a
        mul_q23 0
        asl a l:>$352,b
        add b,a
        load_b 12
        asl b a10,l:>$352
        sub b,a l:>$354,b
        add b,a
        load_b 12
        multiply
        add b,a
        load_b 14
        asl b a10,l:>$353
        sub b,a l:>$355,b
        add b,a
        load_b 14
        multiply
        add b,a
        load_b 16
        asl b a10,l:>$354
        sub b,a
        asr #1,b,b
        multiply
        add b,a
        move y:(r0+2),x0
        move a10,l:>$355
        multiply
        asl #4,a,a
        store_a 26
        rts

; Coefficient routine remains the same integer algorithm and Y layout.
lerp macro offset
        move y:(r1+offset),a
        move y:(r1+offset+3),b
        sub a,b
        move y:(r0+29),y0
        move b1,x0
        mpy x0,y0,b
        add b,a
        endm
        org p:$470
filter_coefficients
        lerp 0
        nop
        move a1,y:(r0)
        lerp 1
        move y:(r0+28),y0
        move a1,x0
        mpy x0,y0,a
        nop
        move a1,y:(r0+1)
        lerp 2
        move y:(r0+28),y0
        move a1,x0
        mpy x0,y0,a
        move #$100000,x1
        add x1,a
        move y:(r0+28),y0
        move a1,x0
        mpy x0,y0,a
        add x0,a
        nop
        move a1,y:(r0+2)
        rts
        end
