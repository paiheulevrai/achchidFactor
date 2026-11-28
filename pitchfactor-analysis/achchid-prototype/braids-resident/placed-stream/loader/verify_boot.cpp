// Cold start from Flash only: no resident/RAM injection and no call trampolines.
#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/peripherals.h"
#include <boot_expected.h>
#include <cstdio>
#include <cstdlib>
#include <cassert>
#include <algorithm>
#include <cmath>
#include <vector>
using namespace dsp56k;
static EMemArea area(unsigned s){return s==0?MemArea_X:s==1?MemArea_Y:MemArea_P;}
int main(){
  DefaultMemoryValidator validator;
  Memory memory{validator,0xe00000};
  Peripherals56367 py;Peripherals56362 px{&py};DSP dsp{memory,&px,&py};
  px.setDeviceId(0x367);px.getTimers().setTimerUpdateInterval(1);
  auto& clock=px.getEsaiClock();clock.setCyclesPerSample(1458);
  clock.setClockSource(EsxiClock::ClockSource::Cycles);clock.setEnabled(false);
  unsigned frames=0,nonzero=0,stereoDifferences=0,maskedCSteps=0;
  double peak=0;bool capture=false,clockStarted=false;
  px.getEsai().setReadRxCallback([](uint64_t& index,Audio::RxFrame& frame){
    frame.resize(2);frame[0]={};frame[1]={};++index;
  });
  px.getEsai().setWriteTxCallback([&](uint64_t& index,const Audio::TxFrame& frame){
    assert(frame.size()==2);if(capture){
      ++frames;nonzero+=frame[0][0]!=0 || frame[1][0]!=0;
      stereoDifferences+=frame[0][0]!=frame[1][0];
      for(unsigned ch=0;ch<2;++ch){const unsigned raw=frame[ch][0]&0xffffff;
        const int sample=(raw&0x800000)?int(raw)-0x1000000:int(raw);
        peak=std::max(peak,std::abs(sample/8388608.0));}
    }++index;
  });
  assert(memory.loadOMF("cold.lod"));
  assert(memory.get(MemArea_P,0x100)==0 && memory.get(MemArea_P,0x300)==0);
  assert(memory.get(MemArea_P,0x40a10f)==0 && memory.get(MemArea_Y,0x420000)==0);
  // Host-input readback latch only; no UART edge and no FIFO bytes injected.
  auto high=[&](){auto& h=px.getHDI08();h.writeHDR(h.readHDR()|(1u<<11));};high();
  dsp.setPC(coldEntry);
  auto step=[&](){
    if(dsp.getPC().toWord()==0x24d){clockStarted=true;clock.setEnabled(true);}
    if(!capture && dsp.getPC().toWord()>=0x40a000 && dsp.getPC().toWord()<0x40c436){
      assert((dsp.regs().sr.var&0x300)==0x300);++maskedCSteps;
    }
    dsp.exec();px.getTimers().exec();
  };
  auto runTo=[&](unsigned pc,unsigned limit){
    unsigned steps=0;while(dsp.getPC().toWord()!=pc && steps++<limit)step();
    if(dsp.getPC().toWord()!=pc){std::printf("FAIL target=%06x PC=%06x steps=%u SR=%x SP=%x R7=%x cycles=%llu\n",pc,dsp.getPC().toWord(),steps,dsp.regs().sr.var,dsp.regs().sp.var,dsp.regs().r[7].var,(unsigned long long)dsp.getCycles());std::fflush(stdout);std::abort();}
    return steps;
  };
  const unsigned loadSteps=runTo(initialReady,2000000);
  unsigned checked=0;
  auto check=[&](const ExpectedWord& w){
    const auto actual=memory.get(area(w.space),w.address);
    if(actual!=w.word){std::printf("FAIL copy space=%u address=%06x got=%06x expected=%06x PC=%06x\n",w.space,w.address,actual,w.word,dsp.getPC().toWord());std::fflush(stdout);std::abort();}++checked;
  };
  for(const auto& w:expectedLoaded)check(w);
  assert(memory.get(MemArea_X,0x500)==0);
  const unsigned prefillSteps=runTo(0x8b1,2000000);high();
  std::printf("BOOT steps_load=%u steps_prefill=%u checks=%u clock=%u SR=%x SP=%x R7=%x jobs=%u W/R=%u/%u PCM=%u/%u DSR3=%x DCR3=%x\n",loadSteps,prefillSteps,checked,clockStarted,dsp.regs().sr.var,dsp.regs().sp.var,dsp.regs().r[7].var,memory.get(MemArea_X,0x500),memory.get(MemArea_X,0x530),memory.get(MemArea_X,0x531),memory.get(MemArea_X,0x510),memory.get(MemArea_X,0x511),px.getDMA().getDSR(3),px.getDMA().getDCR(3));std::fflush(stdout);
  assert(clockStarted && (dsp.regs().sr.var&0x300)==0);
  assert((py.getPortE().hostRead()&0xc0)==0xc0);
  assert(dsp.regs().sp.var==0 && dsp.regs().r[7].var==0x1800);
  assert(memory.get(MemArea_X,0x512)==0 && memory.get(MemArea_X,0x532)==0);
  assert(memory.get(MemArea_P,0x1b1e)==0xbf080 && memory.get(MemArea_P,0x1b1f)==0x300);
  assert(px.getDMA().getDCR(3)&(1u<<22));
  std::printf("BOOT instruction_counter=%llu cycles=%llu masked_C_steps=%u\n",(unsigned long long)dsp.getInstructionCounter(),(unsigned long long)dsp.getCycles(),maskedCSteps);
  capture=true;const auto start=dsp.getCycles();unsigned iterations=0;
  while(frames<4800 && iterations++<30000000)step();
  std::printf("AUDIO frames=%u nonzero=%u underPCM=%u underOutput=%u jobs=%u cycles=%llu steps=%u\n",frames,nonzero,memory.get(MemArea_X,0x512),memory.get(MemArea_X,0x532),memory.get(MemArea_X,0x500),(unsigned long long)(dsp.getCycles()-start),iterations);std::fflush(stdout);
  assert(frames>=4800 && nonzero==0);
  assert(memory.get(MemArea_X,0x512)==0 && memory.get(MemArea_X,0x532)==0);
  assert(memory.get(MemArea_X,0xd9)==memory.get(MemArea_X,0xda));
  assert(memory.get(MemArea_Y,Fresident_rx_write)==0 && memory.get(MemArea_Y,Fresident_rx_read)==0);
  assert(memory.get(MemArea_Y,Fresident_rx_fault)==0);
  for(unsigned i=0;i<6;++i)assert(memory.get(MemArea_Y,Fresident_stats+i)==0);
  const uint64_t bitTime=2*memory.get(MemArea_X,0xdb);
  const unsigned bytes[]={0x90,57,112,0x80,57,0};
  unsigned tx=0,decoded=0,packet=0,previousBit=0;
  uint64_t serialStart=0,maxEdgeLate=0;bool serialActive=false;
  unsigned receivedPointer=memory.get(MemArea_X,0xd9);
  auto line=[&](bool value){auto& h=px.getHDI08();h.writeHDR((h.readHDR()&~(1u<<11))|(unsigned(value)<<11));};
  px.setExecCallback([&]()->uint32_t {
    if(packet==0 && frames>=4800)packet=1;
    if(packet==1 && tx==3 && !serialActive && frames>=7200)packet=2;
    const unsigned limit=packet==2?6:packet==1?3:0;
    const auto now=dsp.getInstructionCounter();
    if(serialActive && now-serialStart>=11*bitTime){serialActive=false;line(true);}
    if(!serialActive && tx<limit){
      serialStart=now;serialActive=true;previousBit=0;line(false);++tx;
      assert(dsp.injectInterrupt(0x10)); // start-bit GPIO edge only, no timer IRQ.
    }
    if(serialActive){
      const unsigned bit=unsigned((now-serialStart)/bitTime);
      if(bit!=previousBit){assert(bit==previousBit+1);maxEdgeLate=std::max(maxEdgeLate,now-serialStart-(previousBit+1)*bitTime);previousBit=bit;}
      line(bit==0?false:bit<=8?((bytes[tx-1]>>(bit-1))&1):true);
    }
    const unsigned pointer=memory.get(MemArea_X,0xd9);
    if(pointer!=receivedPointer){
      assert(decoded<6 && pointer==0x400000+((receivedPointer+1)&1023));
      // Compare the public byte; the resident transport word has upper bits.
      if((memory.get(MemArea_X,receivedPointer)&255)!=bytes[decoded]){
        std::printf("FAIL GPIO byte%u at frame%u pointer%x actual%x expected%x PC%x dt%llu TCSR%x TCR%x TCPR%x DB%x\n",decoded,frames,receivedPointer,memory.get(MemArea_X,receivedPointer),bytes[decoded],dsp.getPC().toWord(),(unsigned long long)(now-serialStart),px.getTimers().readTCSR(2),px.getTimers().readTCR(2),px.getTimers().readTCPR(2),memory.get(MemArea_X,0xdb));std::fflush(stdout);std::abort();}
      ++decoded;receivedPointer=pointer;
    }
    px.getTimers().exec();return 1;
  });
  iterations=0;
  while(frames<12000 && iterations++<30000000)step();
  std::printf("GPIO frames=%u tx=%u exact_decoded=%u note=%u release=%u peak=%.9f stereo_diff=%u underPCM=%u underOutput=%u edge_late_instructions=%llu\n",frames,tx,decoded,memory.get(MemArea_Y,Fresident_stats),memory.get(MemArea_Y,Fresident_stats+1),peak,stereoDifferences,memory.get(MemArea_X,0x512),memory.get(MemArea_X,0x532),(unsigned long long)maxEdgeLate);std::fflush(stdout);
  assert(frames>=12000 && tx==6 && decoded==6);
  assert(memory.get(MemArea_Y,Fresident_stats)==1 && memory.get(MemArea_Y,Fresident_stats+1)==1);
  for(unsigned i=2;i<6;++i)assert(memory.get(MemArea_Y,Fresident_stats+i)==0);
  assert(memory.get(MemArea_Y,Fresident_rx_fault)==0);
  assert(peak>0.01 && peak<0.85 && stereoDifferences==0);
  assert(memory.get(MemArea_X,0x512)==0 && memory.get(MemArea_X,0x532)==0);
  assert(memory.get(MemArea_X,0xd9)==memory.get(MemArea_X,0xda));
  assert(memory.get(MemArea_Y,Fresident_rx_write)==6 && memory.get(MemArea_Y,Fresident_rx_read)==6);
  for(const auto& w:expectedInitial)
    if((w.space==1 && w.address>=0x420000) || w.word==0xabcdef || w.word==0x987654)check(w);
  for(const auto& w:expectedCode)check(w);
  std::puts("PASS cold Flash-only loader, exact initialized words/code, masked boot C, stack guards, 4800 silent + GPIO note/release through 12000 frames, no underflow; no physical timing claim.");
}
