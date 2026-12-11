#include "main.h"
#include "gpio.h"
#include "prog_boot.h"

#define PROG_FLASH_VECTOR_BASE (0x08010000U)

static void ProgSystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState       = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM       = 8;
    RCC_OscInitStruct.PLL.PLLN       = 192;
    RCC_OscInitStruct.PLL.PLLP       = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLQ       = 4;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }

    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                       RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
    {
        Error_Handler();
    }
}

void Error_Handler(void)
{
    __disable_irq();
    while (1)
    {
    }
}

int main(void)
{
    SCB->VTOR = PROG_FLASH_VECTOR_BASE;
    __DSB();
    __ISB();
    __enable_irq();

    HAL_Init();
    ProgSystemClock_Config();
    MX_GPIO_Init();
    ProgBootComInit();

    uint32_t last_toggle = HAL_GetTick();
    while (1)
    {
        ProgBootComCheckActivationRequest();

        if ((HAL_GetTick() - last_toggle) >= 500U)
        {
            last_toggle = HAL_GetTick();
            /* Blink LED1 (PE4) at 1 Hz to distinguish running Prog from Bootloader LED0 (PE3). */
            HAL_GPIO_TogglePin(LED1_CAN1_GPIO_Port, LED1_CAN1_Pin);
        }
    }
}
