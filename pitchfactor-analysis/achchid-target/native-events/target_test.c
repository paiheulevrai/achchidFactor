#include "events.h"
#include "scenario.h"
volatile int event_ready,event_ack,event_done,event_index,event_measuring;
AchNativeEvents event_state;
AchNativePatch event_patch;
int main(void) {
  int i;
  ach_events_init(&event_state);ach_events_patch_clear(&event_patch);
  for(i=0;i<EVENT_COUNT;++i) {
    event_index=i;event_measuring=1;
    event_run(&event_state,&event_patch,event_case(i));
    event_measuring=0;++event_ready;
    while(event_ack!=event_ready){}
  }
  event_done=0x5a;return 0;
}
