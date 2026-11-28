; Native Open303 control update. Emulation addresses only, not hardware placement.
; RC blocks at Y:2800 (main Q40), 2806 (pitch Q32), 280C (accent Q40),
; 2812 (amp Q40). Their coefficient is a scaled alpha, not rounded 1-alpha.
; 2818 note_on, 2819 attack_pending, 281A accent gain Q23,
; 281B env scaler/8 Q23, 281C env offset Q23, 281D nominal log-cutoff Q23,
; 281E/1F scratch, 2820/21 amplitude Q40, 2822/23 frequency Q32,
; 2824/25 normalized log cutoff Q40,
; 2831/32 legacy Q23 pitch coefficients, diagnostic mirrors only.
; 2833 active waveform table base, 2834 filter coefficient table base,
; 2835 (.45+4*accent)/8 Q23, 2836 output volume Q23,
; 2837 log(2)/log(1000) Q23, 2838 output amplitude/8 Q23.
; 2839 idle after startup/panic; stop RC advancement as in the C reference.
; 2840/41 pitchbend/4 Q47; 2842/43 phase increment factor Q47 (low/high).
; Declick biquad L:2340, VCO Y:2140, TB303 coefficients Y:2100.
load_a macro address
        move y:>address+1,a
        move y:>address,a0
        endm
load_b macro address
        move y:>address+1,b
        move y:>address,b0
        endm
store_a macro address
        nop
        move a0,y:>address
        move a1,y:>address+1
        endm
mul_q23 macro address
        move y:>address,x0
        move a0,y0
        move a1,y1
        mpysu x0,y0,a
        asr #24,a,a
        mac x0,y1,a
        endm
mul_q47 macro address
        move y:>address,x0
        move y:>address+1,x1
        move a0,y0
        move a1,y1
        mpyuu x0,y0,a
        asr #24,a,a
        macsu x1,y0,a
        macsu y1,x0,a
        asr #24,a,a
        mac x1,y1,a
        endm

        org p:$533
control_sample
        move y:>$339,a
        tst a
        jeq >control_active
        clr a
        store_a $320
        move a1,y:>$338
        rts
control_active
        move #>$300,r0
        jsr >$521
        move #>$306,r0
        jsr >$521
        clr a
        move y:>$31a,x0
        move x0,b
        tst b
        jeq >accent_target_ready
        load_a $300
accent_target_ready
        store_a $30e
        move #>$30c,r0
        jsr >$521

        move y:>$319,a
        tst a
        jeq >amp_decay
        move #0,x0
        move x0,y:>$319
        move #>$10000,a
        store_a $312
        jmp >amp_ready
amp_decay
        move #>$312,r0
        jsr >$521
amp_ready
        load_a $300
        mul_q23 $335
        asl #3,a,a
        load_b $312
        add b,a
        move #>$2c0,r0
        jsr >$498
        move b1,a
        move b0,a0
        store_a $320
        mul_q23 $336
        asr #20,a,a
        nop
        move a0,y:>$338

        load_a $306
        mul_q47 $340
        asl #2,a,a
        store_a $322
        mul_q47 $342
        store_a $262
        ; CLB returns floor(log2(raw increment))-46 for positive inputs.
        ; Thus the octave index is max(0,CLB+11), without a shift loop.
        clb a,b
        add #11,b
        move #0,x0
        tlt x0,b
        nop
        move b1,x1
        move x1,a
        asl #11,a,a
        add x1,a
        move y:>$333,x0
        add x0,a
        nop
        move a1,y:>$264

        move y:>$31c,a
        asr #7,a,a
        load_b $300
        sub a,b
        nop
        move b1,a
        move b0,a0
        mul_q23 $31b
        asl #3,a,a
        store_a $31e
        load_a $30c
        mul_q23 $31a
        load_b $31e
        add b,a
        mul_q23 $337
        store_a $31e
        move y:>$31d,a
        asr #7,a,a
        load_b $31e
        add b,a
        ; Clamp the coefficient-table domain to [0,1].
        tst a
        jge >cutoff_nonnegative
        clr a
cutoff_nonnegative
        move #>$10000,b
        cmp b,a
        jlt >cutoff_fraction
        move #>$fff,x1
        move #>$7fffff,x0
        jmp >cutoff_row
cutoff_fraction
        store_a $324
        move a1,b
        asr #4,b,b
        nop
        move b1,x1
        asr #5,a,a
        nop
        move a0,b
        and #>$7fffff,b
        nop
        move b1,x0
cutoff_row
        move x0,y:>$25d
        move x1,a
        asl #1,a,a
        add x1,a
        move y:>$334,x0
        add x0,a
        nop
        move a1,r1
        move #>$240,r0
        nop
        jsr >$470
        rts
        end
