/* Compile for Linux with musl and run in CXLinuxEmulator. */
#include <stdio.h>
#include <sys/auxv.h>

#if defined(__i386__) || defined(__x86_64__)
#include <cpuid.h>
#include <fenv.h>

#pragma STDC FENV_ACCESS ON

static int check_sse(void)
{
    /* The volatile operands force both divisions to run after fesetround. */
    volatile double one = 1.0, three = 3.0;
    if (fesetround(FE_UPWARD) || feclearexcept(FE_ALL_EXCEPT)) return 0;
    volatile double up = one / three;
    int inexact = fetestexcept(FE_INEXACT);
    if (fesetround(FE_DOWNWARD)) return 0;
    volatile double down = one / three;
    if (fesetround(FE_TONEAREST)) return 0;
    printf("up=%a down=%a inexact=%d\n", up, down, !!inexact);
    return up > down && inexact;
}
#endif

int main(void)
{
    unsigned long hwcap = getauxval(AT_HWCAP);
    unsigned long entry[2], from_proc = 0;
    FILE *auxv = fopen("/proc/self/auxv", "rb");
    if (!auxv) return 1;
    while (fread(entry, sizeof entry, 1, auxv) == 1 && entry[0] != AT_NULL)
        if (entry[0] == AT_HWCAP) from_proc = entry[1];
    fclose(auxv);
    printf("AT_HWCAP=%lx /proc/self/auxv=%lx\n", hwcap, from_proc);
    if (hwcap != from_proc) return 2;

#if defined(__i386__) || defined(__x86_64__)
    unsigned eax, ebx, ecx, edx;
    __cpuid(1, eax, ebx, ecx, edx);
    printf("CPUID.1:EDX=%x\n", edx);
    return !(check_sse() && hwcap == edx && (edx & bit_SSE));
#elif defined(__arm__)
    return hwcap != (HWCAP_HALF | HWCAP_THUMB | HWCAP_FAST_MULT | HWCAP_VFP | HWCAP_EDSP |
                     HWCAP_VFPv3 | HWCAP_VFPv3D16 | HWCAP_TLS | HWCAP_IDIVA | HWCAP_IDIVT);
#elif defined(__aarch64__)
    return hwcap != (HWCAP_FP | HWCAP_ASIMD);
#endif
}
