#include "braids/macro_oscillator.h"
#include "braids/resources.h"
#include "stmlib/utils/random.h"
#include <cstdio>
#include <cstring>
#include <cstdint>
static braids::MacroOscillator osc;
int main() {
  FILE *lut=std::fopen("increments.h","w");
  std::fprintf(lut,"/* Original Braids oscillator increments, generated from resources.cc. */\nstatic const unsigned long ach_braids_increments[97]={\n");
  for(int i=0;i<97;++i)std::fprintf(lut,"%luUL%s",(unsigned long)braids::lut_oscillator_increments[i],i==96?"};\n":",");
  std::fclose(lut);
  lut=std::fopen("multiply_fixtures.h","w");
  std::fprintf(lut,"/* Independent signed16 x unsigned16, shifted products and unsigned16 squares. */\nstatic const long multiply_cases[512][7]={\n");
  uint32_t multiply_random=0x89543a21;
  for(unsigned i=0;i<512;++i) {
    multiply_random=multiply_random*1664525u+1013904223u;
    int32_t a=int16_t(multiply_random>>16);
    multiply_random=multiply_random*1664525u+1013904223u;
    int32_t b=multiply_random>>16;
    if(i<8){const int aa[]={0,1,-1,-32768,32767,-32768,32767,-1};
      const int bb[]={65535,65535,65535,65535,65535,0,0,1};a=aa[i];b=bb[i];}
    auto floor_shift=[](int32_t v,int n){return v>=0 ? v>>n : -1-((-1-v)>>n);};
    std::fprintf(lut,"{%ldL,%ldL,%ldL,%ldL,%ldL,%ldL,%ldL}%s",(long)a,(long)b,(long)(a*b),
      (long)floor_shift(a*b,8),(long)floor_shift(a*b,15),(long)floor_shift(a*b,16),
      (long)floor_shift(a*13,3),i==511?"};\n":",\n");
  }
  std::fprintf(lut,"static const int mix_cases[512][4]={\n");
  for(unsigned i=0;i<512;++i) {
    multiply_random=multiply_random*1664525u+1013904223u;int16_t a=multiply_random>>16;
    multiply_random=multiply_random*1664525u+1013904223u;int16_t b=multiply_random>>16;
    multiply_random=multiply_random*1664525u+1013904223u;uint16_t balance=multiply_random>>16;
    std::fprintf(lut,"{%d,%d,%u,%d}%s",a,b,balance,stmlib::Mix(a,b,balance),i==511?"};\n":",\n");
  }
  std::fprintf(lut,"static const unsigned long increment_product_cases[96][3]={\n");
  const uint32_t differences[]={0,1,65535,8388607,8388608,8555054};
  for(unsigned i=0;i<96;++i) {
    uint32_t a=differences[i/16],fraction=i%16;
    std::fprintf(lut,"{%luUL,%luUL,%luUL}%s",(unsigned long)a,(unsigned long)fraction,
      (unsigned long)((a*fraction)>>4),i==95?"};\n":",\n");
  }
  std::fprintf(lut,"static const long wrapped_product_cases[512][3]={\n");
  for(unsigned i=0;i<512;++i) {
    multiply_random=multiply_random*1664525u+1013904223u;int32_t a=(multiply_random>>16)&65535;
    multiply_random=multiply_random*1664525u+1013904223u;
    int32_t b=int32_t(multiply_random&0x7fffff)-(multiply_random&0x800000 ? 8388608 : 0);
    if(i<4){const int aa[]={65534,65534,25078,65535};const int bb[]={8388607,-8388608,131070,-131070};a=aa[i];b=bb[i];}
    uint32_t bits=uint32_t(int64_t(a)*int64_t(b));
    int32_t signed_value=bits&0x80000000u ? -1-int32_t(0xffffffffu-bits) : int32_t(bits);
    int32_t expected=signed_value>=0 ? signed_value>>15 : -1-((-1-signed_value)>>15);
    std::fprintf(lut,"{%ldL,%ldL,%ldL}%s",(long)a,(long)b,(long)expected,i==511?"};\n":",\n");
  }
  std::fprintf(lut,"static const unsigned long square_cases[257][2]={\n");
  for(unsigned i=0;i<257;++i) {
    uint32_t a=i==256 ? 65535 : i*256;
    std::fprintf(lut,"{%luUL,%luUL}%s",(unsigned long)a,(unsigned long)(a*a),i==256?"};\n":",\n");
  }
  std::fclose(lut);
  lut=std::fopen("analog_tables.h","w");
  std::fprintf(lut,"/* Unchanged original Braids analog waveform/folder tables. */\n");
  const int16_t *analog_tables[]={braids::wav_sine,braids::ws_sine_fold,braids::ws_tri_fold};
  const char *analog_names[]={"sine","sine_fold","tri_fold"};
  for(int j=0;j<3;++j) {
    std::fprintf(lut,"static const int ach_analog_%s[257]={\n",analog_names[j]);
    for(int i=0;i<257;++i)std::fprintf(lut,"%ldL%s",(long)analog_tables[j][i],i==256?"};\n":",");
  }
  std::fclose(lut);
  lut=std::fopen("division_fixtures.h","w");
  std::fprintf(lut,"/* Independent uint32/uint16 division boundary/random oracle. */\nstatic const unsigned long division_cases[512][3]={\n");
  uint32_t random=0xdecafbad;
  for(unsigned i=0;i<512;++i) {
    random=random*1664525u+1013904223u;
    uint32_t numerator=i<32 ? (i%2 ? 0xffffffffu : 1u<<(i/2)) : random;
    random=random*1664525u+1013904223u;
    uint32_t denominator=i<32 ? 1u<<(i/2) : 1+(random%65535u);
    std::fprintf(lut,"{%luUL,%luUL,%luUL}%s",(unsigned long)numerator,(unsigned long)denominator,
      (unsigned long)(numerator/denominator),i==511?"};\n":",\n");
  }
  std::fclose(lut);
  lut=std::fopen("swarm_tables.h","w");
  std::fprintf(lut,"/* Unchanged original Braids SAW_SWARM tables. */\n#define ACH_SWARM_DAMP %uL\nstatic const unsigned long ach_swarm_cutoff[257]={\n",braids::lut_svf_damp[0]);
  for(int i=0;i<257;++i)std::fprintf(lut,"%luUL%s",(unsigned long)braids::lut_svf_cutoff[i],i==256?"};\n":",");
  std::fprintf(lut,"static const long ach_swarm_overdrive[257]={\n");
  for(int i=0;i<257;++i)std::fprintf(lut,"%ldL%s",(long)braids::ws_moderate_overdrive[i],i==256?"};\n":",");
  std::fclose(lut);
  FILE *f=std::fopen("fixtures.h","w");
  std::fprintf(f,"/* Generated by the unchanged original Braids C++ MacroOscillator. */\n#define BLOCKS 256\n#define FRAMES 24\nstatic const int expected[BLOCKS][FRAMES]={\n");
  std::memset(&osc,0,sizeof(osc));osc.Init();osc.set_shape(braids::MACRO_OSC_SHAPE_CSAW);
  for(int block=0;block<256;++block) {
    int pitch=((block*61)%128)*128+(block*7%128);
    int timbre=(block*7919)&32767,color=(block*1783)&32767;
    uint8_t sync[24]={};int16_t out[24]={};
    for(int i=0;i<24;++i)if(block>=128 && (block*24+i)%17==0)sync[i]=1+((block*13+i*7)%127);
    osc.set_pitch(pitch);osc.set_parameters(timbre,color);osc.Render(sync,out,24);
    std::fprintf(f,"{");for(int i=0;i<24;++i)std::fprintf(f,"%d%s",out[i],i==23?"}":",");
    std::fprintf(f,block==255?"};\n":",\n");
  }
  std::fclose(f);std::puts("Original Braids CSAW: 6144 reference samples generated");
  f=std::fopen("swarm_fixtures.h","w");
  std::fprintf(f,"/* Generated by original Braids C++ MacroOscillator SAW_SWARM. */\nstatic const int swarm_expected[256][24]={\n");
  std::memset(&osc,0,sizeof(osc));osc.Init();osc.set_shape(braids::MACRO_OSC_SHAPE_SAW_SWARM);
  stmlib::Random::Seed(0x21);
  for(int block=0;block<256;++block) {
    int pitch=((block*61)%128)*128+(block*7%128);
    int timbre=(block*7919)&32767,color=(block*1783)&32767;
    uint8_t sync[24]={};int16_t out[24]={};
    for(int i=0;i<24;++i)if(block>=128 && (block*24+i)%17==0)sync[i]=1+((block*13+i*7)%127);
    if(block%29==0)osc.Strike();
    osc.set_pitch(pitch);osc.set_parameters(timbre,color);osc.Render(sync,out,24);
    std::fprintf(f,"{");for(int i=0;i<24;++i)std::fprintf(f,"%d%s",out[i],i==23?"}":",");
    std::fprintf(f,block==255?"};\n":",\n");
  }
  std::fprintf(f,"static const int swarm_regression_pitch[16]={0,-1,-128,11519,11520,11521,12800,16383,16384,17792,17919,17920,17921,20000,32766,32767};\n");
  std::fprintf(f,"static const int swarm_regression_parameter[8]={0,1,1023,10921,10922,16384,32766,32767};\n");
  std::fprintf(f,"static const int swarm_regression_expected[2048][24]={\n");
  for(int block=0;block<2048;++block) {
    if(block%256==0) {
      std::memset(&osc,0,sizeof(osc));osc.Init();
      osc.set_shape(braids::MACRO_OSC_SHAPE_SAW_SWARM);
      stmlib::Random::Seed(0x21);
    }
    const int pitches[]={0,-1,-128,11519,11520,11521,12800,16383,16384,17792,17919,17920,17921,20000,32766,32767};
    const int parameters[]={0,1,1023,10921,10922,16384,32766,32767};
    uint8_t sync[24]={};int16_t out[24]={};
    for(int i=0;i<24;++i)if(block>=1024 && (block*24+i)%31==0)sync[i]=1;
    if(block%13==0)osc.Strike();
    osc.set_pitch(pitches[(block/16)%16]);
    osc.set_parameters(parameters[(block/2)%8],parameters[(block/256)%8]);
    osc.Render(sync,out,24);
    std::fprintf(f,"{");for(int i=0;i<24;++i)std::fprintf(f,"%d%s",out[i],i==23?"}":",");
    std::fprintf(f,block==2047?"};\n":",\n");
  }
  std::fclose(f);std::puts("Original Braids SAW_SWARM: 6144 trajectory + 49152 boundary/sustained reference samples generated");
  f=std::fopen("analog_fixtures.h","w");
  std::fprintf(f,"/* Original MacroOscillator SAW_SQUARE / SINE_TRIANGLE. */\nstatic const int analog_expected[2][256][24]={\n");
  for(int model=0;model<2;++model) {
    std::memset(&osc,0,sizeof(osc));osc.Init();
    osc.set_shape(model ? braids::MACRO_OSC_SHAPE_SINE_TRIANGLE : braids::MACRO_OSC_SHAPE_SAW_SQUARE);
    std::fprintf(f,"{\n");
    for(int block=0;block<256;++block) {
      int pitch=((block*61)%128)*128+(block*7%128);
      int timbre=(block*7919)&32767,color=(block*1783)&32767;
      uint8_t sync[24]={};int16_t out[24]={};
      for(int i=0;i<24;++i)if(block>=128 && (block*24+i)%17==0)sync[i]=1+((block*13+i*7)%127);
      osc.set_pitch(pitch);osc.set_parameters(timbre,color);osc.Render(sync,out,24);
      std::fprintf(f,"{");for(int i=0;i<24;++i)std::fprintf(f,"%d%s",out[i],i==23?"}":",");
      std::fprintf(f,block==255?"}\n":",\n");
    }
    std::fprintf(f,model ? "};\n" : ",\n");
  }
  std::fclose(f);std::puts("Original Braids SAW_SQUARE and SINE_TRIANGLE: 6144 reference samples each generated");
}
