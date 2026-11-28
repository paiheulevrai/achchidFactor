#ifndef ACHCHID_TB303_FILTER_H
#define ACHCHID_TB303_FILTER_H

/* Open303 TB_303 path, C89. Sample rate is the OVERSAMPLED rate. */
typedef struct {
  double two_pi_over_rate, resonance, b0, k, g;
  double hp_b0, hp_b1, hp_a1, hp_x1, hp_y1;
  double y1, y2, y3, y4;
} AchFilter;

#ifdef __cplusplus
extern "C" {
#endif
void ach_filter_init(AchFilter*, double sample_rate);
void ach_filter_reset(AchFilter*);
void ach_filter_resonance(AchFilter*, double percent);
void ach_filter_cutoff(AchFilter*, double hz);
double ach_filter_sample(AchFilter*, double input);
#ifdef __cplusplus
}
#endif

#endif
