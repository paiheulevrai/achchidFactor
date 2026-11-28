#ifndef ACH_PANEL_H
#define ACH_PANEL_H

/* Logical panel only. Driver supplies normalized 0..4095 pot values, debounced
   switches and encoder steps. This does not map the pedal's physical wires. */
enum {
  ACH_VOLUME, ACH_CUTOFF, ACH_RESONANCE, ACH_AMOUNT, ACH_DECAY,
  ACH_FAMILY, ACH_ACCENT, ACH_PARAM1, ACH_PARAM2, ACH_SHAPER,
  ACH_MODEL, ACH_PANEL_PARAMETERS
};
enum { ACH_PANEL_TEXT=7 };
typedef void (*AchPanelChanged)(void*,int parameter,int value);
typedef struct {
  /* models[1] retains original Braids IDs: CSAW=0, SAW_SQUARE=2,
     SINE_TRIANGLE=3, SAW_SWARM=14. Callbacks and CC21 use these IDs too. */
  int values[10], models[2], family;
  int last_pot[10], pickup[10];
  int parameter, boot, previous_tick;
  unsigned long elapsed;
  AchPanelChanged changed;
  void* context;
} AchPanel;

void ach_panel_init(AchPanel*, AchPanelChanged, void*);
void ach_panel_pot(AchPanel*,int pot,int normalized);
void ach_panel_encoder(AchPanel*,int steps);
void ach_panel_cc(AchPanel*,int cc,int value);
void ach_panel_tick(AchPanel*,int milliseconds);
void ach_panel_screen(const AchPanel*,char output[ACH_PANEL_TEXT+1]);
const char* ach_panel_model_name(int family,int model);
const char* ach_panel_parameter_name(const AchPanel*,int parameter);
double ach_panel_parameter_value(const AchPanel*,int parameter);

#endif
