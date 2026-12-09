#ifndef ATK_SELECTED_H
#define ATK_SELECTED_H
#include "live_pll.h"

/* 与命令行诊断的静态状态独立。每次启动、采样间断时重新初始化。 */
void selected_reset(void);
void selected_step(LivePllState *state, const ObserverSample *samples, int direction);
#if ATK_OBSERVER_ID == 5
void hfi_reset(void);
void hfi_inject(uint32_t seq, float rpm, float bus, float duty[3]);
bool hfi_estimate(const ObserverSample *samples, uint32_t seq, float field_angle,
                  float field_rpm, ObserverLive *stats, LivePllState *estimate);
#endif
#endif
