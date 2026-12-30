/* Copyright (c) 2026 hors<horsicq@gmail.com> */
#include <fenv.h>
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#define CHECK(test) do { if (!(test)) { printf("Failed %d: %s\n", __LINE__, #test); return 1; } } while (0)
int main(void)
{
    volatile double one = 1, two = 2, three = 3, zero = 0, max = DBL_MAX, min = DBL_MIN;
    volatile double r, neg, root, value = 2.75;
    volatile float fone = 1, fthree = 3, f;
    volatile int i;
    const int modes[] = { FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO };
    for (unsigned j = 0; j < 4; ++j) {
        CHECK(!fesetround(modes[j]));
        CHECK(fegetround() == modes[j]);
        r = one / three;
        neg = -one / three;
        f = fone / fthree;
        root = sqrt(two);
        CHECK(r == (j == 1 ? 0x1.5555555555556p-2 : 0x1.5555555555555p-2));
        CHECK(neg == (j == 2 ? -0x1.5555555555556p-2 : -0x1.5555555555555p-2));
        CHECK(f == (j < 2 ? 0x1.555556p-2f : 0x1.555554p-2f));
        CHECK(root == (j < 2 ? 0x1.6a09e667f3bcdp+0 : 0x1.6a09e667f3bccp+0));
        CHECK(!feclearexcept(FE_ALL_EXCEPT));
        i = (int)value;
        CHECK(i == 2);
        CHECK(fetestexcept(FE_ALL_EXCEPT) == FE_INEXACT);
#if defined(__aarch64__) || defined(__arm__)
        /* Exercise cached scalar arithmetic with halfway results. */
        volatile double half = 0x1p-53, below = 0x1p-54, factor = 0x1.0000000000001p0;
        volatile float fhalf = 0x1p-24f, fbelow = 0x1p-25f, ffactor = 0x1.000002p0f;
        CHECK(!feclearexcept(FE_ALL_EXCEPT));
        r = one + half;
        CHECK(r == (j == 1 ? 0x1.0000000000001p0 : 1));
        r = one - below;
        CHECK(r == (j < 2 ? 1 : 0x1.fffffffffffffp-1));
        r = factor * 1.5;
        CHECK(r == (j < 2 ? 0x1.8000000000002p0 : 0x1.8000000000001p0));
        f = fone + fhalf;
        CHECK(f == (j == 1 ? 0x1.000002p0f : 1));
        f = fone - fbelow;
        CHECK(f == (j < 2 ? 1 : 0x1.fffffep-1f));
        f = ffactor * 1.5f;
        CHECK(f == (j < 2 ? 0x1.800004p0f : 0x1.800002p0f));
        CHECK(fetestexcept(FE_ALL_EXCEPT) == FE_INEXACT);
#endif
#if defined(__arm__)
        /* A fused operation would retain the small error of the product. */
        double acc = -1;
        float facc = -1;
        CHECK(!feclearexcept(FE_ALL_EXCEPT));
        __asm__ volatile ("vmla.f64 %P0, %P1, %P2" : "+w"(acc) : "w"(0x1.0000002p0), "w"(0x1.ffffffcp-1));
        __asm__ volatile ("vmla.f32 %0, %1, %2" : "+t"(facc) : "t"(0x1.0008p0f), "t"(0x1.fffp-1f));
        CHECK(acc == (j < 2 ? 0 : -0x1p-53) && facc == (j < 2 ? 0 : -0x1p-24f));
        CHECK(fetestexcept(FE_ALL_EXCEPT) == FE_INEXACT);
        CHECK(!feclearexcept(FE_ALL_EXCEPT));
        int rounded;
        __asm__ volatile ("vcvtr.s32.f64 s0, %P1; vmov %0, s0" : "=r"(rounded) : "w"(value) : "s0");
        CHECK(rounded == (j < 2 ? 3 : 2) && fetestexcept(FE_ALL_EXCEPT) == FE_INEXACT);
#elif defined(__powerpc__)
        union { double x; uint64_t bits; } rounded;
        CHECK(!feclearexcept(FE_ALL_EXCEPT));
        __asm__ volatile ("fctiw %0,%1" : "=f"(rounded.x) : "f"(value));
        CHECK((int)rounded.bits == (j < 2 ? 3 : 2) && fetestexcept(FE_ALL_EXCEPT) == FE_INEXACT);
        CHECK(!feclearexcept(FE_ALL_EXCEPT));
        __asm__ volatile ("fctiwz %0,%1" : "=f"(rounded.x) : "f"(INFINITY));
        CHECK((int)rounded.bits == INT32_MAX && fetestexcept(FE_ALL_EXCEPT) == FE_INVALID);
#elif defined(__mips__)
        int rounded;
        CHECK(!feclearexcept(FE_ALL_EXCEPT));
        __asm__ volatile ("cvt.w.d $f0,%1; mfc1 %0,$f0" : "=r"(rounded) : "f"(value) : "$f0");
        CHECK(rounded == (j < 2 ? 3 : 2) && fetestexcept(FE_ALL_EXCEPT) == FE_INEXACT);
        CHECK(!feclearexcept(FE_ALL_EXCEPT));
        __asm__ volatile ("round.w.d $f0,%1; mfc1 %0,$f0" : "=r"(rounded) : "f"(value) : "$f0");
        CHECK(rounded == 3 && fetestexcept(FE_ALL_EXCEPT) == FE_INEXACT);
#endif
    }
    CHECK(!fesetround(FE_TONEAREST));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(!fetestexcept(FE_ALL_EXCEPT));
    r = one / zero;
    CHECK(fetestexcept(FE_ALL_EXCEPT) == FE_DIVBYZERO);
    r = zero / zero;
    CHECK(fetestexcept(FE_ALL_EXCEPT) == (FE_DIVBYZERO | FE_INVALID));
    CHECK(!feclearexcept(FE_DIVBYZERO));
    CHECK(fetestexcept(FE_ALL_EXCEPT) == FE_INVALID);
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    r = max * two;
    CHECK(fetestexcept(FE_ALL_EXCEPT) == (FE_OVERFLOW | FE_INEXACT));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    r = min * min;
    CHECK(fetestexcept(FE_ALL_EXCEPT) == (FE_UNDERFLOW | FE_INEXACT));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    r = one + two;
    CHECK(!fetestexcept(FE_ALL_EXCEPT));
#if defined(__powerpc__)
    /* Partial field writes leave the accrued exception state intact. */
    r = zero / zero;
    __asm__ volatile ("mtfsfi 7,2");
    CHECK(fegetround() == FE_UPWARD);
    __asm__ volatile ("mtfsb0 30");
    CHECK(fegetround() == FE_TONEAREST);
    __asm__ volatile ("mtfsb1 31");
    CHECK(fegetround() == FE_TOWARDZERO && fetestexcept(FE_ALL_EXCEPT) == FE_INVALID);
    union { double x; uint64_t bits; } fpscr;
    __asm__ volatile ("mffs %0" : "=f"(fpscr.x));
    CHECK((fpscr.bits & 0x00200000u) != 0); /* VXZDZ */
#elif defined(__mips__)
    /* The eight FCC bits straddle FS. Updating them must preserve flags. */
    unsigned fcsr;
    __asm__ volatile ("ctc1 %1,$31; cfc1 %0,$31" : "=r"(fcsr) : "r"(0xa080000du));
    CHECK((fcsr & 0xfe80007fu) == 0xa080000du);
#elif defined(__aarch64__)
    volatile union { double x; uint64_t bits; } nan = {.bits = UINT64_C(0x7ff8000000000042)};
    nan.x = nan.x + one;
    CHECK(nan.bits == UINT64_C(0x7ff8000000000042) && !fetestexcept(FE_ALL_EXCEPT));
    value = INFINITY;
    r = value - value;
    CHECK(isnan(r) && fetestexcept(FE_ALL_EXCEPT) == FE_INVALID);
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    /* Fixed rounding ignores FPCR. FRINTI and FRINTX use FPCR and
     * only the latter signals an inexact result. */
    CHECK(!fesetround(FE_UPWARD));
    value = 2.5;
    double rounded;
    __asm__ volatile ("frintn %d0, %d1" : "=w"(rounded) : "w"(value));
    CHECK(rounded == 2 && !fetestexcept(FE_ALL_EXCEPT));
    __asm__ volatile ("frinti %d0, %d1" : "=w"(rounded) : "w"(value));
    CHECK(rounded == 3 && !fetestexcept(FE_ALL_EXCEPT));
    __asm__ volatile ("frintx %d0, %d1" : "=w"(rounded) : "w"(value));
    CHECK(rounded == 3 && fetestexcept(FE_ALL_EXCEPT) == FE_INEXACT);
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    typedef double pair __attribute__((vector_size(16)));
    volatile pair x = {1, 1}, y = {3, 0}, z;
    z = x / y;
    CHECK(z[0] == 0x1.5555555555556p-2 && fetestexcept(FE_ALL_EXCEPT) == (FE_INEXACT | FE_DIVBYZERO));
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    value = NAN;
    __asm__ volatile ("fcmp %d0, %d1" : : "w"(value), "w"(one) : "cc");
    CHECK(!fetestexcept(FE_ALL_EXCEPT));
    __asm__ volatile ("fcmpe %d0, %d1" : : "w"(value), "w"(one) : "cc");
    CHECK(fetestexcept(FE_ALL_EXCEPT) == FE_INVALID);
#elif defined(__arm__)
    value = NAN;
    __asm__ volatile ("vcmp.f64 %P0, %P1" : : "w"(value), "w"(one) : "cc");
    CHECK(!fetestexcept(FE_ALL_EXCEPT));
    __asm__ volatile ("vcmpe.f64 %P0, %P1" : : "w"(value), "w"(one) : "cc");
    CHECK(fetestexcept(FE_ALL_EXCEPT) == FE_INVALID);
#endif
    puts("ok");
    return 0;
}
