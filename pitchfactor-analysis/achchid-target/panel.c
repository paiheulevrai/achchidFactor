#include "panel.h"
#include <math.h>
#include <string.h>
#ifdef ACH_PANEL_FIXED
#include "panel_values.h"
static int display_cutoff(int raw) {
  long scaled=(long)raw*256;
  int index=(int)(scaled/4095),fraction=(int)(scaled%4095);
  if(index==256)return ach_display_cutoff[256];
  return ach_display_cutoff[index]+(int)(((long)(ach_display_cutoff[index+1]-
      ach_display_cutoff[index])*fraction)/4095);
}
#endif

static const int braids_models[4]={0,2,3,14};
static const char* const braids_names[4]={"CSAW","SAW-SQUARE","SINE-TRI","SAW-SWARM"};
static const char* const families[2]={"303","BRAIDS"};
static const char* const names[11]={
  "Volume","Cutoff","Resonance","Env amount","Decay","Engine","Accent","Param1","Param2","Shaper","Model"
};
static int model_count(int family) {return family==0 ? 2 : 4;}
static int model_index(int family,int model) {
  int i;
  if(family==0)return model>=0 && model<2 ? model : -1;
  if(family!=1)return -1;
  for(i=0;i<4;++i)if(braids_models[i]==model)return i;
  return -1;
}
static void changed(AchPanel* s,int parameter,int value) {
  s->parameter=parameter;s->elapsed=0;s->boot=0;
  if(s->changed)s->changed(s->context,parameter,value);
}
static void set(AchPanel* s,int parameter,int raw) {
  int family;
  if(s->values[parameter]==raw)return;
  s->values[parameter]=raw;
  if(parameter==ACH_FAMILY) {
    family=raw*2/4096;
    if(family==s->family)return;
    s->family=family;
    changed(s,parameter,family);
  } else changed(s,parameter,raw);
}
void ach_panel_init(AchPanel* s,AchPanelChanged callback,void* context) {
  int i;
  memset(s,0,sizeof(*s));
  s->changed=callback;s->context=context;s->boot=1;s->parameter=-1;
  s->values[ACH_VOLUME]=2048;s->values[ACH_CUTOFF]=1697;
  s->values[ACH_RESONANCE]=3071;s->values[ACH_AMOUNT]=3071;
  s->values[ACH_DECAY]=2552;s->values[ACH_ACCENT]=3481;
  s->values[ACH_PARAM1]=2048;s->values[ACH_PARAM2]=160;
  for(i=0;i<10;++i)s->last_pot[i]=-1;
}
void ach_panel_pot(AchPanel* s,int pot,int value) {
  int previous,target,family;
  if(pot<0 || pot>=10 || value<0 || value>4095)return;
  previous=s->last_pot[pot];
  if(previous<0){s->last_pot[pot]=value;return;}
  if(value-previous<8 && previous-value<8)return;
  s->last_pot[pot]=value;
  if(s->pickup[pot]) {
    target=s->values[pot];
    if(!((previous<=target && value>=target) || (previous>=target && value<=target) ||
         (value-target<=16 && target-value<=16)))return;
    s->pickup[pot]=0;
  }
  if(pot==ACH_FAMILY) {
    family=value*2/4096;
    /* Hysteresis on the family border, after the per-pot deadband. */
    if(family>s->family && value<2048+24)return;
    if(family<s->family && value>2048-24)return;
  }
  set(s,pot,value);
}
void ach_panel_encoder(AchPanel* s,int steps) {
  int count,value;
  if(!steps)return;
  count=model_count(s->family);
  value=model_index(s->family,s->models[s->family]);
  if(value<0)return;
  value=(value+steps%count)%count;
  if(value<0)value+=count;
  if(s->family==1)value=braids_models[value];
  s->models[s->family]=value;
  changed(s,ACH_MODEL,value);
}
void ach_panel_cc(AchPanel* s,int cc,int value) {
  int parameter=-1,raw;
  if(value<0 || value>127)return;
  /* Custom-firmware mapping; not an Eventide CC contract. */
  switch(cc) {
    case 7: parameter=ACH_VOLUME;break;
    case 74:parameter=ACH_CUTOFF;break;
    case 71:parameter=ACH_RESONANCE;break;
    case 73:parameter=ACH_AMOUNT;break;
    case 75:parameter=ACH_DECAY;break;
    case 20:parameter=ACH_FAMILY;break;
    case 22:parameter=ACH_ACCENT;break;
    case 23:parameter=ACH_PARAM1;break;
    case 24:parameter=ACH_PARAM2;break;
    case 25:parameter=ACH_SHAPER;break;
    case 21:
      raw=value;
      if(model_index(s->family,raw)<0)return;
      s->models[s->family]=raw;changed(s,ACH_MODEL,raw);return;
    default:return;
  }
  if(parameter==ACH_FAMILY) {
    if(value>1)return;
    raw=value*2048+1024;
  } else raw=(value*4095+63)/127;
  s->pickup[parameter]=1;
  set(s,parameter,raw);
}
const char* ach_panel_model_name(int family,int model) {
  int index=model_index(family,model);
  if(index<0)return "?";
  if(family==0)return model ? "SQUARE" : "SAW";
  return braids_names[index];
}
const char* ach_panel_parameter_name(const AchPanel* s,int parameter) {
  if(parameter<0 || parameter>ACH_MODEL)return "?";
  if(parameter==ACH_PARAM1)return s->family==1 ? "Timbre" : "Fine";
  if(parameter==ACH_PARAM2)return s->family==1 ? "Color" : "Slide";
  return names[parameter];
}
double ach_panel_parameter_value(const AchPanel* s,int parameter) {
  double raw;
  if(parameter<0 || parameter>ACH_MODEL)return 0.0;
  if(parameter==ACH_MODEL)return s->models[s->family];
  if(parameter==ACH_FAMILY)return s->family;
  raw=s->values[parameter]/4095.0;
  switch(parameter) {
    case ACH_VOLUME:return raw;
    case ACH_CUTOFF:
#ifdef ACH_PANEL_FIXED
      return display_cutoff(s->values[parameter]);
#else
      return 20.0*pow(1000.0,raw);
#endif
    case ACH_RESONANCE:case ACH_AMOUNT:case ACH_ACCENT:return 100.0*raw;
    case ACH_DECAY:
#ifdef ACH_PANEL_FIXED
      return ach_display_decay[(s->values[parameter]*127+2047)/4095];
#else
      return 30.0*pow(100.0,raw);
#endif
    case ACH_SHAPER:return 0.0;
    case ACH_PARAM1:return s->family==1 ? 32767.0*raw : -100.0+200.0*raw;
    case ACH_PARAM2:return s->family==1 ? 32767.0*raw : 60.0+1020.0*raw;
  }
  return 0.0;
}
void ach_panel_tick(AchPanel* s,int milliseconds) {
  unsigned long delta;
  milliseconds&=0xffffff;
  delta=(unsigned long)((milliseconds-s->previous_tick)&0xffffff);
  s->previous_tick=milliseconds;
  s->elapsed+=delta;
  if(s->boot && s->elapsed>=2000){s->boot=0;s->elapsed=0;}
}
static void window(const char* text,unsigned long elapsed,char out[ACH_PANEL_TEXT+1]) {
  unsigned length=(unsigned)strlen(text),start=0,i;
  if(length>ACH_PANEL_TEXT)start=(unsigned)((elapsed/250)%(length+3));
  for(i=0;i<ACH_PANEL_TEXT;++i)out[i]=(start+i<length) ? text[start+i] : ' ';
  out[ACH_PANEL_TEXT]=0;
}
void ach_panel_screen(const AchPanel* s,char output[ACH_PANEL_TEXT+1]) {
  char text[48],number[12];
  int value,position,i;
  unsigned long name_duration=650;
  const char* name=ach_panel_parameter_name(s,s->parameter);
  unsigned long elapsed=s->elapsed;
  if(s->boot){window("aChChid",elapsed,output);return;}
  if(strlen(name)>ACH_PANEL_TEXT)name_duration+=(strlen(name)-ACH_PANEL_TEXT)*250;
  if(s->parameter>=0 && elapsed<name_duration+850 && s->parameter!=ACH_FAMILY && s->parameter!=ACH_MODEL) {
    if(s->parameter==ACH_SHAPER){window("OFF",0,output);return;}
    if(elapsed<name_duration){window(name,elapsed,output);return;}
    value=(int)(ach_panel_parameter_value(s,s->parameter)*(s->parameter==ACH_VOLUME ? 100.0 : 1.0));
    position=0;if(value<0){number[position++]='-';value=-value;}
    i=position;
    do {number[position++]=(char)('0'+value%10);value/=10;}while(value);
    number[position]=0;
    for(--position;i<position;++i,--position){char c=number[i];number[i]=number[position];number[position]=c;}
    window(number,0,output);return;
  }
  /* Motorola's strcpy macro drops const in its builtin prototype. */
  text[0]=0;strcat(text,families[s->family]);strcat(text," ");
  strcat(text,ach_panel_model_name(s->family,s->models[s->family]));
  window(text,elapsed,output);
}
