#pragma once
// Emulation-only placement and event-to-native-state conversion. Hardware
// placement, physical controls and C ABI integration remain separate work.
extern "C" {
#include "../achchid-target/open303_control.h"
#include "../achchid-target/tb303_filter.h"
}
#include "dsp56kEmu/memory.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>

namespace achprobe {
inline void put(dsp56k::Memory& m,unsigned address,int64_t n) {
  m.set(dsp56k::MemArea_Y,address,dsp56k::TWord(uint64_t(n)&0xffffff));
  m.set(dsp56k::MemArea_Y,address+1,dsp56k::TWord((uint64_t(n)>>24)&0xffffff));
}
inline int64_t get(dsp56k::Memory& m,unsigned address) {
  uint64_t n=m.get(dsp56k::MemArea_Y,address)|
      (uint64_t(m.get(dsp56k::MemArea_Y,address+1))<<24);
  return n&(uint64_t(1)<<47) ? int64_t(n)-int64_t(uint64_t(1)<<48) : int64_t(n);
}
inline void putLong(dsp56k::Memory& m,unsigned address,int64_t n) {
  m.set(dsp56k::MemArea_X,address,dsp56k::TWord((uint64_t(n)>>24)&0xffffff));
  m.set(dsp56k::MemArea_Y,address,dsp56k::TWord(uint64_t(n)&0xffffff));
}
inline int q23(double n) {
  auto fixed=std::llround(n*8388608.0);
  assert(fixed>=-8388608 && fixed<=8388608);
  return int(std::min(int64_t(8388607),fixed));
}
inline int64_t q47(double n) {
  assert(n>=-1.0 && n<1.0);
  return std::llround(n*140737488355328.0);
}
inline void rc(dsp56k::Memory& m,unsigned address,double rate,double ms) {
  double alpha=-std::expm1(-1.0/(rate*0.001*ms));
  int exponent=0;double mantissa=std::frexp(alpha,&exponent);
  int coefficient=int(std::llround(mantissa*8388608.0));
  if(coefficient==8388608){coefficient/=2;++exponent;}
  assert(exponent<=0 && exponent>=-23);
  m.set(dsp56k::MemArea_Y,address+4,coefficient);
  m.set(dsp56k::MemArea_Y,address+5,unsigned(-exponent));
}
inline void biquad(dsp56k::Memory& m,unsigned address,const std::array<double,5>& c) {
  for(unsigned i=0;i<11;++i)putLong(m,address+i,0);
  for(unsigned i=0;i<5;++i) {
    int64_t value=std::llround(c[i]*70368744177664.0);
    assert(value>=-(int64_t(1)<<47) && value<(int64_t(1)<<47));
    putLong(m,address+i,value);
  }
}
inline void parameters(dsp56k::Memory& m,const AchControl& c) {
  using namespace dsp56k;
  m.set(MemArea_Y,0x281a,q23(c.accent_gain));
  m.set(MemArea_Y,0x281b,q23(c.env_scaler/8));
  m.set(MemArea_Y,0x281c,q23(c.env_offset));
  m.set(MemArea_Y,0x281d,q23(std::log(c.cutoff/20)/std::log(1000.0)));
  m.set(MemArea_Y,0x2831,q23(c.pitch_bend/4));
  put(m,0x2840,q47(c.pitch_bend/4));
  m.set(MemArea_Y,0x2835,q23(c.note_on ? (0.45+4*c.accent_gain)/8 : 0));
  m.set(MemArea_Y,0x2836,q23(c.volume));
}
inline void init(dsp56k::Memory& m,const AchControl& c,bool square,unsigned oversampling=4) {
  using namespace dsp56k;
  static_assert(0x4000+49176<=0x11000 && 0x11000+1025<=0x12000,
      "Waveform, limiter and cutoff tables must not overlap");
  for(unsigned i=0;i<68;++i)m.set(MemArea_Y,0x2800+i,0);
  rc(m,0x2800,c.rate,200);rc(m,0x2806,c.rate,c.slide_ms);
  rc(m,0x280c,c.rate,15);rc(m,0x2812,c.rate,1230);
  const auto& b=c.declick;
  biquad(m,0x2340,{b.b0,b.b1,b.b2,b.a1,b.a2});
  m.set(MemArea_Y,0x2832,q23(65536.0/(oversampling*c.rate)));
  put(m,0x2842,q47(65536.0/(oversampling*c.rate)));
  m.set(MemArea_Y,0x2833,0x4000+(square?12*2049:0));
  m.set(MemArea_Y,0x2834,0x12000);
  m.set(MemArea_Y,0x2837,q23(std::log(2.0)/std::log(1000.0)));
  m.set(MemArea_Y,0x2839,c.idle);
  AchFilter f;ach_filter_init(&f,oversampling*c.rate);ach_filter_resonance(&f,100);
  for(unsigned row=0;row<=4096;++row) {
    ach_filter_cutoff(&f,20.0*std::pow(1000.0,double(row)/4096));
    const double values[]={f.b0,f.k/64,(f.k/17-1)/8};
    for(unsigned k=0;k<3;++k)m.set(MemArea_Y,0x12000+3*row+k,q23(values[k])&0xffffff);
  }
  parameters(m,c);
}
inline void note(dsp56k::Memory& m,const AchControl& c,int pitch,bool accent,bool slide) {
  using namespace dsp56k;
  rc(m,0x2800,c.rate,accent?200:c.decay);
  rc(m,0x2806,c.rate,c.slide_ms);
  rc(m,0x2812,c.rate,1230);
  put(m,0x2808,std::llround(c.target_frequency*4294967296.0));
  if(!slide) {
    put(m,0x2800,std::llround(c.main_initial*1099511627776.0));
    put(m,0x2806,std::llround(c.target_frequency*4294967296.0));
    m.set(MemArea_Y,0x2819,1);
  }
  m.set(MemArea_Y,0x2818,1);
  m.set(MemArea_Y,0x2839,0);
  parameters(m,c);
  (void)pitch;
}
inline void release(dsp56k::Memory& m,const AchControl& c) {
  rc(m,0x2812,c.rate,-1000.0/(c.rate*std::log(1.0-c.amp_release)));
  m.set(dsp56k::MemArea_Y,0x2818,0);
  parameters(m,c);
}
inline void panic(dsp56k::Memory& m,const AchControl& c) {
  parameters(m,c);
  put(m,0x2812,0);
  for(unsigned i=5;i<11;++i)putLong(m,0x2340+i,0);
  m.set(dsp56k::MemArea_Y,0x2838,0);
  m.set(dsp56k::MemArea_Y,0x2839,1);
}
}
