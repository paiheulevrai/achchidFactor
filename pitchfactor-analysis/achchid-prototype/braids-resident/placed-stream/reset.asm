        org p:$734
        clr a
        move #>$350,r0
        nop
        nop
        nop
        do #11,reset_0_done
        move a10,l:(r0)+
reset_0_done
        nop
        move #>$285,r0
        nop
        nop
        nop
        do #6,reset_1_done
        move a10,l:(r0)+
reset_1_done
        nop
        move #>$295,r0
        nop
        nop
        nop
        do #6,reset_2_done
        move a10,l:(r0)+
reset_2_done
        nop
        move #>$2a5,r0
        nop
        nop
        nop
        do #6,reset_3_done
        move a10,l:(r0)+
reset_3_done
        nop
        move #>$2b5,r0
        nop
        nop
        nop
        do #6,reset_4_done
        move a10,l:(r0)+
reset_4_done
        nop
        move #>$120,r0
        nop
        nop
        nop
        do #25,reset_5_done
        move a10,l:(r0)+
reset_5_done
        nop
        move #>$170,r0
        nop
        nop
        nop
        do #12,reset_6_done
        move a10,l:(r0)+
reset_6_done
        nop
        move #>$120,r0
        move r0,x:>$160
        rts
        end
