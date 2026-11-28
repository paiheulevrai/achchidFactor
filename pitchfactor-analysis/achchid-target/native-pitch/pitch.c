#include "pitch.h"
#include "tables.h"
static AchPitchFixed unpack(const AchPitchWords *word) {
  return ((AchPitchFixed)word->high<<24)+(AchPitchFixed)word->low;
}
AchPitchFixed ach_pitch_note_q32(int note) {
  if(note<0)note=0;else if(note>127)note=127;
  return unpack(&pitch_notes[note]);
}
AchPitchFixed ach_pitch_bend_q47(int bend) {
  int index,fraction,third,small;
  AchPitchFixed a,b,c,d,second,slope;
  if(bend< -8192)bend=-8192;else if(bend>8191)bend=8191;
  index=(bend+8192)>>6;fraction=(bend+8192)&63;
  /* Uniform nodes at i-1, i, i+1, i+2. Newton u=1+fraction/64. */
  a=unpack(&pitch_bends[index]);b=unpack(&pitch_bends[index+1]);
  c=unpack(&pitch_bends[index+2]);d=unpack(&pitch_bends[index+3]);
  third=(int)(d-c-c-c+b+b+b-a);
  /* The table generator proves |third|*64 < 2^23: native int24 product. */
  small=third*(fraction-64)/192;
  second=((c-b-b+a)+(AchPitchFixed)small)*(AchPitchFixed)fraction;
  second>>=7;
  slope=(b-a)+second;
  return a+((slope*(AchPitchFixed)(fraction+64))>>6);
}
