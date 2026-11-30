#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/peripherals.h"
#include "runtime_layout.h"
#include "braids/macro_oscillator.h"
#include "stmlib/utils/random.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <vector>
using namespace dsp56k;
namespace dsp56k { extern bool panelSeparateExternalY; }

struct Validator final:IMemoryValidator {
  std::function<void(EMemArea,TWord)> write;
  bool memValidateAccess(EMemArea area,TWord address,bool writing) const override {
    if(writing && write)write(area,address);
    return true;
  }
};

int main(int argc,char** argv) {
  const bool aliased=argc>1 && !std::strcmp(argv[1],"--aliased");
  const bool coldPxShared=argc>1 && !std::strcmp(argv[1],"--cold-px-shared");
  const bool rejectAllShared=argc>1 && !std::strcmp(argv[1],"--reject-all-shared");
  const bool diagnosticUi=argc>1 && !std::strcmp(argv[1],"--diagnostic-ui");
  const bool audioStarvation=argc>1 && !std::strcmp(argv[1],"--audio-starvation");
  const bool swarmReference=audioStarvation || (argc>1 && !std::strcmp(argv[1],"--swarm-reference"));
  const unsigned frameLimit=swarmReference ? 103200 : diagnosticUi ? 56400 : 50400;
  const unsigned offset=argc>1 && !std::strcmp(argv[1],"--shifted") ? 37 : 0;
  Validator validator;Memory memory(validator,0xe00000);
  panelSeparateExternalY=coldPxShared;
  if(coldPxShared || rejectAllShared)memory.setExternalMemory(0x400000,true);
  if(coldPxShared || rejectAllShared) {
    memory.set(MemArea_P,0x400000,0x123456);
    assert(memory.get(MemArea_X,0x400000)==0x123456);
    memory.set(MemArea_Y,0x400000,0x654321);
    assert(memory.get(MemArea_P,0x400000)==(coldPxShared ? 0x123456 : 0x654321));
    memory.set(MemArea_P,0x400000,0);
    memory.set(MemArea_Y,0x400000,0);
  }
  Peripherals56367 py;Peripherals56362 px(&py);DSP dsp(memory,&px,&py);
  assert(memory.loadOMF("loader/cold.lod"));
  px.setDeviceId(0x367);px.getTimers().setTimerUpdateInterval(1);
  auto& clock=px.getEsaiClock();clock.setCyclesPerSample(audioStarvation ? 1000 : 1458);
  clock.setClockSource(EsxiClock::ClockSource::Cycles);clock.setEnabled(false);
  auto& port=px.getPortC();auto& clockPort=py.getPortE();
  std::array<unsigned,30> adc{};
  constexpr unsigned Volume=10,Cutoff=9,Resonance=5,Amount=6,Decay=7,Accent=8;
  constexpr unsigned Family=1,Param1=2,Param2=3,Shaper=4;
  adc[Volume]=1023;adc[Cutoff]=123;adc[Family]=1023;
  unsigned input=0,clocks=0,previousClock=0,scanCount=0,txword=0,previousFrame=0;
  unsigned frames=0,nonzero=0,stereo=0,silentNonzero=0,oscillators[2]={},oscillatorChecks=0;
  uint64_t expectedPhase=0,expectedOscillator=0;
  bool oscillatorPending=false;
  bool capture=false;
  uint64_t routeEnableCycle=0,routeSettleCycles=0;
  double peak=0,oscillatorPeak[2]={};
  std::array<uint32_t,8> lastRows{};
  unsigned expectedTx=0;
  port.setCallbackDspWrite([&]{
    const unsigned frame=port.hostRead()&2;
    if(previousFrame && !frame) {
      clocks=0;txword=0;
      unsigned row=memory.get(MemArea_X,0x4004a7);
      unsigned base=memory.get(MemArea_X,0x4004a4)+row*2;
      expectedTx=(memory.get(MemArea_X,base+1)<<8)|(memory.get(MemArea_X,base)&255);
    }
    if(!previousFrame && frame && capture) {
      assert(clocks==40);++scanCount;
      unsigned row=memory.get(MemArea_X,0x4004a7);
      if(txword!=expectedTx) {
        std::printf("FAIL panel TX=%08x expected=%08x row=%u PC=%x frames=%u port=%x direction=%x control=%x\n",
            txword,expectedTx,row,dsp.getCurrentInstructionPC(),frames,port.hostRead(),
            port.getDirection(),port.getControl());std::fflush(stdout);
      }
      assert(txword==expectedTx);
      if((txword&255)!=(255^(1u<<row))) {
        std::printf("FAIL row select TX=%08x row=%u frames=%u patchCount=%u Cwords=",txword,row,frames,
            memory.get(MemArea_Y,Fresident_patch));
        for(unsigned i=0;i<16;++i)std::printf("%06x ",memory.get(MemArea_Y,Fresident_panel_words+i));
        std::puts("");std::fflush(stdout);
      }
      assert((txword&255)==(255^(1u<<row)));
      lastRows[row]=txword>>8;
    }
    previousFrame=frame;
  });
  clockPort.setCallbackDspWrite([&]{
    const unsigned value=clockPort.hostRead();
    if(!(previousClock&0x80) && (value&0x80)) {
      assert(!(value&0x40));
      routeEnableCycle=dsp.getCycles();
    }
    if(!(previousClock&0x40) && (value&0x40)) {
      assert(value&0x80);
      routeSettleCycles=dsp.getCycles()-routeEnableCycle;
      assert(routeSettleCycles>=7500000);
    }
    if(!(previousClock&8) && (value&8)) {
      if(!clocks) {
        unsigned row=memory.get(MemArea_X,0x4004a7);
        unsigned base=memory.get(MemArea_X,0x4004a4)+row*2;
        expectedTx=(memory.get(MemArea_X,base+1)<<8)|(memory.get(MemArea_X,base)&255);
      }
      if(clocks<24 || clocks>=32)txword=(txword<<1)|((port.hostRead()>>10)&1);
      ++clocks;
    } else if((previousClock&8) && !(value&8)) {
      if(clocks>=24 && clocks<40)port.hostWrite(((input>>(39-clocks))&1)<<7);
      else if(clocks==40)port.hostWrite(((input>>16)&1)<<7);
    }
    previousClock=value;
  });
  px.getEsai().setReadRxCallback([](uint64_t& index,Audio::RxFrame& frame) {
    frame.resize(2);frame[0]={};frame[1]={};++index;
  });
  px.getEsai().setWriteTxCallback([&](uint64_t& index,const Audio::TxFrame& frame) {
    if(capture) {
      ++frames;
      const auto a=frame[0][0]&0xffffff,b=frame[1][0]&0xffffff;
      if(a || b){++nonzero;if(frames<=4800)++silentNonzero;}
      stereo+=a!=b;
      const int sample=a&0x800000 ? int(a)-0x1000000 : int(a);
      peak=std::max(peak,std::abs(sample/8388608.0));
      if(frames>=24800 && frames<26000)oscillatorPeak[0]=std::max(oscillatorPeak[0],std::abs(sample/8388608.0));
      if(frames>=28000 && frames<29200)oscillatorPeak[1]=std::max(oscillatorPeak[1],std::abs(sample/8388608.0));
    }
    ++index;
  });
  auto line=[&](bool high) {
    auto& h=px.getHDI08();h.writeHDR((h.readHDR()&~(1u<<11))|(unsigned(high)<<11));
  };
  line(true);dsp.setPC(0xd80000);
  unsigned cachedBootEntries=0,cachedRuntimeEntries=0;
  uint64_t cacheInstruction=~uint64_t(0);
  auto checkCache=[&](unsigned pc) {
    if(dsp.getInstructionCounter()==cacheInstruction)return;
    cacheInstruction=dsp.getInstructionCounter();
    if(capture)assert(dsp.regs().sr.var&SR_CE);
    if(pc==Fresident_braids_entry) {
      if(!(dsp.regs().sr.var&SR_CE)) {
        std::puts("FAIL: instruction cache disabled at external C entry");
        std::fflush(stdout);
      }
      assert(dsp.regs().sr.var&SR_CE);
      assert((dsp.regs().sr.var&0x300)==(capture ? 0u : 0x300u));
      if(capture)++cachedRuntimeEntries;else ++cachedBootEntries;
    }
  };
  validator.write=[&](EMemArea area,TWord address) {
    if(area==MemArea_P && address==dsp.getPC().toWord())checkCache(address);
  };
  auto step=[&] {
    if(dsp.getPC().toWord()==0x24d)clock.setEnabled(true);
    dsp.exec();px.getTimers().exec();
  };
  unsigned steps=0;
  while(dsp.getPC().toWord()!=0x8b1 && ++steps<4000000) {
    if(rejectAllShared && dsp.getPC().toWord()==0x400546) {
      const auto before=memory.get(MemArea_P,0x400548);
      assert(before!=0);
      step();
      const auto after=memory.get(MemArea_P,0x400548);
      std::printf("ALL-SHARED negative control: resident P:400548=%06x -> %06x after original Y clear; PC=%x\n",
          before,after,dsp.getPC().toWord());
      assert(after==0);
      std::puts("PASS rejected all-shared boot model: original resident erases its own executing code.");
      return 0;
    }
    step();
  }
  assert(!rejectAllShared);
  if(dsp.getPC().toWord()!=0x8b1) {
    std::printf("FAIL boot timeout PC=%x cold_px_shared=%u\n",dsp.getPC().toWord(),coldPxShared);
    std::fflush(stdout);
  }
  assert(dsp.getPC().toWord()==0x8b1);
  assert((dsp.regs().sr.var&SR_CE) && cachedBootEntries==5);
  assert((clockPort.hostRead()&0xc0)==0xc0 && routeSettleCycles>=7500000);
  std::printf("PASS audio DSP route: E7/E6 enabled, settling=%llu cycles (>=50 ms at 150 MHz)\n",
      (unsigned long long)routeSettleCycles);
  assert((dsp.regs().sr.var&0x300)==0 && dsp.regs().sp.var==0);
  assert(memory.get(MemArea_X,0x512)==0 && memory.get(MemArea_X,0x532)==0);
  if(aliased) {
    auto copy=[&](EMemArea space,unsigned start,unsigned end) {
      for(unsigned a=start;a<end;++a)memory.set(MemArea_P,a,memory.get(space,a));
    };
    copy(MemArea_X,0x400000,0x400500);
    copy(MemArea_Y,0x418000,DataEnd+8);copy(MemArea_Y,0x41a000,0x41a800);
    copy(MemArea_Y,0x420000,0x423003);copy(MemArea_Y,0x424000,0x424401);
    copy(MemArea_Y,0x428000,0x434018);
    memory.setExternalMemory(0x400000,true);dsp.clearOpcodeCache();
  }
  capture=true;
  // Physical switch/ADC changes and actual resident MIDI GPIO reception run together.
  struct Message {unsigned frame;std::array<unsigned,3> bytes;};
  std::vector<Message> messages={
    {4800,{0x90,57,112}}, {18000,{0xb0,21,2}}, {19000,{0xb0,21,3}},
    {20000,{0xb0,21,14}}, {21000,{0xb0,21,0}},
    {35000,{0x90,65,111}}, {45600,{0x80,65,0}}
  };
  if(swarmReference) {
    messages={{4800,{0xb0,21,14}},{5000,{0x90,36,111}}};
    const unsigned pitches[]={36,78,79,100,127,115,116,0};
    const unsigned parameters[]={0,1,42,43,64,126,127};
    for(unsigned i=0;i<64;++i) {
      unsigned frame=6000+i*1440;
      messages.push_back({frame,{0xb0,23,parameters[i%7]}});
      messages.push_back({frame+160,{0xb0,24,parameters[(i/7)%7]}});
      messages.push_back({frame+320,{0x90,pitches[i%8],i&1 ? 112u : 111u}});
    }
  }
  unsigned packet=0,byte=0,decoded=0,tx=0,previousBit=0;
  unsigned receivePointer=memory.get(MemArea_X,0xd9);
  uint64_t serialStart=0;bool active=false;
  const uint64_t bitTime=2*memory.get(MemArea_X,0xdb);
  std::vector<unsigned> expectedBytes;
  for(const auto& message:messages)
    for(unsigned b:message.bytes)expectedBytes.push_back(b);
  unsigned lastStage=0;
  auto word=[&](unsigned address){return memory.get(MemArea_Y,address);};
  braids::MacroOscillator reference{};
  std::array<int16_t,24> expectedSwarm{};
  unsigned swarmChecks=0,swarmModel=0,swarmPitch=0,swarmTimbre=0,swarmColor=0;
  bool swarmPending=false;
  uint64_t referenceInstruction=UINT64_MAX;
  unsigned wideSwarmBlocks=0,previousUnderruns=0;
  uint64_t producerStart=0,producerMaximum=0,producerTotal=0;
  unsigned producerCalls=0;
  unsigned diagnosticPhase=0;
  auto checkDiagnostic=[&](unsigned output,unsigned pcm,bool saturated) {
    assert(word(Fresident_audio_output_under)==output && word(Fresident_audio_pcm_under)==pcm);
    const unsigned glyphs[2][7]={
      {0x2b6a,0x7b6f,0x7b6f,0x7292,0x6ba4,0x7b6f,0x628e},
      {0x2b6a,0x7bce,0x7bce,0x7bce,0x6ba4,0x7bce,0x7bce}};
    for(unsigned x=0;x<28;++x)for(unsigned y=0;y<5;++y) {
      const bool expected=x%4<3 && (glyphs[saturated][x/4]>>(12-y*3))&(1u<<(2-x%4));
      const unsigned mask=1u<<(4-y+5*(x/7));
      assert(!(word(Fresident_panel_words+1+2*(x%7))&mask)==expected);
      assert(!(lastRows[x%7]&mask)==expected);
    }
    assert(!(lastRows[2]&(1u<<21)) && !(lastRows[0]&(1u<<20)));
  };
  auto checkSwarm=[&] {
    if(!swarmPending)return;
    for(unsigned i=0;i<24;++i) {
      const unsigned raw=word(Fresident_output+1+i);
      const int actual=raw&0x800000 ? int(raw)-0x1000000 : int(raw);
      if(actual!=expectedSwarm[i]) {
        std::printf("FAIL original C++ Swarm frame=%u sample=%u pitch=%u timbre=%u color=%u actual=%d expected=%d\n",
            frames,i,swarmPitch,swarmTimbre,swarmColor,actual,expectedSwarm[i]);
        std::fflush(stdout);std::abort();
      }
      ++swarmChecks;
    }
    swarmPending=false;
  };
  auto stage=[&] {
    if(swarmReference)return;
    if(diagnosticUi && frames>=50400) {
      if(diagnosticPhase==0) {
        assert(memory.get(MemArea_X,0x512)==0 && memory.get(MemArea_X,0x532)==0);
        memory.set(MemArea_X,0x532,7);memory.set(MemArea_X,0x512,3);diagnosticPhase=1;
      } else if(diagnosticPhase==1 && frames>=52800) {
        checkDiagnostic(7,3,false);
        memory.set(MemArea_X,0x532,1234);memory.set(MemArea_X,0x512,123);diagnosticPhase=2;
      } else if(diagnosticPhase==2 && frames>=55200) {
        checkDiagnostic(1234,123,true);diagnosticPhase=3;
      }
      return;
    }
    unsigned current=frames/1200;
    if(current==22 || current==30) {
      const unsigned states[4]={0x20,0x60,0x40,0};
      input=(input&~0x60u)|states[std::min((frames%1200)/240,3u)];
    }
    if(current==lastStage)return;
    lastStage=current;
    switch(current) {
      case 4:
        assert(word(0x35e)==unsigned(uint64_t(737)*8388607/4095));
        assert(word(0x35f)==unsigned(uint64_t(1697)*8388607/4095));
        assert(word(0x35d)==1);
        break;
      case 5:adc[Cutoff]=900;break;
      case 6:adc[Resonance]=300;break;
      case 7:adc[Amount]=350;break;
      case 8:adc[Decay]=900;break;
      case 9:adc[Volume]=700;break;
      case 10:adc[Accent]=500;break;
      case 11:adc[Param1]=800;break; // timbre
      case 12:adc[Param2]=600;break; // color
      case 18:adc[Family]=1023;break; // establish high family position
      case 19:adc[Family]=0;break; // select 303
      case 20:assert(word(0x35d)==0);adc[Param1]=200;break; // fine
      case 21:adc[Param2]=900;break; // slide
      case 22:break; // complete quadrature cycle: saw -> square
      case 23:assert(word(0x333)==0x428000+12*2049);input=1;break;
      case 24:
        assert(word(Fresident_stats)==2 && word(0x31a)==0);
        input=3;break; // both test contacts held
      case 25:
        assert(word(Fresident_stats)==3 && word(0x31a)>0);
        input=0;break; // restore held MIDI note
      case 26:
        assert(word(Fresident_stats)==4 && word(0x31a)>0);
        input=4;break; // panic
      case 27:input=0;break;
      case 28:adc[Family]=1023;break; // back to Braids
      case 30:assert(word(0x35d)==1);break;
      case 31:assert(word(Fresident_request)==2);adc[Param1]=1023;break;
      case 32:adc[Param2]=1023;break;
      case 33:assert(word(Fresident_request+2)==32767);adc[Shaper]=900;break; // Shaper OFF
      case 34:assert(word(Fresident_request+3)==32767);break;
      case 35:input=1;break; // test note in Braids too
      case 36:
        assert(word(Fresident_stats)==6 && word(Fresident_request+1)==36*128+1536);
        input=0;break;
      case 37:assert(word(Fresident_stats)==7 && word(Fresident_request+1)==65*128+1536);break;
      case 38:input=4;break; // final panic after note-off
      case 39:input=0;break;
    }
    std::printf("frame=%u family=%u cutoff=%x volume=%x notes=%u release=%u panic=%u underruns=%u/%u\n",
        frames,word(0x35d),word(0x31d),word(0x336),word(Fresident_stats),
        word(Fresident_stats+1),word(Fresident_stats+2),
        memory.get(MemArea_X,0x512),memory.get(MemArea_X,0x532));
    std::fflush(stdout);
    assert(memory.get(MemArea_X,0x512)==0 && memory.get(MemArea_X,0x532)==0);
  };
  auto referenceExec=[&](unsigned pc) {
    const bool referenceStep=dsp.getInstructionCounter()!=referenceInstruction;
    referenceInstruction=dsp.getInstructionCounter();
    if(referenceStep && pc==0xc00)producerStart=dsp.getCycles();
    if(referenceStep && pc==0x818 && producerStart) {
      const uint64_t elapsed=dsp.getCycles()-producerStart;
      producerMaximum=std::max(producerMaximum,elapsed);
      producerTotal+=elapsed;++producerCalls;producerStart=0;
    }
    if(referenceStep && pc==Fresident_braids_entry)checkSwarm();
    if(referenceStep && pc==Fach_swarm_init) {
      std::memset(&reference,0,sizeof(reference));
      reference.Init();reference.set_shape(braids::MACRO_OSC_SHAPE_SAW_SWARM);
      stmlib::Random::Seed(0x21);
    }
    if(referenceStep && pc==Fach_swarm_strike)reference.Strike();
    if(referenceStep && pc==Fach_swarm_render) {
      checkSwarm();
      const uint64_t bp=word(Fswarm+18)|(uint64_t(word(Fswarm+19))<<24);
      if(bp>0x7fffff && bp<0xffffff800000ull)++wideSwarmBlocks;
      const uint32_t rng=word(Fswarm+14)|(word(Fswarm+15)<<24);
      if(rng!=stmlib::Random::state()) {
        std::printf("FAIL Swarm RNG before render frame=%u actual=%08x expected=%08x strike=%u\n",
            frames,rng,stmlib::Random::state(),word(Fswarm+20));
        std::fflush(stdout);std::abort();
      }
      if(word(Fswarm+20))reference.Strike();
      swarmModel=word(Fresident_request);
      swarmPitch=word(Fresident_request+1);
      swarmTimbre=word(Fresident_request+2);swarmColor=word(Fresident_request+3);
      assert(swarmModel==14);
      std::array<uint8_t,24> sync{};
      for(unsigned i=0;i<24;++i)sync[i]=uint8_t(word(Fresident_sync+i));
      reference.set_pitch(int16_t(swarmPitch));
      reference.set_parameters(int16_t(swarmTimbre),int16_t(swarmColor));
      reference.Render(sync.data(),expectedSwarm.data(),24);
      swarmPending=true;
    }
  };
  validator.write=[&](EMemArea area,TWord address) {
    // Opcode fetches remain observable even when an IRQ suppresses peripheral callbacks.
    if(area==MemArea_P && address==dsp.getPC().toWord()) {
      checkCache(address);referenceExec(address);
    }
    if(area!=MemArea_Y || (address!=0x265 && address!=0x261))return;
    // Memory::get also marks reads as writes; qualify the two native store PCs.
    unsigned pc=dsp.getCurrentInstructionPC();
    if((address==0x265 && pc!=0xe20) || (address==0x261 && pc!=0xe29))return;
    const uint64_t mask=(uint64_t(1)<<48)-1;
    auto pair=[&](unsigned address){return uint64_t(word(address))|(uint64_t(word(address+1))<<24);};
    if(address==0x265) {
      assert(!oscillatorPending);
      oscillatorPending=true;
      uint64_t phase=pair(0x260),increment=pair(0x262);
      unsigned address=word(0x264)+unsigned(phase>>37);
      auto signedWord=[](unsigned w){return w&0x800000 ? int(w)-0x1000000 : int(w);};
      int64_t first=signedWord(word(address)),next=signedWord(word(address+1));
      expectedOscillator=uint64_t((first*16777216ll+
          2*(next-first)*int64_t((phase>>14)&0x7fffff))>>5)&mask;
      expectedPhase=(phase+increment)&mask;
      assert(((dsp.regs().a.var>>8)&mask)==expectedOscillator);
      ++oscillators[word(0x333)==0x428000 ? 0 : 1];
    } else {
      if(!oscillatorPending || ((dsp.regs().a.var>>8)&mask)!=expectedPhase ||
          pair(0x265)!=expectedOscillator) {
        std::printf("303 oracle PC=%x pending=%u phase=%llx expected=%llx output=%llx expected=%llx\n",
            dsp.getCurrentInstructionPC(),oscillatorPending,
            (unsigned long long)((dsp.regs().a.var>>8)&mask),(unsigned long long)expectedPhase,
            (unsigned long long)pair(0x265),(unsigned long long)expectedOscillator);
        std::fflush(stdout);
      }
      assert(oscillatorPending && ((dsp.regs().a.var>>8)&mask)==expectedPhase &&
          pair(0x265)==expectedOscillator);
      oscillatorPending=false;++oscillatorChecks;
    }
  };
  px.setExecCallback([&]()->uint32_t {
    const unsigned underruns=memory.get(MemArea_X,0x532);
    if(underruns!=previousUnderruns) {
      if(!previousUnderruns)std::printf("FIRST output underrun frame=%u pitch=%u timbre=%u color=%u wideSwarmBlocks=%u producerMax=%llu PC=%x\n",
          frames,word(Fresident_request+1),word(Fresident_request+2),word(Fresident_request+3),
          wideSwarmBlocks,(unsigned long long)producerMaximum,dsp.getCurrentInstructionPC());
      previousUnderruns=underruns;
    }
    if(px.getSHI().hasTxData()) {
      unsigned pointer=memory.get(MemArea_X,0x4004de);
      if(pointer>=0x4004c0 && pointer<0x4004de)px.getSHI().exchange(adc[pointer-0x4004c0]<<14);
    }
    if(memory.get(MemArea_X,0x400483)!=0xfffffe) {
      std::printf("CORRUPT first row=%x PC=%x R0/1/4=%x/%x/%x M0/1/4=%x/%x/%x LC=%x\n",
          memory.get(MemArea_X,0x400483),dsp.getCurrentInstructionPC(),dsp.regs().r[0].var,
          dsp.regs().r[1].var,dsp.regs().r[4].var,dsp.regs().m[0].var,dsp.regs().m[1].var,
          dsp.regs().m[4].var,dsp.regs().lc.var);std::fflush(stdout);std::abort();
    }
    stage();
    const auto now=dsp.getInstructionCounter();
    if(active && now-serialStart>=11*bitTime) {
      active=false;line(true);
      if(++byte==3){byte=0;++packet;}
    }
    if(!active && packet<messages.size() && frames>=messages[packet].frame+offset) {
      active=true;serialStart=now;previousBit=0;line(false);++tx;
      assert(dsp.injectInterrupt(0x10));
    }
    if(active) {
      unsigned bit=unsigned((now-serialStart)/bitTime);
      if(bit!=previousBit){assert(bit==previousBit+1);previousBit=bit;}
      unsigned value=messages[packet].bytes[byte];
      line(bit==0?false:bit<=8?((value>>(bit-1))&1):true);
    }
    unsigned pointer=memory.get(MemArea_X,0xd9);
    if(pointer!=receivePointer) {
      assert(decoded<expectedBytes.size());
      assert((memory.get(MemArea_X,receivePointer)&255)==expectedBytes[decoded++]);
      receivePointer=pointer;
    }
    px.getTimers().exec();return 1;
  });
  steps=0;
  while(frames<frameLimit && ++steps<500000000)step();
  std::printf("UI frames=%u decoded=%u/%zu scans=%u peak=%.8f stereo=%u silent_nonzero=%u PCMunder=%u outputUnder=%u\n",
      frames,decoded,expectedBytes.size(),scanCount,peak,stereo,silentNonzero,
      memory.get(MemArea_X,0x512),memory.get(MemArea_X,0x532));
  assert(frames>=frameLimit && decoded==expectedBytes.size() && tx==expectedBytes.size());
  std::printf("PASS: %u Saw Swarm PCM samples exactly match original C++ under MIDI/UI; %u blocks with BP outside signed24.\n",
      swarmChecks,wideSwarmBlocks);
  std::printf("Producer: %u blocks mean=%.2f max=%llu cycles including UI/MIDI/IRQ\n",
      producerCalls,producerCalls ? double(producerTotal)/producerCalls : 0.0,
      (unsigned long long)producerMaximum);
  assert(swarmChecks>240);
  assert((dsp.regs().sr.var&SR_CE) && cachedRuntimeEntries>1000);
  std::printf("PASS instruction cache: %u masked boot C entries and %u interruptible runtime C entries retain CE; no hardware timing claim.\n",
      cachedBootEntries,cachedRuntimeEntries);
  assert(word(Fresident_rx_fault)==0);
  for(unsigned i=0;i<8;++i) {
    assert(word(0xff8+i)==0xabcdef && word(0x1800+i)==0xabcdef && word(DataEnd+i)==0xabcdef);
    assert(memory.get(MemArea_X,0x17f8+i)==0x987654 && memory.get(MemArea_X,0x1900+i)==0x987654);
  }
  if(diagnosticUi) {
    assert(diagnosticPhase==3);
    assert(memory.get(MemArea_X,0x532)==1234 && memory.get(MemArea_X,0x512)==123);
    std::puts("PASS diagnostic UI: injected O007P03 and saturated O999P99 reached serial display; both fault LEDs set.");
    return 0;
  }
  if(audioStarvation) {
    assert(memory.get(MemArea_X,0x532)>999 && memory.get(MemArea_X,0x512)==0);
    assert(word(Fresident_audio_output_under)>999 && word(Fresident_audio_pcm_under)==0);
    const unsigned glyphs[7]={0x2b6a,0x7bce,0x7bce,0x7bce,0x6ba4,0x7b6f,0x7b6f};
    for(unsigned x=0;x<28;++x)for(unsigned y=0;y<5;++y) {
      const bool expected=x%4<3 && (glyphs[x/4]>>(12-y*3))&(1u<<(2-x%4));
      assert(!(lastRows[x%7]&(1u<<(4-y+5*(x/7))))==expected);
    }
    assert(!(lastRows[2]&(1u<<21)) && (lastRows[0]&(1u<<20)));
    std::puts("PASS diagnostic starvation: real output underruns displayed O999P00; hypothetical 1000 cycles/slot, NOT measured hardware timing.");
    return 0;
  }
  if(swarmReference) {
    assert(memory.get(MemArea_X,0x512)==0 && memory.get(MemArea_X,0x532)==0);
    assert(swarmChecks>90000 && peak>0.01 && peak<=0.85 && !stereo && !silentNonzero);
    return 0;
  }
  assert(scanCount>500 && nonzero>1000 && peak>0.01 && peak<=0.85 && stereo==0 && !silentNonzero);
  assert(word(Fresident_stats)==7 && word(Fresident_stats+1)==1 && word(Fresident_stats+2)==2);
  assert(word(0x339)==1 && word(0x35d)==1);
  assert(word(0x31d)>7000000 && word(0x336)>5000000);
  assert(word(0x304)!=0 && word(0x30a)!=0 && word(0x35c)!=0x400000);
  assert(memory.get(MemArea_X,0x512)==0 && memory.get(MemArea_X,0x532)==0);
  for(unsigned row=0;row<8;++row)
    assert(lastRows[row]==memory.get(MemArea_X,0x400484+row*2));
  assert(oscillators[0]>1000 && oscillators[1]>1000 && oscillatorChecks>2000);
  assert(oscillatorPeak[0]>0.001 && oscillatorPeak[1]>0.001);
  std::printf("PASS: %u exact 303 oscillator checks (saw=%u square=%u); stack/data guards intact; alias=%u cold_px_shared=%u offset=%u.\n",
      oscillatorChecks,oscillators[0],oscillators[1],aliased,coldPxShared,offset);
  std::printf("303 audio peaks saw=%.8f square=%.8f\n",oscillatorPeak[0],oscillatorPeak[1]);
  std::puts("PASS: cold loader, physical ADC/serial panel, all four Braids -> 303 saw/square -> Braids, MIDI/test notes and panic coexist without underruns.");
}
