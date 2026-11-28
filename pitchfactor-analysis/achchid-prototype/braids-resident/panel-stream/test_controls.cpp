extern "C" {
#include "panel_events.h"
#include "../../../achchid-target/open303_control.h"
#include "../../../achchid-target/tb303_filter.h"
}
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

static unsigned word(const AchNativePatch& p,unsigned address) {
  for(unsigned i=0;i<p.count;++i)
    if(p.words[i].space==ACH_EVENT_Y && p.words[i].address==address)return p.words[i].word;
  assert(false);return 0;
}
static double q23(unsigned value) {
  return (value&0x800000 ? int(value)-0x1000000 : int(value))/8388608.0;
}
int main() {
  AchPanel panel;ach_panel_init(&panel,nullptr,nullptr);
  AchPanelEvents state;ach_panel_events_init(&state);
  AchNativeEvents events;ach_events_init(&events);
  AchNativePatch patch;
  AchControl control;ach_control_init(&control,48000);
  AchFilter filter;ach_filter_init(&filter,96000);
  double maxEnv=0,maxOffset=0,maxCutoff=0,maxDisplay=0;
  for(int raw=0;raw<4096;++raw) {
    for(int amount:{0,997,2048,4095}) {
      panel.values[ACH_CUTOFF]=raw;panel.values[ACH_AMOUNT]=amount;
      ach_events_patch_clear(&patch);
      ach_panel_events_parameter(&state,&events,&patch,&panel,ACH_CUTOFF);
      ach_control_filter(&control,20*std::pow(1000.,raw/4095.),amount*100./4095);
      maxEnv=std::fmax(maxEnv,std::abs(q23(word(patch,0x360))-control.env_scaler/8));
      maxOffset=std::fmax(maxOffset,std::abs(q23(word(patch,0x361))-control.env_offset));
      maxCutoff=std::fmax(maxCutoff,std::abs(q23(word(patch,0x35f))-raw/4095.));
      assert(patch.count==3);
      maxDisplay=std::fmax(maxDisplay,std::abs(ach_panel_parameter_value(&panel,ACH_CUTOFF)-
          20*std::pow(1000.,raw/4095.)));
    }
    panel.values[ACH_VOLUME]=raw;ach_events_patch_clear(&patch);
    ach_panel_events_parameter(&state,&events,&patch,&panel,ACH_VOLUME);
    assert(std::abs(q23(word(patch,0x35e))-raw/4095.)<2./8388608);
  }
  for(int index=0;index<128;++index) {
    int raw=(index*4095+63)/127;
    panel.values[ACH_RESONANCE]=raw;ach_events_patch_clear(&patch);
    ach_panel_events_parameter(&state,&events,&patch,&panel,ACH_RESONANCE);
    ach_filter_resonance(&filter,index*100./127);
    assert(std::abs(q23(word(patch,0x362))-filter.resonance)<2./8388608);
    panel.values[ACH_DECAY]=raw;ach_events_patch_clear(&patch);
    ach_panel_events_parameter(&state,&events,&patch,&panel,ACH_DECAY);
    ach_panel_events_note(&state,&patch,0,0);
    double expectedMs=30*std::pow(100.,index/127.);
    double alpha=std::ldexp(word(patch,0x304)/8388608.,-int(word(patch,0x305)));
    assert(std::abs(alpha/-std::expm1(-1/(48*expectedMs))-1)<1.3e-7);
    double initial=(word(patch,0x300)+double(word(patch,0x301))*16777216.)/1099511627776.;
    assert(std::abs(initial-std::exp(1/(48*expectedMs)))<1./1099511627776.);
    panel.family=0;panel.values[ACH_PARAM1]=raw;ach_events_patch_clear(&patch);
    ach_panel_events_parameter(&state,&events,&patch,&panel,ACH_PARAM1);
    double fine=(word(patch,0x35b)+double(word(patch,0x35c))*16777216.)/140737488355328.;
    assert(std::abs(fine-std::pow(2.,(-100+200*index/127.)/1200)/2)<1./140737488355328.);
    panel.values[ACH_PARAM2]=raw;ach_events_patch_clear(&patch);
    ach_panel_events_parameter(&state,&events,&patch,&panel,ACH_PARAM2);
    alpha=std::ldexp(word(patch,0x30a)/8388608.,-int(word(patch,0x30b)));
    assert(std::abs(alpha/-std::expm1(-1/(48*(60+1020*index/127.)))-1)<1.3e-7);
    assert(patch.count<=ACH_EVENT_PATCH_MAX);
  }
  assert(maxEnv<3./8388608 && maxOffset<2./8388608 && maxCutoff<2./8388608);
  assert(maxDisplay<3);
  ach_events_patch_clear(&patch);
  ach_events_note(&events,&patch,127,1,0);ach_events_panic(&events,&patch);
  ach_events_bend(&events,&patch,8191);
  for(int parameter=0;parameter<ACH_SHAPER;++parameter)
    ach_panel_events_parameter(&state,&events,&patch,&panel,parameter);
  assert(patch.count<=ACH_EVENT_PATCH_MAX);
  std::printf("PASS fixed control laws: 4096 cutoffs x 4 amounts, volumes; all 128 resonance/decay/fine/slide entries. Max Q23 env/offset/cutoff error %.9g/%.9g/%.9g\n",
      maxEnv,maxOffset,maxCutoff);
  std::printf("PASS display cutoff max error %.6g Hz; accumulated patch %u/%u words\n",
      maxDisplay,patch.count,ACH_EVENT_PATCH_MAX);
}
