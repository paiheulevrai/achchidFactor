; Accurate native RC step for envelopes, pitch slew and accent smoothing.
; R0 -> Y: state low/high, target low/high, alpha mantissa Q23, right shift.
; state += alpha * (target-state), alpha=mantissa/2^(23+shift).
; 0 <= alpha < 1; instantaneous assignments are done by the event handler.
; Scaled small alpha avoids rounding exp(-1/tau) near one to only 23 bits.
; Clobbers A/B/X0/X1/Y0/Y1. State units are chosen by caller (Q40 or Q32).
        org p:$521
rc_sample
        move y:(r0+3),a
        move y:(r0+2),a0
        move y:(r0+1),b
        move y:(r0),b0
        sub b,a
        move y:(r0+4),x0
        move a0,y0
        move a1,y1
        mpysu x0,y0,a
        asr #24,a,a
        mac x0,y1,a
        move y:(r0+5),x1
        asr x1,a,a
        add b,a
        nop
        move a0,y:(r0)
        move a1,y:(r0+1)
        rts
        end
