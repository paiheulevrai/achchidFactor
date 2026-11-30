#ifndef ACH_PITCHFACTOR_PANEL_H
#define ACH_PITCHFACTOR_PANEL_H

#include "panel.h"
#include "midi_mono.h"

enum { ACH_PF_POTS=10, ACH_PF_ROWS=8, ACH_PF_WIDTH=28, ACH_PF_HEIGHT=5 };
enum { ACH_PF_BUTTON_SCANS=20, ACH_PF_ENCODER_EDGES=4 };
enum {
  ACH_PF_TAP,ACH_PF_OVERLOAD,ACH_PF_SIGNAL,
  ACH_PF_LEFT_GREEN,ACH_PF_LEFT_RED,ACH_PF_MIDDLE_GREEN,ACH_PF_MIDDLE_RED,
  ACH_PF_RIGHT_GREEN,ACH_PF_RIGHT_RED,ACH_PF_FX1=13,ACH_PF_LEDS=23
};

/* Contacts 0/1 are the two held test notes; contact 2 is panic.
   The caller owns note arbitration (AchMidi), not this decoder. */
typedef void (*AchPfContact)(void*,int contact,int pressed);
typedef struct {
  AchPanel* panel;
  AchPfContact contact;
  void* context;
  int candidate,stable,count,encoder_stable,encoder_delta;
} AchPfPanel;

void ach_pf_init(AchPfPanel*,AchPanel*,AchPfContact,void*);
void ach_pf_contacts(AchPfPanel*,unsigned int received);
void ach_pf_midi_contact(void* midi,int contact,int pressed);
void ach_pf_pots(AchPfPanel*,const unsigned int adc[30]);
/* Physical order: six top pots L->R, then four bottom pots L->R. */
int ach_pf_parameter(int physical_pot);
int ach_pf_adc_slot(int physical_pot);
/* Internal driver coordinates/LED IDs must be within the enums above. */
void ach_pf_pixel(unsigned int words[16],int x,int y,int lit);
void ach_pf_words_init(unsigned int words[16]);
void ach_pf_led(unsigned int words[16],int led,int lit);
void ach_pf_lights(const AchPfPanel*,unsigned int words[16]);
void ach_pf_screen(const AchPanel*,unsigned int words[16]);
void ach_pf_audio_status(unsigned int output,unsigned int pcm,unsigned int words[16]);

#endif
