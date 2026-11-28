; Emulation allocation only; not a deployable firmware.
; SPSC PCM ring Y:2400..247f; W/R X:2120/2121, underflow/min 2122/2123.
; Metadata: eight 256-word slots Y:38000..387ff, count + <=64 triples.
; Triple = (space: 0=X/1=Y, absolute address, word). Invalid spaces skipped.
; X:2130 sample-in-block, X:2131 metadata read, X:2132 metadata write.
; Initialize all three to zero with the PCM counters. Invalid counts are empty.
; C bridge is preemptible. Only final W publication exposes PCM AND metadata.
; Consumer must run BEFORE control_sample. It applies a patch on sample 0/24.
; Caller/ISR saves A/B/X0/X1/R0/R1/R4 and supplies linear M0/M1.
; Producer restores M1 to linear as in the original FIFO; uses linear M0.
        org p:$818
stream_publish
        move #>$41821d,r0
        move x:>$510,a
        and #127,a
        add #$400,a
        nop
        move a1,r1
        move #127,m1
        nop
        do #24,copy_done
        move y:(r0)+,x0
        move x0,y:(r1)+
copy_done
        move #>$ffffff,m1
        move x:>$522,a
        and #7,a
        asl #8,a,a
        add #$41a000,a
        nop
        move a1,r1
        move #>$418155,r0
        nop
        nop
        move y:(r0)+,a
        tst a
        jlt >publish_empty_patch
        cmp #64,a
        jgt >publish_empty_patch
        move a1,y:(r1)+
        tst a
        jeq >publish_patch_done
        move a1,x0
        asl #1,a,a
        add x0,a
        nop
        move a1,x0
        nop
        do x0,patch_copy_done
        move y:(r0)+,x0
        move x0,y:(r1)+
patch_copy_done
        jmp >publish_patch_done
publish_empty_patch
        clr a
        nop
        move a1,y:(r1)
publish_patch_done
        move x:>$522,a
        add #1,a
        and #7,a
        nop
        move a1,x:>$522
        move x:>$510,a
        add #24,a
        nop
        move a1,x:>$510
        rts

        org p:$6c1
stream_consume
        move x:>$510,a
        move x:>$511,b
        sub b,a
        nop
        move a1,x0
        move x0,a
        tst a
        jeq >stream_empty
        move x:>$513,b
        cmp b,a
        jge >minimum_ready
        move a1,x:>$513
minimum_ready
        move x:>$520,a
        tst a
        jne >patch_applied
        move x:>$521,a
        and #7,a
        asl #8,a,a
        add #$41a000,a
        nop
        move a1,r0
        nop
        nop
        nop
        move y:(r0)+,a
        tst a
        jle >patch_applied
        cmp #64,a
        jgt >patch_applied
        move a1,x0
        nop
        do x0,patch_apply_done
        move y:(r0)+,x0
        move y:(r0)+,r1
        move y:(r0)+,x1
        move x0,a
        tst a
        jne >patch_try_y
        move x1,x:(r1)
        jmp >patch_next
patch_try_y
        cmp #1,a
        jne >patch_next
        move x1,y:(r1)
patch_next
        nop
patch_apply_done
patch_applied
        move x:>$511,a
        and #127,a
        add #$400,a
        nop
        move a1,r4
        nop
        nop
        nop
        move y:(r4),a
        asl #1,a,a
        move a10,l:>$108
        move x:>$520,a
        add #1,a
        cmp #24,a
        jne >consume_in_block
        clr a
        nop
        move a1,x:>$520
        move x:>$521,a
        add #1,a
        and #7,a
        nop
        move a1,x:>$521
        jmp >consume_advance
consume_in_block
        move a1,x:>$520
consume_advance
        move x:>$511,a
        add #1,a
        nop
        move a1,x:>$511
        rts
stream_empty
        clr a
        nop
        move a10,l:>$108
        move x:>$512,a
        add #1,a
        nop
        move a1,x:>$512
        rts
        end
