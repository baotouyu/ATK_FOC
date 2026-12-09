#include "motor.h"
#include "platform.h"
#include "stm32f4xx.h"
#include <math.h>
#include <stddef.h>

/* PM1：84 MHz / (2 × 2100) = 20 kHz。计数上行至峰值前 1 µs 触发采样。 */
enum { PERIOD = 2100, TRIGGER = PERIOD - 84, SETTLE = 252, DEAD_TIME = 84,
       SAMPLE_CCR_MAX = TRIGGER - SETTLE, MIN_SHIFTED_CCR = DEAD_TIME / 2 + 1,
       ZERO_FRAMES = 256, ADC_MAX = 4095 };
static const float volts_per_count = 3.3f / ADC_MAX;
static const uint16_t pwm_pins = GPIO_Pin_13 | GPIO_Pin_14 | GPIO_Pin_15;
static volatile MotorState state;
static uint32_t enabled_at_ms, run_duration_ms;
static volatile uint32_t faults;
static uint32_t start_blockers;
static volatile bool have_sample;
static volatile MotorSample latest;
static MotorLimits limits;
static MotorStep controller;
static MotorCommit after_commit;
static bool (*volatile off_watch)(const MotorSample *);

void motor_watch_off_samples(bool (*watch)(const MotorSample *))
{
    off_watch = watch;
}
static uint16_t hot_adc;
static uint16_t zero_count;
static uint32_t zero_sum[3];
static float zero[3];
static uint8_t window_mask = 7u;
static uint8_t speed_divider;
static volatile bool frame_ready;
static bool initialized;
static volatile MotorTiming timing;
static volatile MotorFrameTiming frame;

static uint32_t lock_irqs(void)
{
    uint32_t previous = __get_PRIMASK();
    __disable_irq();
    return previous;
}

static void neutral(void)
{
    TIM_SetCompare1(TIM1, PERIOD / 2);
    TIM_SetCompare2(TIM1, PERIOD / 2);
    TIM_SetCompare3(TIM1, PERIOD / 2);
    window_mask = 7u;
}

static void outputs_off(void)
{
    GPIO_ResetBits(GPIOF, GPIO_Pin_10);
    TIM_CtrlPWMOutputs(TIM1, DISABLE);
    neutral();
    state = MOTOR_OFF;
    frame_ready = false;
}

static void trip(uint32_t cause)
{
    uint32_t key = lock_irqs();
    outputs_off();
    faults |= cause;
    __set_PRIMASK(key);
}

static void timing_trip(MotorTimingReason reason, uint32_t cnt, uint32_t cr1, uint32_t sr, uint32_t cycles)
{
    uint32_t key = lock_irqs();
    if (!faults && timing.first.reason == TIMING_OK) {
        timing.first.reason = reason;
        timing.first.state = state;
        timing.first.ready = frame_ready;
        timing.first.cnt = cnt;
        timing.first.down = (cr1 & TIM_CR1_DIR) != 0;
        timing.first.uif = (sr & TIM_SR_UIF) != 0;
        timing.first.cycles = cycles;
        timing.first.moe = (TIM1->BDTR & TIM_BDTR_MOE) != 0;
        timing.first.gate = (GPIOF->ODR & GPIO_Pin_10) != 0;
        timing.first.frame = frame;
    }
    trip(MOTOR_FAULT_TIMING);
    __set_PRIMASK(key);
}

void motor_read_timing(MotorTiming *result)
{
    /* 前台可被整个 ISR 抢占；若复制期间采样、首次故障或谷值更新则重读。
     * 串口 STATUS 拷贝大结构时，ADC / BKIN 仍可按原优先级进入。 */
    uint32_t seq;
    MotorState before;
    bool valley;
    do {
        seq=latest.sequence; before=state; valley=timing.valley_seen;
        __DMB();
        *result=timing;
        __DMB();
    } while (seq!=latest.sequence || before!=state || valley!=timing.valley_seen);
}

