#ifndef ACH_SAWSQUARE_NEXT_H
#define ACH_SAWSQUARE_NEXT_H
#include "../analog.h"
void ach_sawsquare_next_init(AchAnalogMacro *s);
void ach_sawsquare_next_render(AchAnalogMacro *s,int pitch,int timbre,int color,
                              const int *sync,int *output,int count);
#endif
