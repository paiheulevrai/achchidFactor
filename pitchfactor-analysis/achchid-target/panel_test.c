#include "panel.h"
#include "pitchfactor_panel.h"
#include <string.h>
#ifdef ACH_HOST
#include <stdio.h>
#endif
volatile int test_done,test_failures;
static AchPanel panel;
static char display[ACH_PANEL_TEXT+1];
static int updates,last_parameter,last_value;
static AchPfPanel physical;
static unsigned int adc[30],words[16],before_words[16];
static int contacts,contact_id,contact_down;
static AchMidi midi;
static int notes,releases,panics,note_pitch,note_accent,note_slide;
static void note(void* context,int pitch,int accent,int slide) {
  (void)context;++notes;note_pitch=pitch;note_accent=accent;note_slide=slide;
}
static void release(void* context) {(void)context;++releases;}
static void panic(void* context) {(void)context;++panics;}
static void changed(void* context,int parameter,int value) {
  (void)context;++updates;last_parameter=parameter;last_value=value;
}
#define CHECK(x) do {if(!(x))++test_failures;}while(0)
static void contact(void* context,int id,int down) {
  (void)context;++contacts;contact_id=id;contact_down=down;
}
static void stable(unsigned int input) {
  int i;for(i=0;i<ACH_PF_BUTTON_SCANS;++i)ach_pf_contacts(&physical,input);
}
static void physical_test(void) {
  static const unsigned int boot_glyphs[7]={0x03eb,0x3923,0x49ed,0x3923,0x49ed,0x2092,0x12eb};
  static const int expected[10]={
    ACH_VOLUME,ACH_CUTOFF,ACH_RESONANCE,ACH_AMOUNT,ACH_DECAY,ACH_ACCENT,
    ACH_FAMILY,ACH_PARAM1,ACH_PARAM2,ACH_SHAPER
  };
  static const int expected_slots[10]={10,9,5,6,7,8,1,2,3,4};
  static const int forward_models[4]={2,3,14,0},reverse_models[4]={14,3,2,0};
  int i,j,k,phase,before;
  AchMidiCallbacks callbacks;
  ach_panel_init(&panel,changed,0);ach_pf_init(&physical,&panel,contact,0);
  stable(0);CHECK(!contacts);
  ach_pf_contacts(&physical,1);ach_pf_contacts(&physical,0);CHECK(!contacts);
  stable(1);CHECK(contacts==1 && contact_id==0 && contact_down==1);
  stable(1);CHECK(contacts==1);
  stable(0);CHECK(contacts==2 && contact_down==0);
  stable(2);CHECK(contacts==3 && contact_id==1 && contact_down==1);
  stable(4);CHECK(contacts==5 && contact_id==2 && contact_down==1);
  stable(0);CHECK(contacts==6 && contact_id==2 && contact_down==0);
  for(i=0;i<4;++i) {
    ach_panel_init(&panel,changed,0);ach_panel_cc(&panel,20,1);
    ach_pf_init(&physical,&panel,contact,0);
    stable((unsigned int)(i^(i>>1))<<5);before=updates;
    phase=(i+1)&3;ach_pf_contacts(&physical,(unsigned int)(phase^(phase>>1))<<5);
    ach_pf_contacts(&physical,(unsigned int)(i^(i>>1))<<5);
    CHECK(updates==before);
    phase=(i+2)&3;ach_pf_contacts(&physical,(unsigned int)(phase^(phase>>1))<<5);
    ach_pf_contacts(&physical,(unsigned int)(i^(i>>1))<<5);
    CHECK(updates==before);
    for(k=0;k<4;++k) {
      before=updates;
      for(j=1;j<=4;++j) {
        phase=(i+j)&3;ach_pf_contacts(&physical,(unsigned int)(phase^(phase>>1))<<5);
        CHECK(updates==before+(j==4));
      }
      CHECK(panel.models[1]==forward_models[k]);
    }
    for(k=0;k<4;++k) {
      before=updates;
      for(j=1;j<=4;++j) {
        phase=(i-j+4)&3;ach_pf_contacts(&physical,(unsigned int)(phase^(phase>>1))<<5);
        CHECK(updates==before+(j==4));
      }
      CHECK(panel.models[1]==reverse_models[k]);
    }
    before=updates;
    for(j=1;j<=2;++j) {
      phase=(i+j)&3;ach_pf_contacts(&physical,(unsigned int)(phase^(phase>>1))<<5);
    }
    for(j=1;j>=0;--j) {
      phase=(i+j)&3;ach_pf_contacts(&physical,(unsigned int)(phase^(phase>>1))<<5);
    }
    CHECK(updates==before);
    phase=(i+1)&3;ach_pf_contacts(&physical,(unsigned int)(phase^(phase>>1))<<5);
    phase=(i+3)&3;ach_pf_contacts(&physical,(unsigned int)(phase^(phase>>1))<<5);
    phase=(i+1)&3;ach_pf_contacts(&physical,(unsigned int)(phase^(phase>>1))<<5);
    CHECK(updates==before);
    for(j=1;j<=4;++j) {
      phase=(i+1+j)&3;ach_pf_contacts(&physical,(unsigned int)(phase^(phase>>1))<<5);
      CHECK(updates==before+(j==4));
    }
    stable((unsigned int)(phase^(phase>>1))<<5);
    CHECK(updates==before+1 && panel.models[1]==2);
  }
  ach_pf_init(&physical,&panel,contact,0);before=contacts;
  stable(3);CHECK(contacts==before);
  stable(0);CHECK(contacts==before+2);
  CHECK(ach_pf_parameter(-1)==-1 && ach_pf_adc_slot(10)==-1);
  for(i=0;i<10;++i) {
    ach_panel_init(&panel,changed,0);ach_pf_init(&physical,&panel,contact,0);
    for(j=0;j<30;++j)adc[j]=0;
    CHECK(ach_pf_parameter(i)==expected[i]);
    CHECK(ach_pf_adc_slot(i)==expected_slots[i]);
    ach_pf_pots(&physical,adc);
    adc[ach_pf_adc_slot(i)]=1023U<<14;before=updates;
    ach_pf_pots(&physical,adc);
    CHECK(updates==before+1 && last_parameter==expected[i]);
    CHECK(panel.values[expected[i]]==4095);
    adc[ach_pf_adc_slot(i)]=0;ach_pf_pots(&physical,adc);
    CHECK(panel.values[expected[i]]==0);
  }
  ach_panel_init(&panel,changed,0);
  for(i=0;i<16;++i)before_words[i]=words[i]=(0x345678U+i*0x123U)&0xffffffU;
  ach_pf_screen(&panel,words);
  for(i=0;i<28;++i)for(j=0;j<5;++j) {
    int lit=i%4<3 && ((boot_glyphs[i/4]>>(12-j*3))&(1U<<(2-i%4)));
    CHECK((!(words[1+2*(i%7)]&(1U<<(4-j+5*(i/7)))))==!!lit);
  }
  for(i=0;i<16;++i) {
    if(!(i&1) || i==15)CHECK(words[i]==before_words[i]);
    else CHECK((words[i]&0xf00000U)==(before_words[i]&0xf00000U));
  }
  {
    static const unsigned int counts[3][2]={{0,0},{7,3},{0xffffffU,0xffffffU}};
    static const unsigned int expected_text[3][7]={
      {0x2b6a,0x7b6f,0x7b6f,0x7b6f,0x6ba4,0x7b6f,0x7b6f},
      {0x2b6a,0x7b6f,0x7b6f,0x7292,0x6ba4,0x7b6f,0x628e},
      {0x2b6a,0x7bce,0x7bce,0x7bce,0x6ba4,0x7bce,0x7bce}
    };
    for(k=0;k<3;++k) {
      for(i=0;i<16;++i)words[i]=before_words[i];
      ach_pf_audio_status(counts[k][0],counts[k][1],words);
      for(i=0;i<28;++i)for(j=0;j<5;++j) {
        int lit=i%4<3 && ((expected_text[k][i/4]>>(12-j*3))&(1U<<(2-i%4)));
        CHECK((!(words[1+2*(i%7)]&(1U<<(4-j+5*(i/7)))))==!!lit);
      }
      for(i=0;i<16;++i) {
        if(!(i&1) || i==15)CHECK(words[i]==before_words[i]);
        else CHECK((words[i]&0xf00000U)==(before_words[i]&0xf00000U));
      }
    }
  }
  ach_panel_tick(&panel,2000);
  ach_panel_cc(&panel,20,1);ach_panel_cc(&panel,25,127);
  CHECK(ach_panel_parameter_value(&panel,ACH_SHAPER)==0.0);
  ach_panel_screen(&panel,display);CHECK(!strcmp(display,"OFF    "));
  ach_panel_cc(&panel,71,100);
  ach_panel_screen(&panel,display);CHECK(!strcmp(display,"Resonan"));
  ach_panel_tick(&panel,2750);
  ach_panel_screen(&panel,display);CHECK(!strcmp(display,"onance "));
  ach_panel_tick(&panel,3400);
  ach_panel_screen(&panel,display);CHECK(display[0]>='0' && display[0]<='9');
  ach_panel_tick(&panel,4250);
  ach_panel_screen(&panel,display);CHECK(!strcmp(display,"AW     "));
  ach_pf_words_init(words);
  for(i=0;i<8;++i)CHECK((words[2*i]&255U)==(255U^(1U<<i)));
  ach_panel_cc(&panel,20,0);ach_panel_cc(&panel,21,0);
  ach_pf_lights(&physical,words);
  CHECK(!(words[1]&(1U<<22))); /* 303 saw = FX1 */
  ach_panel_cc(&panel,20,1);ach_panel_cc(&panel,21,14);
  ach_pf_lights(&physical,words);
  CHECK(!(words[11]&(1U<<22))); /* swarm = FX6 */
  CHECK(words[1]&(1U<<22));
  stable(7);ach_pf_lights(&physical,words);
  CHECK(!(words[7]&(1U<<21)) && !(words[9]&(1U<<21)) && !(words[11]&(1U<<20)));
  memset(&callbacks,0,sizeof(callbacks));
  callbacks.note=note;callbacks.release=release;callbacks.panic=panic;
  ach_midi_init(&midi,0,&callbacks,0);ach_midi_bassbot(&midi);
  ach_pf_init(&physical,&panel,ach_pf_midi_contact,&midi);stable(0);
  ach_midi_feed(&midi,0x90);ach_midi_feed(&midi,60);ach_midi_feed(&midi,111);
  CHECK(notes==1 && note_pitch==60 && !note_accent && !note_slide);
  stable(1);CHECK(notes==2 && note_pitch==36 && !note_accent && note_slide);
  stable(3);CHECK(notes==3 && note_pitch==36 && note_accent && note_slide);
  stable(1);CHECK(notes==4 && note_pitch==36 && !note_accent && note_slide);
  stable(0);CHECK(notes==5 && note_pitch==60 && !note_accent && !releases);
  stable(4);CHECK(panics==1 && midi.count==0);
  stable(4);CHECK(panics==1);
  stable(0);CHECK(panics==1 && !releases);
  ach_midi_feed(&midi,0x90);ach_midi_feed(&midi,36);ach_midi_feed(&midi,112);
  stable(1);stable(0);CHECK(midi.count==1 && note_pitch==36 && note_accent);
  ach_midi_feed(&midi,0x80);ach_midi_feed(&midi,36);ach_midi_feed(&midi,0);
  CHECK(midi.count==0 && releases==1);
}
int main(void) {
  int before,i,previous,supported;
  test_done=test_failures=0;
  ach_panel_init(&panel,changed,0);
  ach_panel_screen(&panel,display);CHECK(!strcmp(display,"aChChid"));
  ach_panel_tick(&panel,250);ach_panel_screen(&panel,display);CHECK(!strcmp(display,"aChChid"));
  ach_panel_tick(&panel,2000);CHECK(!panel.boot);
  ach_panel_encoder(&panel,-1);CHECK(panel.models[0]==1 && last_value==1);
  ach_panel_cc(&panel,20,1);CHECK(panel.family==1);
  CHECK(panel.models[1]==0);
  ach_panel_encoder(&panel,1);CHECK(panel.models[1]==2 && last_value==2 && last_parameter==ACH_MODEL);
  ach_panel_encoder(&panel,1);CHECK(panel.models[1]==3 && last_value==3);
  ach_panel_encoder(&panel,1);CHECK(panel.models[1]==14 && last_value==14);
  ach_panel_encoder(&panel,1);CHECK(panel.models[1]==0);
  ach_panel_encoder(&panel,-1);CHECK(panel.models[1]==14 && last_value==14);
  ach_panel_encoder(&panel,5);CHECK(panel.models[1]==0);
  ach_panel_encoder(&panel,-9);CHECK(panel.models[1]==14);
  CHECK(!strcmp(ach_panel_model_name(1,0),"CSAW"));
  CHECK(!strcmp(ach_panel_model_name(1,2),"SAW-SQUARE"));
  CHECK(!strcmp(ach_panel_model_name(1,3),"SINE-TRI"));
  CHECK(!strcmp(ach_panel_model_name(1,14),"SAW-SWARM"));
  for(i=0;i<128;++i) {
    supported=i==0 || i==2 || i==3 || i==14;
    before=updates;previous=panel.models[1];ach_panel_cc(&panel,21,i);
    if(supported) {
      CHECK(panel.models[1]==i && updates==before+1 && last_value==i && last_parameter==ACH_MODEL);
      CHECK(strcmp(ach_panel_model_name(1,i),"?"));
    } else {
      CHECK(panel.models[1]==previous && updates==before);
      CHECK(!strcmp(ach_panel_model_name(1,i),"?"));
    }
  }
  before=updates;ach_panel_cc(&panel,20,2);CHECK(panel.family==1 && updates==before);
  CHECK(!strcmp(ach_panel_model_name(2,0),"?"));
  ach_panel_cc(&panel,20,1);CHECK(panel.models[1]==14);
  CHECK(!strcmp(ach_panel_parameter_name(&panel,ACH_PARAM1),"Timbre"));
  CHECK(!strcmp(ach_panel_parameter_name(&panel,ACH_PARAM2),"Color"));
  ach_panel_cc(&panel,20,0);CHECK(panel.models[0]==1);
  before=updates;ach_panel_cc(&panel,21,2);CHECK(panel.models[0]==1 && updates==before);
  CHECK(!strcmp(ach_panel_parameter_name(&panel,ACH_PARAM1),"Fine"));
  CHECK(!strcmp(ach_panel_parameter_name(&panel,ACH_PARAM2),"Slide"));
  ach_panel_cc(&panel,25,127);CHECK(ach_panel_parameter_value(&panel,ACH_SHAPER)==0.0);
  ach_panel_pot(&panel,ACH_CUTOFF,0);
  ach_panel_cc(&panel,74,100);before=updates;
  ach_panel_pot(&panel,ACH_CUTOFF,1000);CHECK(updates==before && panel.pickup[ACH_CUTOFF]);
  ach_panel_pot(&panel,ACH_CUTOFF,3300);CHECK(updates==before+1 && !panel.pickup[ACH_CUTOFF]);
  ach_panel_screen(&panel,display);CHECK(!strcmp(display,"Cutoff "));
  ach_panel_tick(&panel,2700);ach_panel_screen(&panel,display);CHECK(display[0]>='0' && display[0]<='9');
  before=updates;ach_panel_pot(&panel,ACH_CUTOFF,3302);CHECK(updates==before);
  ach_panel_pot(&panel,ACH_FAMILY,0);panel.pickup[ACH_FAMILY]=0;
  ach_panel_pot(&panel,ACH_FAMILY,2050);CHECK(panel.family==0);
  ach_panel_pot(&panel,ACH_FAMILY,2080);CHECK(panel.family==1);
  ach_panel_pot(&panel,ACH_FAMILY,2040);CHECK(panel.family==1);
  ach_panel_pot(&panel,ACH_FAMILY,2010);CHECK(panel.family==0);
  before=updates;ach_panel_pot(&panel,-1,400);ach_panel_pot(&panel,0,4096);
  ach_panel_cc(&panel,20,3);ach_panel_cc(&panel,7,128);CHECK(updates==before);
  panel.previous_tick=0xfffffc;panel.elapsed=0;ach_panel_tick(&panel,8);CHECK(panel.elapsed==12);
  CHECK(last_parameter>=0);
  physical_test();
  test_done=0x5a;
#ifdef ACH_HOST
  printf("Logical panel: failures=%d updates=%d; boot/model/CC/pickup/hysteresis/timer tests complete\n",test_failures,updates);
#endif
  return test_failures ? 1 : 0;
}
