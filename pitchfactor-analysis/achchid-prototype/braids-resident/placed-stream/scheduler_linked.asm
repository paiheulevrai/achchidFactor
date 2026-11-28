; Foreground only: resident MIDI pump, Braids producer, native filter renderer.
; Audio DMA IRQ merely drains the eight-block output ring.
        org p:$8b1
serial_audio_loop
        jsr >$85f
        move x:>$530,a
        move x:>$531,x0
        sub x0,a
        nop
        move a1,x0
        move x0,a
        cmp #6,a
        jge >try_braids
        move x:>$510,a
        move x:>$511,x0
        sub x0,a
        nop
        move a1,x0
        move x0,a
        cmp #4,a
        jlt >try_braids
        jsr >$7f3
        jmp >serial_audio_loop
try_braids
        move x:>$510,a
        move x:>$511,x0
        sub x0,a
        nop
        move a1,x0
        move x0,a
        cmp #104,a
        jgt >serial_audio_loop
        jsr >$8df
        jsr >$818
        jmp >serial_audio_loop
        end
