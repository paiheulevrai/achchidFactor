/* Translation of DigitalOscillator::RenderSawSwarm, Emilie Gillet, MIT.
   Every ARM signed32 product is reduced modulo 2^32 BEFORE its right shift. */
#include "swarm.h"
#include "csaw.h"
#include "swarm_tables.h"
#include "products.h"
#ifndef ACH_HOST
#include "fastmath/swarm_advance.h"
#endif
#define U32(v) ((v)&0xffffffffUL)
#ifdef ACH_HOST
#define INLINE
#else
#define INLINE __inline__
#endif
static INLINE long s32(unsigned long v) {
  v=U32(v);
  return v&0x80000000UL ? -(long)(0xffffffffUL-v)-1L : (long)v;
}
static INLINE long asr(long v,int n) {
#ifdef ACH_HOST
  return v>=0 ? v>>n : -1L-((-1L-v)>>n);
#else
  return v>>n;
#endif
}
static INLINE long mul(long a,long b) {
  return s32((unsigned long)a*(unsigned long)b);
}
static INLINE long add(long a,long b) {
  return s32((unsigned long)a+(unsigned long)b);
}
static INLINE long clip(long v) {
  return v>32767L ? 32767L : v< -32767L ? -32767L : v;
}
static INLINE long product_bp(int coefficient,long state) {
#ifndef ACH_HOST
  if(state>=-8388608L && state<=8388607L)
    return (long)ach_product_wrap_q15(coefficient,(int)state);
#endif
  return asr(mul((long)coefficient,state),15);
}
void ach_swarm_init(AchSwarm *s,unsigned long seed) {
  int i;for(i=0;i<7;++i)s->phase[i]=0;
  s->rng=U32(seed);s->lp=0;s->bp=0;s->strike=1;s->pitch=0;s->prepared=0;
}
void ach_swarm_strike(AchSwarm *s) {s->strike=1;}
void ach_swarm_render(AchSwarm *s,int pitch,int timbre,int color,
                      const int *sync,int *output,int count) {
  long detune,saw_detune,integral,fractional,a,b,hp_cutoff,f,damp;
  long bp=s->bp,lp=s->lp,sample,notch,hp;
  unsigned long position;
  int i,j,index;
  /* DigitalOscillator::set_pitch smooths consecutive high pitches before Render clamps. */
  if(s->pitch>11520 && pitch>11520)pitch=(s->pitch+pitch)>>1;
  if(pitch>17920)pitch=17920;else if(pitch<0)pitch=0;
  /* Reuse exact coefficients only while the effective, smoothed pitch and parameters match. */
  if(!s->prepared || pitch!=s->pitch || timbre!=s->timbre || color!=s->color) {
    detune=(long)timbre+1024L;detune=asr(mul(detune,detune),9);
    for(i=0;i<7;++i) {
      saw_detune=mul(detune,(long)i-3L);
      integral=asr(saw_detune,16);fractional=saw_detune&65535L;
      a=(long)ach_braids_increment(pitch+(int)integral);
      b=(long)ach_braids_increment(pitch+(int)integral+1);
      s->increments[i]=U32((unsigned long)a+(unsigned long)asr(mul(b-a,fractional),16));
    }
    hp_cutoff=(long)pitch+(color<10922 ? asr(((long)color-10922L)*24L,5)
                                      : asr(((long)color-10922L)*12L,5));
    if(hp_cutoff<0)hp_cutoff=0;else if(hp_cutoff>32767L)hp_cutoff=32767L;
    position=(unsigned long)hp_cutoff<<17;
    index=(int)(position>>24);
    a=ach_swarm_cutoff[index];b=ach_swarm_cutoff[index+1];
    s->cutoff=a+(long)(((unsigned long)(b-a)*((position>>8)&65535UL))>>16);
    s->timbre=timbre;s->color=color;s->prepared=1;
  }
  s->pitch=pitch;f=s->cutoff;
  if(s->strike) {
    for(i=1;i<7;++i) {
      s->rng=U32(s->rng*1664525UL+1013904223UL);
      s->phase[i]=s->rng;
    }
    s->strike=0;
  }
  damp=ACH_SWARM_DAMP;
  for(i=0;i<count;++i) {
    if(sync[i])for(j=1;j<7;++j)s->phase[j]=0;
 #ifdef ACH_HOST
    sample=-28672;
    for(j=0;j<7;++j) {
      s->phase[j]=U32(s->phase[j]+s->increments[j]);
      sample+=(long)(s->phase[j]>>19);
    }
 #else
    sample=(long)ach_swarm_advance(s->phase,s->increments);
 #endif
    position=(unsigned long)(sample+32768L)&65535UL;
    index=(int)(position>>8);
    a=ach_swarm_overdrive[index];b=ach_swarm_overdrive[index+1];
    sample=a+(long)ach_product_q8((int)(b-a),(int)(position&255UL));
    /* A wrapped product >>15 fits signed17; these sums fit signed18. */
    notch=sample-product_bp((int)damp,bp);
    lp=clip(lp+product_bp((int)f,bp));
    hp=notch-lp;
    bp=add(bp,(long)ach_product_wrap_q15((int)f,(int)hp));
    output[i]=(int)clip(hp);
  }
  s->bp=bp;s->lp=lp;
}
