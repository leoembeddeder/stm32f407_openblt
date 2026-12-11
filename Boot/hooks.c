#include "boot.h"
#include "led.h"
#include "main.h"

#if (BOOT_CPU_USER_PROGRAM_START_HOOK > 0)
blt_bool CpuUserProgramStartHook(void)
{
    LedBlinkExit();
    return BLT_TRUE;
}
#endif

#if (BOOT_COM_MBRTU_ENABLE > 0)
void MbRtuDriverOutputControlHook(blt_bool enable)
{
    /* STM32F407ZGT6 RS485 direction pin: PG6 (1 = TX drive, 0 = RX receive) */
    HAL_GPIO_WritePin(RS485_RE_GPIO_Port, RS485_RE_Pin,
                      (enable == BLT_TRUE) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
#endif

#if (BOOT_COP_HOOKS_ENABLE > 0)
void CopInitHook(void)
{
    LedBlinkInit(100U);
}

void CopServiceHook(void)
{
    LedBlinkTask();
}
#endif

#if (BOOT_COM_USB_ENABLE > 0)
void UsbConnectHook(blt_bool connect)
{
    (void)connect;
}

void UsbEnterLowPowerModeHook(void)
{
}

void UsbLeaveLowPowerModeHook(void)
{
}
#endif
