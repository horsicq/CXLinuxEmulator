/* Exercise Thumb-2 branch encodings directly now that the emulator relies
 * on the decoder for the full immediate, even across MOVW/MOVT prefixes. */
#include <cdisasm/cdisasm_arm.h>
#include <stdio.h>

static int check(unsigned first, unsigned second, unsigned name, uint64_t target)
{
    const uint8_t bytes[] = {(uint8_t)first, (uint8_t)(first >> 8), (uint8_t)second, (uint8_t)(second >> 8)};
    cdisasm_arm_decode_flags flags = CDISASM_ARM_DECODE_FLAGS_NONE_INITIALIZER;
    cdisasm_arm_instruction ins;
    uint32_t size = cdisasm_arm_decode(CDISASM_ARM_CPU_CORTEX_A9, CDISASM_ARM_MODE_T32,
                                       bytes, sizeof(bytes), 0x2000002, &flags, &ins);
    if (name == 0 ? size == 0 : (size == 4 && ins.name_id == name &&
        (!target || (ins.branch_target == target && ins.operand_count == 1 && ins.operand[0].imm == target)))) {
        return 1;
    }
    fprintf(stderr, "Unexpected Thumb decode at %04x %04x (size %u, expected name %u)\n", first, second, (unsigned)size, name);
    return 0;
}

int main(void)
{
    /* With J1 = J2 = 1, the signed high part is simply S:imm10.
     * BLX uses the aligned PC and reserves bit zero. */
    for (unsigned first = 0xf000; first <= 0xf7ff; ++first) {
        int high = first < 0xf400 ? (int)first - 0xf000 : (int)first - 0xf800;
        uint64_t base = (uint64_t)(0x2000004 + high * 4096);
        if (!check(first, 0xbfff, CDISASM_ARM_NAME_B, base + 4096) ||
            !check(first, 0xf800, CDISASM_ARM_NAME_BL, base + 2) ||
            !check(first, 0xeffe, CDISASM_ARM_NAME_BLX, base + 4092) ||
            !check(first, 0xefff, 0, 0)) {
            return 1;
        }
    }
    return !(check(0xf6c2, 0xdaeb, CDISASM_ARM_NAME_BL, 0x16c25dc) &&
             check(0xf2c1, 0xe0cc, CDISASM_ARM_NAME_BLX, 0x26c119c) &&
             check(0xf6f2, 0xcfc7, 0, 0) &&
             check(0xf240, 0x0000, CDISASM_ARM_NAME_MOVW, 0) &&
             check(0xf2c0, 0x0000, CDISASM_ARM_NAME_MOVT, 0));
}
