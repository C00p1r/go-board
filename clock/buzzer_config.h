/*
 * buzzer_config.h — 提示音的頻率/節奏（docs/03 第三節）與 Timer2/CCP1 暫存器常數
 */
#ifndef BUZZER_CONFIG_H
#define BUZZER_CONFIG_H

#include "hw_config.h"

/* 1：低於硬體 PWM 最低頻率時改用 Timer2 中斷翻轉 RC2（需在 ISR 呼叫 Buzzer_ISR）
 * 0：不用中斷，低頻被夾到 PWM 最低頻率（32 MHz 為 1953 Hz） */
#ifndef BUZZER_SOFT_TONE
#define BUZZER_SOFT_TONE 1
#endif

/* ---- 規格音效 ---- */
#define BUZZER_SWITCH_HZ          2000u   /* 合法換邊 / 開局 */
#define BUZZER_SWITCH_MS          80u
#define BUZZER_COUNTDOWN_HZ       1500u   /* 讀秒最後 5 秒 */
#define BUZZER_COUNTDOWN_MS       100u
#define BUZZER_ILLEGAL_HZ         500u    /* 違規：嗶 - 停 - 嗶 */
#define BUZZER_ILLEGAL_BEEP_MS    150u
#define BUZZER_ILLEGAL_GAP_MS     100u
#define BUZZER_TIMEOUT_HZ         400u    /* 超時判負長音 */
#define BUZZER_TIMEOUT_MS         1500u

/* ---- Timer2 ---- */
#define BUZZER_T2_PRESCALER_COUNT 3u
#define BUZZER_T2_PRESCALERS      { 1u, 4u, 16u }
#define BUZZER_T2_CKPS_BITS       { 0x00u, 0x01u, 0x02u }  /* T2CKPS 對應上面的 prescaler */
#define BUZZER_T2_CKPS_MASK       0x03u
#define BUZZER_T2_ON              0x04u
#define BUZZER_T2_OFF             0x00u
#define BUZZER_T2_POSTSCALE_SHIFT 3u
#define BUZZER_T2_POSTSCALE_MASK  0x0Fu
#define BUZZER_T2_POSTSCALE_MAX   16UL
#define BUZZER_PR2_PERIOD_MAX     256UL   /* PR2+1 的上限 */
#define BUZZER_PWM_PERIOD_MIN     2UL     /* PR2+1 太小時 duty 沒有意義 */

/* ---- CCP1 ---- */
#define BUZZER_CCP1CON_OFF        0x00u
#define BUZZER_CCP1CON_PWM        0x0Cu   /* PWM, P1A active-high, single output */
#define BUZZER_DC1B_SHIFT         4u      /* duty 低 2 bit 在 CCP1CON<5:4> */
#define BUZZER_DC1B_MASK          0x03u
#define BUZZER_DUTY_HIGH_SHIFT    2u      /* duty 高 8 bit 在 CCPR1L */
#define BUZZER_DUTY50_PER_PERIOD  2UL     /* 50% duty：DC = 2 * (PR2+1)（DC 單位為 Tosc） */

/* 軟體方波：每個週期翻轉 2 次 */
#define BUZZER_TOGGLES_PER_PERIOD 2UL
/* Buzzer_ToneFreqX10 的放大倍數（保留一位小數） */
#define BUZZER_FREQ_X10_SCALE     10UL

#endif /* BUZZER_CONFIG_H */
