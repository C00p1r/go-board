/*
 * buttons.h — 4 顆按鍵的防彈跳與長按偵測（ISR 端），以事件位元交給主迴圈
 *
 * 防彈跳：連續 2 次 10 ms 取樣為按下才算按下、連續 2 次放開才算放開；只在按下緣產生事件。
 * 長按：設定鍵按住 BUTTON_LONG_PRESS_TICKS（clock_config.h）產生一次長按事件。
 * 腳位在 hw_config.h 的 BTN_*_IS_DOWN()。
 */
#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdint.h>

typedef enum {
    BUTTON_BLACK,     /* 黑方拍鐘 RB4 */
    BUTTON_WHITE,     /* 白方拍鐘 RB1 */
    BUTTON_SET,       /* 設定 / 確認 RB2 */
    BUTTON_PAUSE,     /* 暫停 / 調整 RB3 */
    BUTTON_COUNT
} ButtonId;

/* 事件為位元旗標，一次可取回多個 */
typedef enum {
    BUTTON_EVENT_NONE        = 0x00,
    BUTTON_EVENT_BLACK_PRESS = 0x01,
    BUTTON_EVENT_WHITE_PRESS = 0x02,
    BUTTON_EVENT_SET_PRESS   = 0x04,
    BUTTON_EVENT_PAUSE_PRESS = 0x08,
    BUTTON_EVENT_SET_LONG    = 0x10
} ButtonEvent;

void    Buttons_Init(void);
void    Buttons_Tick10ms(void);    /* ISR-safe：只取樣與設旗標 */
uint8_t Buttons_TakeEvents(void);  /* 主迴圈：取走並清除累積的 ButtonEvent 位元 */

#endif /* BUTTONS_H */
