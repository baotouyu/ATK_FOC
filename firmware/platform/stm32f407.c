#include "platform.h"
#include "stm32f4xx.h"
#include <string.h>

static volatile uint32_t milliseconds;
enum { RX_SIZE = 256 };
static volatile uint8_t rx_buffer[RX_SIZE];
static volatile uint32_t rx_wraps;
static uint32_t rx_tail;
static char wave_tx[325];

void SysTick_Handler(void)
{
    ++milliseconds;
}

void platform_init(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef uart;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOB | RCC_AHB1Periph_GPIOE, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);

    /* JP7 连接 PB6/TX、PB7/RX 到 CH340C。 */
    GPIO_PinAFConfig(GPIOB, GPIO_PinSource6, GPIO_AF_USART1);
    GPIO_PinAFConfig(GPIOB, GPIO_PinSource7, GPIO_AF_USART1);
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_6 | GPIO_Pin_7;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_Speed = GPIO_Speed_25MHz;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(GPIOB, &gpio);

    /* ATK-DMF407 V1.2 原理图第 2、5 页。PE2/PE3/PE4 按下接地。 */
    gpio.GPIO_Pin = GPIO_Pin_2 | GPIO_Pin_3 | GPIO_Pin_4;
    gpio.GPIO_Mode = GPIO_Mode_IN;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(GPIOE, &gpio);

    USART_StructInit(&uart);
    uart.USART_BaudRate = 1000000; /* PCLK2 = 42 MHz，BRR = 42。 */
    uart.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(USART1, &uart);
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_DMA2, ENABLE);
    /* RX 同样使用 DMA：控制中断期间，连续入站的 UART 字节直接进入环形缓冲。 */
    DMA2_Stream2->PAR = (uint32_t)&USART1->DR;
    DMA2_Stream2->M0AR = (uint32_t)rx_buffer;
    DMA2_Stream2->NDTR = RX_SIZE;
    DMA2_Stream2->CR = (4u << 25) | DMA_SxCR_MINC | DMA_SxCR_CIRC | DMA_SxCR_TCIE | DMA_SxCR_EN;
    NVIC_SetPriority(DMA2_Stream2_IRQn, 8);
    NVIC_EnableIRQ(DMA2_Stream2_IRQn);
    DMA2_Stream7->PAR = (uint32_t)&USART1->DR;
    DMA2_Stream7->M0AR = (uint32_t)wave_tx;
    DMA2_Stream7->CR = (4u << 25) | DMA_SxCR_MINC | DMA_SxCR_DIR_0;
    USART1->CR3 |= USART_CR3_DMAT | USART_CR3_DMAR;
    USART_Cmd(USART1, ENABLE);
    SysTick_Config(SystemCoreClock / 1000u);
}

void DMA2_Stream2_IRQHandler(void)
{
    if (DMA2->LISR & DMA_LISR_TCIF2) {
        DMA2->LIFCR = DMA_LIFCR_CTCIF2;
        ++rx_wraps;
    }
}

int platform_read_char(void)
{
    uint32_t wraps, remaining;
    do {
        wraps = rx_wraps;
        remaining = DMA2_Stream2->NDTR;
    } while (wraps != rx_wraps || !remaining || (DMA2->LISR & DMA_LISR_TCIF2));
    uint32_t head = wraps * RX_SIZE + RX_SIZE - remaining;
    if (USART1->SR & (USART_SR_ORE | USART_SR_FE | USART_SR_NE | USART_SR_PE)) {
        (void)USART1->DR;
        rx_tail = head;
        return PLATFORM_RX_LOST;
    }
    if (head - rx_tail > RX_SIZE) {
        rx_tail = head;
        return PLATFORM_RX_LOST;
    }
    if (rx_tail == head) { return PLATFORM_RX_EMPTY; }
    return rx_buffer[rx_tail++ % RX_SIZE];
}

void platform_log_write(const char *text)
{
    while (DMA2_Stream7->CR & DMA_SxCR_EN) {}
    while (*text != '\0') {
        while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET) {
            /* 等待发送寄存器空闲。 */
        }
        USART_SendData(USART1, (uint8_t)*text++);
    }
}

bool platform_wave_write(const char *data, unsigned length)
{
    /* 轮询输出的末尾换行可能仍在 DR，待 TC 再切换到 DMA。 */
    if ((DMA2_Stream7->CR & DMA_SxCR_EN) || !(USART1->SR & USART_SR_TC) ||
        length == 0 || length > sizeof wave_tx) {
        return false;
    }
    memcpy(wave_tx, data, length);
    DMA2->HIFCR = DMA_HIFCR_CTCIF7 | DMA_HIFCR_CHTIF7 | DMA_HIFCR_CTEIF7 |
                  DMA_HIFCR_CDMEIF7 | DMA_HIFCR_CFEIF7;
    DMA2_Stream7->NDTR = length;
    __DMB();
    DMA2_Stream7->CR |= DMA_SxCR_EN;
    return true;
}

uint32_t platform_millis(void)
{
    return milliseconds;
}

uint8_t platform_keys_down(void)
{
    return (uint8_t)((~GPIOE->IDR >> 2) & 7u);
}

void platform_idle(void)
{
    __WFI();
}
