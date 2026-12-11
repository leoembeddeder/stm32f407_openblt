#include "boot.h"
#include "stm32f4xx.h"

#define CPU_USER_PROGRAM_STARTADDR_PTR    ((blt_addr)(NvmGetUserProgBaseAddress() + 0x00000004U))
#define CPU_USER_PROGRAM_VECTABLE_OFFSET  ((blt_int32u)NvmGetUserProgBaseAddress())

#if (BOOT_CPU_USER_PROGRAM_START_HOOK > 0)
extern blt_bool CpuUserProgramStartHook(void);
#endif
extern void CpuJumpToUserProgram(blt_int32u msp, blt_int32u reset_handler);

void CpuInit(void)
{
    CpuIrqDisable();
}

void CpuStartUserProgram(void)
{
    blt_int32u vec_base;
    blt_int32u prog_sp;
    blt_int32u prog_reset;

    if (NvmVerifyChecksum() == BLT_FALSE)
    {
#if (BOOT_COM_DEFERRED_INIT_ENABLE > 0) && (BOOT_COM_ENABLE > 0)
        ComDeferredInit();
#endif
#if (BOOT_EVENTS_ENABLE > 0)
        EventsProcess(EVENT_ID_ON_SUPPRESS, BLT_NULL);
#endif
        return;
    }

#if (BOOT_CPU_USER_PROGRAM_START_HOOK > 0)
    if (CpuUserProgramStartHook() == BLT_FALSE)
    {
#if (BOOT_COM_DEFERRED_INIT_ENABLE > 0) && (BOOT_COM_ENABLE > 0)
        ComDeferredInit();
#endif
#if (BOOT_EVENTS_ENABLE > 0)
        EventsProcess(EVENT_ID_ON_SUPPRESS, BLT_NULL);
#endif
        return;
    }
#endif

#if (BOOT_COM_ENABLE > 0)
    ComFree();
#endif

#if (BOOT_EVENTS_ENABLE > 0)
    EventsProcess(EVENT_ID_ON_EXIT, BLT_NULL);
#endif

    /* Return SYSCLK to 16 MHz HSI while TIM1 still provides HAL_GetTick() timeouts. */
    (void)HAL_RCC_DeInit();
    /* Stop TIM1 and SysTick after HAL_RCC_DeInit() (which re-initializes SysTick). */
    TimerReset();
    /* Hardware-reset peripherals and invoke HAL_MspDeInit(). */
    (void)HAL_DeInit();

    /* Restore default 0 wait-state flash latency at 16 MHz HSI and flush ART caches. */
    __HAL_FLASH_SET_LATENCY(FLASH_LATENCY_0);
    if (READ_BIT(FLASH->ACR, FLASH_ACR_ICEN) != 0U)
    {
        __HAL_FLASH_INSTRUCTION_CACHE_DISABLE();
        __HAL_FLASH_INSTRUCTION_CACHE_RESET();
        __HAL_FLASH_INSTRUCTION_CACHE_ENABLE();
    }
    if (READ_BIT(FLASH->ACR, FLASH_ACR_DCEN) != 0U)
    {
        __HAL_FLASH_DATA_CACHE_DISABLE();
        __HAL_FLASH_DATA_CACHE_RESET();
        __HAL_FLASH_DATA_CACHE_ENABLE();
    }

    for (uint32_t i = 0U; i < 8U; i++)
    {
        NVIC->ICER[i] = 0xFFFFFFFFU;
        NVIC->ICPR[i] = 0xFFFFFFFFU;
    }

    vec_base = CPU_USER_PROGRAM_VECTABLE_OFFSET;
    SCB->VTOR = vec_base & (blt_int32u)0x1FFFFF80U;
    __DSB();
    __ISB();

    prog_sp = *((const volatile blt_int32u *)vec_base);
    prog_reset = *((const volatile blt_int32u *)(vec_base + 4U));
    CpuJumpToUserProgram(prog_sp, prog_reset);

#if (BOOT_COM_DEFERRED_INIT_ENABLE > 0) && (BOOT_COM_ENABLE > 0)
    ComDeferredInit();
#endif
}

void CpuMemCopy(blt_addr dest, blt_addr src, blt_int16u len)
{
    blt_int8u *from = (blt_int8u *)src;
    blt_int8u *to   = (blt_int8u *)dest;

    while (len-- > 0U)
    {
        *to++ = *from++;
        CopService();
    }
}

void CpuMemSet(blt_addr dest, blt_int8u value, blt_int16u len)
{
    blt_int8u *to = (blt_int8u *)dest;

    while (len-- > 0U)
    {
        *to++ = value;
        CopService();
    }
}
