#include "platform.h"
#include "stm32f4xx.h"
#include <string.h>

static volatile uint32_t milliseconds;
enum { RX_SIZE = 128 };
static volatile uint8_t rx_buffer[RX_SIZE];
static volatile unsigned rx_head, rx_tail;
static volatile uint8_t rx_lost;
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
    uart.USART_BaudRate = 115200;
    uart.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(USART1, &uart);
    NVIC_SetPriority(USART1_IRQn, 8);
    NVIC_EnableIRQ(USART1_IRQn);
    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    USART_Cmd(USART1, ENABLE);
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_DMA2, ENABLE);
    DMA2_Stream7->PAR = (uint32_t)&USART1->DR;
    DMA2_Stream7->M0AR = (uint32_t)wave_tx;
    DMA2_Stream7->CR = (4u << 25) | DMA_SxCR_MINC | DMA_SxCR_DIR_0;
    USART1->CR3 |= USART_CR3_DMAT;
    SysTick_Config(SystemCoreClock / 1000u);
}

void USART1_IRQHandler(void)
{
    uint32_t status = USART1->SR;
    uint8_t byte = (uint8_t)USART1->DR;
    unsigned next = (rx_head + 1u) % RX_SIZE;
    if ((status & (USART_SR_ORE | USART_SR_FE | USART_SR_NE | USART_SR_PE)) || next == rx_tail) {
        rx_lost = 1;
    } else if (status & USART_SR_RXNE) {
        rx_buffer[rx_head] = byte;
        rx_head = next;
    }
}

int platform_read_char(void)
{
    if (rx_lost) {
        NVIC_DisableIRQ(USART1_IRQn);
        rx_tail = rx_head;
        rx_lost = 0;
        NVIC_EnableIRQ(USART1_IRQn);
        return PLATFORM_RX_LOST;
    }
    if (rx_tail == rx_head) { return PLATFORM_RX_EMPTY; }
    int byte = rx_buffer[rx_tail];
    rx_tail = (rx_tail + 1u) % RX_SIZE;
    return byte;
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
