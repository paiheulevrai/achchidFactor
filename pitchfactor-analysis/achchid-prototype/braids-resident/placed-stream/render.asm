; Actual Open303 wavetable -> HP1 -> TB_303 -> quarterband -> AP/HP2/notch.
; Emulation harness addresses only. Not a deployable pedal firmware.
; TB303 states L:$3000, audio biquads in L, oscillator state Y:$2140.
; ISR save area X:$2100, block counter at X:$2112.
; One TX-DMA completion renders 4 mono frames, with 4 filter steps/frame.
run_stage macro previous,next,entry
        move b1,a
        move b0,a0
        move #>next,r0
        nop
        nop
        nop
        jsr >entry
        endm
        org p:$779
foreground_audio_body
        move #>$ffffff,m0
        move #>$ffffff,m1
        move #>$ffffff,m2
        move #>$ffffff,m3
        move #>$240,r0
        do #4,frames_done
        jsr >$6c1
        move y:>$33a,a
        tst a
        jeq >idle_transition_ready
        clr a
        nop
        move a1,y:>$33a
        jsr >$734
idle_transition_ready
        move x:>$501,a
        tst a
        jeq >control_ready
        jsr >$533
control_ready
        move y:>$339,a
        tst a
        jeq >external_active
        clr a
        jmp >amplitude_ready
external_active
        move #>$100,r3
        do #2,oversamples_done
        move l:>$108,a
        neg a
        move #>$280,r0
        nop
        nop
        jsr >$4d3
        move b1,a
        move b0,a0
        move a10,l:>$356
        move #>$240,r0
        nop
        nop
        jsr >$400
        move a10,l:(r3)+
        nop
oversamples_done
        jsr >$67f
        move #>$290,r0
        nop
        nop
        nop
        jsr >$4fa
        run_stage $290,$2a0,$4d3
        run_stage $2a0,$2b0,$498
        move x:>$501,a
        tst a
        move b1,a
        move b0,a0
        jeq >amplitude_ready
        move y:>$338,x0
        move a0,y0
        move a1,y1
        mpysu x0,y0,b
        asr #24,b,b
        mpy x0,y1,a
        add b,a
        asl #3,a,a
        move #>$2d0,r0
        nop
        nop
        move a0,y:(r0)
        move a1,y:(r0+1)
        jsr >$63a
amplitude_ready
        asr #17,a,a
        nop
        move a0,x:(r2)+
        move a0,x:(r2)+
        nop
frames_done
        rts
        end
