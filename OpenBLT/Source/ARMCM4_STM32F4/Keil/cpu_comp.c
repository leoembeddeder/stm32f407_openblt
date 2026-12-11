#include "boot.h"
#include "stm32f4xx.h"

void CpuIrqDisable(void)
{
    __disable_irq();
}

void CpuIrqEnable(void)
{
    __enable_irq();
}

#if defined(__CC_ARM)
__asm void CpuJumpToUserProgram(blt_int32u msp, blt_int32u reset_handler)
{
    MSR MSP, R0
    DSB
    ISB
    CPSIE I
    BX R1
}
#else
__attribute__((naked)) void CpuJumpToUserProgram(blt_int32u msp __attribute__((unused)),
                                                 blt_int32u reset_handler __attribute__((unused)))
{
    __ASM volatile (
        "msr msp, r0 \n\t"
        "dsb         \n\t"
        "isb         \n\t"
        "cpsie i     \n\t"
        "bx r1       \n\t"
    );
}
#endif