static void configure_gpio(GPIO_TypeDef *port, uint16_t pins, GPIOMode_TypeDef mode,
                           GPIOPuPd_TypeDef pull)
{
    GPIO_InitTypeDef gpio;
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = pins;
    gpio.GPIO_Mode = mode;
    gpio.GPIO_PuPd = pull;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(port, &gpio);
}

static void init_pins(void)
{
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA | RCC_AHB1Periph_GPIOB |
                           RCC_AHB1Periph_GPIOF, ENABLE);
    GPIO_ResetBits(GPIOF, GPIO_Pin_10);
    configure_gpio(GPIOF, GPIO_Pin_10, GPIO_Mode_OUT, GPIO_PuPd_DOWN);
    configure_gpio(GPIOA, GPIO_Pin_0 | GPIO_Pin_3 | GPIO_Pin_6, GPIO_Mode_AN, GPIO_PuPd_NOPULL);
    configure_gpio(GPIOB, GPIO_Pin_0 | GPIO_Pin_1, GPIO_Mode_AN, GPIO_PuPd_NOPULL);
    configure_gpio(GPIOF, GPIO_Pin_7 | GPIO_Pin_8 | GPIO_Pin_9, GPIO_Mode_AN, GPIO_PuPd_NOPULL);
    for (uint8_t phase = 0; phase < 3; ++phase) {
        GPIO_PinAFConfig(GPIOA, GPIO_PinSource8 + phase, GPIO_AF_TIM1);
        GPIO_PinAFConfig(GPIOB, GPIO_PinSource13 + phase, GPIO_AF_TIM1);
    }
    GPIO_PinAFConfig(GPIOB, GPIO_PinSource12, GPIO_AF_TIM1);
    configure_gpio(GPIOB, GPIO_Pin_12, GPIO_Mode_AF, GPIO_PuPd_UP);
    configure_gpio(GPIOA, GPIO_Pin_8 | GPIO_Pin_9 | GPIO_Pin_10, GPIO_Mode_AF, GPIO_PuPd_DOWN);
    configure_gpio(GPIOB, pwm_pins, GPIO_Mode_AF, GPIO_PuPd_DOWN);
}

static void init_timer(void)
{
    TIM_TimeBaseInitTypeDef timer;
    TIM_OCInitTypeDef oc;
    TIM_BDTRInitTypeDef bridge;
    TIM_TimeBaseStructInit(&timer);
    timer.TIM_Period = PERIOD;
    timer.TIM_CounterMode = TIM_CounterMode_CenterAligned3;
    /* 两个端点均产生更新，无需依赖奇数重复计数器的启动相位。
     * ADC 回调只在峰值之后写预装载值，所以下一个谷值统一装载。 */
    timer.TIM_RepetitionCounter = 0;
    TIM_TimeBaseInit(TIM1, &timer);
    TIM_OCStructInit(&oc);
    oc.TIM_OCMode = TIM_OCMode_PWM1;
    oc.TIM_OutputState = TIM_OutputState_Enable;
    oc.TIM_OutputNState = TIM_OutputNState_Enable;
    oc.TIM_Pulse = PERIOD / 2;
    TIM_OC1Init(TIM1, &oc);
    TIM_OC2Init(TIM1, &oc);
    TIM_OC3Init(TIM1, &oc);
    TIM_OC1PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_OC2PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_OC3PreloadConfig(TIM1, TIM_OCPreload_Enable);
    oc.TIM_OCMode = TIM_OCMode_PWM2;
    oc.TIM_Pulse = TRIGGER;
    TIM_OC4Init(TIM1, &oc);
    TIM_SelectOutputTrigger(TIM1, TIM_TRGOSource_OC4Ref);
    TIM_BDTRStructInit(&bridge);
    bridge.TIM_OSSIState = TIM_OSSIState_Enable;
    bridge.TIM_OSSRState = TIM_OSSRState_Enable;
    bridge.TIM_DeadTime = DEAD_TIME;
    bridge.TIM_Break = TIM_Break_Enable;
    bridge.TIM_BreakPolarity = TIM_BreakPolarity_Low;
    bridge.TIM_AutomaticOutput = TIM_AutomaticOutput_Disable;
    TIM_BDTRConfig(TIM1, &bridge);
    TIM_GenerateEvent(TIM1, TIM_EventSource_Update);
    TIM_ClearFlag(TIM1, TIM_FLAG_Update | TIM_FLAG_Break);
    TIM_ITConfig(TIM1, TIM_IT_Update | TIM_IT_Break, ENABLE);
}

