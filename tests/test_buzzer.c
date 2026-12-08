/*
 * tests/test_buzzer.c — 在 PC 上測 buzzer.c：暫存器計算與音型狀態機（Timer2/CCP1 用假暫存器）
 * 執行：sh tests/run_tests.sh
 */
#include <stdio.h>
#include <string.h>
#include "hw_config.h"
#include "buzzer_config.h"
#include "buzzer.h"

static int g_pass, g_fail;
#define CHECK(cond) do { if (cond) { g_pass++; } else { g_fail++; \
    printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static bool is_sounding(void)
{
    return (T2CON & BUZZER_T2_ON) != 0u;
}

/* 回傳接下來 n 個 tick 中「發聲中」的 tick 數 */
static int sounding_ticks(int n)
{
    int on = 0;
    while (n-- > 0) {
        Buzzer_Tick10ms();
        if (is_sounding()) {
            on++;
        }
    }
    return on;
}

static void print_tone(uint16_t f, const BuzzerTone_t *t)
{
    unsigned long x10 = (unsigned long)Buzzer_ToneFreqX10(t);
    printf("  %4u Hz -> %s PR2=%3u T2CON=0x%02X actual %lu.%lu Hz\n", f,
           t->mode == BUZZER_MODE_PWM ? "PWM " : "SOFT", t->pr2, t->t2con, x10 / 10, x10 % 10);
}

static void test_calc(void)
{
    static const uint16_t low[3] = { BUZZER_COUNTDOWN_HZ, BUZZER_ILLEGAL_HZ, BUZZER_TIMEOUT_HZ };
    BuzzerTone_t t;
    int i;
    printf("[pure] buzzer register calc @ %lu Hz\n", (unsigned long)_XTAL_FREQ);

    CHECK(Buzzer_CalcTone(BUZZER_SWITCH_HZ, &t) == BUZZER_MODE_PWM);
    print_tone(BUZZER_SWITCH_HZ, &t);
    CHECK(t.pr2 == 249 && (t.t2con & BUZZER_T2_CKPS_MASK) == 0x02 && (t.t2con & BUZZER_T2_ON));
    CHECK((unsigned)(((unsigned)t.ccpr1l << 2) | t.dc1b) == 2u * (t.pr2 + 1u));   /* 50% duty */
    CHECK(Buzzer_ToneFreqX10(&t) == 20000u);

    for (i = 0; i < 3; i++) {
        uint32_t x10;
        CHECK(Buzzer_CalcTone(low[i], &t) == BUZZER_MODE_SOFT);   /* 32 MHz：PWM 最低 1953 Hz */
        print_tone(low[i], &t);
        x10 = Buzzer_ToneFreqX10(&t);
        CHECK(x10 * 100u >= (uint32_t)low[i] * 10u * 99u && x10 * 100u <= (uint32_t)low[i] * 10u * 101u);
    }
    CHECK(Buzzer_CalcTone(4000, &t) == BUZZER_MODE_PWM && Buzzer_ToneFreqX10(&t) == 40000u);
    CHECK(Buzzer_CalcTone(0, &t) == BUZZER_MODE_OFF);
}

static void test_patterns(void)
{
    printf("[unit] buzzer pattern state machine\n");
    Buzzer_Init();
    CHECK(!Buzzer_IsBusy() && !is_sounding());

    /* 換邊音：PWM，下一個 tick 開始，80 ms = 8 tick */
    Buzzer_PlaySwitch();
    CHECK(Buzzer_IsBusy());
    CHECK(sounding_ticks(1) == 1);
    CHECK(CCP1CON != BUZZER_CCP1CON_OFF && PIE1bits.TMR2IE == 0);
    CHECK(sounding_ticks(7) == 7);
    CHECK(sounding_ticks(1) == 0);
    CHECK(!Buzzer_IsBusy() && CCP1CON == BUZZER_CCP1CON_OFF);

    /* 違規音：15 tick 響、10 tick 停、15 tick 響；軟體方波 → Timer2 中斷開、CCP1 關 */
    Buzzer_PlayIllegalMove();
    CHECK(sounding_ticks(1) == 1);
    CHECK(PIE1bits.TMR2IE == 1 && CCP1CON == BUZZER_CCP1CON_OFF);
    CHECK(sounding_ticks(14) == 14);
    CHECK(sounding_ticks(10) == 0);
    CHECK(Buzzer_IsBusy());
    CHECK(sounding_ticks(15) == 15);
    CHECK(sounding_ticks(5) == 0);
    CHECK(!Buzzer_IsBusy() && PIE1bits.TMR2IE == 0 && host_buzzer_pin == 0);

    /* Buzzer_ISR 在軟體方波時翻轉腳位 */
    Buzzer_PlayTimeout();
    Buzzer_Tick10ms();
    PIR1bits.TMR2IF = 1;
    Buzzer_ISR();
    CHECK(host_buzzer_pin == 1 && PIR1bits.TMR2IF == 0);
    PIR1bits.TMR2IF = 1;
    Buzzer_ISR();
    CHECK(host_buzzer_pin == 0);

    /* 超時長音 1500 ms = 150 tick；中途 Stop 立即停 */
    CHECK(sounding_ticks(100) == 100);
    Buzzer_Stop();
    CHECK(sounding_ticks(1) == 0);
    CHECK(!Buzzer_IsBusy());

    /* 新音效會打斷舊音效 */
    Buzzer_PlayTimeout();
    sounding_ticks(20);
    Buzzer_PlayCountdown();
    CHECK(sounding_ticks(10) == 10);
    CHECK(sounding_ticks(1) == 0);
}

int main(void)
{
    test_calc();
    test_patterns();
    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
