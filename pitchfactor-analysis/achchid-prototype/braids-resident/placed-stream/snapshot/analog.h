/* Analog Braids macro models, Emilie Gillet, MIT (LICENSE.mutable). */
#ifndef ACH_BRAIDS_ANALOG_H
#define ACH_BRAIDS_ANALOG_H
#include "csaw.h"
typedef struct {AchAnalog osc[2];int previous_color;} AchAnalogMacro;
/* Initialize a fresh instance for one selected macro model. */
void ach_analog_macro_init(AchAnalogMacro *s);
void ach_sawsquare_render(AchAnalogMacro *s,int pitch,int timbre,int color,
                         const int *sync,int *output,int count);
void ach_sinetriangle_render(AchAnalogMacro *s,int pitch,int timbre,int color,
                            const int *sync,int *output,int count);
#endif
