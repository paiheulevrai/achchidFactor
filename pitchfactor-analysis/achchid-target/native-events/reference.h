#pragma once
#include "events.h"
#include "scenario.h"
#include "../../achchid-prototype/control_image.h"
#include <cstdio>
struct EventOracle {
  dsp56k::DefaultMemoryValidator validator;
  dsp56k::Memory expected{validator,0x20000},actual{validator,0x20000};
  AchControl control;
  AchNativeEvents hostState;
  AchNativePatch hostPatch{};
  unsigned maxPatch=0;int64_t maxBendError=0;
  unsigned expectedReset=0,resetChecks=0;
  EventOracle() {
    ach_control_init(&control,48000);ach_control_filter(&control,350,75);
    control.accent=85;control.decay=530;control.volume=.18;ach_control_slide_time(&control,100);
    achprobe::init(expected,control,false,2);ach_events_init(&hostState);
    for(const auto& w:ach_events_initial_x2)actual.set(w.space?dsp56k::MemArea_Y:dsp56k::MemArea_X,w.address,w.word);
    assert(actual.get(dsp56k::MemArea_Y,ACH_EVENT_RESET_ADDRESS)==0);
  }
  bool check(int index,const AchNativePatch& patch) {
    auto e=event_case(index);event_run(&hostState,&hostPatch,e);
    // Simulate consumption of the preceding block before starting a fresh patch.
    if(e.clear){actual.set(dsp56k::MemArea_Y,ACH_EVENT_RESET_ADDRESS,0);expectedReset=0;}
    if(e.kind==0 && !e.c && control.idle)expectedReset=1;
    if(e.kind==2)expectedReset=0;
    if(e.kind==2) {
      for(unsigned addr=0x2345;addr<=0x234a;++addr)for(auto space:{dsp56k::MemArea_X,dsp56k::MemArea_Y}) {
        actual.set(space,addr,0x123456+addr);expected.set(space,addr,0x123456+addr);
      }
      actual.set(dsp56k::MemArea_Y,0x2812,123456);expected.set(dsp56k::MemArea_Y,0x2812,123456);
      actual.set(dsp56k::MemArea_Y,0x2838,123456);expected.set(dsp56k::MemArea_Y,0x2838,123456);
    }
    if(patch.count!=hostPatch.count || patch.count>ACH_EVENT_PATCH_MAX){std::printf("FAIL count index%d actual%u host%u\n",index,patch.count,hostPatch.count);return false;}
    for(unsigned i=0;i<patch.count;++i) {
      const auto& a=patch.words[i];const auto& b=hostPatch.words[i];
      if(a.space!=b.space || a.address!=b.address || a.word!=b.word){std::printf("FAIL integer patch index%d entry%u: %u:%x=%x vs %u:%x=%x\n",index,i,a.space,a.address,a.word,b.space,b.address,b.word);return false;}
      actual.set(a.space?dsp56k::MemArea_Y:dsp56k::MemArea_X,a.address,a.word);
    }
    switch(e.kind) {
    case 0:ach_control_note(&control,std::max(0,std::min(127,e.a)),e.b,e.c);achprobe::note(expected,control,e.a,e.b,e.c);break;
    case 1:ach_control_release(&control);achprobe::release(expected,control);break;
    case 2:ach_control_panic(&control);achprobe::panic(expected,control);break;
    case 3:ach_control_bend(&control,std::max(-8192,std::min(8191,e.a))*2.0/8192);achprobe::parameters(expected,control);break;
    case 4:
      if(e.a==7){control.volume=e.b/127.0;expected.set(dsp56k::MemArea_Y,0x2836,achprobe::q23(control.volume));}
      if(e.a==22)control.accent=e.b*100/127;
      break;
    }
    for(unsigned addr=0x2800;addr<0x2844;++addr) {
      if(addr==0x2840 || addr==0x2841 || addr==ACH_EVENT_RESET_ADDRESS)continue;
      auto a=actual.get(dsp56k::MemArea_Y,addr),b=expected.get(dsp56k::MemArea_Y,addr);
      if(a!=b){std::printf("FAIL control_image index%d Y%x actual%x expected%x\n",index,addr,a,b);return false;}
    }
    const auto actualReset=actual.get(dsp56k::MemArea_Y,ACH_EVENT_RESET_ADDRESS);
    if(actualReset!=expectedReset){std::printf("FAIL sticky reset index%d actual%u expected%u\n",index,actualReset,expectedReset);return false;}
    // Explicit expectations independent of event converter/transition oracle.
    const int burst=index-(1024+16384+256);
    if(burst==7 || burst==12 || burst==14) {
      const unsigned required=burst==12?0:1;
      if(actualReset!=required){std::printf("FAIL accumulated panic/note/release case%d reset%u required%u\n",burst,actualReset,required);return false;}
      ++resetChecks;
    }
    for(unsigned addr=0x2340;addr<0x234b;++addr)for(auto space:{dsp56k::MemArea_X,dsp56k::MemArea_Y})
      if(actual.get(space,addr)!=expected.get(space,addr)){std::printf("FAIL declick index%d addr%x\n",index,addr);return false;}
    const auto bendError=std::abs(achprobe::get(actual,0x2840)-achprobe::get(expected,0x2840));
    maxBendError=std::max(maxBendError,bendError);
    if(bendError>3){std::printf("FAIL bend bound index%d error%lld\n",index,(long long)bendError);return false;}
    maxPatch=std::max(maxPatch,patch.count);return true;
  }
};
