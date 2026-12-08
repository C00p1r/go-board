/*
 * tick_timer.h — Timer0 10 ms 系統 tick（棋鐘專用的硬體計時）
 * 參數（週期、prescaler、補償）在 hw_config.h 的 TICK_*。
 * 由 Clock_Init() / Clock_ISR() 使用，隊友不需要直接呼叫。
 */
#ifndef TICK_TIMER_H
#define TICK_TIMER_H

#include <stdint.h>
#include <stdbool.h>

void     TickTimer_Init(void);            /* 設定並啟動 Timer0、開 TMR0IE 與 PEIE；不碰 GIE */
bool     TickTimer_TakeInterrupt(void);   /* ISR 用：是 Timer0 中斷就 reload、清旗標並回傳 true */
uint16_t TickTimer_Uptime(void);          /* 開機後經過的 tick 數（溢位自然繞回，除錯心跳用） */

#endif /* TICK_TIMER_H */
