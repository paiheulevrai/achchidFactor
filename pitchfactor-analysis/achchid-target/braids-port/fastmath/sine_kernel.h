#ifndef ACH_SINE_KERNEL_H
#define ACH_SINE_KERNEL_H
/* DSP C ABI. Tables have 257 signed16 values stored as native int24 words. */
int ach_sine_fold_sample(unsigned long *phase,unsigned long half_increment,
                         int gain,const int *sine,const int *fold);
int ach_tri_fold_sample(unsigned long *phase,unsigned long half_increment,
                        int gain,const int *fold);
#endif
