#include "boot.h"
#include "led.h"
#include "main.h"

static blt_int16u led_blink_interval = 0U;
static blt_int32u next_toggle_time   = 0U;

void LedBlinkInit(blt_int16u interval)
{
    led_blink_interval = interval;
    HAL_GPIO_WritePin(LED0_STAT_GPIO_Port, LED0_STAT_Pin, GPIO_PIN_SET);
    next_toggle_time = TimerGet() + led_blink_interval;
}

void LedBlinkTask(void)
{
    if (led_blink_interval == 0U)
    {
        return;
    }

    blt_int32u now = TimerGet();
    if ((blt_int32s)(now - next_toggle_time) >= 0)
    {
        next_toggle_time = now + led_blink_interval;
        HAL_GPIO_TogglePin(LED0_STAT_GPIO_Port, LED0_STAT_Pin);
    }
}

void LedBlinkExit(void)
{
    HAL_GPIO_WritePin(LED0_STAT_GPIO_Port, LED0_STAT_Pin, GPIO_PIN_SET);
}