static void injected_adc(ADC_TypeDef *adc, const uint8_t *channels, uint8_t count)
{
    ADC_InitTypeDef init;
    ADC_StructInit(&init);
    init.ADC_ScanConvMode = ENABLE;
    ADC_Init(adc, &init);
    ADC_InjectedSequencerLengthConfig(adc, count);
    for (uint8_t i = 0; i < count; ++i) {
        /* ADC1 的末位采样较长，整组在 ADC2 和 ADC3 之后完成。 */
        uint8_t time = (adc == ADC1 && i == count - 1) ? ADC_SampleTime_84Cycles : ADC_SampleTime_15Cycles;
        ADC_InjectedChannelConfig(adc, channels[i], i + 1, time);
    }
    ADC_ExternalTrigInjectedConvConfig(adc, ADC_ExternalTrigInjecConv_T1_TRGO);
    ADC_ExternalTrigInjectedConvEdgeConfig(adc, ADC_ExternalTrigInjecConvEdge_Rising);
    ADC_Cmd(adc, ENABLE);
}

void motor_init(void)
{
    if (initialized) { return; }
    init_pins();
    if (SystemCoreClock != 168000000u) {
        faults |= MOTOR_FAULT_CLOCK;
        return;
    }
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM1 | RCC_APB2Periph_ADC1 |
                           RCC_APB2Periph_ADC2 | RCC_APB2Periph_ADC3, ENABLE);
    init_timer();
    /* APB1 为 42 MHz，TIM2 以 84 MHz 连续计数，脱离调试器或 WFI 时亦可计时。 */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);
    TIM2->ARR = UINT32_MAX;
    TIM2->CR1 = TIM_CR1_CEN;
    ADC_CommonInitTypeDef common;
    ADC_CommonStructInit(&common);
    common.ADC_Prescaler = ADC_Prescaler_Div2;
    ADC_CommonInit(&common);
    static const uint8_t adc1[] = {ADC_Channel_8, ADC_Channel_9, ADC_Channel_0};
    static const uint8_t adc2[] = {ADC_Channel_6};
    static const uint8_t adc3[] = {ADC_Channel_3, ADC_Channel_7, ADC_Channel_6, ADC_Channel_5};
    injected_adc(ADC2, adc2, 1);
    injected_adc(ADC3, adc3, 4);
    injected_adc(ADC1, adc1, 3);
    ADC_ITConfig(ADC1, ADC_IT_JEOC, ENABLE);
    /* 即使控制回调超时，更新中断也能在下一边界关闭输出。BKIN 独立关断 MOE。 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);
    NVIC_SetPriority(ADC_IRQn, 2);
    NVIC_SetPriority(TIM1_UP_TIM10_IRQn, 1);
    NVIC_SetPriority(TIM1_BRK_TIM9_IRQn, 1);
    NVIC_EnableIRQ(ADC_IRQn);
    NVIC_EnableIRQ(TIM1_UP_TIM10_IRQn);
    NVIC_EnableIRQ(TIM1_BRK_TIM9_IRQn);
    initialized = true;
    TIM_Cmd(TIM1, ENABLE);
}

bool motor_temperature_c(uint16_t raw, float *degrees_c)
{
    if (!degrees_c || raw <= 1 || raw >= ADC_MAX - 1) { return false; }
    float resistance = 4700.0f * (ADC_MAX - raw) / raw;
    *degrees_c = 1.0f / (1.0f / 298.15f + logf(resistance / 10000.0f) / 3380.0f) - 273.15f;
    return true;
}

bool motor_read(MotorSample *sample)
{
    if (!sample) { return false; }
    uint32_t seq;
    bool ok;
    do {
        seq=latest.sequence;
        __DMB();
        ok=have_sample;
        *sample=latest;
        __DMB();
    } while (seq!=latest.sequence);
    return ok && (uint32_t)(platform_millis()-sample->captured_ms)<=1u;
}

void motor_read_status(MotorStatus *result)
{
    do {
        result->state = state;
        result->measuring = timing.measuring;
        result->faults = faults;
        result->have_sample = motor_read(&result->sample);
    } while (result->state!=state || result->faults!=faults);
}

uint32_t motor_sample_sequence(void)
{
    return latest.sequence;
}

static void calibrate(const uint16_t raw[3])
{
    for (unsigned i = 0; i < 3; ++i) {
        /* 1.25 V 标称偏置，容许约 ±0.2 V。 */
        if (raw[i] < 1300 || raw[i] > 1800) {
            zero_count = 0;
            return;
        }
    }
    for (unsigned i = 0; i < 3; ++i) {
        if (zero_count == 0) { zero_sum[i] = 0; }
        zero_sum[i] += raw[i];
    }
    if (++zero_count == ZERO_FRAMES) {
        for (unsigned i = 0; i < 3; ++i) { zero[i] = (float)zero_sum[i] / ZERO_FRAMES; }
    }
}

