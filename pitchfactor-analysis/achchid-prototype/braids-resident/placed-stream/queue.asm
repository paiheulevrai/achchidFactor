; Isolated foreground native-audio queue. No C/Braids and no MIDI driver here.
; X2500..253f: eight slots of eight interleaved stereo output words.
; X2150 W /2151 R: monotonic24 block counters, publish after complete calculation.
; X2152 underflow /2153 minimum blocks /2154 foreground blocks rendered.
; X2160..2167 reserved IRQ save; R2/R3/R5/R6/R7 and DO context untouched by IRQ.
; Render API P20520: return A1=1 if produced, 0 if full. Calls native body P7600.
; Render clobbers same working registers as original audio ISR, except R5/R6/R7.
; M0..M3 set linear by renderer. Interrupts must already be configured by caller.
        org p:$7f3
foreground_audio_render
        move x:>$530,a
        move x:>$531,x0
        sub x0,a
        nop
        move a1,x0
        move x0,a
        cmp #7,a
        jgt >foreground_audio_full
        move x:>$530,a
        and #7,a
        asl #3,a,a
        add #$480,a
        nop
        move a1,r2
        jsr >$779
        move x:>$530,a
        add #1,a
        nop
        move a1,x:>$530
        move x:>$534,a
        add #1,a
        nop
        move a1,x:>$534
        move #1,a
        rts
foreground_audio_full
        clr a
        rts

        org p:$300
foreground_audio_dma
        move a0,x:>$540
        move a1,x:>$541
        move a2,x:>$542
        move x0,x:>$543
        move r0,x:>$544
        move r1,x:>$545
        move m0,x:>$546
        move m1,x:>$547
        move #>$ffffff,m0
        move #>$ffffff,m1
        move x:>$530,a
        move x:>$531,x0
        sub x0,a
        nop
        move a1,x0
        move x0,a
        tst a
        jeq >foreground_audio_empty
        move x:>$533,x0
        cmp x0,a
        jge >foreground_audio_minimum
        move a1,x:>$533
foreground_audio_minimum
        move x:>$531,a
        and #7,a
        asl #3,a,a
        add #$480,a
        nop
        move a1,r0
        move #>$98,r1
        nop
        nop
        move x:(r0)+,x0
        move x0,x:(r1)+
        move x:(r0)+,x0
        move x0,x:(r1)+
        move x:(r0)+,x0
        move x0,x:(r1)+
        move x:(r0)+,x0
        move x0,x:(r1)+
        move x:(r0)+,x0
        move x0,x:(r1)+
        move x:(r0)+,x0
        move x0,x:(r1)+
        move x:(r0)+,x0
        move x0,x:(r1)+
        move x:(r0)+,x0
        move x0,x:(r1)+
        move x:>$531,a
        add #1,a
        nop
        move a1,x:>$531
        jmp >foreground_audio_irq_done
foreground_audio_empty
        clr a
        nop
        move a1,x:>$98
        move a1,x:>$99
        move a1,x:>$9a
        move a1,x:>$9b
        move a1,x:>$9c
        move a1,x:>$9d
        move a1,x:>$9e
        move a1,x:>$9f
        move x:>$532,a
        add #1,a
        nop
        move a1,x:>$532
foreground_audio_irq_done
        move x:>$500,a
        add #1,a
        nop
        move a1,x:>$500
        move x:>$547,m1
        move x:>$546,m0
        move x:>$545,r1
        move x:>$544,r0
        move x:>$543,x0
        move x:>$542,a2
        move x:>$541,a1
        move x:>$540,a0
        rti
        end
