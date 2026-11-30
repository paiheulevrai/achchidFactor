/* Included in the voice translation unit to reuse its one MIDI/note owner. */
volatile unsigned int resident_panel_adc[30],resident_panel_received,resident_panel_scan;
volatile unsigned int resident_panel_adc_ready;
volatile unsigned int resident_audio_output_under,resident_audio_pcm_under;
unsigned int resident_panel_words[16],resident_panel_dirty,resident_panel_blocks;
AchPanel resident_panel;
static AchPfPanel physical_panel;
static AchPanelEvents panel_events;
static unsigned int previous_scan;
static int next_pot,panel_init_pending;

static void panel_write(unsigned int address,unsigned int value) {
  ach_events_write(&resident_patch,ACH_EVENT_Y,address,value);
}
static void panel_changed(void* context,int parameter,int value) {
  int model;
  (void)context;
  if(parameter==ACH_MODEL || parameter==ACH_FAMILY) {
    model=resident_panel.models[resident_panel.family];
    panel_write(0x35d,(unsigned int)resident_panel.family);
    if(resident_panel.family)voice_control(0,21,model);
    else panel_write(0x333,0x428000U+(unsigned int)model*12U*2049U);
    /* A family change must not leave the former family's parameter laws active. */
    ach_panel_events_parameter(&panel_events,&events,&resident_patch,&resident_panel,ACH_PARAM1);
    ach_panel_events_parameter(&panel_events,&events,&resident_patch,&resident_panel,ACH_PARAM2);
    if(resident_panel.family) {
      resident_request[2]=(int)(((long)resident_panel.values[ACH_PARAM1]*32767)/4095);
      resident_request[3]=(int)(((long)resident_panel.values[ACH_PARAM2]*32767)/4095);
    }
  } else if((parameter==ACH_PARAM1 || parameter==ACH_PARAM2) && resident_panel.family)
    resident_request[parameter==ACH_PARAM1?2:3]=(int)(((long)value*32767)/4095);
  else ach_panel_events_parameter(&panel_events,&events,&resident_patch,&resident_panel,parameter);
}
static void panel_runtime_init(void) {
  ach_panel_init(&resident_panel,panel_changed,0);
  /* Match the previously validated candidate's startup controls. */
  resident_panel.family=1;resident_panel.values[ACH_FAMILY]=3072;
  resident_panel.values[ACH_VOLUME]=737;
  resident_panel.models[1]=resident_request[0];
  ach_pf_init(&physical_panel,&resident_panel,ach_pf_midi_contact,&midi);
  ach_panel_events_init(&panel_events);
  previous_scan=resident_panel_scan=resident_panel_blocks=0;next_pot=0;
  resident_audio_output_under=resident_audio_pcm_under=0;
  ach_pf_words_init(resident_panel_words);
  ach_pf_screen(&resident_panel,resident_panel_words);
  ach_pf_lights(&physical_panel,resident_panel_words);
  resident_panel_dirty=1;
  panel_init_pending=1;
}
static void panel_runtime_cc(int cc,int value) {ach_panel_cc(&resident_panel,cc,value);}
static void panel_runtime_note(int accent,int slide) {
  ach_panel_events_note(&panel_events,&resident_patch,accent,slide);
}
static int panel_runtime_family(void) {return resident_panel.family;}
static void panel_runtime_service(void) {
  unsigned int raw;
  int i;
  resident_panel_blocks=(resident_panel_blocks+1)&0xffffffU;
  if(!(resident_panel_blocks&1))
    ach_panel_tick(&resident_panel,(resident_panel.previous_tick+1)&0xffffffU);
  if(panel_init_pending) {
    for(i=0;i<ACH_SHAPER;++i)
      ach_panel_events_parameter(&panel_events,&events,&resident_patch,&resident_panel,i);
    panel_init_pending=0;
  }
  if(previous_scan!=resident_panel_scan) {
    previous_scan=resident_panel_scan;
    ach_pf_contacts(&physical_panel,resident_panel_received);
    if(resident_panel_adc_ready) {
      raw=(resident_panel_adc[ach_pf_adc_slot(next_pot)]>>14)&1023U;
      ach_panel_pot(&resident_panel,ach_pf_parameter(next_pot),(int)((raw*4095+511)/1023));
      next_pot=(next_pot+1)%10;
    }
  }
  if(!(resident_panel_blocks%40)) {
    ach_pf_screen(&resident_panel,resident_panel_words);
    ach_pf_lights(&physical_panel,resident_panel_words);
    if(resident_audio_output_under || resident_audio_pcm_under)
      ach_pf_audio_status(resident_audio_output_under,resident_audio_pcm_under,resident_panel_words);
    ach_pf_led(resident_panel_words,ACH_PF_OVERLOAD,resident_audio_output_under!=0);
    ach_pf_led(resident_panel_words,ACH_PF_SIGNAL,resident_audio_pcm_under!=0);
    resident_panel_dirty=1;
  }
}
