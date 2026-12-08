/*
 * tests/host_tick_timer.c — 主機測試用的 Timer0 替身（測試直接呼叫 Clock_Tick10ms() 推進時間）
 */
#include "tick_timer.h"

void TickTimer_Init(void)
{
}

bool TickTimer_TakeInterrupt(void)
{
    return false;
}

uint16_t TickTimer_Uptime(void)
{
    return 0u;
}
