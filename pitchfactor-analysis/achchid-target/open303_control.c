/* Derived from rosic_Open303, DecayEnvelope, AnalogEnvelope, LeakyIntegrator,
   BiquadFilter. Only the external-MIDI aChChid configuration is retained.
   Original sources and provenance are linked in README.fr.md. */
#include "open303_control.h"
#include <math.h>
#include <float.h>
#include <string.h>

#define ACH_PI 3.1415926535897932384626433832795

static double coefficient(double rate, double ms)
{
  return ms > 0.0 ? exp(-1.0 / (rate*0.001*ms)) : 0.0;
}

void ach_control_filter(AchControl* s, double cutoff, double amount)
{
  double e, c, low, high;
  /* Do not clamp the mapping to the measured interval: Open303 extrapolates. */
  s->cutoff = cutoff;
  s->amount = amount;
  e = amount * 0.01;
  c = log(cutoff / 313.8152786059267) / log(2394.411986817546 / 313.8152786059267);
  low = 3.773996325111173*e + 0.736965594166206;
  high = 4.194548788411135*e + 0.864344900642434;
  s->env_scaler = (1.0-c)*low + c*high;
  s->env_offset = 0.048292930943553*c + 0.294391201442418;
}

void ach_control_slide_time(AchControl* s, double ms)
{
  if(ms < 0.0) return;
  /* Actual RC time. Open303's public setSlideTime multiplies its input by .2;
     the aChChid wrapper compensates by multiplying by five. */
  s->slide_ms = ms;
  s->pitch_coefficient = coefficient(s->rate, ms);
}

void ach_control_bend(AchControl* s, double semitones)
{
  s->pitch_bend = pow(2.0, semitones/12.0);
}

void ach_control_init(AchControl* s, double rate)
{
  double w, sine, cosine, alpha, scale;
  memset(s,0,sizeof(*s));
  if(rate <= 0.0) rate=44100.0;
  s->rate=rate;
  s->tuning=440.0;
  s->pitch_bend=1.0;
  s->volume=1.0;
  s->decay=1000.0;
  s->target_frequency=440.0;
  s->accent_coefficient=coefficient(rate,15.0);
  s->main_coefficient=coefficient(rate,200.0);
  s->main_value=s->main_initial=1.0/s->main_coefficient;
  s->amp_increment=1000.0/rate;
  s->amp_decay=1.0-coefficient(rate,1230.0);
  s->amp_release=1.0-coefficient(rate,0.5);
  s->idle=1;
  ach_control_filter(s,1000.0,25.0);
  ach_control_slide_time(s,60.0);
  w=2.0*ACH_PI*200.0/rate;
  sine=sin(w);cosine=cos(w);
  alpha=sine/(2.0*sqrt(0.5));
  scale=1.0/(1.0+alpha);
  s->declick.a1=2.0*cosine*scale;
  s->declick.a2=(alpha-1.0)*scale;
  s->declick.b1=(1.0-cosine)*scale;
  s->declick.b0=s->declick.b2=0.5*s->declick.b1;
}

void ach_control_note(AchControl* s, int pitch, int accented, int slide)
{
  s->accent_gain=accented ? s->accent*0.01 : 0.0;
  s->main_coefficient=coefficient(s->rate,accented ? 200.0 : s->decay);
  s->main_initial=1.0/s->main_coefficient;
  s->amp_release=1.0-coefficient(s->rate,accented ? 50.0 : 1.0);
  s->target_frequency=s->tuning*pow(2.0,(pitch-69.0)/12.0);
  if(!slide) {
    s->slewed_frequency=s->target_frequency;
    s->main_value=s->main_initial;
    s->amp_time=0.0;
    s->note_on=1;
    if(s->idle) {
      s->declick.x1=s->declick.x2=s->declick.y1=s->declick.y2=0.0;
      s->declick_velocity=0.0;
    }
  }
  s->idle=0;
}

void ach_control_release(AchControl* s)
{
  s->note_on=0;
  s->amp_time=1230.0+s->amp_increment;
}

void ach_control_panic(AchControl* s)
{
  /* All Sound Off must silence immediately; ordinary Note Off preserves release. */
  ach_control_release(s);
  s->idle=1;
  s->amp_value=0.0;
  s->declick.x1=s->declick.x2=s->declick.y1=s->declick.y2=0.0;
  s->declick_velocity=0.0;
}

void ach_control_sample(AchControl* s, AchControlFrame* f)
{
  double main, tmp1, tmp2, amp, out;
  AchBiquad* b;
  if(s->idle) {
    f->frequency=s->target_frequency;
    f->cutoff=s->cutoff;
    f->amplitude=0.0;
    return;
  }
  s->slewed_frequency=s->target_frequency + s->pitch_coefficient*(s->slewed_frequency-s->target_frequency);
  f->frequency=s->slewed_frequency*s->pitch_bend;
  main=s->main_value*=s->main_coefficient;
  tmp1=s->env_scaler*(main-s->env_offset);
  tmp2=s->accent_gain>0.0 ? main : 0.0;
  s->accent_value=tmp2+s->accent_coefficient*(s->accent_value-tmp2);
  tmp2=s->accent_gain*s->accent_value;
  f->cutoff=s->cutoff*pow(2.0,tmp1+tmp2);
  /* Amp attack and hold are both zero. Preserve the inclusive time comparison:
     the first sample after a trigger reaches 1, then starts the decay. */
  if(s->amp_time<=0.0) {
    amp=s->amp_value+1.0*(1.0-s->amp_value);
    s->amp_time+=s->amp_increment;
  } else if(s->amp_time<=1230.0) {
    amp=s->amp_value+s->amp_decay*(0.0-s->amp_value);
    s->amp_time+=s->amp_increment;
  } else if(s->note_on) {
    amp=s->amp_value+s->amp_decay*(0.0-s->amp_value);
  } else {
    amp=s->amp_value+s->amp_release*(0.0-s->amp_value);
    s->amp_time+=s->amp_increment;
  }
  s->amp_value=amp;
  if(s->note_on) amp+=0.45*main+s->accent_gain*4.0*main;
  b=&s->declick;
  /* Equivalent LOWPASS12 difference equation with unity DC gain by
     construction. Direct form loses the small 1-a1-a2 term when the Motorola
     software mantissa rounds coefficients independently. Keep the velocity
     separately rather than subtracting two nearly equal output states. */
  s->declick_velocity=-b->a2*s->declick_velocity+
      b->b0*(amp+2.0*b->x1+b->x2-4.0*b->y1);
  out=b->y1+s->declick_velocity+FLT_MIN;
  b->x2=b->x1;b->x1=amp;b->y2=b->y1;b->y1=out;
  f->amplitude=out*s->volume;
}
