#ifndef ACH_OPEN303_CONTROL_H
#define ACH_OPEN303_CONTROL_H

/* Open303 control path, C89. Floating implementation is a reference/baseline;
   it is not a claim that per-sample software floating point meets real time. */
typedef struct {
  double b0, b1, b2, a1, a2, x1, x2, y1, y2;
} AchBiquad;

typedef struct {
  double rate, tuning, pitch_bend, volume;
  double cutoff, amount, decay, accent, slide_ms;
  double env_scaler, env_offset;
  double main_coefficient, main_initial, main_value;
  double target_frequency, slewed_frequency, pitch_coefficient;
  double accent_gain, accent_value, accent_coefficient;
  double amp_value, amp_time, amp_increment, amp_decay, amp_release;
  int note_on, idle;
  AchBiquad declick;
  double declick_velocity;
} AchControl;

typedef struct {
  double frequency, cutoff, amplitude;
} AchControlFrame;

void ach_control_init(AchControl*, double sample_rate);
void ach_control_filter(AchControl*, double cutoff, double amount);
void ach_control_slide_time(AchControl*, double actual_time_ms);
void ach_control_note(AchControl*, int midi_pitch, int accent, int slide);
void ach_control_release(AchControl*);
void ach_control_panic(AchControl*);
void ach_control_bend(AchControl*, double semitones);
void ach_control_sample(AchControl*, AchControlFrame*);

#endif
