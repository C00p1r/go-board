/*
 * clock_config.h — 棋鐘行為參數：SETTING 可選值與預設值、各種時間長度（docs/03、docs/05 暫定）
 */
#ifndef CLOCK_CONFIG_H
#define CLOCK_CONFIG_H

#include "hw_config.h"

#define SECONDS_PER_MINUTE        60u
#define CLOCK_MINUTES(m)          ((uint16_t)((m) * SECONDS_PER_MINUTE))
#define CLOCK_MS_TO_TICKS(ms)     ((ms) / TICK_PERIOD_MS)

/* ---- SETTING 可選的值（RB4 下一個 / RB1 上一個，兩端循環） ---- */
#define CLOCK_MAIN_TIME_OPTIONS   { 10u, CLOCK_MINUTES(1), CLOCK_MINUTES(5), CLOCK_MINUTES(10), CLOCK_MINUTES(20) }
#define CLOCK_BYO_SEC_OPTIONS     { 10u, 20u, 30u }
#define CLOCK_BYO_COUNT_OPTIONS   { 1u, 2u, 3u }

/* 開機預設值（必須是上面清單中的值；不在清單中則用清單第一個） */
#define CLOCK_DEFAULT_MAIN_SEC    10u
#define CLOCK_DEFAULT_BYO_SEC     10u
#define CLOCK_DEFAULT_BYO_COUNT   2u

#define CLOCK_TICKS_PER_SEC       TICK_HZ
#define CLOCK_ILLEGAL_SHOW_TICKS  CLOCK_MS_TO_TICKS(1500u)   /* 違規提示顯示 1.5 s */
#define CLOCK_COUNTDOWN_SEC       5u                         /* 讀秒剩 5..1 秒每秒短音 */

/* 按鍵 */
#define BUTTON_LONG_PRESS_TICKS   CLOCK_MS_TO_TICKS(2000u)   /* RB2 長按 > 2 s */

#endif /* CLOCK_CONFIG_H */
