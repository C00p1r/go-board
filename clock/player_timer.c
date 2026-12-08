/*
 * player_timer.c — 主時間 / 讀秒倒數（每秒呼叫一次 Tick1s，只用於當前回合方）
 */
#include "clock_config.h"
#include "player_timer.h"

static void start_byoyomi_period(PlayerTimer_t *t, const TimeControl *tc)
{
    t->in_byoyomi = true;
    t->byo_sec = tc->byo_len_sec;
}

static TimerResult tick_main_time(PlayerTimer_t *t, const TimeControl *tc)
{
    if (t->main_sec != 0u) {
        t->main_sec--;
    }
    if (t->main_sec != 0u) {
        return TIMER_NO_EVENT;
    }
    if (t->byo_times == 0u) {
        return TIMER_TIMEOUT;               /* 沒有讀秒的設定 */
    }
    start_byoyomi_period(t, tc);
    return TIMER_ENTERED_BYOYOMI;
}

static TimerResult tick_byoyomi(PlayerTimer_t *t, const TimeControl *tc)
{
    if (t->byo_sec != 0u) {
        t->byo_sec--;
    }
    if (t->byo_sec == 0u) {
        if (t->byo_times > 1u) {
            t->byo_times--;
            start_byoyomi_period(t, tc);
            return TIMER_PERIOD_USED;
        }
        return TIMER_TIMEOUT;
    }
    if (t->byo_sec <= CLOCK_COUNTDOWN_SEC) {
        return TIMER_COUNTDOWN;
    }
    return TIMER_NO_EVENT;
}

void PlayerTimer_Load(PlayerTimer_t *t, const TimeControl *tc)
{
    t->main_sec = tc->main_sec;
    t->byo_times = tc->byo_times;
    t->in_byoyomi = false;
    t->byo_sec = 0u;
    if (tc->main_sec == 0u) {
        start_byoyomi_period(t, tc);
    }
}

TimerResult PlayerTimer_Tick1s(PlayerTimer_t *t, const TimeControl *tc)
{
    return t->in_byoyomi ? tick_byoyomi(t, tc) : tick_main_time(t, tc);
}

/* 讀秒中合法落子：秒數重置、次數不扣 */
void PlayerTimer_OnLegalMove(PlayerTimer_t *t, const TimeControl *tc)
{
    if (t->in_byoyomi) {
        start_byoyomi_period(t, tc);
    }
}

bool PlayerTimer_InByoyomi(const PlayerTimer_t *t)
{
    return t->in_byoyomi != 0u;
}
