/*
 * tick_timer.c — Timer0 10 ms 系統 tick
 */
#include "hw_config.h"
#include "tick_timer.h"

static volatile uint16_t s_uptime_ticks;

void TickTimer_Init(void)
{
    T0CON = TICK_T0CON_STOPPED;
    TMR0H = (uint8_t)(TICK_TIMER0_RELOAD >> BYTE_SHIFT);    /* 16-bit：先寫 H 再寫 L */
    TMR0L = (uint8_t)(TICK_TIMER0_RELOAD & BYTE_MASK);
    INTCONbits.TMR0IF = 0;
    INTCONbits.TMR0IE = 1;
    T0CONbits.TMR0ON = 1;
    INTCONbits.PEIE = 1;            /* 蜂鳴器 Timer2（低頻軟體方波）是周邊中斷，也要開 */
}

/* 用「加上 reload」而不是覆寫：進 ISR 前已多跑的 count（中斷延遲，例如 WS2812B 關中斷）
 * 會被保留，週期不漂移；延遲 < 10 ms 都不會丟 tick。 */
static void reload(void)
{
    uint8_t low = TMR0L;            /* 先讀 L 才會鎖存 H */
    uint16_t next = (uint16_t)(((uint16_t)TMR0H << BYTE_SHIFT) | low) + TICK_TIMER0_RELOAD;
    TMR0H = (uint8_t)(next >> BYTE_SHIFT);
    TMR0L = (uint8_t)next;
}

bool TickTimer_TakeInterrupt(void)
{
    if (!(INTCONbits.TMR0IE && INTCONbits.TMR0IF)) {
        return false;
    }
    reload();
    INTCONbits.TMR0IF = 0;
    s_uptime_ticks++;
    return true;
}

uint16_t TickTimer_Uptime(void)
{
    uint8_t saved;
    uint16_t ticks;
    HW_CRITICAL_BEGIN(saved);
    ticks = s_uptime_ticks;
    HW_CRITICAL_END(saved);
    return ticks;
}
