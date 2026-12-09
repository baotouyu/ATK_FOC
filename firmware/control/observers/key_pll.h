#ifndef ATK_KEY_PLL_H
#define ATK_KEY_PLL_H

#include "observer_bench.h"

void key_pll_reset(bool enabled);
bool key_pll_enabled(void);
void key_pll_collect(const MotorSample *sample, uint32_t count, uint16_t remaining);
void key_pll_process(void);
/* 返回负值请求关断，0 使用 I-F，1 使用输出的电流矢量角。 */
int key_pll_angle(uint32_t sequence, float *angle);
ObserverLive key_pll_status(void);

#endif
