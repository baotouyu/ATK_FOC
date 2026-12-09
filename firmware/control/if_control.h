#ifndef ATK_IF_CONTROL_H
#define ATK_IF_CONTROL_H

#include "platform/motor.h"

typedef struct {
    uint32_t sequence, time_us;
    uint16_t remaining;
    uint8_t stage, measured_mask;
    float field_rpm, angle_rad, bus_v, current_a[3], id_ref, id, iq;
} IfTraceRow;

/* 前台仅在停机后读取，下一次接受的点动或计时请求将覆盖数据。 */
unsigned if_control_trace(const IfTraceRow **rows, float *requested_rpm);

/* 前台显式启动，转速为带符号的旋转磁场同步机械转速。用 motor_disable() 关断。 */
bool if_control_start(float field_rpm, const MotorLimits *limits);
bool if_control_key_start(float rpm, const MotorLimits *limits, uint32_t duration_ms);
/* 从启动时开始计时，更新磁场给定不会延长运行时间。 */
bool if_control_start_for(float field_rpm, const MotorLimits *limits, uint32_t duration_ms);
/* 运行中只更新磁场给定，速度斜坡和电流环状态继续推进。 */
bool if_control_set_field_rpm(float field_rpm);
bool if_control_jog(float field_rpm, const MotorLimits *limits, uint32_t duration_ms);
bool if_control_capture_jog(float field_rpm, const MotorLimits *limits, uint32_t duration_ms, MotorCommit observe);
bool if_control_measure(float field_rpm, const MotorLimits *limits, uint32_t duration_ms);

#endif