static void read_currents(MotorSample *s)
{
    uint16_t raw[3] = {ADC1->JDR1, ADC2->JDR1, ADC3->JDR1};
    if (zero_count < ZERO_FRAMES) {
        calibrate(raw);
        if (zero_count < ZERO_FRAMES) { return; }
    }
    s->measured_mask = window_mask;
    float sum = 0.0f;
    unsigned missing = 0;
    for (unsigned i = 0; i < 3; ++i) {
        if (window_mask & (1u << i)) {
            if (raw[i] <= 1 || raw[i] >= ADC_MAX - 1) {
                s->measured_mask &= ~(1u << i);
                return;
            }
            /* 低侧分流正压降对应电流由电机流回桥臂。 */
            s->current_a[i] = (zero[i] - raw[i]) * (3.3f / (ADC_MAX * 0.12f));
            sum += s->current_a[i];
        } else { missing = i; }
    }
    if (window_mask != 7u) { s->current_a[missing] = -sum; }
    s->currents_valid = true;
}

static uint32_t sample_fault(const MotorSample *s, const MotorLimits *active, uint16_t max_adc)
{
    if (!s->currents_valid) { return MOTOR_FAULT_SAMPLE; }
    if (s->bus_v < active->bus_min_v || s->bus_v > active->bus_max_v) { return MOTOR_FAULT_BUS; }
    if (s->temperature_adc <= 1 || s->temperature_adc >= max_adc) { return MOTOR_FAULT_TEMPERATURE; }
    for (unsigned i = 0; i < 3; ++i) {
        if (fabsf(s->current_a[i]) >= active->current_max_a) { return MOTOR_FAULT_CURRENT; }
    }
    return 0;
}

