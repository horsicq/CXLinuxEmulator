/* Copyright (c) 2026 hors<horsicq@gmail.com> */
#include <fenv.h>
#include <stdio.h>
#include <xxemul/xxemul.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); goto fail; } } while (0)

static int test_mode(xxemul_mode mode)
{
    /* fdiv.d f3,f1,f2,dyn; fdiv.d f3,f1,f2,rdn; fmadd.d f3,f1,f2,f4,dyn; fcvt.wu.d x3,f1,rdn */
    static const uint8_t code[] = {0xd3, 0xf1, 0x20, 0x1a, 0xd3, 0xa1, 0x20, 0x1a, 0xc3, 0xf1, 0x20, 0x22, 0xd3, 0xa1, 0x10, 0xc2};
    xxemul_config config = {XXEMUL_ARCH_RISCV, mode, 0x1000, 0x1000, code, sizeof(code), 0x1000};
    xxemul_status status;
    xxemul *cpu = xxemul_create(&config, &status);
    xxemul_riscv_state r;
    CHECK(cpu && status == XXEMUL_STATUS_OK);
    CHECK(xxemul_get_riscv_state(cpu, &r) == XXEMUL_STATUS_OK);
    r.f[1] = UINT64_C(0x3ff0000000000000); /* 1 */
    r.f[2] = UINT64_C(0x4008000000000000); /* 3 */
    for (unsigned frm = 0; frm <= 7; ++frm) {
        r.pc = config.entry_address;
        r.fcsr = (frm << 5) | 8u; /* A previous divide by zero. */
        CHECK(xxemul_set_riscv_state(cpu, &r) == XXEMUL_STATUS_OK);
        status = xxemul_step(cpu, NULL);
        CHECK(xxemul_get_riscv_state(cpu, &r) == XXEMUL_STATUS_OK);
        if (frm > 4) {
            CHECK(status == XXEMUL_STATUS_UNSUPPORTED_INSTRUCTION);
            CHECK(r.pc == config.entry_address && r.fcsr == ((frm << 5) | 8u));
            continue;
        }
        CHECK(status == XXEMUL_STATUS_OK && r.fcsr == ((frm << 5) | 9u));
        CHECK(r.f[3] == UINT64_C(0x3fd5555555555555) + (frm == 3));
        CHECK(xxemul_step(cpu, NULL) == XXEMUL_STATUS_OK);
        CHECK(xxemul_get_riscv_state(cpu, &r) == XXEMUL_STATUS_OK);
        CHECK(r.f[3] == UINT64_C(0x3fd5555555555555)); /* Static rounding wins. */
    }
    r.pc = config.entry_address + 8;
    r.fcsr = 4u << 5; /* Ties to maximum magnitude. */
    r.f[2] = r.f[1];
    r.f[4] = UINT64_C(0x3ca0000000000000); /* 2^-53 */
    CHECK(xxemul_set_riscv_state(cpu, &r) == XXEMUL_STATUS_OK);
    CHECK(xxemul_step(cpu, NULL) == XXEMUL_STATUS_OK);
    CHECK(xxemul_get_riscv_state(cpu, &r) == XXEMUL_STATUS_OK);
    CHECK(r.f[3] == r.f[1] + 1 && r.fcsr == 129u);
    r.fcsr = 0;
    r.f[1] = UINT64_C(0xbfe8000000000000); /* -0.75 rounds to -1, invalid for unsigned. */
    CHECK(xxemul_set_riscv_state(cpu, &r) == XXEMUL_STATUS_OK);
    CHECK(xxemul_step(cpu, NULL) == XXEMUL_STATUS_OK);
    CHECK(xxemul_get_riscv_state(cpu, &r) == XXEMUL_STATUS_OK);
    CHECK(r.x[3] == 0 && r.fcsr == 16u);
    xxemul_destroy(cpu);
    return 1;
fail:
    if (cpu) xxemul_destroy(cpu);
    return 0;
}

int main(void)
{
    fenv_t saved;
    if (feholdexcept(&saved) || fesetround(FE_DOWNWARD) || feraiseexcept(FE_INVALID)) return 1;
    const int ok = test_mode(XXEMUL_MODE_RISCV32) && test_mode(XXEMUL_MODE_RISCV64) &&
                   fegetround() == FE_DOWNWARD && fetestexcept(FE_ALL_EXCEPT) == FE_INVALID;
    (void)fesetenv(&saved);
    return !ok;
}
