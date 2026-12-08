#ifndef ATK_IF_CONTROL_H
#define ATK_IF_CONTROL_H

#include "platform/motor.h"

/* 前台显式启动，转速为带符号的旋转磁场同步机械转速。用 motor_disable() 关断。 */
bool if_control_start(float field_rpm, const MotorLimits *limits);
bool if_control_jog(float field_rpm, const MotorLimits *limits, uint32_t duration_ms);
bool if_control_measure(float field_rpm, const MotorLimits *limits, uint32_t duration_ms);

#endif
