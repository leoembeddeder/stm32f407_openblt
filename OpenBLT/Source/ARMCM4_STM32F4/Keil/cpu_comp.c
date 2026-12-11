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