static bool begin_run(MotorStep step, const MotorLimits *requested, uint32_t duration_ms,
                      bool measuring, MotorCommit observe)
{
    if (!step || !requested ||
        !(requested->bus_min_v > 0 && requested->bus_max_v > requested->bus_min_v &&
          requested->bus_max_v < 25.0f * 3.3f && requested->current_max_a > 0 &&
          isfinite(requested->current_max_a) && requested->board_max_c > -40 &&
          requested->board_max_c <= 125)) {
        start_blockers = MOTOR_FAULT_COMMAND;
        return false;
    }
    if (!initialized) {
        start_blockers = faults ? faults : MOTOR_FAULT_SAMPLE;
        return false;
    }
    float ntc = 10000.0f * expf(3380.0f * (1.0f / (requested->board_max_c + 273.15f) - 1.0f / 298.15f));
    uint16_t threshold = (uint16_t)(ADC_MAX * 4700.0f / (4700.0f + ntc));
    uint32_t key = lock_irqs();
    MotorSample check = latest;
    start_blockers = faults;
    if (state != MOTOR_OFF) { start_blockers |= MOTOR_FAULT_COMMAND; }
    if (!have_sample || platform_millis() - check.captured_ms > 1u) {
        start_blockers |= MOTOR_FAULT_SAMPLE;
    } else {
        start_blockers |= sample_fault(&check, requested, threshold);
    }
    if (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_12) == Bit_RESET) { start_blockers |= MOTOR_FAULT_BREAK; }
    bool ok = start_blockers == 0u;
    if (ok) {
        limits = *requested;
        controller = step;
        after_commit = observe;
        off_watch = NULL;
        hot_adc = threshold;
        enabled_at_ms = platform_millis();
        run_duration_ms = duration_ms;
        frame_ready = false;
        timing = (MotorTiming){.min_ticks = PERIOD, .measuring = measuring};
        frame = (MotorFrameTiming){0};
        speed_divider = 0;
        state = MOTOR_ARMING;
    }
    __set_PRIMASK(key);
    return ok;
}

bool motor_enable_for(MotorStep step, const MotorLimits *requested, uint32_t duration_ms)
{
    return begin_run(step, requested, duration_ms, false, NULL);
}

bool motor_measure_for(MotorStep step, const MotorLimits *requested, uint32_t duration_ms)
{
    return duration_ms && begin_run(step, requested, duration_ms, true, NULL);
}

bool motor_run_traced_for(MotorStep step, const MotorLimits *requested, uint32_t duration_ms,
                          bool measuring, MotorCommit observe)
{
    return duration_ms && begin_run(step, requested, duration_ms, measuring, observe);
}

bool motor_enable(MotorStep step, const MotorLimits *requested)
{
    return motor_enable_for(step, requested, 0u);
}

bool motor_enable_observed(MotorStep step, const MotorLimits *requested, MotorCommit observe)
{
    return begin_run(step, requested, 0u, false, observe);
}

MotorState motor_state(void) { return state; }
uint32_t motor_start_blockers(void) { return start_blockers; }

void motor_disable(void)
{
    uint32_t key = lock_irqs();
    if (initialized) { outputs_off(); }
    __set_PRIMASK(key);
}

uint32_t motor_faults(void) { return faults; }

bool motor_is_off(void) { return state == MOTOR_OFF; }
bool motor_measuring(void) { return state != MOTOR_OFF && timing.measuring; }

bool motor_clear_fault(void)
{
    uint32_t key = lock_irqs();
    bool ok = initialized && state == MOTOR_OFF && GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_12) == Bit_SET;
    if (ok && limits.current_max_a > 0 && (faults & (MOTOR_FAULT_CURRENT | MOTOR_FAULT_BUS |
                                                      MOTOR_FAULT_SAMPLE | MOTOR_FAULT_TEMPERATURE))) {
        MotorSample check = latest;
        ok = have_sample && platform_millis() - check.captured_ms <= 1u &&
             !sample_fault(&check, &limits, hot_adc);
    }
    if (ok) {
        TIM_ClearITPendingBit(TIM1, TIM_IT_Break);
        TIM_ITConfig(TIM1, TIM_IT_Break, ENABLE);
        faults = 0;
    }
    __set_PRIMASK(key);
    return ok;
}

