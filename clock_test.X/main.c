/*
 * main.c — 棋鐘與提示模組「單機測試」主程式（PIC18F4520, XC8）
 *
 * 內容：32 MHz 時脈、唯一的 ISR、除錯 UART、主迴圈 + 假棋盤（config bits 在 config_bits.c）。
 * 整合時不帶這個檔：隊友 main.c 只要加 Clock_Init()、ISR 裡的 Clock_ISR()、主迴圈的 Clock_Task()
 * 與落子時的 Clock_ConfirmSwitchTurn() / Clock_RejectMove()，見 docs/07。
 */
#include <stdbool.h>
#include "hw_config.h"
#include "main_config.h"
#include "chess_clock.h"
#include "debug_uart.h"
#include "diag.h"
#include "tick_timer.h"

static void start_oscillator(void)
{
    uint16_t loops = OSC_STABLE_WAIT_LOOPS;
    OSCCON = OSC_OSCCON_INTOSC_8MHZ;
    OSCTUNEbits.PLLEN = 1;          /* 4x PLL → 32 MHz */
    while (!OSCCONbits.IOFS && --loops != 0u) {
        /* 有上限，INTOSC 不穩也不會卡死 */
    }
}

void __interrupt() ISR(void)
{
    Clock_ISR();                    /* Timer0 10 ms tick + 蜂鳴器 Timer2 */
}

/* 代替隊友的 Board_TryCommitMove() */
static bool fake_board_accepts(Player mover)
{
#if FAKE_ILLEGAL
    static uint8_t black_taps;
    static uint8_t white_taps;
    uint8_t *taps = (mover == PLAYER_WHITE) ? &white_taps : &black_taps;

    (*taps)++;
    if (*taps >= FAKE_ILLEGAL_EVERY_NTH) {
        *taps = 0u;
        return false;
    }
#else
    (void)mover;
#endif
    return true;
}

void main(void)
{
    Player tap;

    start_oscillator();
    Debug_Init();
    Diag_ReportBoot();
    RCONbits.IPEN = 0;              /* 相容模式：單一 ISR */

    Debug_PrintLine("Clock_Init...");   /* 若停在這行之後沒下文 → 卡在 LCD / I2C 初始化 */
    Clock_Init();                   /* 按鍵、LCD（含開機 delay）、蜂鳴器、Timer0 tick */
    Debug_PrintLine("Clock_Init done");
    Diag_ReportI2C();

    INTCONbits.GIE = 1;
    Debug_PrintLine("interrupts on, entering main loop");

    while (true) {
        Diag_Monitor(TickTimer_Uptime());
        Clock_Task();
        tap = (Player)Clock_PopPressEvent();
        if (tap == PLAYER_NONE) {
            continue;
        }
        if (fake_board_accepts(tap)) {
            Clock_ConfirmSwitchTurn();
        } else {
            Clock_RejectMove();
        }
    }
}
