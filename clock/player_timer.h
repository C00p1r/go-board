/*
 * player_timer.h — 單一玩家的主時間 + 讀秒（byo-yomi）純邏輯，不碰硬體（docs/02 演算法）
 */
#ifndef PLAYER_TIMER_H
#define PLAYER_TIMER_H

#include <stdint.h>
#include <stdbool.h>
#include "clock_types.h"

typedef struct {
    uint16_t main_sec;    /* 剩餘主時間（秒） */
    uint8_t  byo_sec;     /* 當前讀秒倒數（秒） */
    uint8_t  byo_times;   /* 剩餘讀秒次數 */
    uint8_t  in_byoyomi;  /* 0: 主時間, 1: 讀秒 */
} PlayerTimer_t;

typedef enum {
    TIMER_NO_EVENT,
    TIMER_ENTERED_BYOYOMI,   /* 主時間用完，進入讀秒 */
    TIMER_COUNTDOWN,         /* 讀秒剩最後幾秒（要響短音） */
    TIMER_PERIOD_USED,       /* 一次讀秒用完：次數 -1、秒數重置 */
    TIMER_TIMEOUT            /* 最後一次讀秒用完：超時負 */
} TimerResult;

void        PlayerTimer_Load(PlayerTimer_t *t, const TimeControl *tc);
TimerResult PlayerTimer_Tick1s(PlayerTimer_t *t, const TimeControl *tc);
void        PlayerTimer_OnLegalMove(PlayerTimer_t *t, const TimeControl *tc);
bool        PlayerTimer_InByoyomi(const PlayerTimer_t *t);

#endif /* PLAYER_TIMER_H */
