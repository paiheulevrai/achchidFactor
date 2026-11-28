#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/memory.h"
#include "dsp56kEmu/peripherals.h"
#include <cstdio>
#include <stdexcept>
int main() {
  using namespace dsp56k;
  DefaultMemoryValidator validator;Memory memory(validator,0x10000);
  if(!memory.loadOMF("panel.lod"))return 2;
  auto symbol=[&](char space,const std::string& name) {
    for(const auto& item:memory.getSymbols().at(space))
      if(item.second.names.count(name))return item.first;
    throw std::runtime_error("Missing "+name);
  };
  auto exit=symbol('P',"Fexit"),done=symbol('Y',"Ftest_done"),failures=symbol('Y',"Ftest_failures");
  PeripheralsNop px,py;DSP dsp(memory,&px,&py);dsp.setPC(0);
  for(unsigned i=0;i<5000000 && dsp.getPC().toWord()!=exit;++i)dsp.exec();
  std::printf("DSP logical panel: done=%x failures=%u instructions=%llu cycles=%llu\n",
      memory.get(MemArea_Y,done),memory.get(MemArea_Y,failures),
      (unsigned long long)dsp.getInstructionCounter(),(unsigned long long)dsp.getCycles());
  return dsp.getPC().toWord()==exit && memory.get(MemArea_Y,done)==0x5a && !memory.get(MemArea_Y,failures) ? 0 : 1;
}
