#include "panel_events.h"
#include "panel_constants.h"

static void y(AchNativePatch* p,unsigned int address,unsigned int word) {
  ach_events_write(p,ACH_EVENT_Y,address,word);
}
static void pair(AchNativePatch* p,unsigned int address,const unsigned int* words) {
  y(p,address,words[0]);y(p,address+1,words[1]);
}
static int interpolate(int a,int b,int raw) {
  return a+(int)(((AchPitchFixed)(b-a)*raw)/4095);
}
static int index(int raw) {return (raw*127+2047)/4095;}
void ach_panel_events_init(AchPanelEvents* s) {s->decay=79;}
void ach_panel_events_parameter(AchPanelEvents* s,AchNativeEvents* e,AchNativePatch* p,
                                const AchPanel* panel,int parameter) {
  int value=panel->values[parameter],i=index(value),low,high;
  switch(parameter) {
    case ACH_VOLUME:
      e->volume_q23=(unsigned int)(((AchPitchFixed)value*8388607L)/4095);
      y(p,0x35e,e->volume_q23);break;
    case ACH_CUTOFF:case ACH_AMOUNT:
      low=interpolate(ach_env_corners[0],ach_env_corners[1],panel->values[ACH_AMOUNT]);
      high=interpolate(ach_env_corners[2],ach_env_corners[3],panel->values[ACH_AMOUNT]);
      y(p,0x360,(unsigned int)interpolate(low,high,panel->values[ACH_CUTOFF])&0xffffffU);
      y(p,0x361,(unsigned int)interpolate(ach_offset_ends[0],ach_offset_ends[1],
                                       panel->values[ACH_CUTOFF])&0xffffffU);
      y(p,0x35f,(unsigned int)(((AchPitchFixed)panel->values[ACH_CUTOFF]*8388607L)/4095));
      break;
    case ACH_RESONANCE:y(p,0x362,ach_resonance[i]);break;
    case ACH_DECAY:
      s->decay=i;
      if(e->release_mode!=2)pair(p,0x304,ach_decay[i]);
      break;
    case ACH_ACCENT:e->accent_percent=(unsigned int)(value*100/4095);break;
    case ACH_PARAM1:
      if(!panel->family)pair(p,0x35b,ach_fine[i]);
      break;
    case ACH_PARAM2:
      if(!panel->family)pair(p,0x30a,ach_slide[i]);
      break;
  }
}
void ach_panel_events_note(const AchPanelEvents* s,AchNativePatch* p,int accent,int slide) {
  if(!accent) {
    pair(p,0x304,ach_decay[s->decay]);
    if(!slide)pair(p,0x300,ach_initial_decay[s->decay]);
  }
}
