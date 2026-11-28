#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/memory.h"
#include "dsp56kEmu/peripherals.h"
#include <cstdio>
#include <stdexcept>
#include <limits>
#include <map>
#include <vector>
#include <algorithm>
int main() {
  using namespace dsp56k;
  DefaultMemoryValidator validator;Memory memory(validator,0x20000);
  if(!memory.loadOMF("csaw.lod"))return 2;
  auto symbol=[&](char space,const std::string& name) {
    for(const auto& item:memory.getSymbols().at(space))if(item.second.names.count(name))return item.first;
    throw std::runtime_error("Missing "+name);
  };
  auto exit=symbol('P',"Fexit"),done=symbol('Y',"Ftest_done"),failures=symbol('Y',"Ftest_failures");
  auto rendering=symbol('Y',"Ftest_rendering");
  auto model_address=symbol('Y',"Ftest_model");
  uint64_t begin=0,total[4]={},maximum[4]={},minimum[4]={UINT64_MAX,UINT64_MAX,UINT64_MAX,UINT64_MAX};unsigned blocks[4]={};
  const char *model_names[]={"CSAW","SAW_SWARM","SAW_SQUARE","SINE_TRIANGLE"};
  std::map<unsigned,std::string> functions;
  for(const auto& item:memory.getSymbols().at('P'))for(const auto& name:item.second.names)
    if(name.size()>1 && (name[0]=='F' || name=="lmpy_ab" || name=="lmpy_ba"))functions[item.first]=name;
  std::map<unsigned,uint64_t> profile[4];
  bool active=false;
  PeripheralsNop px,py;DSP dsp(memory,&px,&py);dsp.setPC(0);
  for(unsigned i=0;i<100000000 && dsp.getPC().toWord()!=exit;++i) {
    auto pc=dsp.getPC().toWord();auto before=dsp.getCycles();dsp.exec();
    auto model=memory.get(MemArea_Y,model_address);
    if(active && model<4){auto owner=functions.upper_bound(pc);if(owner!=functions.begin()){--owner;profile[model][owner->first]+=dsp.getCycles()-before;}}
    bool now=memory.get(MemArea_Y,rendering)!=0;
    if(now && !active)begin=dsp.getCycles();
    if(active && !now){auto elapsed=dsp.getCycles()-begin;total[model]+=elapsed;minimum[model]=std::min(minimum[model],elapsed);maximum[model]=std::max(maximum[model],elapsed);++blocks[model];}
    active=now;
  }
  std::printf("DSP Braids: done=%x failures=%u model=%u block=%u frame=%u instructions=%llu cycles=%llu\n",
    memory.get(MemArea_Y,done),memory.get(MemArea_Y,failures),memory.get(MemArea_Y,symbol('Y',"Ftest_model")),memory.get(MemArea_Y,symbol('Y',"Ftest_block")),
    memory.get(MemArea_Y,symbol('Y',"Ftest_frame")),(unsigned long long)dsp.getInstructionCounter(),(unsigned long long)dsp.getCycles());
  if(memory.get(MemArea_Y,failures)) {
    auto actual=symbol('Y',"Ftest_product_actual"),expected=symbol('Y',"Ftest_product_expected");
    std::printf("Product actual=%06x %06x expected=%06x %06x; first output=%06x\n",memory.get(MemArea_Y,actual),memory.get(MemArea_Y,actual+1),
      memory.get(MemArea_Y,expected),memory.get(MemArea_Y,expected+1),memory.get(MemArea_Y,symbol('Y',"Foutput")));
  }
  for(int model=0;model<4;++model)if(blocks[model]) {
    std::printf("Actual compiled %s: %u blocks, mean=%.2f cycles/sample, min/max=%llu/%llu cycles/24 samples including call and rendering marker\n",
      model_names[model],blocks[model],double(total[model])/(blocks[model]*24),(unsigned long long)minimum[model],(unsigned long long)maximum[model]);
    std::vector<std::pair<uint64_t,unsigned>> sorted;
    for(auto item:profile[model])sorted.push_back({item.second,item.first});
    std::sort(sorted.rbegin(),sorted.rend());
    for(unsigned j=0;j<std::min(7u,unsigned(sorted.size()));++j)
      std::printf("  %s @%06x: %llu cycles, %.2f%% of measured body\n",functions[sorted[j].second].c_str(),sorted[j].second,
        (unsigned long long)sorted[j].first,100.0*sorted[j].first/total[model]);
  }
  return dsp.getPC().toWord()==exit && memory.get(MemArea_Y,done)==0x5a && !memory.get(MemArea_Y,failures) ? 0 : 1;
}
