#ifndef ACH_EVENT_SCENARIO_H
#define ACH_EVENT_SCENARIO_H
#define EVENT_COUNT (1024+16384+256+15)
typedef struct {int kind,a,b,c,clear;} EventCase;
/* Deterministic test transport only, not a MIDI parser. */
static EventCase event_case(int index) {
  EventCase e;int part;
  e.kind=0;e.a=e.b=e.c=0;e.clear=(index&7)==0;
  if(index<1024) {
    part=index&7;e.a=index>>3;
    if(part==1 || part==3)e.b=1;
    if(part==1 || part==6)e.c=1;
    if(part==2 || part==4 || part==7)e.kind=1;
    if(part==5)e.kind=2;
  }else if(index<1024+16384){e.kind=3;e.a=index-1024-8192;}
  else if(index<1024+16384+256){part=index-1024-16384;e.kind=4;e.a=part<128?7:22;e.b=part&127;}
  else {
    part=index-(1024+16384+256);e.clear=0;
    if(part<2){e.kind=4;e.a=part?65:64;e.b=127;}
    else if(part<4){e.kind=0;e.a=part==2?-1:128;e.b=1;}
    else if(part<6){e.kind=3;e.a=part==4?-9000:9000;}
    else if(part==6)e.kind=2;
    else if(part==7){e.kind=0;e.a=69;e.b=1;}
    else if(part==8){e.kind=3;e.a=0;}
    else if(part==9){e.kind=4;e.a=7;e.b=64;}
    else if(part==10)e.kind=1;
    else if(part==11){e.kind=0;e.a=70;e.c=1;}
    else if(part==12)e.kind=2;
    else if(part==13){e.kind=0;e.a=71;}
    else e.kind=1;
  }
  return e;
}
static void event_run(AchNativeEvents* s,AchNativePatch* p,EventCase e) {
  if(e.clear)ach_events_patch_clear(p);
  switch(e.kind) {
  case 0:ach_events_note(s,p,e.a,e.b,e.c);break;
  case 1:ach_events_release(s,p);break;
  case 2:ach_events_panic(s,p);break;
  case 3:ach_events_bend(s,p,e.a);break;
  case 4:ach_events_cc(s,p,e.a,e.b);break;
  }
}
#endif
