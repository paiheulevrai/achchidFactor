#include "csaw.h"
#include "swarm.h"
#include "analog.h"
#include "sawsquare-next/sawsquare.h"
#include "midi_mono.h"
#include "events.h"

/* Original resident GPIO/timer receiver -> bounded native pump -> raw-byte queue. */
volatile unsigned int resident_rx[256],resident_rx_write,resident_rx_read,resident_rx_fault;
volatile int resident_request[4]; /* model, raw Braids pitch, timbre, color */
int resident_sync[24],resident_output[26];
unsigned int resident_stats[6]; /* note, release, panic, bend, model, overflow */
AchNativePatch resident_patch;
static AchCsaw csaw;
static AchSwarm swarm;
static AchAnalogMacro analog;
static AchMidi midi;
static AchNativeEvents events;
static int initialized_model;
static unsigned int dispatched;
#ifdef ACH_PANEL
#include "../panel-stream/runtime.h"
#endif

static void model_init(int model) {
  if(model==0)ach_csaw_init(&csaw);
  else if(model==14)ach_swarm_init(&swarm,0x21UL);
  else ach_analog_macro_init(&analog);
  initialized_model=model;
}
static void note(void* context,int pitch,int accent,int slide) {
  (void)context;
  ++dispatched;
  ach_events_note(&events,&resident_patch,pitch,accent,slide);
#ifdef ACH_PANEL
  panel_runtime_note(accent,slide);
#endif
  resident_request[1]=pitch*128+1536;
  if(resident_request[0]==14)ach_swarm_strike(&swarm);
  ++resident_stats[0];
}
static void release(void* context) {
  (void)context;++dispatched;ach_events_release(&events,&resident_patch);++resident_stats[1];
}
static void panic(void* context) {
  (void)context;++dispatched;ach_events_panic(&events,&resident_patch);++resident_stats[2];
}
static void bend(void* context,int value) {
  (void)context;++dispatched;ach_events_bend(&events,&resident_patch,value);++resident_stats[3];
}
#ifndef ACH_PANEL
#define voice_control control
#endif
static void voice_control(void* context,int cc,int value) {
  (void)context;
  ++dispatched;
  if(cc==21) {
    if(value==0 || value==2 || value==3 || value==14) {
      if(value!=resident_request[0]) {
        resident_request[0]=value;model_init(value);++resident_stats[4];
      }
    }
  } else if(cc==23)resident_request[2]=value*32767/127;
  else if(cc==24)resident_request[3]=value*32767/127;
  else ach_events_cc(&events,&resident_patch,cc,value);
}
#ifdef ACH_PANEL
static void control(void* context,int cc,int value) {
  (void)context;++dispatched;panel_runtime_cc(cc,value);
}
#endif

int resident_braids_entry(int command) {
  int model,pitch,timbre,color,i;
  unsigned int queued;
  AchMidiCallbacks cb;
  if(command==0) {
    cb.note=note;cb.release=release;cb.panic=panic;cb.bend=bend;cb.control=control;
    ach_midi_init(&midi,0,&cb,0);ach_midi_bassbot(&midi);ach_events_init(&events);
    resident_rx_write=resident_rx_read=resident_rx_fault=0;
    for(i=0;i<6;++i)resident_stats[i]=0;
    ach_events_patch_clear(&resident_patch);
#ifdef ACH_PANEL
    panel_runtime_init();
#endif
    model=resident_request[0];
    if(model!=0 && model!=2 && model!=3 && model!=14)return -1;
    model_init(model);return 0;
  }
  if(command==2){ach_swarm_strike(&swarm);return 0;}
  if(command!=1)return -1;
  ach_events_patch_clear(&resident_patch);
  queued=(resident_rx_write-resident_rx_read)&0xffffffU;
  if(resident_rx_fault || queued>256) {
    resident_rx_fault=0;
    resident_rx_read=resident_rx_write;++resident_stats[5];ach_midi_panic(&midi);
    midi.status=midi.position=midi.sysex=0;
  } else {
    /* One action and <=32 bytes per block keeps a burst from starving audio.
       The parser retains running status/partial messages for the next block. */
    if(queued>32)queued=32;
    dispatched=0;
    while(queued && !dispatched) {
      unsigned int byte=resident_rx[resident_rx_read&255U];
      resident_rx_read=(resident_rx_read+1)&0xffffffU;
      ach_midi_feed(&midi,byte);--queued;
    }
  }
  model=resident_request[0];pitch=resident_request[1];
#ifdef ACH_PANEL
  panel_runtime_service();
  model=resident_request[0];pitch=resident_request[1];
  if(!panel_runtime_family()) {
    for(i=0;i<24;++i)resident_output[i+1]=0;
    return 0;
  }
#endif
  timbre=resident_request[2];color=resident_request[3];
  if(model!=initialized_model)model_init(model);
  if(model==0)ach_csaw_render(&csaw,pitch,timbre,color,resident_sync,resident_output+1,0,24);
  else if(model==14)ach_swarm_render(&swarm,pitch,timbre,color,resident_sync,resident_output+1,24);
  else if(model==2)ach_sawsquare_next_render(&analog,pitch,timbre,color,resident_sync,resident_output+1,24);
  else if(model==3)ach_sinetriangle_render(&analog,pitch,timbre,color,resident_sync,resident_output+1,24);
  else return -1;
  return 0;
}
#ifdef ACH_PANEL
#include "../panel-stream/runtime.c"
#endif
