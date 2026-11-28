#ifndef ACH_PANEL_EVENTS_H
#define ACH_PANEL_EVENTS_H
#include "panel.h"
#include "events.h"
typedef struct {
  int decay;
} AchPanelEvents;
void ach_panel_events_init(AchPanelEvents*);
void ach_panel_events_parameter(AchPanelEvents*,AchNativeEvents*,AchNativePatch*,const AchPanel*,int);
void ach_panel_events_note(const AchPanelEvents*,AchNativePatch*,int accent,int slide);
#endif
