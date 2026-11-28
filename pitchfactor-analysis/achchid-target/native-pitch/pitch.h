#ifndef ACH_NATIVE_PITCH_H
#define ACH_NATIVE_PITCH_H
#ifdef ACH_HOST
#include <stdint.h>
typedef int64_t AchPitchFixed;
#else
/* Motorola C89: int24, long48. No software floating point. */
typedef long AchPitchFixed;
#endif
#ifdef __cplusplus
extern "C" {
#endif
/* MIDI note clamped to 0..127, A4=440Hz, unsigned positive frequency Q32. */
AchPitchFixed ach_pitch_note_q32(int note);
/* Signed MIDI bend clamped to -8192..8191, range +/-2 semitones.
   Returns round-accurate 2^(bend/49152)/4 in positive Q47. */
AchPitchFixed ach_pitch_bend_q47(int bend);
#ifdef __cplusplus
}
#endif
#endif
