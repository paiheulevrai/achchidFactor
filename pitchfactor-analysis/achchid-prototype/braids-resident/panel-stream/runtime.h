#include "panel_events.h"
#include "pitchfactor_panel.h"
static void panel_runtime_init(void);
static void panel_runtime_cc(int cc,int value);
static void panel_runtime_note(int accent,int slide);
static void panel_runtime_service(void);
static int panel_runtime_family(void);
