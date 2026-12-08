/*
 * buzzer.c — 非阻塞提示音
 *
 * 主程式呼叫 Buzzer_Play*() 只「算好暫存器值 + 排好節奏」並送出請求；真正寫 Timer2/CCP1
 * 都在 10 ms tick（ISR）裡。這樣硬體函式只屬於 ISR 呼叫樹，XC8 不會因為兩個 context
 * 都呼叫而複製函式；代價是音效最多晚 10 ms 開始，對提示音無感。
 *
 * 音型狀態機（ISR）：
 *   IDLE → FIRST_TONE → (GAP → SECOND_TONE) → IDLE
 * 單聲音效沒有第二聲，FIRST_TONE 結束直接回 IDLE。
 */
#include "buzzer_config.h"
#include "buzzer.h"

static const uint8_t k_prescalers[BUZZER_T2_PRESCALER_COUNT] = BUZZER_T2_PRESCALERS;
static const uint8_t k_ckps_bits[BUZZER_T2_PRESCALER_COUNT]  = BUZZER_T2_CKPS_BITS;
#define SLOWEST_PRESCALER_INDEX (BUZZER_T2_PRESCALER_COUNT - 1u)

/* ===========================================================================
 * 暫存器計算（純計算）
 *   PWM 週期   = (PR2+1) * pre / Fcy                → PR2+1 = Fcy / (f * pre)
 *   軟體方波   = Timer2 中斷週期為半週期 = pre * post * (PR2+1) / Fcy
 * ========================================================================= */
static void clear_tone(BuzzerTone_t *out)
{
    out->mode = BUZZER_MODE_OFF;
    out->pr2 = 0u;
    out->t2con = BUZZER_T2_OFF;
    out->ccpr1l = 0u;
    out->dc1b = 0u;
}

static void fill_pwm_tone(BuzzerTone_t *out, uint8_t prescaler_index, uint32_t period)
{
    uint16_t duty = (uint16_t)(BUZZER_DUTY50_PER_PERIOD * period);
    out->mode = BUZZER_MODE_PWM;
    out->pr2 = (uint8_t)(period - 1UL);
    out->t2con = (uint8_t)(BUZZER_T2_ON | k_ckps_bits[prescaler_index]);
    out->ccpr1l = (uint8_t)(duty >> BUZZER_DUTY_HIGH_SHIFT);
    out->dc1b = (uint8_t)(duty & BUZZER_DC1B_MASK);
}

static void fill_soft_tone(BuzzerTone_t *out, uint8_t prescaler_index, uint32_t postscale, uint32_t period)
{
    out->mode = BUZZER_MODE_SOFT;
    out->pr2 = (uint8_t)(period - 1UL);
    out->t2con = (uint8_t)((uint8_t)((postscale - 1UL) << BUZZER_T2_POSTSCALE_SHIFT)
                           | BUZZER_T2_ON | k_ckps_bits[prescaler_index]);
}

static uint32_t divide_rounded(uint32_t value, uint32_t divisor)
{
    return (value + (divisor >> 1)) / divisor;
}

/* 選最小的 prescaler：解析度最高 */
static bool try_pwm(uint16_t freq_hz, BuzzerTone_t *out)
{
    uint32_t counts = INSTRUCTION_CLOCK_HZ / (uint32_t)freq_hz;
    uint32_t period;
    uint8_t i;

    for (i = 0u; i < BUZZER_T2_PRESCALER_COUNT; i++) {
        period = divide_rounded(counts, k_prescalers[i]);
        if (period <= BUZZER_PR2_PERIOD_MAX) {
            if (period < BUZZER_PWM_PERIOD_MIN) {
                period = BUZZER_PWM_PERIOD_MIN;     /* 太高頻：夾到最高可用頻率 */
            }
            fill_pwm_tone(out, i, period);
            return true;
        }
    }
    return false;
}

#if BUZZER_SOFT_TONE
static bool try_soft(uint16_t freq_hz, BuzzerTone_t *out)
{
    uint32_t half_period = INSTRUCTION_CLOCK_HZ / (BUZZER_TOGGLES_PER_PERIOD * (uint32_t)freq_hz);
    uint32_t span;
    uint32_t postscale;
    uint32_t period;
    uint8_t i;

    for (i = 0u; i < BUZZER_T2_PRESCALER_COUNT; i++) {
        span = (uint32_t)k_prescalers[i] * BUZZER_PR2_PERIOD_MAX;
        postscale = (half_period + span - 1UL) / span;     /* 讓 PR2+1 <= 256 的最小 postscaler */
        if (postscale == 0UL) {
            postscale = 1UL;
        }
        if (postscale <= BUZZER_T2_POSTSCALE_MAX) {
            period = divide_rounded(half_period, (uint32_t)k_prescalers[i] * postscale);
            if (period < 1UL) {
                period = 1UL;
            }
            if (period > BUZZER_PR2_PERIOD_MAX) {
                period = BUZZER_PR2_PERIOD_MAX;
            }
            fill_soft_tone(out, i, postscale, period);
            return true;
        }
    }
    return false;
}
#endif

