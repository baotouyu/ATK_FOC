#include <stdint.h>

#define REG32(address) (*(volatile uint32_t *)(address))

#define RCC_AHB1ENR     REG32(0x40023830u)
#define RCC_APB2ENR     REG32(0x40023844u)
#define GPIOB_MODER     REG32(0x40020400u)
#define GPIOB_AFRL      REG32(0x40020420u)
#define USART1_SR       REG32(0x40011000u)
#define USART1_DR       REG32(0x40011004u)
#define USART1_BRR      REG32(0x40011008u)
#define USART1_CR1      REG32(0x4001100Cu)
#define SYSTICK_CTRL    REG32(0xE000E010u)
#define SYSTICK_LOAD    REG32(0xE000E014u)
#define SYSTICK_VAL     REG32(0xE000E018u)

#define HSI_HZ          16000000u
#define BAUD_RATE       115200u
#define TX_EMPTY        (1u << 7)
#define COUNTFLAG       (1u << 16)

static void uart_init(void)
{
    RCC_AHB1ENR |= 1u << 1;   /* GPIOB clock */
    (void)RCC_AHB1ENR;
    RCC_APB2ENR |= 1u << 4;   /* USART1 clock */
    (void)RCC_APB2ENR;

    /* PB6 = AF7 USART1_TX, routed through JP7 pins 1 and 2. */
    GPIOB_AFRL = (GPIOB_AFRL & ~(0xFu << 24)) | (7u << 24);
    GPIOB_MODER = (GPIOB_MODER & ~(3u << 12)) | (2u << 12);

    /* After reset APB2 runs at HSI. Oversampling by 16, 8N1. */
    USART1_BRR = (HSI_HZ + BAUD_RATE / 2u) / BAUD_RATE;
    USART1_CR1 = (1u << 13) | (1u << 3);  /* UE, TE */
}

static void uart_write(const char *text)
{
    while (*text != '\0') {
        while ((USART1_SR & TX_EMPTY) == 0u) {
            /* Wait for space in the transmit data register. */
        }
        USART1_DR = (uint8_t)*text++;
    }
}

int main(void)
{
    uart_init();
    SYSTICK_LOAD = HSI_HZ - 1u;
    SYSTICK_VAL = 0u;
    SYSTICK_CTRL = (1u << 2) | 1u;  /* Core clock, polling mode. */

    for (;;) {
        uart_write("Hello, world!\r\n");
        while ((SYSTICK_CTRL & COUNTFLAG) == 0u) {
            /* One second at the reset clock frequency. */
        }
    }
}