static void apply_duty(const float duty[3], const MotorSample *sample)
{
    uint16_t ticks[3];
    uint16_t shift = 0;
    uint8_t valid = 0;
    unsigned count = 0;
    for (unsigned i = 0; i < 3; ++i) {
        if (!(duty[i] >= 0.0f && duty[i] <= 1.0f)) { trip(MOTOR_FAULT_COMMAND); return; }
        ticks[i] = (uint16_t)(duty[i] * PERIOD + 0.5f);
        if (ticks[i] <= SAMPLE_CCR_MAX) { valid |= 1u << i; ++count; }
    }
    if (count < 2) {
        uint16_t low = ticks[0], high = ticks[0];
        for (unsigned i = 1; i < 3; ++i) {
            if (ticks[i] < low) { low = ticks[i]; }
            if (ticks[i] > high) { high = ticks[i]; }
        }
        /* 中间值刚好进入窗口所需的最小公共偏移，三组相间计数差均保留。 */
        uint16_t middle = ticks[0] + ticks[1] + ticks[2] - low - high;
        shift = middle - SAMPLE_CCR_MAX;
        /* 中心对齐时完整指令脉宽为 2 × CCR，平移后仍须宽于硬件死区。 */
        if (low < shift + MIN_SHIFTED_CCR) {
            trip(MOTOR_FAULT_SAMPLE);
            timing.window_fault = true;
            timing.window_fault_sequence = sample->sequence;
            for (unsigned i = 0; i < 3; ++i) { timing.window_fault_ccr[i] = ticks[i]; }
            return;
        }
        valid = 0;
        for (unsigned i = 0; i < 3; ++i) {
            ticks[i] -= shift;
            if (ticks[i] <= SAMPLE_CCR_MAX) { valid |= 1u << i; }
        }
    }
    /* 离开零点前完成三个影子寄存器写入，预留 2 µs。 */
    uint32_t key = lock_irqs();
    if (state != MOTOR_RUNNING) {
        __set_PRIMASK(key);
        return;
    }
    uint32_t sr = TIM1->SR;
    uint32_t cnt = TIM1->CNT;
    uint32_t cr1 = TIM1->CR1;
    if (!(cr1 & TIM_CR1_DIR) || (sr & TIM_SR_UIF) || cnt < 168u) {
        timing_trip(TIMING_CCR_DEADLINE, cnt, cr1, sr, TIM2->CNT);
        __set_PRIMASK(key);
        return;
    }
    TIM1->CCR1 = ticks[0];
    TIM1->CCR2 = ticks[1];
    TIM1->CCR3 = ticks[2];
    frame.ccr_cycles = TIM2->CNT;
    uint32_t remaining = TIM1->CNT;
    frame.stage = 3;
    window_mask = valid;
    frame_ready = true;
    ++timing.commits;
    if (shift) {
        ++timing.shifted_frames;
        if (shift > timing.max_shift_ticks) { timing.max_shift_ticks = shift; }
    }
    if (remaining < timing.min_ticks) {
        timing.min_ticks = remaining;
        timing.tightest = frame;
        timing.valley_seen = false;
    }
    __set_PRIMASK(key);
    if (after_commit) { after_commit(sample, timing.commits, (uint16_t)remaining); }
}

