#include "reference.h"
#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/peripherals.h"
#include <stdexcept>
int main() {
  using namespace dsp56k;DefaultMemoryValidator validator;Memory memory(validator,0x40000);
  if(!memory.loadOMF("events.lod"))return 2;
  auto symbol=[&](char space,const char* name) {
    for(const auto& item:memory.getSymbols().at(space))if(item.second.names.count(name))return item.first;
    throw std::runtime_error(name);
  };
  unsigned exit=symbol('P',"Fexit"),ready=symbol('Y',"Fevent_ready"),ack=symbol('Y',"Fevent_ack"),
    done=symbol('Y',"Fevent_done"),patchAddress=symbol('Y',"Fevent_patch"),
    measuring=symbol('Y',"Fevent_measuring");
  PeripheralsNop px,py;DSP dsp(memory,&px,&py);dsp.setPC(0);
  const unsigned startup=symbol('Y',"Fach_events_initial_x2");
  for(unsigned i=0;i<90;++i) {
    const auto& w=ach_events_initial_x2[i];
    if(memory.get(MemArea_Y,startup+3*i)!=w.space ||
       memory.get(MemArea_Y,startup+3*i+1)!=w.address ||
       memory.get(MemArea_Y,startup+3*i+2)!=w.word) {
      std::printf("FAIL compiled startup image entry%u\n",i);return 1;
    }
  }
  EventOracle oracle;unsigned count=0;uint64_t start=0,total=0,maximum=0;bool active=false;
  uint64_t kindTotal[5]={},kindMax[5]={};unsigned kindCount[5]={};
  for(unsigned instructions=0;instructions<300000000 && dsp.getPC().toWord()!=exit;++instructions) {
    dsp.exec();bool now=memory.get(MemArea_Y,measuring)!=0;
    if(now && !active)start=dsp.getCycles();
    if(active && !now){auto cost=dsp.getCycles()-start;total+=cost;maximum=std::max(maximum,cost);
      unsigned kind=unsigned(event_case(int(count)).kind);kindTotal[kind]+=cost;kindMax[kind]=std::max(kindMax[kind],cost);++kindCount[kind];}
    active=now;
    if(memory.get(MemArea_Y,ready)!=count) {
      AchNativePatch patch{};patch.count=memory.get(MemArea_Y,patchAddress);
      if(patch.count>ACH_EVENT_PATCH_MAX){std::printf("FAIL patch bound index%u count%u\n",count,patch.count);return 1;}
      for(unsigned i=0;i<patch.count;++i) {
        patch.words[i].space=memory.get(MemArea_Y,patchAddress+1+3*i);
        patch.words[i].address=memory.get(MemArea_Y,patchAddress+2+3*i);
        patch.words[i].word=memory.get(MemArea_Y,patchAddress+3+3*i);
      }
      if(!oracle.check(int(count),patch))return 1;
      ++count;memory.set(MemArea_Y,ack,count);
    }
  }
  if(dsp.getPC().toWord()!=exit || count!=EVENT_COUNT || memory.get(MemArea_Y,done)!=0x5a){std::printf("FAIL completion PC%x count%u\n",dsp.getPC().toWord(),count);return 1;}
  std::printf("PASS actual DSP events=%u maxPatch=%u maxBendError=%lld Q47 units; mean %.2f max %llu model cycles/event incl test dispatch\n",count,oracle.maxPatch,(long long)oracle.maxBendError,double(total)/count,(unsigned long long)maximum);
  assert(oracle.resetChecks==3);std::printf("Explicit sticky reset accumulation cases: %u PASS\n",oracle.resetChecks);
  for(unsigned k=0;k<5;++k)std::printf("Kind%u count%u mean%.2f max%llu cycles incl test dispatch\n",k,kindCount[k],double(kindTotal[k])/kindCount[k],(unsigned long long)kindMax[k]);
}
