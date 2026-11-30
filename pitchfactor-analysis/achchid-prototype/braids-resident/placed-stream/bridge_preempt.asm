        org p:$8df
        move sr,x:>$5a4
        ori #$3,mr
        move a0,x:>$580
        move a1,x:>$581
        move a2,x:>$582
        move b0,x:>$583
        move b1,x:>$584
        move b2,x:>$585
        move x0,x:>$586
        move x1,x:>$587
        move y0,x:>$588
        move y1,x:>$589
        move r0,x:>$58a
        move r1,x:>$58b
        move r2,x:>$58c
        move r3,x:>$58d
        move r4,x:>$58e
        move r5,x:>$58f
        move r6,x:>$590
        move r7,x:>$591
        move n0,x:>$592
        move n1,x:>$593
        move n2,x:>$594
        move n3,x:>$595
        move n4,x:>$596
        move n5,x:>$597
        move n6,x:>$598
        move n7,x:>$599
        move m0,x:>$59a
        move m1,x:>$59b
        move m2,x:>$59c
        move m3,x:>$59d
        move m4,x:>$59e
        move m5,x:>$59f
        move m6,x:>$5a0
        move m7,x:>$5a1
        move la,x:>$5a2
        move lc,x:>$5a3
        move #>$80300,sr
        move #>$ffffff,m0
        move #>$ffffff,m1
        move #>$ffffff,m2
        move #>$ffffff,m3
        move #>$ffffff,m4
        move #>$ffffff,m5
        move #>$ffffff,m6
        move #>$ffffff,m7
        move #>$1000,r6
        move x:>$5b0,a
        move #>$80000,sr
        nop
        jsr >$40a10f
        ori #$3,mr
        move a1,x:>$5b1
        move x:>$580,a0
        move x:>$581,a1
        move x:>$582,a2
        move x:>$583,b0
        move x:>$584,b1
        move x:>$585,b2
        move x:>$586,x0
        move x:>$587,x1
        move x:>$588,y0
        move x:>$589,y1
        move x:>$58a,r0
        move x:>$58b,r1
        move x:>$58c,r2
        move x:>$58d,r3
        move x:>$58e,r4
        move x:>$58f,r5
        move x:>$590,r6
        move x:>$591,r7
        move x:>$592,n0
        move x:>$593,n1
        move x:>$594,n2
        move x:>$595,n3
        move x:>$596,n4
        move x:>$597,n5
        move x:>$598,n6
        move x:>$599,n7
        move x:>$59a,m0
        move x:>$59b,m1
        move x:>$59c,m2
        move x:>$59d,m3
        move x:>$59e,m4
        move x:>$59f,m5
        move x:>$5a0,m6
        move x:>$5a1,m7
        move x:>$5a2,la
        move x:>$5a3,lc
        move x:>$5a4,sr
        nop
        rts
        org p:$994
        move #>$418000,r0
        move #>$0,a
        do #1,clear_0_done
        move a1,y:(r0)+
clear_0_done
        nop
        move #>$418001,r0
        move #>$0,a
        do #1,clear_1_done
        move a1,y:(r0)+
clear_1_done
        nop
        move #>$418002,r0
        move #>$0,a
        do #8,clear_2_done
        move a1,y:(r0)+
clear_2_done
        nop
        move #>$41800a,r0
        move #>$0,a
        do #273,clear_3_done
        move a1,y:(r0)+
clear_3_done
        nop
        move #>$41811b,r0
        move #>$0,a
        do #25,clear_4_done
        move a1,y:(r0)+
clear_4_done
        nop
        move #>$418134,r0
        move #>$0,a
        do #21,clear_5_done
        move a1,y:(r0)+
clear_5_done
        nop
        move #>$418149,r0
        move #>$0,a
        do #12,clear_6_done
        move a1,y:(r0)+
clear_6_done
        nop
        move #>$418155,r0
        move #>$0,a
        do #193,clear_7_done
        move a1,y:(r0)+
clear_7_done
        nop
        move #>$418216,r0
        move #>$0,a
        do #6,clear_8_done
        move a1,y:(r0)+
clear_8_done
        nop
        move #>$41821c,r0
        move #>$0,a
        do #26,clear_9_done
        move a1,y:(r0)+
clear_9_done
        nop
        move #>$418236,r0
        move #>$0,a
        do #24,clear_10_done
        move a1,y:(r0)+
clear_10_done
        nop
        move #>$41824e,r0
        move #>$0,a
        do #4,clear_11_done
        move a1,y:(r0)+
clear_11_done
        nop
        move #>$418252,r0
        move #>$0,a
        do #1,clear_12_done
        move a1,y:(r0)+
clear_12_done
        nop
        move #>$418253,r0
        move #>$0,a
        do #1,clear_13_done
        move a1,y:(r0)+
clear_13_done
        nop
        move #>$418254,r0
        move #>$0,a
        do #1,clear_14_done
        move a1,y:(r0)+
clear_14_done
        nop
        move #>$418255,r0
        move #>$0,a
        do #256,clear_15_done
        move a1,y:(r0)+
clear_15_done
        nop
        rts
        end
