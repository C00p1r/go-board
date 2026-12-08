/*
 * buzzer.h — 非阻塞提示音（Timer2 + CCP1 on RC2，被動蜂鳴器）
 *
 * 用法：
 *   主程式：Buzzer_Init() 一次；之後隨時呼叫 Buzzer_Play / Buzzer_PlayXxx（立即返回）。
 *   10 ms tick（ISR）：Buzzer_Tick10ms()（Clock_Tick10ms() 已代呼叫）。
 *   ISR：Buzzer_ISR()（低頻音用 Timer2 中斷翻轉腳位，見 buzzer_config.h 的 BUZZER_SOFT_TONE）。
 *
 * ⚠ 32 MHz 時硬體 PWM 最低只到 1953 Hz，1500/500/400 Hz 走軟體方波。頻率/節奏在 buzzer_config.h。
 */
#ifndef BUZZER_H
#define BUZZER_H

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    BUZZER_MODE_OFF,
    BUZZER_MODE_PWM,     /* CCP1 硬體 PWM，Timer2 不開中斷 */
    BUZZER_MODE_SOFT     /* CCP1 關閉，Timer2 中斷翻轉 RC2 */
} BuzzerMode;

/* 由 Buzzer_CalcTone 算出的暫存器值（可在 PC 測試） */
typedef struct {
    BuzzerMode mode;
    uint8_t    pr2;
    uint8_t    t2con;    /* 含 TMR2ON、prescaler、postscaler */
    uint8_t    ccpr1l;   /* PWM duty 高 8 bit */
    uint8_t    dc1b;     /* PWM duty 低 2 bit */
} BuzzerTone_t;

BuzzerMode Buzzer_CalcTone(uint16_t freq_hz, BuzzerTone_t *out);
uint32_t   Buzzer_ToneFreqX10(const BuzzerTone_t *t);   /* 實際頻率 x10（驗證用） */

void Buzzer_Init(void);
void Buzzer_Play(uint16_t freq_hz, uint16_t duration_ms);   /* 打斷目前音效 */
void Buzzer_Stop(void);
bool Buzzer_IsBusy(void);

void Buzzer_Tick10ms(void);   /* ISR-safe：只動暫存器與計數 */
void Buzzer_ISR(void);        /* 放在 ISR：Timer2 中斷（軟體方波） */

void Buzzer_PlaySwitch(void);       /* 2000 Hz, 80 ms */
void Buzzer_PlayCountdown(void);    /* 1500 Hz, 100 ms */
void Buzzer_PlayIllegalMove(void);  /* 500 Hz, 150 ms x2，中間停 100 ms */
void Buzzer_PlayTimeout(void);      /* 400 Hz, 1500 ms */

#endif /* BUZZER_H */
