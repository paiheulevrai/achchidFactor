/* Derived from the repository's Open303 TeeBeeFilter (TB_303 mode only)
   and OnePoleFilter (150 Hz feedback highpass). See README.fr.md. */
#include "tb303_filter.h"
#include <math.h>
#include <float.h>

#define ACH_PI 3.1415926535897932384626433832795
#define ACH_INV_SQRT2 0.70710678118654752440084436210485

void ach_filter_reset(AchFilter* s)
{
  s->hp_x1 = s->hp_y1 = 0.0;
  s->y1 = s->y2 = s->y3 = s->y4 = 0.0;
}

void ach_filter_init(AchFilter* s, double rate)
{
  double x;
  if (rate <= 0.0) rate = 44100.0;
  s->two_pi_over_rate = 2.0 * ACH_PI / rate;
  x = exp(-2.0 * ACH_PI * 150.0 * (1.0 / rate));
  s->hp_b0 = 0.5 * (1.0 + x);
  s->hp_b1 = -0.5 * (1.0 + x);
  s->hp_a1 = x;
  s->resonance = 0.0;
  ach_filter_cutoff(s, 1000.0);
  ach_filter_reset(s);
}

void ach_filter_resonance(AchFilter* s, double percent)
{
  /* Same parameter law; caller updates cutoff after changing resonance. */
  double raw = 0.01 * percent;
  s->resonance = (1.0 - exp(-3.0 * raw)) / (1.0 - exp(-3.0));
}

void ach_filter_cutoff(AchFilter* s, double hz)
{
  double wc, fx, r;
  if (hz < 20.0) hz = 20.0;
  else if (hz > 20000.0) hz = 20000.0;
  wc = s->two_pi_over_rate * hz;
  fx = wc * ACH_INV_SQRT2 / (2 * ACH_PI);
  r = s->resonance;
  /* The generic a1/k polynomials are overwritten or unused in TB_303 mode. */
  s->b0 = (0.00045522346 + 6.1922189 * fx) /
          (1.0 + 12.358354 * fx + 4.4156345 * (fx * fx));
  s->k = fx*(fx*(fx*(fx*(fx*(fx+7198.6997)-5837.7917)-476.47308)+614.95611)+213.87126)+16.998792;
  s->g = s->k * 0.058823529411764705882352941176471;
  s->g = (s->g - 1.0) * r + 1.0;
  s->g = s->g * (1.0 + r);
  s->k = s->k * r;
}

double ach_filter_sample(AchFilter* s, double input)
{
  double feedback, highpass, y0;
  feedback = s->k * s->y4;
  highpass = s->hp_b0 * feedback + s->hp_b1 * s->hp_x1 +
             s->hp_a1 * s->hp_y1 + FLT_MIN;
  s->hp_x1 = feedback;
  s->hp_y1 = highpass;
  y0 = input - highpass;
  s->y1 += 2*s->b0*(y0-s->y1+s->y2);
  s->y2 += s->b0*(s->y1-2*s->y2+s->y3);
  s->y3 += s->b0*(s->y2-2*s->y3+s->y4);
  s->y4 += s->b0*(s->y3-2*s->y4);
  return 2*s->g*s->y4;
}
