/* Specialized Braids SAW_SQUARE port, derived from Emilie Gillet's Braids.
   MIT license in ../LICENSE.mutable. Original phase32/BLEP/rounding retained. */
#include "sawsquare.h"
#include "../products.h"
#include "../multiply.h"
#define U32(v) ((v)&0xffffffffUL)
#ifdef ACH_HOST
#define INLINE
#else
#define INLINE __inline__
#endif
static INLINE int s16(int v) {return ((v&65535)^32768)-32768;}
static INLINE int half(int v) {
#ifdef ACH_HOST
  return v>=0 ? v>>1 : -1-((-1-v)>>1);
#else
  return v>>1;
#endif
}
static INLINE int blep(unsigned long t) {
  if(t>65535UL)t=65535UL;
  return ach_product_square_q18((unsigned int)t);
}
static INLINE int next_blep(unsigned long t) {
  if(t>65535UL)t=65535UL;
  return -ach_product_square_q18((unsigned int)(65535UL-t));
}
static void render(AchAnalog *s,int saw,int pitch,int parameter,
                   const int *sync,int *out,int count) {
  unsigned long phase=s->phase,step,delta,pw,reset_time,phase_at_reset,t;
  int next_sample=(int)s->next_sample,high=s->high,this_sample,before,after,discontinuity;
  int i,sync_reset,self_reset,transition;
  if(s->first){pitch=7680;parameter=0;s->first=0;}
  s->increment=ach_braids_increment(pitch);step=s->previous_increment;
  delta=step<s->increment ? ach_braids_div32_16(s->increment-step,(unsigned int)count)
                         : U32(~ach_braids_div32_16(step-s->increment,(unsigned int)count));
  if(saw && parameter<1024)parameter=1024;
  if(!saw && parameter>32000)parameter=32000;
  pw=saw ? (unsigned long)parameter<<16 : (unsigned long)(32768-parameter)<<16;
  for(i=0;i<count;++i) {
    step=U32(step+delta);this_sample=next_sample;next_sample=0;
    sync_reset=0;self_reset=0;transition=0;reset_time=0;
    if(sync[i]) {
      reset_time=(unsigned long)(sync[i]-1)<<9;
      phase_at_reset=U32(phase+ach_umul16((unsigned int)(65535UL-reset_time),(unsigned int)(step>>16)));
      sync_reset=1;
      if(phase_at_reset<phase || (!high && phase_at_reset>=pw))transition=1;
      if(saw) {
        before=(int)(phase_at_reset>>18)+(int)(U32(phase_at_reset-pw)>>18);
        after=(int)(U32(0UL-pw)>>18);discontinuity=after-before;
        this_sample+=ach_product_q15(discontinuity,blep(reset_time));
        next_sample+=ach_product_q15(discontinuity,next_blep(reset_time));
      } else if(phase_at_reset>=pw) {
        this_sample-=blep(reset_time);next_sample-=next_blep(reset_time);
      }
    }
    phase=U32(phase+step);if(phase<step)self_reset=1;
    while(transition || !sync_reset) {
      if(!high) {
        if(phase<pw)break;
        t=ach_braids_div32_16(phase-pw,(unsigned int)(step>>16));
        if(saw){this_sample-=half(blep(t));next_sample-=half(next_blep(t));}
        else {this_sample+=blep(t);next_sample+=next_blep(t);}
        high=1;
      }
      if(high) {
        if(!self_reset)break;
        self_reset=0;t=ach_braids_div32_16(phase,(unsigned int)(step>>16));
        if(saw){this_sample-=half(blep(t));next_sample-=half(next_blep(t));}
        else {this_sample-=blep(t);next_sample-=next_blep(t);}
        high=0;
      }
    }
    if(sync_reset){phase=ach_umul16((unsigned int)reset_time,(unsigned int)(step>>16));high=0;}
    if(saw)next_sample+=(int)(phase>>18)+(int)(U32(phase-pw)>>18);
    else if(phase>=pw)next_sample+=32767;
    before=this_sample-16384;out[i]=s16(before+before);
  }
  s->next_sample=(long)next_sample;s->previous_increment=step;s->phase=phase;s->high=high;
}
/* Keep the no-sync hot path free of reset temporaries and branches. The
   variable/square transition loop is unchanged, including repeated rises. */
static void render_plain(AchAnalog *s,int saw,int pitch,int parameter,int *out,int count) {
  unsigned long phase=s->phase,step,delta,pw,t;
  int next_sample=(int)s->next_sample,high=s->high,this_sample,self_reset,i,before;
  if(s->first){pitch=7680;parameter=0;s->first=0;}
  s->increment=ach_braids_increment(pitch);step=s->previous_increment;
  delta=step<s->increment ? ach_braids_div32_16(s->increment-step,(unsigned int)count)
                         : U32(~ach_braids_div32_16(step-s->increment,(unsigned int)count));
  if(saw && parameter<1024)parameter=1024;
  if(!saw && parameter>32000)parameter=32000;
  pw=saw ? (unsigned long)parameter<<16 : (unsigned long)(32768-parameter)<<16;
  for(i=0;i<count;++i) {
    step=U32(step+delta);this_sample=next_sample;next_sample=0;
    phase=U32(phase+step);self_reset=phase<step;
    for(;;) {
      if(!high) {
        if(phase<pw)break;
        t=ach_braids_div32_16(phase-pw,(unsigned int)(step>>16));
        if(saw){this_sample-=half(blep(t));next_sample-=half(next_blep(t));}
        else {this_sample+=blep(t);next_sample+=next_blep(t);}
        high=1;
      }
      if(!self_reset)break;
      self_reset=0;t=ach_braids_div32_16(phase,(unsigned int)(step>>16));
      if(saw){this_sample-=half(blep(t));next_sample-=half(next_blep(t));}
      else {this_sample-=blep(t);next_sample-=next_blep(t);}
      high=0;
    }
    if(saw)next_sample+=(int)(phase>>18)+(int)(U32(phase-pw)>>18);
    else if(phase>=pw)next_sample+=32767;
    before=this_sample-16384;out[i]=s16(before+before);
  }
  s->next_sample=(long)next_sample;s->previous_increment=step;s->phase=phase;s->high=high;
}
void ach_sawsquare_next_init(AchAnalogMacro *s) {
  ach_csaw_init(&s->osc[0]);ach_csaw_init(&s->osc[1]);s->previous_color=0;
}
void ach_sawsquare_next_render(AchAnalogMacro *s,int pitch,int timbre,int color,
                              const int *sync,int *output,int count) {
  int temp[24],i,balance,attenuated,plain=1,xfade=0,inc=32767/count,delta=color-s->previous_color;
  for(i=0;i<count;++i)if(sync[i]){plain=0;break;}
  if(plain) {
    render_plain(&s->osc[0],1,pitch,timbre,output,count);
    render_plain(&s->osc[1],0,pitch,timbre,temp,count);
  } else {
    render(&s->osc[0],1,pitch,timbre,sync,output,count);
    render(&s->osc[1],0,pitch,timbre,sync,temp,count);
  }
  for(i=0;i<count;++i) {
    xfade+=inc;balance=(s->previous_color+ach_product_q15(delta,xfade))*2;
    attenuated=s16(ach_product_q8(temp[i],148));
    output[i]=s16(ach_product_mix(output[i],attenuated,balance));
  }
  s->previous_color=color;
}