BuzzerMode Buzzer_CalcTone(uint16_t freq_hz, BuzzerTone_t *out)
{
    clear_tone(out);
    if (freq_hz == 0u) {
        return BUZZER_MODE_OFF;
    }
    if (try_pwm(freq_hz, out)) {
        return BUZZER_MODE_PWM;
    }
#if BUZZER_SOFT_TONE
    if (try_soft(freq_hz, out)) {
        return BUZZER_MODE_SOFT;
    }
    fill_soft_tone(out, SLOWEST_PRESCALER_INDEX, BUZZER_T2_POSTSCALE_MAX, BUZZER_PR2_PERIOD_MAX);
    return BUZZER_MODE_SOFT;
#else
    fill_pwm_tone(out, SLOWEST_PRESCALER_INDEX, BUZZER_PR2_PERIOD_MAX);
    return BUZZER_MODE_PWM;
#endif
}

uint32_t Buzzer_ToneFreqX10(const BuzzerTone_t *t)
{
    uint8_t ckps = (uint8_t)(t->t2con & BUZZER_T2_CKPS_MASK);
    uint32_t prescaler = k_prescalers[SLOWEST_PRESCALER_INDEX];
    uint32_t postscale = (uint32_t)((t->t2con >> BUZZER_T2_POSTSCALE_SHIFT) & BUZZER_T2_POSTSCALE_MASK) + 1UL;
    uint32_t period = (uint32_t)t->pr2 + 1UL;
    uint8_t i;

    for (i = 0u; i < BUZZER_T2_PRESCALER_COUNT; i++) {
        if (k_ckps_bits[i] == ckps) {
            prescaler = k_prescalers[i];
            break;
        }
    }
    switch (t->mode) {
    case BUZZER_MODE_PWM:
        return (INSTRUCTION_CLOCK_HZ * BUZZER_FREQ_X10_SCALE) / (prescaler * period);
    case BUZZER_MODE_SOFT:
        return (INSTRUCTION_CLOCK_HZ * BUZZER_FREQ_X10_SCALE)
               / (BUZZER_TOGGLES_PER_PERIOD * prescaler * postscale * period);
    default:
        return 0UL;
    }
}

#ifndef BUZZER_CALC_ONLY
/* ===========================================================================
 * 音型狀態機
 * ========================================================================= */
typedef enum {
    PATTERN_IDLE,
    PATTERN_FIRST_TONE,
    PATTERN_GAP,
    PATTERN_SECOND_TONE
} PatternState;

/* 主程式寫（臨界區內）、ISR 讀 */
static volatile BuzzerMode s_mode;
static volatile uint8_t    s_pr2;
static volatile uint8_t    s_t2con;
static volatile uint8_t    s_ccpr1l;
static volatile uint8_t    s_dc1b;
static volatile uint16_t   s_first_ticks;
static volatile uint16_t   s_gap_ticks;
static volatile uint16_t   s_second_ticks;   /* 0 = 單聲 */
static volatile bool       s_start_requested;
static volatile bool       s_stop_requested;
/* 只在 ISR 改 */
static volatile PatternState s_pattern_state;
static uint16_t              s_ticks_left;

/* ---- ISR context ---- */
static void tone_off(void)
{
    T2CON = BUZZER_T2_OFF;
    PIE1bits.TMR2IE = 0;
    CCP1CON = BUZZER_CCP1CON_OFF;     /* RC2 回到 LATC2 控制 */
    BUZZER_LAT_LOW();                 /* 停在低電位，避免蜂鳴器模組持續導通 */
}

static void tone_on(void)
{
    T2CON = BUZZER_T2_OFF;
    PR2 = s_pr2;
    TMR2 = 0u;
    switch (s_mode) {
    case BUZZER_MODE_PWM:
        PIE1bits.TMR2IE = 0;
        CCPR1L = s_ccpr1l;
        CCP1CON = (uint8_t)(BUZZER_CCP1CON_PWM | (uint8_t)(s_dc1b << BUZZER_DC1B_SHIFT));
        break;
    case BUZZER_MODE_SOFT:
        CCP1CON = BUZZER_CCP1CON_OFF;
        BUZZER_LAT_LOW();
        PIR1bits.TMR2IF = 0;
        PIE1bits.TMR2IE = 1;          /* 需要 INTCONbits.PEIE = 1 */
        break;
    default:
        return;
    }
    T2CON = s_t2con;
}

static bool has_second_tone(void)
{
    return s_second_ticks != 0u;
}

