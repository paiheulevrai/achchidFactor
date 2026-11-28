#ifndef ACH_NATIVE_EVENTS_H
#define ACH_NATIVE_EVENTS_H
#include "../native-pitch/pitch.h"
#ifdef __cplusplus
extern "C" {
#endif
#define ACH_EVENT_PATCH_MAX 64
#define ACH_EVENT_X 0
#define ACH_EVENT_Y 1
/* Sticky request consumed/cleared once by ISR before control_sample.
   Panic cancels an earlier request; a subsequent non-slide idle note sets it. */
#define ACH_EVENT_RESET_ADDRESS 0x283a
/* Each entry is one physical 24-bit memory write; publish only a complete patch.
   Consumer applies entries in order, before control_sample, without C reentry. */
typedef struct { unsigned int space,address,word; } AchNativeWord;
typedef struct { unsigned int count; AchNativeWord words[ACH_EVENT_PATCH_MAX]; } AchNativePatch;
/* Generated RAM defaults for x2, 90 words. Apply at startup, not in the ISR.
   Includes control/declick state, not the separately owned cutoff LUT. */
extern const AchNativeWord ach_events_initial_x2[90];
typedef struct {
  int note_on,idle,accented,release_mode;
  unsigned int accent_percent,volume_q23;
  AchPitchFixed bend_q47;
} AchNativeEvents;
/* Fixed configuration: 48kHz, cutoff350, amount75, decay530ms, accent85%,
   volume.18, slide100ms, A4=440, bend +/-2 semitones. Init resets C state only;
   the native control RAM/coefficients must already have their startup image. */
void ach_events_init(AchNativeEvents*);
/* Clear once before gathering all events for one block. Event calls APPEND;
   a repeated space/address replaces its previous value (last write wins). */
void ach_events_patch_clear(AchNativePatch*);
void ach_events_write(AchNativePatch*,unsigned int space,unsigned int address,unsigned int word);
void ach_events_note(AchNativeEvents*,AchNativePatch*,int note,int accent,int slide);
void ach_events_release(AchNativeEvents*,AchNativePatch*);
void ach_events_panic(AchNativeEvents*,AchNativePatch*);
void ach_events_bend(AchNativeEvents*,AchNativePatch*,int signed_bend);
/* CC7 -> volume 0..1. CC22 -> accent 0..100%, latched on next note.
   Returns 1 when supported, 0 (patch unchanged) otherwise. */
int ach_events_cc(AchNativeEvents*,AchNativePatch*,int cc,int value);
#ifdef __cplusplus
}
#endif
#endif
