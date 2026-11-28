#ifndef ACHCHID_MIDI_MONO_H
#define ACHCHID_MIDI_MONO_H

/* C89, including targets where a char/int occupies a 24-bit addressable word. */
typedef struct {
  void (*note)(void*, int pitch, int accent, int slide);
  void (*release)(void*);
  void (*panic)(void*);
  void (*bend)(void*, int value); /* -8192 ... 8191 */
  void (*control)(void*, int cc, int value);
} AchMidiCallbacks;

typedef struct {
  AchMidiCallbacks callbacks;
  void* context;
  int channel, accent_threshold;
  int status, position, first, sysex;
  int count;
  int held[130], accent[130]; /* 128 MIDI keys, two independent test switches. */
} AchMidi;

void ach_midi_init(AchMidi*, int channel, const AchMidiCallbacks*, void* context);
/* Opt-in BassBot-style accent threshold (112 inclusive); call after init. */
void ach_midi_bassbot(AchMidi*);
void ach_midi_feed(AchMidi*, unsigned int byte);
void ach_midi_test(AchMidi*, int accented, int down);
void ach_midi_panic(AchMidi*);
void ach_midi_channel(AchMidi*, int channel);

#endif
