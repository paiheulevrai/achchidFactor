#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/memory.h"
#include "dsp56kEmu/peripherals.h"
#include "rosic_BlendOscillator.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <vector>

namespace {
constexpr uint64_t mask48=(uint64_t(1)<<48)-1;
constexpr unsigned state=0x1000,tableBase=0x2000,stride=2049;
constexpr double signalScale=1099511627776.0;
int64_t down(int64_t n,unsigned bits) {
  return n<0 ? -((-n+((int64_t(1)<<bits)-1))>>bits) : n>>bits;
}
int32_t signed24(uint32_t n) {return n&0x800000 ? int32_t(n)-0x1000000 : int32_t(n);}
}

int main() {
  using namespace dsp56k;
  DefaultMemoryValidator validator;
  Memory memory(validator,0x20000);
  assert(memory.loadOMF("oscillator_native.lod"));
  memory.set(MemArea_P,0x10,0xbf080);memory.set(MemArea_P,0x11,0x400);
  PeripheralsNop px,py;
  DSP dsp(memory,&px,&py);
  dsp.regs().r[0].var=state;
  std::array<rosic::MipMappedWaveTable,2> tables;
  tables[0].setWaveform(rosic::MipMappedWaveTable::SAW303);
  tables[1].setWaveform(rosic::MipMappedWaveTable::SQUARE303);
  rosic::BlendOscillator reference;
  reference.setWaveTable1(&tables[0]);reference.setWaveTable2(&tables[1]);
  std::ofstream binary("open303-tables-q21.bin",std::ios::binary);assert(binary);
  double tableError=0,maxTable=0;
  for(unsigned wave=0;wave<2;++wave)for(unsigned level=0;level<12;++level)
  for(unsigned index=0;index<stride;++index) {
    const double value=tables[wave].getValueLinear(int(index%2048),0.0,int(level))*(wave?0.5:1.0);
    const auto fixed=std::llround(value*2097152.0);
    assert(fixed>=-8388608 && fixed<8388608);
    tableError=std::max(tableError,std::fabs(value-fixed/2097152.0));
    maxTable=std::max(maxTable,std::fabs(value));
    unsigned address=tableBase+(wave*12+level)*stride+index;
    memory.set(MemArea_Y,address,TWord(fixed)&0xffffff);
    for(unsigned byte=0;byte<3;++byte)binary.put(char(uint64_t(fixed)>>(8*byte)));
  }
  assert(binary.good());binary.close();
  uint64_t total=0,cycles=0,minCycles=~uint64_t(0),maxCycles=0;
  double maxError=0,errorSquared=0;
  unsigned levelsVisited=0;
  auto put48=[&](unsigned offset,uint64_t v) {
    memory.set(MemArea_Y,state+offset,TWord(v&0xffffff));
    memory.set(MemArea_Y,state+offset+1,TWord((v>>24)&0xffffff));
  };
  auto get48=[&](unsigned offset) {
    return uint64_t(memory.get(MemArea_Y,state+offset))|
      (uint64_t(memory.get(MemArea_Y,state+offset+1))<<24);
  };
  const double rates[]={176400,192000};
  // Include exact octave boundaries and their two neighbors, low and high MIDI.
  std::vector<double> frequencies={8.175798915643707,32.70319566257483,65.40639132514966,
      220,440,880,2093.004522404789,12543.853951415975,19999};
  for(double rate:rates)for(unsigned wave=0;wave<2;++wave)for(unsigned scenario=0;scenario<2;++scenario) {
    reference.setSampleRate(rate);reference.setBlendFactor(double(wave));reference.resetPhase();
    uint64_t phase=0,increment=0;
    put48(0,0);
    double frequency=220;
    for(unsigned sample=0;sample<32768;++sample) {
      if(sample%1024==0) {
        if(scenario==0)frequency=frequencies[(sample/1024)%frequencies.size()];
        else {
          double boundary=rate/2048*std::pow(2.0,int(sample/3072)%12-4);
          frequency=boundary*(sample/1024%3==0 ? 1.0-1e-8 : sample/1024%3==1 ? 1.0 : 1.0+1e-8);
        }
        reference.setFrequency(frequency);reference.calculateIncrement();
        int exponent=0;std::frexp(reference.getIncrement(),&exponent);
        unsigned level=unsigned(std::max(0,std::min(11,exponent-1+2)));
        levelsVisited|=1u<<level;
        memory.set(MemArea_Y,state+4,tableBase+(wave*12+level)*stride);
        increment=uint64_t(std::llround(frequency/rate*281474976710656.0));
        put48(2,increment);
      }
      if(sample==16384) {phase=0;put48(0,0);reference.resetPhase();}
      unsigned index=unsigned(phase>>37);
      int fraction=int((phase&((uint64_t(1)<<37)-1))>>14);
      unsigned address=memory.get(MemArea_Y,state+4)+index;
      int v0=signed24(memory.get(MemArea_Y,address));
      int v1=signed24(memory.get(MemArea_Y,address+1));
      int64_t expected=down(int64_t(v0)*16777216+2*int64_t(v1-v0)*fraction,5);
      auto start=dsp.getCycles();dsp.setPC(0x10);
      unsigned steps=0;
      while(dsp.getPC().toWord()!=0x12 && ++steps<100)dsp.exec();
      assert(dsp.getPC().toWord()==0x12);
      uint64_t elapsed=dsp.getCycles()-start;
      cycles+=elapsed;minCycles=std::min(minCycles,elapsed);maxCycles=std::max(maxCycles,elapsed);
      uint64_t raw=get48(5);
      int64_t actual=raw&(uint64_t(1)<<47) ? int64_t(raw)-int64_t(uint64_t(1)<<48) : int64_t(raw);
      phase=(phase+increment)&mask48;
      if(actual!=expected || get48(0)!=phase) {
        std::printf("FAIL sample=%u wave=%u expected=%lld actual=%lld phase=%llx expected_phase=%llx\n",
          sample,wave,(long long)expected,(long long)actual,
          (unsigned long long)get48(0),(unsigned long long)phase);return 1;
      }
      double delta=actual/signalScale-reference.getSample();
      maxError=std::max(maxError,std::fabs(delta));errorSquared+=delta*delta;++total;
    }
  }
  std::printf("PASS: %llu native oscillator samples, phase/interpolation exact vs integer oracle.\n",
      (unsigned long long)total);
  std::printf("Against actual Open303 oscillator: max_abs_error=%.12g RMS=%.12g; table peak=%.9g quantization=%.9g levels=%03x\n",
      maxError,std::sqrt(errorSquared/total),maxTable,tableError,levelsVisited);
  std::printf("Cycles including JSR/RTS: mean=%.2f min=%llu max=%llu; tables=%u words/%u bytes.\n",
      double(cycles)/total,(unsigned long long)minCycles,(unsigned long long)maxCycles,24*stride,24*stride*3);
  assert(maxError<0.000001 && levelsVisited==0x3ff);
}
