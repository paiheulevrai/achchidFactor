/* Faithful C89 translation of AnalogOscillator::RenderCSaw and the CSAW
   MacroOscillator wrapper. Copyright 2012 Emilie Gillet; MIT, LICENSE.mutable. */
#include "csaw.h"
#include "increments.h"
#include "multiply.h"
#include "products.h"
#define U32(v) ((v)&0xffffffffUL)
#ifdef ACH_HOST
#define INLINE
#else
#define INLINE __inline__
#endif
static INLINE int s16(int v) {
  return ((v&65535)^32768)-32768;
}
static INLINE long blep(unsigned long t) {
  if(t>65535UL)t=65535UL;
  return ach_product_square_q18((unsigned int)t);
}
static INLINE long next_blep(unsigned long t) {
  if(t>65535UL)t=65535UL;
  t=65535UL-t;
  return -(long)ach_product_square_q18((unsigned int)t);
}
/* Exact unsigned32 / unsigned16, using two native unsigned24 divisions.
   After the first quotient, remainder < 65536, so remainder<<8 fits uint24. */
INLINE unsigned long ach_braids_div32_16(unsigned long numerator,unsigned int denominator) {
  unsigned int upper=(unsigned int)(numerator>>8),q,remainder,last;
  q=upper/denominator;
  remainder=upper-q*denominator;
  last=(remainder<<8)+(unsigned int)(numerator&255UL);
  return ((unsigned long)q<<8)+(unsigned long)(last/denominator);
}
unsigned long ach_braids_increment(int pitch) {
  int p,shifts=0,index;
  unsigned long a,b;
  if(pitch>=16384)pitch=16383;
  p=pitch-16384;
  while(p<0){p+=1536;++shifts;}
  index=p>>4;a=ach_braids_increments[index];b=ach_braids_increments[index+1];
  return (a+(unsigned long)ach_product_increment((unsigned int)(b-a),p&15))>>shifts;
}
void ach_csaw_init(AchCsaw *s) {
  s->phase=0;s->increment=1;s->previous_increment=0;s->next_sample=0;
  s->high=0;s->depth=-16383;s->first=1;s->previous_parameter=0;
}
void ach_csaw_render(AchCsaw *s,int pitch,int timbre,int color,
                     const int *sync,int *output,int *sync_out,int count) {
  unsigned long step,delta,pw,pw_parameter,reset_time,phase_at_reset,t;
  long this_sample,next_sample,discontinuity,before,after,value;
  int i,sync_reset,self_reset,transition,analog_color=color;
  int shift=(32767-color)>>4;
  if(count<=0)return;
  /* Original first shape change calls Init after parameter setters. */
  if(s->first){pitch=7680;timbre=0;analog_color=0;s->first=0;}
  pw_parameter=(unsigned long)timbre*49152UL;
  s->increment=ach_braids_increment(pitch);
  step=s->previous_increment;
  delta=step<s->increment ? ach_braids_div32_16(s->increment-step,(unsigned int)count)
                         : U32(~ach_braids_div32_16(step-s->increment,(unsigned int)count));
  next_sample=s->next_sample;
  for(i=0;i<count;++i) {
    sync_reset=0;self_reset=0;transition=0;reset_time=0;
    step=U32(step+delta);
    pw=pw_parameter;
    if(pw<U32(step<<3))pw=U32(step<<3);
    this_sample=next_sample;next_sample=0;
    if(sync[i]) {
      reset_time=(unsigned long)(sync[i]-1)<<9;
      phase_at_reset=U32(s->phase+ach_umul16((unsigned int)(65535UL-reset_time),(unsigned int)(step>>16)));
      sync_reset=1;
      if(phase_at_reset<s->phase || (!s->high && phase_at_reset>=pw))transition=1;
      if(s->phase>=pw) {
        s->depth=-2048+(analog_color>>2);
        discontinuity=(long)s->depth-(long)(phase_at_reset>>18);
        this_sample+=ach_product_q15((int)discontinuity,(int)blep(reset_time));
        next_sample+=ach_product_q15((int)discontinuity,(int)next_blep(reset_time));
      }
    }
    s->phase=U32(s->phase+step);
    if(s->phase<step)self_reset=1;
    if(sync_out)sync_out[i]=s->phase<step ?
      (int)((s->phase/(step>>7)+1UL)&255UL) : 0;
    while(transition || !sync_reset) {
      if(!s->high) {
        if(s->phase<pw)break;
        t=ach_braids_div32_16(s->phase-pw,(unsigned int)(step>>16));
        before=s->depth;after=(long)(s->phase>>18);
        discontinuity=s16(after-before);
        this_sample+=ach_product_q15((int)discontinuity,(int)blep(t));
        next_sample+=ach_product_q15((int)discontinuity,(int)next_blep(t));
        s->high=1;
      }
      if(s->high) {
        if(!self_reset)break;
        self_reset=0;s->depth=-2048+(analog_color>>2);
        t=ach_braids_div32_16(s->phase,(unsigned int)(step>>16));
        discontinuity=s16((long)s->depth-16383L);
        this_sample+=ach_product_q15((int)discontinuity,(int)blep(t));
        next_sample+=ach_product_q15((int)discontinuity,(int)next_blep(t));
        s->high=0;
      }
    }
    if(sync_reset){s->phase=ach_umul16((unsigned int)reset_time,(unsigned int)(step>>16));s->high=0;}
    next_sample+=s->phase<pw ? s->depth : (long)(s->phase>>18);
    value=this_sample-8192L;value=s16(value+value);
    output[i]=s16((long)ach_product_q3((int)(value+shift),13));
  }
  s->next_sample=next_sample;s->previous_increment=step;
}