static void enter_pattern_state(PatternState next)
{
    s_pattern_state = next;
    switch (next) {
    case PATTERN_FIRST_TONE:
        s_ticks_left = s_first_ticks;
        tone_on();
        break;
    case PATTERN_GAP:
        s_ticks_left = s_gap_ticks;
        tone_off();
        break;
    case PATTERN_SECOND_TONE:
        s_ticks_left = s_second_ticks;
        tone_on();
        break;
    case PATTERN_IDLE:
    default:
        s_pattern_state = PATTERN_IDLE;
        tone_off();
        break;
    }
}

static PatternState state_after(PatternState current)
{
    switch (current) {
    case PATTERN_FIRST_TONE:
        return has_second_tone() ? PATTERN_GAP : PATTERN_IDLE;
    case PATTERN_GAP:
        return PATTERN_SECOND_TONE;
    default:
        return PATTERN_IDLE;
    }
}

void Buzzer_Tick10ms(void)
{
    if (s_stop_requested) {
        s_stop_requested = false;
        enter_pattern_state(PATTERN_IDLE);
        return;
    }
    if (s_start_requested) {
        s_start_requested = false;
        enter_pattern_state(PATTERN_FIRST_TONE);
        return;
    }
    if (s_pattern_state == PATTERN_IDLE) {
        return;
    }
    if (s_ticks_left != 0u) {
        s_ticks_left--;
    }
    if (s_ticks_left == 0u) {
        enter_pattern_state(state_after(s_pattern_state));
    }
}

void Buzzer_ISR(void)
{
    if (PIE1bits.TMR2IE && PIR1bits.TMR2IF) {
        PIR1bits.TMR2IF = 0;
        BUZZER_LAT_TOGGLE();
    }
}

/* ---- 主程式 context ---- */
void Buzzer_Init(void)
{
    /* 不呼叫 tone_off()：它屬於 ISR 呼叫樹（見檔頭） */
    T2CON = BUZZER_T2_OFF;
    PIE1bits.TMR2IE = 0;
    PIR1bits.TMR2IF = 0;
    CCP1CON = BUZZER_CCP1CON_OFF;
    BUZZER_LAT_LOW();
    BUZZER_TRIS_OUT();
    s_pattern_state = PATTERN_IDLE;
    s_start_requested = false;
    s_stop_requested = false;
}

static uint16_t ms_to_ticks(uint16_t ms)
{
    uint16_t ticks = (uint16_t)((ms + TICK_PERIOD_MS - 1u) / TICK_PERIOD_MS);
    return (ticks == 0u) ? 1u : ticks;
}

static void request_pattern(uint16_t freq_hz, uint16_t first_ms, uint16_t gap_ms, uint16_t second_ms)
{
    BuzzerTone_t tone;
    uint8_t g;
    uint16_t first = ms_to_ticks(first_ms);
    uint16_t gap = ms_to_ticks(gap_ms);
    uint16_t second = (second_ms != 0u) ? ms_to_ticks(second_ms) : 0u;

    (void)Buzzer_CalcTone(freq_hz, &tone);

    HW_CRITICAL_BEGIN(g);
    s_mode = tone.mode;
    s_pr2 = tone.pr2;
    s_t2con = tone.t2con;
    s_ccpr1l = tone.ccpr1l;
    s_dc1b = tone.dc1b;
    s_first_ticks = first;
    s_gap_ticks = gap;
    s_second_ticks = second;
    s_stop_requested = false;
    s_start_requested = true;
    HW_CRITICAL_END(g);
}

void Buzzer_Play(uint16_t freq_hz, uint16_t duration_ms)
{
    request_pattern(freq_hz, duration_ms, 0u, 0u);
}

void Buzzer_Stop(void)
{
    uint8_t g;
    HW_CRITICAL_BEGIN(g);
    s_start_requested = false;
    s_stop_requested = true;
    HW_CRITICAL_END(g);
}

bool Buzzer_IsBusy(void)
{
    return s_start_requested || s_pattern_state != PATTERN_IDLE;
}

void Buzzer_PlaySwitch(void)
{
    request_pattern(BUZZER_SWITCH_HZ, BUZZER_SWITCH_MS, 0u, 0u);
}

void Buzzer_PlayCountdown(void)
{
    request_pattern(BUZZER_COUNTDOWN_HZ, BUZZER_COUNTDOWN_MS, 0u, 0u);
}

void Buzzer_PlayIllegalMove(void)
{
    request_pattern(BUZZER_ILLEGAL_HZ, BUZZER_ILLEGAL_BEEP_MS, BUZZER_ILLEGAL_GAP_MS, BUZZER_ILLEGAL_BEEP_MS);
}

void Buzzer_PlayTimeout(void)
{
    request_pattern(BUZZER_TIMEOUT_HZ, BUZZER_TIMEOUT_MS, 0u, 0u);
}
#endif /* BUZZER_CALC_ONLY */
