/* C89 translation of Braids SAW_SQUARE and SINE_TRIANGLE, including their
   variable saw/square BLEP and 2x oversampled sine/triangle folding cores.
   Copyright 2012 Emilie Gillet; MIT, see LICENSE.mutable. */
#include "analog.h"
#include "analog_tables.h"
#include "multiply.h"
#include "products.h"
#ifndef ACH_HOST
#include "fastmath/sine_kernel.h"
#endif
#define U32(v) ((v)&0xffffffffUL)
#ifdef ACH_HOST
#define INLINE
#else
#define INLINE __inline__
#endif
static INLINE int s16(int v) {
  return ((v&65535)^32768)-32768;
}
static INLINE long asr(long v,int n) {
#ifdef ACH_HOST
  return v>=0 ? v>>n : -1L-((-1L-v)>>n);
#else
  return v>>n;
#endif
}
static INLINE long blep(unsigned long t) {
  if(t>65535UL)t=65535UL;
  return ach_product_square_q18((unsigned int)t);
}
static INLINE long next_blep(unsigned long t) {
  if(t>65535UL)t=65535UL;
  t=65535UL-t;return -(long)ach_product_square_q18((unsigned int)t);
}
#ifdef ACH_HOST
static INLINE int interpolate88(const int *table,int phase) {
  int index=(phase&65535)>>8;
  int a=table[index],b=table[index+1];
  return s16(a+ach_product_q8((int)(b-a),phase&255));
}
static INLINE int sine(unsigned long phase) {
  int index=(int)(phase>>24);
  int a=ach_analog_sine[index],b=ach_analog_sine[index+1];
  return s16(a+ach_product_q16((int)(b-a),(int)((phase>>8)&65535UL)));
}
#endif
static void analog_render(AchAnalog *s,int shape,int pitch,int parameter,
                          const int *sync,int *out,int count) {
  unsigned long step,delta,pw=0,reset_time,phase_at_reset,t;
  long this_sample,next_sample,discontinuity,before,after;
  long parameter_delta,parameter_xfade=0,parameter_increment=32767/count;
  int i,sync_reset,self_reset,transition,gain,interpolated;
#ifdef ACH_HOST
  int j,triangle,phase16,folded;
#endif
  if(s->first){pitch=7680;parameter=0;s->first=0;}
  s->increment=ach_braids_increment(pitch);step=s->previous_increment;
  delta=step<s->increment ? ach_braids_div32_16(s->increment-step,(unsigned int)count)
                         : U32(~ach_braids_div32_16(step-s->increment,(unsigned int)count));
  parameter_delta=(long)parameter-s->previous_parameter;
  if(shape==1 && parameter<1024)parameter=1024;
  if(shape==3 && parameter>32000)parameter=32000;
  next_sample=s->next_sample;
  for(i=0;i<count;++i) {
    step=U32(step+delta);
    if(shape>=6) {
      parameter_xfade+=parameter_increment;
      interpolated=s->previous_parameter+ach_product_q15((int)parameter_delta,(int)parameter_xfade);
      gain=2048+ach_product_q15(interpolated,30720);
      if(sync[i])s->phase=0;
#ifdef ACH_HOST
      out[i]=0;
      for(j=0;j<2;++j) {
        s->phase=U32(s->phase+(step>>1));
        if(shape==6) {
          phase16=(int)(s->phase>>16);
          triangle=s16((long)((phase16<<1)^(phase16&32768 ? 65535 : 0)));
          triangle=s16((long)triangle+32768L);
          triangle=s16((long)ach_product_q15(triangle,gain));
          folded=interpolate88(ach_analog_tri_fold,triangle+32768);
        } else {
          triangle=s16((long)ach_product_q15(sine(s->phase),gain));
          folded=interpolate88(ach_analog_sine_fold,triangle+32768);
        }
        out[i]=s16((long)out[i]+asr((long)folded,1));
      }
#else
      if(shape==6)
        out[i]=ach_tri_fold_sample(&s->phase,step>>1,gain,ach_analog_tri_fold);
      else
        out[i]=ach_sine_fold_sample(&s->phase,step>>1,gain,ach_analog_sine,ach_analog_sine_fold);
#endif
      continue;
    }
    pw=shape==1 ? (unsigned long)parameter<<16 : (unsigned long)(32768-parameter)<<16;
    this_sample=next_sample;next_sample=0;
    sync_reset=0;self_reset=0;transition=0;reset_time=0;
    if(sync[i]) {
      reset_time=(unsigned long)(sync[i]-1)<<9;
      phase_at_reset=U32(s->phase+ach_umul16((unsigned int)(65535UL-reset_time),(unsigned int)(step>>16)));
      sync_reset=1;
      if(phase_at_reset<s->phase || (!s->high && phase_at_reset>=pw))transition=1;
      if(shape==1) {
        before=(long)(phase_at_reset>>18)+(long)(U32(phase_at_reset-pw)>>18);
        after=(long)(U32(0UL-pw)>>18);discontinuity=after-before;
        this_sample+=ach_product_q15((int)discontinuity,(int)blep(reset_time));
        next_sample+=ach_product_q15((int)discontinuity,(int)next_blep(reset_time));
      } else if(phase_at_reset>=pw) {
        this_sample-=blep(reset_time);next_sample-=next_blep(reset_time);
      }
    }
    s->phase=U32(s->phase+step);
    if(s->phase<step)self_reset=1;
    while(transition || !sync_reset) {
      if(!s->high) {
        if(s->phase<pw)break;
        t=ach_braids_div32_16(s->phase-pw,(unsigned int)(step>>16));
        if(shape==1){this_sample-=asr(blep(t),1);next_sample-=asr(next_blep(t),1);}
        else {this_sample+=blep(t);next_sample+=next_blep(t);}
        s->high=1;
      }
      if(s->high) {
        if(!self_reset)break;
        self_reset=0;t=ach_braids_div32_16(s->phase,(unsigned int)(step>>16));
        if(shape==1){this_sample-=asr(blep(t),1);next_sample-=asr(next_blep(t),1);}
        else {this_sample-=blep(t);next_sample-=next_blep(t);}
        s->high=0;
      }
    }
    if(sync_reset){s->phase=ach_umul16((unsigned int)reset_time,(unsigned int)(step>>16));s->high=0;}
    if(shape==1)next_sample+=(long)(s->phase>>18)+(long)(U32(s->phase-pw)>>18);
    else if(s->phase>=pw)next_sample+=32767;
    before=this_sample-16384L;out[i]=s16(before+before);
  }
  s->next_sample=next_sample;s->previous_increment=step;
  if(shape>=6)s->previous_parameter=parameter;
}
void ach_analog_macro_init(AchAnalogMacro *s) {
  ach_csaw_init(&s->osc[0]);ach_csaw_init(&s->osc[1]);s->previous_color=0;
}
static void mix(AchAnalogMacro *s,int color,const int *b,int *out,int count,int square) {
  int i,balance,attenuated;
  long delta=(long)color-s->previous_color,xfade=0,inc=32767/count;
  for(i=0;i<count;++i) {
    xfade+=inc;
    balance=(s->previous_color+ach_product_q15((int)delta,(int)xfade))*2;
    attenuated=square ? s16((long)ach_product_q8(b[i],148)) : b[i];
    out[i]=s16((long)ach_product_mix(out[i],attenuated,balance));
  }
  s->previous_color=color;
}
void ach_sawsquare_render(AchAnalogMacro *s,int pitch,int timbre,int color,
                         const int *sync,int *output,int count) {
  int temp[24];
  analog_render(&s->osc[0],1,pitch,timbre,sync,output,count);
  analog_render(&s->osc[1],3,pitch,timbre,sync,temp,count);
  mix(s,color,temp,output,count,1);
}
void ach_sinetriangle_render(AchAnalogMacro *s,int pitch,int timbre,int color,
                            const int *sync,int *output,int count) {
  int temp[24];long attenuation_sine=32767L-6L*((long)pitch-11776L);
  long attenuation_tri=32767L-7L*((long)pitch-10240L);
  if(attenuation_sine<0)attenuation_sine=0;else if(attenuation_sine>32767L)attenuation_sine=32767L;
  if(attenuation_tri<0)attenuation_tri=0;else if(attenuation_tri>32767L)attenuation_tri=32767L;
  analog_render(&s->osc[0],7,pitch,ach_product_q15(timbre,(int)attenuation_sine),sync,output,count);
  analog_render(&s->osc[1],6,pitch,ach_product_q15(timbre,(int)attenuation_tri),sync,temp,count);
  mix(s,color,temp,output,count,0);
}
