#ifndef ACH_BRAIDS_MULTIPLY_H
#define ACH_BRAIDS_MULTIPLY_H
/* Full unsigned16 x unsigned16 product. Used as a long value, never as an
   inline long-to-int shifted expression: use canonical products.h for those. */
#ifdef ACH_HOST
static __inline__ unsigned long ach_umul16(unsigned int a,unsigned int b) {
  return (unsigned long)a*(unsigned long)b;
}
#else
static unsigned long ach_umul16(unsigned int a,unsigned int b) {
  long result;
  __asm("mpy %1,%2,%0\n\tasr %0" : "=D" (result) : "S" (a), "R" (b));
  return (unsigned long)result;
}
#endif
#endif
