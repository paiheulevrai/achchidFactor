; int ach_swarm_advance(unsigned long *phase, const unsigned long *increments)
; Motorola g563c C ABI: A1=phase pointer, B1=increments pointer, result A1/A0=0.
; Each array contains seven unsigned32 values in C long Y low/high pairs.
; phase=(phase+inc)&0xffffffff; result=-28672+sum(phase>>19).
; Preserves B0/B1/B2, X/Y, every AGU register and M0/M1; nine Y stack words.
; M6 must be linear as required by the C ABI. No saturation or approximation.
        opt noidw
        section ach_swarm_advance_native
        org p:
        global Fach_swarm_advance
Fach_swarm_advance
        move r0,y:(r6)+
        move r1,y:(r6)+
        move x0,y:(r6)+
        move x1,y:(r6)+
        move m0,y:(r6)+
        move m1,y:(r6)+
        move b0,y:(r6)+
        move b1,y:(r6)+
        move b2,y:(r6)
        move a1,r0
        move b1,r1
        move #>$ffffff,m0
        move #>$ffffff,m1
        clr a
        clr b
        move #>-28672,b0
        do #7,phases_done
        move y:(r0+1),a
        move y:(r0),a0
        move y:(r1)+,x0
        move y:(r1)+,x1
        add x,a
        and #>$ff,a
        nop
        move a0,y:(r0)+
        move a1,y:(r0)+
        asr #19,a,a
        add a,b
phases_done
        nop
        move b0,a
        move y:(r6)-,b2
        move y:(r6)-,b1
        move y:(r6)-,b0
        move y:(r6)-,m1
        move y:(r6)-,m0
        move y:(r6)-,x1
        move y:(r6)-,x0
        move y:(r6)-,r1
        move y:(r6),r0
        tst a
        rts
        endsec
