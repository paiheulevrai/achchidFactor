#include "events.h"
#include "constants.h"
void ach_events_write(AchNativePatch* p,unsigned int space,unsigned int address,unsigned int word) {
  unsigned int i;
  for(i=0;i<p->count;++i)if(p->words[i].space==space && p->words[i].address==address) {
    p->words[i].word=word;return;
  }
  /* Union of all event addresses is bounded below capacity64. */
  p->words[p->count].space=space;p->words[p->count].address=address;
  p->words[p->count].word=word;++p->count;
}
static void y(AchNativePatch* p,unsigned int address,unsigned int word) {ach_events_write(p,ACH_EVENT_Y,address,word);}
static void fixed(AchNativePatch* p,unsigned int address,AchPitchFixed n) {
  y(p,address,(unsigned int)(n&0xffffffL));y(p,address+1,(unsigned int)((n>>24)&0xffffffL));
}
static void rc(AchNativePatch* p,unsigned int address,const unsigned int* values) {
  y(p,address+4,values[0]);y(p,address+5,values[1]);
}
static void parameters(AchNativeEvents* s,AchNativePatch* p) {
  y(p,0x281a,ach_accent_q23[s->accented]);
  y(p,0x2835,s->note_on?ach_boost_q23[s->accented]:0);
}
static void reset_declick(AchNativePatch* p) {
  unsigned int i;for(i=5;i<11;++i){ach_events_write(p,ACH_EVENT_X,0x2340+i,0);y(p,0x2340+i,0);}
}
void ach_events_patch_clear(AchNativePatch* p) {p->count=0;}
void ach_events_init(AchNativeEvents* s) {
  s->note_on=0;s->idle=1;s->accented=0;s->release_mode=0;
  s->accent_percent=85;s->volume_q23=1509949;s->bend_q47=ach_pitch_bend_q47(0);
}
void ach_events_note(AchNativeEvents* s,AchNativePatch* p,int note,int accent,int slide) {
  AchPitchFixed frequency=ach_pitch_note_q32(note);
  s->accented=accent?(int)s->accent_percent:0;s->release_mode=accent?2:1;
  rc(p,0x2800,ach_main_rc[accent?1:0]);rc(p,0x2812,ach_amp_decay_rc);
  fixed(p,0x2808,frequency);
  if(!slide) {
    y(p,0x2800,ach_initial_main[accent?1:0][0]);y(p,0x2801,ach_initial_main[accent?1:0][1]);
    fixed(p,0x2806,frequency);y(p,0x2819,1);s->note_on=1;
    if(s->idle){reset_declick(p);y(p,ACH_EVENT_RESET_ADDRESS,1);}
  }
  s->idle=0;y(p,0x2818,1);y(p,0x2839,0);parameters(s,p);
}
void ach_events_release(AchNativeEvents* s,AchNativePatch* p) {
  s->note_on=0;rc(p,0x2812,ach_release_rc[s->release_mode]);y(p,0x2818,0);y(p,0x2835,0);
}
void ach_events_panic(AchNativeEvents* s,AchNativePatch* p) {
  s->note_on=0;s->idle=1;y(p,0x2835,0);fixed(p,0x2812,0);reset_declick(p);
  y(p,0x2838,0);y(p,0x2839,1);y(p,ACH_EVENT_RESET_ADDRESS,0);
}
void ach_events_bend(AchNativeEvents* s,AchNativePatch* p,int bend) {
  s->bend_q47=ach_pitch_bend_q47(bend);
  y(p,0x2831,(unsigned int)((s->bend_q47+8388608L)>>24));fixed(p,0x2840,s->bend_q47);
}
int ach_events_cc(AchNativeEvents* s,AchNativePatch* p,int cc,int value) {
  if(value<0)value=0;
  if(value>127)value=127;
  if(cc==7){s->volume_q23=ach_volume_q23[value];y(p,0x2836,s->volume_q23);return 1;}
  if(cc==22){s->accent_percent=(unsigned int)(value*100/127);return 1;}
  return 0;
}
