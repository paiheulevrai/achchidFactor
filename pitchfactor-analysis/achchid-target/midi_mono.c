#include "midi_mono.h"

static int find(const AchMidi* s, int key) {
  int i;
  for (i=0;i<s->count;++i) if (s->held[i]==key) return i;
  return -1;
}
static void remove_at(AchMidi* s, int index) {
  int i;
  for (i=index;i+1<s->count;++i) {
    s->held[i]=s->held[i+1]; s->accent[i]=s->accent[i+1];
  }
  --s->count;
}
static void sound(AchMidi* s, int slide) {
  int key=s->held[s->count-1];
  s->callbacks.note(s->context,key>=128 ? 36 : key,s->accent[s->count-1],slide);
}
static void down(AchMidi* s, int key, int accent) {
  int legato=s->count!=0;
  int index=find(s,key);
  /* A repeated Note On retriggers that key; it does not accumulate key counts. */
  if (index>=0) remove_at(s,index);
  s->held[s->count]=key; s->accent[s->count]=accent; ++s->count;
  sound(s,legato);
}
static void up(AchMidi* s, int key) {
  int index=find(s,key), was_current;
  if (index<0) return;
  was_current=index==s->count-1;
  remove_at(s,index);
  if (!was_current) return;
  if (s->count) sound(s,1);
  else s->callbacks.release(s->context);
}
void ach_midi_init(AchMidi* s, int channel, const AchMidiCallbacks* cb, void* context) {
  s->callbacks=*cb; s->context=context;
  s->channel=channel>=0 && channel<16 ? channel : 0;
  s->accent_threshold=100;
  s->status=s->position=s->first=s->sysex=s->count=0;
}
void ach_midi_panic(AchMidi* s) {
  s->count=0;
  s->callbacks.panic(s->context);
}
void ach_midi_bassbot(AchMidi* s) {
  s->accent_threshold=112;
}
void ach_midi_channel(AchMidi* s, int channel) {
  if (channel<0 || channel>=16 || channel==s->channel) return;
  ach_midi_panic(s); s->channel=channel;
  s->status=s->position=s->sysex=0;
}
void ach_midi_test(AchMidi* s, int accented, int pressed) {
  int key=accented ? 129 : 128;
  if (pressed) {
    if (find(s,key)<0) down(s,key,accented!=0);
  } else up(s,key);
}
void ach_midi_feed(AchMidi* s, unsigned int byte) {
  int type;
  if (byte>255) return;
  /* System real-time can occur between ANY two MIDI bytes, including SysEx. */
  if (byte>=0xf8) {
    if (byte==0xff) {
      ach_midi_panic(s); s->status=s->position=s->sysex=0;
    }
    return;
  }
  if (byte>=0x80) {
    if (byte==0xf0) {s->sysex=1; s->status=s->position=0; return;}
    if (byte>=0xf0) {s->sysex=0; s->status=s->position=0; return;}
    s->sysex=0; s->status=(int)byte; s->position=0; return;
  }
  if (s->sysex || !s->status) return;
  type=s->status&0xf0;
  if (type==0xc0 || type==0xd0) return; /* One-byte messages have no synth action yet. */
  if (!s->position) {s->first=(int)byte; s->position=1; return;}
  s->position=0;
  if ((s->status&15)!=s->channel) return;
  if (type==0x90) {
    if (byte) down(s,s->first,(int)byte>=s->accent_threshold);
    else up(s,s->first);
  } else if (type==0x80) up(s,s->first);
  else if (type==0xe0) s->callbacks.bend(s->context,s->first+((int)byte<<7)-8192);
  else if (type==0xb0) {
    if (s->first==120 || s->first==123) ach_midi_panic(s);
    else s->callbacks.control(s->context,s->first,(int)byte);
  }
}
