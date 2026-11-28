#ifndef ACH_BRAIDS_PRODUCTS_H
#define ACH_BRAIDS_PRODUCTS_H
/* Full signed16/u16 products, shifted once with floor rounding. Canonical
   integer24 output in A1/B1, low accumulator cleared for old GCC's normalizer. */
#ifdef ACH_HOST
static __inline__ long ach_product_asr(long v,int shift) {
  return v>=0 ? v>>shift : -1L-((-1L-v)>>shift);
}
#define ACH_PRODUCT(name,shift,left) \
static __inline__ int name(int a,int b) {return (int)ach_product_asr((long)a*(long)b,shift);}
#else
#define ACH_PRODUCT(name,shift,left) \
static __inline__ int name(int a,int b) {int result; \
  __asm("mpy %1,%2,%0\n\tasl #" #left ",%0,%0\n\tmove #0,%h0" \
    : "=D" (result) : "S" (a), "R" (b));return result;}
#endif
ACH_PRODUCT(ach_product_q3,3,20)
ACH_PRODUCT(ach_product_q8,8,15)
ACH_PRODUCT(ach_product_q15,15,8)
ACH_PRODUCT(ach_product_q16,16,7)
#undef ACH_PRODUCT
static __inline__ int ach_product_increment(unsigned int difference,int fraction) {
#ifdef ACH_HOST
  return (int)(((unsigned long)difference*(unsigned long)fraction)>>4);
#else
  int result;
  /* difference can exceed signed24 slightly near the highest LUT octave. */
  __asm("mpysu %1,%2,%0\n\tasl #19,%0,%0\n\tmove #0,%h0"
    : "=D" (result) : "R" (fraction), "S" (difference));
  return result;
#endif
}
static __inline__ int ach_product_square_q18(unsigned int a) {
#ifdef ACH_HOST
  return (int)(((unsigned long)a*(unsigned long)a)>>18);
#else
  int result;
  __asm("mpy %1,%1,%0\n\tasl #5,%0,%0\n\tmove #0,%h0" : "=D" (result) : "R" (a));
  return result;
#endif
}
static __inline__ int ach_product_mix(int a,int b,int balance) {
#ifdef ACH_HOST
  return (int)ach_product_asr((long)a*(65535L-balance)+(long)b*balance,16);
#else
  int result,complement=65535-balance;
  __asm("mpy %1,%2,%0\n\tmac %3,%4,%0\n\tasl #7,%0,%0\n\tmove #0,%h0"
    : "=D" (result) : "S" (a), "R" (complement), "S" (b), "R" (balance));
  return result;
#endif
}
/* ARM signed32 multiplication wraps BEFORE >>15. Both inputs fit signed24;
   callers with a wider state must use their original long fallback. */
static __inline__ int ach_product_wrap_q15(int a,int b) {
#ifdef ACH_HOST
  unsigned long bits=((unsigned long)a*(unsigned long)b)&0xffffffffUL;
  long signed_value=bits&0x80000000UL ? -(long)(0xffffffffUL-bits)-1L : (long)bits;
  return (int)ach_product_asr(signed_value,15);
#else
  int result;
  __asm("mpy %1,%2,%0\n\tasl #8,%0,%0\n\tand #$1ffff,%0\n\teor #$10000,%0\n\tnop\n\tmove %e0,%0\n\tadd #-$10000,%0\n\tmove #0,%h0"
    : "=D" (result) : "S" (a), "R" (b));
  return result;
#endif
}
#endif
