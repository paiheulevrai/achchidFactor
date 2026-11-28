#include "reference.h"
int main() {
  EventOracle oracle;AchNativeEvents state;AchNativePatch patch{};ach_events_init(&state);
  for(int i=0;i<EVENT_COUNT;++i){event_run(&state,&patch,event_case(i));if(!oracle.check(i,patch))return 1;}
  assert(oracle.resetChecks==3);
  std::printf("PASS host events=%d maxPatch=%u maxBendError=%lld Q47 units; explicit sticky reset cases=%u\n",EVENT_COUNT,oracle.maxPatch,(long long)oracle.maxBendError,oracle.resetChecks);
}
