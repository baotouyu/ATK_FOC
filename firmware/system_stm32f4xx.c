#include "stm32f4xx.h"

uint32_t SystemCoreClock = HSI_VALUE;

void SystemCoreClockUpdate(void)
{
    RCC_ClocksTypeDef clocks;

    RCC_GetClocksFreq(&clocks);
    SystemCoreClock = clocks.HCLK_Frequency;
}

/* Called by the STM32F40_41xxx startup file before main(). */
void SystemInit(void)
{
    RCC_DeInit();
    NVIC_SetVectorTable(NVIC_VectTab_FLASH, 0);
    SystemCoreClockUpdate();
}
