#ifndef ACH_SWARM_ADVANCE_H
#define ACH_SWARM_ADVANCE_H
/* DSP C ABI only: seven unsigned32 values stored as C long low/high Y pairs. */
int ach_swarm_advance(unsigned long *phase,const unsigned long *increments);
#endif
