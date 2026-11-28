; Rational polyphase implementation of the redesigned x2 Open303 anti-alias.
; Different transfer function from x4; adaptation matched at 20 kHz/48 kHz output.
; Long memory words: X holds high 24 bits, Y holds low 24 bits.
; Input L:1700..1701, history L:1800..1818 (25), next write pointer X:1840,
; allpole state L:1880..188B (y2,y1 per section), output L:18F0.
; Coefficients L:1900..1918 = 25 numerator Q43, then 12 feedback Q46 + guard.
; Feedback L:1919..1924, unused final prefetch guard L:1925.
; History/allpole states hold input/8 for headroom, restored at output.
; Returns Q40 in A. Bare convention; clobbers A/B/X/Y/R0/R1/R4/M4.
multiply macro shift,prefetch
        mpyuu x0,y0,a
        asr #24,a,a
        macsu x1,y0,a
        macsu y1,x0,a
        asr #24,a,a
        if prefetch
        mac x1,y1,a l:(r4)+,y
        else
        mac x1,y1,a
        endif
        if shift>0
        asl #shift,a,a
        endif
        endm
        org p:$67f
halfband_sample
        move #>$100,r0
        move x:>$160,r4
        move #24,m4
        nop
        do #2,push_done
        move l:(r0)+,a
        asr #3,a,a
        nop
        move a10,l:(r4)-
push_done
        move r4,x:>$160
        move (r4)+
        move #>$200,r0
        clr b
        move l:(r4)+,y
        nop
        move l:(r0)+,x
        do #25,fir_done
        multiply 0,1
        add a,b l:(r0)+,x
fir_done
        asl #4,b,b
        move #>$170,r1
        nop
        nop
        nop
        do #6,allpole_done
        move l:(r1)+,y
        multiply 1,0
        add a,b l:(r0)+,x
        move l:(r1),y
        multiply 1,0
        add a,b l:(r0)+,x
        move (r1)-
        move y,l:(r1)+
        move b10,l:(r1)+
allpole_done
        asl #3,b,b
        nop
        move b10,l:>$1e0
        move b1,a
        move b0,a0
        rts
        end
