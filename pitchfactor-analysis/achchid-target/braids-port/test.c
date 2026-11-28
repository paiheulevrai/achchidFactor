#include "csaw.h"
#include "fixtures.h"
#include "swarm.h"
#include "swarm_fixtures.h"
#include "division_fixtures.h"
#include "analog.h"
#include "analog_fixtures.h"
#include "multiply.h"
#include "multiply_fixtures.h"
#include "products.h"
#ifdef ACH_HOST
#include <stdio.h>
#endif
volatile int test_done,test_failures,test_block,test_frame,test_rendering,test_model;
volatile long test_product_actual,test_product_expected;
static AchCsaw state;
static AchSwarm swarm;
static AchAnalogMacro analog;
static int sync[24],output[24];
int main(void) {
  int b,i,pitch,timbre,color,model;
  test_model=4;
  for(i=0;i<512;++i) {
    test_product_actual=(long)ach_product_q15((int)multiply_cases[i][0],(int)multiply_cases[i][1]);
    test_product_expected=multiply_cases[i][4];
    if(test_product_actual!=test_product_expected) {
      ++test_failures;test_frame=i;test_done=0x5a;return 1;
    }
    if(ach_product_q8((int)multiply_cases[i][0],(int)multiply_cases[i][1])!=multiply_cases[i][3] ||
       ach_product_q15((int)multiply_cases[i][0],(int)multiply_cases[i][1])!=multiply_cases[i][4] ||
       ach_product_q16((int)multiply_cases[i][0],(int)multiply_cases[i][1])!=multiply_cases[i][5] ||
       ach_product_q3((int)multiply_cases[i][0],13)!=multiply_cases[i][6]) {
      ++test_failures;test_frame=i+1024;test_done=0x5a;return 1;
    }
    if(ach_product_mix(mix_cases[i][0],mix_cases[i][1],mix_cases[i][2])!=mix_cases[i][3]) {
      ++test_failures;test_frame=i+1536;test_done=0x5a;return 1;
    }
  }
  for(i=0;i<257;++i)if(ach_umul16((unsigned int)square_cases[i][0],(unsigned int)square_cases[i][0])!=square_cases[i][1]) {
    ++test_failures;test_frame=i+512;test_done=0x5a;return 1;
  }
  for(i=0;i<257;++i)if(ach_product_square_q18((unsigned int)square_cases[i][0])!=(int)(square_cases[i][1]>>18)) {
    ++test_failures;test_frame=i+2048;test_done=0x5a;return 1;
  }
  for(i=0;i<96;++i)if(ach_product_increment((unsigned int)increment_product_cases[i][0],(int)increment_product_cases[i][1])!=(int)increment_product_cases[i][2]) {
    ++test_failures;test_frame=i+2560;test_done=0x5a;return 1;
  }
  for(i=0;i<512;++i)if(ach_product_wrap_q15((int)wrapped_product_cases[i][0],(int)wrapped_product_cases[i][1])!=(int)wrapped_product_cases[i][2]) {
    ++test_failures;test_frame=i+3072;test_done=0x5a;return 1;
  }
  test_model=0;
  for(i=0;i<512;++i)if(ach_braids_div32_16(division_cases[i][0],(unsigned int)division_cases[i][1])!=division_cases[i][2]) {
    ++test_failures;test_frame=i;test_done=0x5a;return 1;
  }
  ach_csaw_init(&state);
  for(b=0;b<BLOCKS;++b) {
    pitch=((b*61)%128)*128+(b*7%128);
    timbre=(int)(((long)b*7919L)&32767L);color=(int)(((long)b*1783L)&32767L);
    for(i=0;i<24;++i)sync[i]=b>=128 && (b*24+i)%17==0 ? 1+((b*13+i*7)%127) : 0;
    test_block=b;
    test_rendering=1;
    ach_csaw_render(&state,pitch,timbre,color,sync,output,0,24);
    test_rendering=0;
    for(i=0;i<24;++i)if(output[i]!=expected[b][i]) {
      test_frame=i;++test_failures;
#ifdef ACH_HOST
      printf("CSAW mismatch block=%d frame=%d actual=%d expected=%d\n",b,i,output[i],expected[b][i]);
#endif
      test_done=0x5a;return 1;
    }
  }
  test_model=1;ach_swarm_init(&swarm,0x21UL);
  for(b=0;b<BLOCKS;++b) {
    pitch=((b*61)%128)*128+(b*7%128);
    timbre=(int)(((long)b*7919L)&32767L);color=(int)(((long)b*1783L)&32767L);
    for(i=0;i<24;++i)sync[i]=b>=128 && (b*24+i)%17==0 ? 1+((b*13+i*7)%127) : 0;
    if(b%29==0)ach_swarm_strike(&swarm);
    test_block=b;test_rendering=1;
    ach_swarm_render(&swarm,pitch,timbre,color,sync,output,24);
    test_rendering=0;
    for(i=0;i<24;++i)if(output[i]!=swarm_expected[b][i]) {
      test_frame=i;++test_failures;
#ifdef ACH_HOST
      printf("SWARM mismatch block=%d frame=%d actual=%d expected=%d\n",b,i,output[i],swarm_expected[b][i]);
#endif
      test_done=0x5a;return 1;
    }
  }
  for(b=0;b<2048;++b) {
    if(b%256==0)ach_swarm_init(&swarm,0x21UL);
    pitch=swarm_regression_pitch[(b/16)%16];
    timbre=swarm_regression_parameter[(b/2)%8];color=swarm_regression_parameter[(b/256)%8];
    for(i=0;i<24;++i)sync[i]=b>=1024 && (b*24+i)%31==0 ? 1 : 0;
    if(b%13==0)ach_swarm_strike(&swarm);
    test_block=b+BLOCKS;test_rendering=1;
    ach_swarm_render(&swarm,pitch,timbre,color,sync,output,24);
    test_rendering=0;
    for(i=0;i<24;++i)if(output[i]!=swarm_regression_expected[b][i]) {
      test_frame=i;++test_failures;
#ifdef ACH_HOST
      printf("SWARM sustained mismatch block=%d frame=%d pitch=%d timbre=%d color=%d actual=%d expected=%d\n",
          b,i,pitch,timbre,color,output[i],swarm_regression_expected[b][i]);
#endif
      test_done=0x5a;return 1;
    }
  }
  for(model=0;model<2;++model) {
    test_model=model+2;ach_analog_macro_init(&analog);
    for(b=0;b<BLOCKS;++b) {
      pitch=((b*61)%128)*128+(b*7%128);
      timbre=(int)(((long)b*7919L)&32767L);color=(int)(((long)b*1783L)&32767L);
      for(i=0;i<24;++i)sync[i]=b>=128 && (b*24+i)%17==0 ? 1+((b*13+i*7)%127) : 0;
      test_block=b;test_rendering=1;
      if(model)ach_sinetriangle_render(&analog,pitch,timbre,color,sync,output,24);
      else ach_sawsquare_render(&analog,pitch,timbre,color,sync,output,24);
      test_rendering=0;
      for(i=0;i<24;++i)if(output[i]!=analog_expected[model][b][i]) {
        test_frame=i;++test_failures;
#ifdef ACH_HOST
        printf("Analog mismatch model=%d block=%d frame=%d actual=%d expected=%d\n",model,b,i,output[i],analog_expected[model][b][i]);
#endif
        test_done=0x5a;return 1;
      }
    }
  }
  test_done=0x5a;
#ifdef ACH_HOST
  printf("CSAW, SAW_SWARM, SAW_SQUARE and SINE_TRIANGLE C89: %d samples each match original Braids exactly\n",BLOCKS*FRAMES);
  printf("Independent arithmetic: 512 divisions, 512 shifted-product sets, 512 MAC mixes, 257 square sets, 96 unsigned24 pitch products\n");
  printf("SAW_SWARM: additional 49152 exact sustained/boundary samples, pitch smoothing/clamping, parameter limits, repeated parameters, strike and sync\n");
#endif
  return 0;
}
