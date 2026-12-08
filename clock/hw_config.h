/*
 * hw_config.h — 硬體設定集中處（時脈、腳位、系統 tick、臨界區）
 *
 * 整合進隊友專案時，硬體相關只需要改這個檔。
 * 定義 HOST_TEST 時（PC 上 gcc 單元測試）改用 tests/host_sfr.h 的假暫存器與模擬按鍵。
 */
#ifndef HW_CONFIG_H
#define HW_CONFIG_H

#include <stdint.h>

/* ---------------------------------------------------------------------------
 * 系統時脈：INTOSC 8 MHz + 4x PLL = 32 MHz（暫定，見 docs/05）
 * ------------------------------------------------------------------------- */
#ifndef _XTAL_FREQ
#define _XTAL_FREQ 32000000UL
#endif
#define INSTRUCTION_CLOCK_HZ   (_XTAL_FREQ / 4UL)      /* Fcy：Timer0/2、MSSP 的時脈來源 */

#define OSC_OSCCON_INTOSC_8MHZ 0x70u                   /* IRCF=111, SCS=00（primary = INTIO67） */
#define OSC_STABLE_WAIT_LOOPS  0xFFFFu                 /* 等 IOFS 的上限，避免卡死 */

/* ---------------------------------------------------------------------------
 * 系統 tick：Timer0 16-bit，每 10 ms 一次中斷
 * ------------------------------------------------------------------------- */
#define TICK_PERIOD_MS         10u
#define TICK_HZ                (1000u / TICK_PERIOD_MS)
#define TICK_TIMER0_PRESCALE   2UL
#define TICK_T0CON_STOPPED     0x00u   /* TMR0ON=0, 16-bit, Fosc/4, PSA=0, T0PS=000 → 1:2 */
#define TICK_TIMER0_COUNTS     (INSTRUCTION_CLOCK_HZ / TICK_TIMER0_PRESCALE / TICK_HZ)
#if TICK_TIMER0_COUNTS > 65535UL
#error "Timer0: tick period does not fit in 16 bit with this prescaler"
#endif
/* 讀 TMR0 到寫回之間跑掉的 count（約 20 Tcy）+ 寫入後停 2 Tcy + prescaler 被清，
 * 依 XC8 2.46 -O0 組語估算；改最佳化等級要重算。 */
#ifndef TICK_TIMER0_COMP
#define TICK_TIMER0_COMP       11u
#endif
#define TICK_TIMER0_RELOAD     ((uint16_t)(65536UL - TICK_TIMER0_COUNTS + TICK_TIMER0_COMP))

#define BYTE_SHIFT             8u
#define BYTE_MASK              0xFFu

#ifndef HOST_TEST
/* ===================== 目標硬體 (PIC18F4520 / XC8) ======================= */
#include <xc.h>

/* 按鍵：按下 = Low（一端接腳、一端接 GND）。讀輸入用 PORTx。 */
/* 黑方鍵在 RB4：RB0/INT0 是隊友搖桿 SW 的落子鍵（見 docs/05） */
#define BTN_BLACK_IS_DOWN()   (PORTBbits.RB4 == 0)   /* 黑方拍鐘 / SETTING 下一個值 */
#define BTN_WHITE_IS_DOWN()   (PORTBbits.RB1 == 0)   /* 白方拍鐘 */
#define BTN_SET_IS_DOWN()     (PORTBbits.RB2 == 0)   /* 設定 / 確認 */
#define BTN_PAUSE_IS_DOWN()   (PORTBbits.RB3 == 0)   /* 暫停 / 調整 */

#define BTN_TRIS_INIT()  do { TRISBbits.TRISB4 = 1; TRISBbits.TRISB1 = 1; \
                              TRISBbits.TRISB2 = 1; TRISBbits.TRISB3 = 1; } while (0)

/* RBPU 會開「整個」Port B 輸入腳的上拉；按鍵搬到別的 Port 時改成空巨集並外接上拉。 */
#define BTN_PULLUP_INIT()  do { INTCON2bits.RBPU = 0; } while (0)

/* 蜂鳴器：CCP1 固定在 RC2（PIC18F4520 無法搬移）。 */
#define BUZZER_PIN_MASK     0x04u                    /* RC2 */
#define BUZZER_TRIS_OUT()   do { TRISCbits.TRISC2 = 0; } while (0)
#define BUZZER_LAT_LOW()    do { LATCbits.LATC2 = 0; } while (0)
#define BUZZER_LAT_TOGGLE() do { LATC ^= BUZZER_PIN_MASK; } while (0)

/* 臨界區：保存並關閉全域中斷（IPEN=1 時 GIE=GIEH，也一併擋住低優先）。 */
#define HW_CRITICAL_BEGIN(saved)  do { (saved) = INTCONbits.GIE; INTCONbits.GIE = 0; } while (0)
#define HW_CRITICAL_END(saved)    do { if (saved) { INTCONbits.GIE = 1; } } while (0)

#else
/* ===================== PC 主機單元測試 ==================================== */
#include "host_sfr.h"
#define BTN_BLACK_IS_DOWN()   (host_btn_down[HOST_BTN_BLACK] != 0)
#define BTN_WHITE_IS_DOWN()   (host_btn_down[HOST_BTN_WHITE] != 0)
#define BTN_SET_IS_DOWN()     (host_btn_down[HOST_BTN_SET] != 0)
#define BTN_PAUSE_IS_DOWN()   (host_btn_down[HOST_BTN_PAUSE] != 0)
#define BTN_TRIS_INIT()       do { } while (0)
#define BTN_PULLUP_INIT()     do { } while (0)
#define BUZZER_TRIS_OUT()     do { } while (0)
#define BUZZER_LAT_LOW()      do { host_buzzer_pin = 0; } while (0)
#define BUZZER_LAT_TOGGLE()   do { host_buzzer_pin ^= 1; } while (0)
#define HW_CRITICAL_BEGIN(saved)  do { (saved) = 0; } while (0)
#define HW_CRITICAL_END(saved)    do { (void)(saved); } while (0)
#endif

#endif /* HW_CONFIG_H */
