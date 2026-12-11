#include "boot.h"
#include "stm32f4xx.h"

/* 100 kHz (10 us per tick) shared with Modbus RTU T3.5 timing */
#define TIMER_COUNTER_FREQ_HZ  (100000UL)
#define TIMER_COUNTS_PER_MS    (TIMER_COUNTER_FREQ_HZ / 1000UL)

static TIM_HandleTypeDef timerTimHandle;
static blt_int32u millisecond_counter = 0U;
static blt_int16u free_running_counter_last = 0U;
static blt_bool   timer_initialized = BLT_FALSE;

void TimerInit(void)
{
    uint32_t pclk2_freq = HAL_RCC_GetPCLK2Freq();
    uint32_t tim_mul = ((RCC->CFGR & RCC_CFGR_PPRE2) == RCC_CFGR_PPRE2_DIV1) ? 1U : 2U;
    uint32_t tim_clk = pclk2_freq * tim_mul;

    __HAL_RCC_TIM1_CLK_ENABLE();

    timerTimHandle.Instance               = TIM1;
    timerTimHandle.Init.Prescaler         = (uint32_t)((tim_clk / TIMER_COUNTER_FREQ_HZ) - 1U);
    timerTimHandle.Init.CounterMode       = TIM_COUNTERMODE_UP;
    timerTimHandle.Init.Period            = 0xFFFFU;
    timerTimHandle.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    timerTimHandle.Init.RepetitionCounter = 0U;
    timerTimHandle.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    (void)HAL_TIM_Base_Init(&timerTimHandle);
    TIM1->EGR = TIM_EGR_UG;
    (void)HAL_TIM_Base_Start(&timerTimHandle);

    millisecond_counter = 0U;
    free_running_counter_last = (blt_int16u)__HAL_TIM_GET_COUNTER(&timerTimHandle);
    timer_initialized = BLT_TRUE;
}

void TimerReset(void)
{
    timer_initialized = BLT_FALSE;
    (void)HAL_TIM_Base_Stop(&timerTimHandle);
    (void)HAL_TIM_Base_DeInit(&timerTimHandle);
    __HAL_RCC_TIM1_FORCE_RESET();
    __HAL_RCC_TIM1_RELEASE_RESET();
    __HAL_RCC_TIM1_CLK_DISABLE();

    SysTick->CTRL = 0U;
    SysTick->LOAD = 0U;
    SysTick->VAL  = 0U;
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;
}

void TimerUpdate(void)
{
    blt_int16u now_cnt;
    blt_int16u delta;

    if (timer_initialized == BLT_FALSE)
    {
        return;
    }

    now_cnt = (blt_int16u)__HAL_TIM_GET_COUNTER(&timerTimHandle);
    delta   = (blt_int16u)(now_cnt - free_running_counter_last);

    if (delta >= (blt_int16u)TIMER_COUNTS_PER_MS)
    {
        blt_int16u ms_counts = (blt_int16u)(delta / (blt_int16u)TIMER_COUNTS_PER_MS);
        millisecond_counter += ms_counts;
        free_running_counter_last = (blt_int16u)(free_running_counter_last +
                                    (blt_int16u)(ms_counts * (blt_int16u)TIMER_COUNTS_PER_MS));
    }
}

blt_int32u TimerGet(void)
{
    TimerUpdate();
    return millisecond_counter;
}

uint32_t HAL_GetTick(void)
{
    return (timer_initialized == BLT_TRUE) ? TimerGet() : uwTick;
}
