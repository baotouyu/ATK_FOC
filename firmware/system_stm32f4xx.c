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
    /* 按 CMSIS 的 Cortex-M4F 启动约定启用 CP10、CP11。 */
    SCB->CPACR |= (0xFu << 20);
    __DSB();
    __ISB();
    RCC_DeInit();
    /* 3.3 V F407，电压等级 1，HSI / 16 × 336 / 2 = 168 MHz。 */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_PWR, ENABLE);
    PWR->CR |= 1u << 14; /* F407 的 VOS 是单个 bit 14。 */
    FLASH_SetLatency(FLASH_Latency_5);
    FLASH_InstructionCacheCmd(ENABLE);
    FLASH_DataCacheCmd(ENABLE);
    FLASH_PrefetchBufferCmd(ENABLE);
    RCC_PCLK1Config(RCC_HCLK_Div4);
    RCC_PCLK2Config(RCC_HCLK_Div4);
    RCC_PLLConfig(RCC_PLLSource_HSI, 16, 336, 2, 7);
    RCC_PLLCmd(ENABLE);
    uint32_t timeout = 1000000u;
    while (RCC_GetFlagStatus(RCC_FLAG_PLLRDY) == RESET && timeout > 0u) {
        --timeout;
    }
    if (timeout > 0u && (PWR->CSR & PWR_CSR_VOSRDY) &&
        (FLASH->ACR & FLASH_ACR_LATENCY) == FLASH_Latency_5) {
        RCC_SYSCLKConfig(RCC_SYSCLKSource_PLLCLK);
        while (RCC_GetSYSCLKSource() != 0x08u) { }
    }
    NVIC_SetVectorTable(NVIC_VectTab_FLASH, 0);
    SystemCoreClockUpdate();
}
