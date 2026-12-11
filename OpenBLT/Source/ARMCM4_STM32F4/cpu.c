#include "boot.h"
#include "stm32f4xx.h"

#define CPU_USER_PROGRAM_STARTADDR_PTR    ((blt_addr)(NvmGetUserProgBaseAddress() + 0x00000004U))
#define CPU_USER_PROGRAM_VECTABLE_OFFSET  ((blt_int32u)NvmGetUserProgBaseAddress())

#if (BOOT_CPU_USER_PROGRAM_START_HOOK > 0)
extern blt_bool CpuUserProgramStartHook(void);
#endif

void CpuInit(void)
{
    CpuIrqDisable();
}

void CpuStartUserProgram(void)
{
    void (*pProgResetHandler)(void);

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

    HAL_DeInit();
    TimerReset();
    SCB->VTOR = CPU_USER_PROGRAM_VECTABLE_OFFSET & (blt_int32u)0x1FFFFF80U;
    __DSB();
    __ISB();

    __set_MSP(*((uint32_t *)CPU_USER_PROGRAM_VECTABLE_OFFSET));
    pProgResetHandler = (void (*)(void))(*((blt_addr *)CPU_USER_PROGRAM_STARTADDR_PTR));
    CpuIrqEnable();
    pProgResetHandler();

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
