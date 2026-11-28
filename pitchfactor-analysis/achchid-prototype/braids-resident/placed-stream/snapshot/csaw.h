/* CSAW port of Mutable Instruments Braids (Emilie Gillet, MIT).
   See LICENSE.mutable. Explicit ARM 16/32-bit semantics on DSP24/long48. */
#ifndef ACH_BRAIDS_CSAW_H
#define ACH_BRAIDS_CSAW_H
typedef struct {
  unsigned long phase, increment, previous_increment;
  long next_sample;
  int high, depth, first,previous_parameter;
} AchAnalog;
typedef AchAnalog AchCsaw;
void ach_csaw_init(AchCsaw *s);
unsigned long ach_braids_increment(int pitch);
/* numerator <= 0xffffffff, 1 <= denominator <= 65535. */
unsigned long ach_braids_div32_16(unsigned long numerator,unsigned int denominator);
/* aChChid block contract: count 1..24, raw Braids pitch 0..16383,
   timbre/color 0..32767, sync bytes 0..255 represented as native ints.
   Pitch/sample-rate conversion belongs to the caller, as in aChChid. */
void ach_csaw_render(AchCsaw *s,int pitch,int timbre,int color,
                     const int *sync,int *output,int *sync_out,int count);
#endif
