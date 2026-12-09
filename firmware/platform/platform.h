#ifndef ATK_FOC_PLATFORM_H
#define ATK_FOC_PLATFORM_H

#include <stdint.h>
#include <stdbool.h>

/* 上电后在前台调用一次，初始化日志和毫秒时基。 */
void platform_init(void);

/* 发送以空字符结尾的文本。此接口允许阻塞，仅供前台使用。 */
void platform_log_write(const char *text);

/* 前台启动整帧 DMA。忙时丢弃新波形，命令回执等待在途帧结束。 */
bool platform_wave_write(const char *data, unsigned length);

/* 非阻塞串口接收。负值分别表示暂无数据和接收丢帧。 */
enum { PLATFORM_RX_EMPTY = -1, PLATFORM_RX_LOST = -2 };
int platform_read_char(void);

/* 单调毫秒计数，按 uint32_t 自然回绕。 */
uint32_t platform_millis(void);

/* 位 0、1、2 分别表示 KEY0、KEY1、KEY2，按下时置位。 */
uint8_t platform_keys_down(void);

/* 等待下一次中断，返回后由应用重新检查时间。 */
void platform_idle(void);

#endif
