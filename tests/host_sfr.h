/*
 * tests/host_sfr.h — PC 單元測試用的假 PIC 暫存器與模擬按鍵（只在 HOST_TEST 下被 hw_config.h 引入）
 * 變數本體定義在 tests/host_sfr.c。
 */
#ifndef HOST_SFR_H
#define HOST_SFR_H

#include <stdint.h>

enum { HOST_BTN_BLACK, HOST_BTN_WHITE, HOST_BTN_SET, HOST_BTN_PAUSE, HOST_BTN_COUNT };
extern volatile uint8_t host_btn_down[HOST_BTN_COUNT];   /* 1 = 按下 */
extern volatile uint8_t host_buzzer_pin;

extern volatile uint8_t T2CON, PR2, TMR2, CCP1CON, CCPR1L;
typedef struct { unsigned TMR2IE : 1; } HostPie1Bits;
typedef struct { unsigned TMR2IF : 1; } HostPir1Bits;
extern volatile HostPie1Bits PIE1bits;
extern volatile HostPir1Bits PIR1bits;

#endif /* HOST_SFR_H */
