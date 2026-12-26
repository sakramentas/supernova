/* SPDX-License-Identifier: MIT
 *
 * Functions that clang's Windows target expects from Microsoft's C runtime: divisions, conversions
 * between 64-bit integers and floats, and the check of large stack frames. Their names and
 * registers are given. On the unit they are missing or pass floats in another way, so the program
 * must not import them; ihu-check.py of the OpenIHU SDK looks for that.
 *
 * From rt64.c of AYastrebov's sensus-apps (MIT), extended.
 */
typedef unsigned long long u64;
typedef long long s64;

/* ---- division of 64 bits ---- */

/* Used by the assembly below, so not static */
u64 shim_udivmod(u64 dividend, u64 divisor, u64 *remainder) {
  u64 quotient = 0;
  u64 rest = 0;
  for (int bit = 63; bit >= 0; bit--) {
    rest = (rest << 1) | ((dividend >> bit) & 1);
    if (rest >= divisor) {
      rest -= divisor;
      quotient |= 1ull << bit;
    }
  }
  *remainder = rest;
  return quotient;
}

static u64 magnitude(s64 value) {
  return value < 0 ? 0 - (u64)value : (u64)value;
}

u64 shim_sdivmod(s64 dividend, s64 divisor, s64 *remainder) {
  u64 rest;
  u64 quotient = shim_udivmod(magnitude(dividend), magnitude(divisor), &rest);
  *remainder = (s64)(dividend < 0 ? 0 - rest : rest);
  return (dividend < 0) != (divisor < 0) ? 0 - quotient : quotient;
}

/* In: r0:r1 divisor, r2:r3 dividend. Out: r0:r1 quotient, r2:r3 remainder. */
#define DIVISION_64(name, function)                                                                \
  __attribute__((naked)) void name(void) {                                                         \
    __asm__("push {r4, lr}\n"                                                                      \
            "sub sp, #16\n"                                                                        \
            "mov r12, r0\n" /* swap divisor and dividend */                                        \
            "mov r4, r1\n"                                                                         \
            "mov r0, r2\n"                                                                         \
            "mov r1, r3\n"                                                                         \
            "mov r2, r12\n"                                                                        \
            "mov r3, r4\n"                                                                         \
            "add r12, sp, #8\n" /* the fifth word: where the remainder goes */                     \
            "str r12, [sp]\n"                                                                      \
            "bl " function "\n"                                                                    \
            "ldrd r2, r3, [sp, #8]\n"                                                              \
            "add sp, #16\n"                                                                        \
            "pop {r4, pc}\n");                                                                     \
  }

DIVISION_64(__rt_udiv64, "shim_udivmod")
DIVISION_64(__rt_sdiv64, "shim_sdivmod")

/* ---- division of 32 bits: the Cortex-A9 that we build for has no instruction for it ---- */

/* Quotient in the lower half, remainder in the upper half: in registers that is r0 and r1. */
u64 shim_udiv32(unsigned dividend, unsigned divisor) {
  unsigned quotient = 0;
  if (!divisor) {
    __builtin_trap();
  }
  if (dividend >= divisor) {
    int shift = __builtin_clz(divisor) - __builtin_clz(dividend);
    divisor <<= shift;
    while (shift >= 0) {
      if (dividend >= divisor) {
        dividend -= divisor;
        quotient |= 1u << shift;
      }
      divisor >>= 1;
      shift--;
    }
  }
  return (u64)dividend << 32 | quotient;
}

u64 shim_sdiv32(int dividend, int divisor) {
  u64 result = shim_udiv32(dividend < 0 ? 0 - (unsigned)dividend : (unsigned)dividend,
                           divisor < 0 ? 0 - (unsigned)divisor : (unsigned)divisor);
  unsigned quotient = (unsigned)result;
  unsigned remainder = (unsigned)(result >> 32);
  if ((dividend < 0) != (divisor < 0)) {
    quotient = 0 - quotient;
  }
  if (dividend < 0) {
    remainder = 0 - remainder;
  }
  return (u64)remainder << 32 | quotient;
}

/* In: r0 divisor, r1 dividend. Out: r0 quotient, r1 remainder. */
#define DIVISION_32(name, function)                                                                \
  __attribute__((naked)) void name(void) {                                                         \
    __asm__("mov r12, r0\n"                                                                        \
            "mov r0, r1\n"                                                                         \
            "mov r1, r12\n"                                                                        \
            "b.w " function "\n");                                                                 \
  }

DIVISION_32(__rt_udiv, "shim_udiv32")
DIVISION_32(__rt_sdiv, "shim_sdiv32")

/* ---- conversions. Floats are in floating point registers, as clang's Windows target wants ---- */

static const double TWO_TO_32 = 4294967296.0;

double __u64tod(u64 x) {
  return (double)(unsigned)(x >> 32) * TWO_TO_32 + (double)(unsigned)x;
}

double __i64tod(s64 x) {
  return x < 0 ? -__u64tod(magnitude(x)) : __u64tod((u64)x);
}

float __u64tos(u64 x) {
  if (x >> 53) {
    /* Too long for a double. The lowest 12 bits become one that says "there was something", so
     * that the number is not rounded twice. */
    unsigned lowest = (unsigned)x & 0xFFF;
    x = (x & ~0xFFFull) | (lowest ? 0x800 : 0);
  }
  return (float)__u64tod(x);
}

float __i64tos(s64 x) {
  return x < 0 ? -__u64tos(magnitude(x)) : __u64tos((u64)x);
}

u64 __dtou64(double d) {
  if (!(d > 0)) { /* also for NaN */
    return 0;
  }
  unsigned high = (unsigned)(d / TWO_TO_32);
  unsigned low = (unsigned)(d - (double)high * TWO_TO_32);
  return (u64)high << 32 | low;
}

s64 __dtoi64(double d) {
  return d < 0 ? (s64)(0 - __dtou64(-d)) : (s64)__dtou64(d);
}

u64 __stou64(float f) {
  return __dtou64(f);
}

s64 __stoi64(float f) {
  return __dtoi64(f);
}

/* ---- large stack frames ---- */

/* The stack grows page by page and only in order, so a function that needs much of it calls this
 * first, and it touches each page on the way down.
 * In: r4 the number of words wanted. Out: r4 the number of bytes. All other registers stay. */
__attribute__((naked)) void __chkstk(void) {
  __asm__("push {r0, r1}\n"
          "lsl r4, r4, #2\n"
          "mov r0, sp\n"
          "sub r1, r0, r4\n"
          "1: sub r0, r0, #4096\n"
          "cmp r0, r1\n"
          "blo 2f\n"
          "ldr r12, [r0]\n"
          "b 1b\n"
          "2: ldr r12, [r1]\n"
          "pop {r0, r1}\n"
          "bx lr\n");
}