void ADC_IRQHandler(void)
{
    uint32_t entry = TIM2->CNT;
    uint32_t cnt = TIM1->CNT;
    uint32_t adc_status = ADC->CSR;
    if (!(adc_status & ADC_CSR_JEOC1) || !(ADC1->CR1 & ADC_CR1_JEOCIE)) { return; }
    if (state != MOTOR_OFF) {
        uint32_t key = lock_irqs();
        frame = (MotorFrameTiming){.sequence = latest.sequence + 1u, .adc_cycles = entry,
                    .adc_cnt = cnt, .adc_status = adc_status, .stage = 1};
        __set_PRIMASK(key);
    }
    const uint32_t others = ADC_CSR_JEOC2 | ADC_CSR_JEOC3;
    bool complete = (adc_status & others) == others;
    ADC1->SR = ~(uint32_t)ADC_SR_JEOC;
    ADC2->SR = ~(uint32_t)ADC_SR_JEOC;
    ADC3->SR = ~(uint32_t)ADC_SR_JEOC;
    MotorSample s = {0};
    s.sequence = latest.sequence + 1u;
    s.captured_ms = platform_millis();
    if (complete) { read_currents(&s); }
    s.bus_v = ADC1->JDR2 * (25.0f * volts_per_count);
    s.temperature_adc = ADC1->JDR3;
    s.phase_ground_v[0] = ADC3->JDR2 * (25.0f * volts_per_count);
    s.phase_ground_v[1] = ADC3->JDR3 * (25.0f * volts_per_count);
    s.phase_ground_v[2] = ADC3->JDR4 * (25.0f * volts_per_count);
    latest = s;
    have_sample = complete;
    if (state == MOTOR_OFF) {
        if (complete && off_watch && !off_watch(&s)) { off_watch = NULL; }
        return;
    }
    uint32_t cause = sample_fault(&s, &limits, hot_adc);
    if (cause) {
        trip(cause);
        if (cause == MOTOR_FAULT_BUS) {
            timing.bus_fault_sequence = s.sequence;
            timing.bus_fault_v = s.bus_v;
            timing.bus_min_v = limits.bus_min_v;
            timing.bus_max_v = limits.bus_max_v;
        } else if (cause == MOTOR_FAULT_CURRENT) {
            timing.current_fault_sample = s;
            timing.current_limit_a = limits.current_max_a;
        }
        return;
    }
    if (frame_ready) {
        timing_trip(TIMING_ADC_READY, TIM1->CNT, TIM1->CR1, TIM1->SR, TIM2->CNT);
        return;
    }
    if (state == MOTOR_RUNNING) {
        float duty[3] = {NAN, NAN, NAN};
        bool slow_tick = ++speed_divider == 5u;
        if (slow_tick) { speed_divider = 0; }
        frame.call_cycles = TIM2->CNT;
        frame.called = true;
        if (!controller(&s, slow_tick, duty)) { trip(MOTOR_FAULT_COMMAND); return; }
        frame.control_cycles = TIM2->CNT;
        frame.stage = 2;
        apply_duty(duty, &s);
    } else {
        frame_ready = state == MOTOR_ARMING;
    }
}

void TIM1_UP_TIM10_IRQHandler(void)
{
    uint32_t entry = TIM2->CNT;
    uint32_t sr = TIM1->SR;
    uint32_t cr1 = TIM1->CR1;
    uint32_t cnt = TIM1->CNT;
    if (!(sr & TIM_SR_UIF) || !(TIM1->DIER & TIM_DIER_UIE)) { return; }
    TIM1->SR = (uint16_t)~TIM_SR_UIF;
    if (cnt > PERIOD / 2) { return; } /* 峰值，谷值才检查交付期限 */
    if (frame_ready && frame.stage == 3 && !timing.valley_seen) {
        timing.valley_cycles = entry;
        timing.valley_seen = true;
    }
    if (state != MOTOR_OFF && run_duration_ms && platform_millis() - enabled_at_ms >= run_duration_ms) {
        outputs_off();
        return;
    }
    if (state == MOTOR_RUNNING && !frame_ready) {
        timing_trip(TIMING_VALLEY_EMPTY, cnt, cr1, sr, entry);
        return;
    }
    if (state == MOTOR_ARMING && frame_ready) {
        if (!GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_12) || TIM_GetFlagStatus(TIM1, TIM_FLAG_Break)) {
            trip(MOTOR_FAULT_BREAK);
            return;
        }
        if (!timing.measuring) {
            TIM_CtrlPWMOutputs(TIM1, ENABLE);
            GPIO_SetBits(GPIOF, GPIO_Pin_10);
        }
        state = MOTOR_RUNNING;
    }
    frame_ready = false;
    frame.stage = 0;
}

void TIM1_BRK_TIM9_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM1, TIM_IT_Break)) {
        TIM_ITConfig(TIM1, TIM_IT_Break, DISABLE);
        trip(MOTOR_FAULT_BREAK);
        TIM_ClearITPendingBit(TIM1, TIM_IT_Break);
    }
}
