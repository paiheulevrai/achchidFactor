/* Mutable Instruments Braids SAW_SWARM C89 port; MIT, LICENSE.mutable. */
#ifndef ACH_BRAIDS_SWARM_H
#define ACH_BRAIDS_SWARM_H
typedef struct {
  unsigned long phase[7],rng;
  long lp,bp;
  int strike,pitch;
  unsigned long increments[7];
  long cutoff;
  int timbre,color,prepared;
} AchSwarm;
void ach_swarm_init(AchSwarm *s,unsigned long seed);
void ach_swarm_strike(AchSwarm *s);
/* Same raw pitch/parameter/block contract as CSAW. Seed/state are modulo32.
   strike randomizes six detuned phases; external sync resets those six only. */
void ach_swarm_render(AchSwarm *s,int pitch,int timbre,int color,
                      const int *sync,int *output,int count);
#endif
