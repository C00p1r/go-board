/*
 * clock_display.h — 棋鐘畫面：把時間狀態排成 16x2 文字，並只重寫有變的那一行
 * 只能在主迴圈呼叫（會走 I2C）。版面與字串見 display_config.h。
 */
#ifndef CLOCK_DISPLAY_H
#define CLOCK_DISPLAY_H

#include <stdbool.h>
#include "clock_types.h"
#include "player_timer.h"
#include "clock_setting.h"
#include "lcd_i2c.h"

typedef enum {
    DISPLAY_ROW_TOP,
    DISPLAY_ROW_BOTTOM,
    DISPLAY_ROW_COUNT
} DisplayRow;

#define DISPLAY_LINE_SIZE (LCD_COLS + 1u)   /* 16 字元 + '\0' */

void Display_Init(void);                    /* LCD_Init（含開機 delay） */

void Display_ShowSetting(const TimeControl *tc, SettingField selected);
void Display_ShowPlaying(const PlayerTimer_t *black, const PlayerTimer_t *white,
                         Player mover, const TimeControl *tc, bool show_illegal);
void Display_ShowPaused(const PlayerTimer_t *black, const PlayerTimer_t *white);
void Display_ShowGameOver(Player winner);
void Display_ShowResignConfirm(Player mover);
void Display_ShowResigned(Player winner);
void Display_ShowScoringPending(void);
void Display_ShowScoring(uint8_t black2, uint8_t white2, uint8_t mask);
void Display_ShowScoreResult(uint8_t black2, uint8_t white2, Player winner);

/* 純格式化（不碰 LCD，可在 PC 測試）：line 至少 DISPLAY_LINE_SIZE bytes，輸出恰 16 字元 */
void Display_FormatSetting(char *top, char *bottom, const TimeControl *tc, SettingField selected);
void Display_FormatPlayerLine(char *line, Player who, bool is_mover,
                              const PlayerTimer_t *t, const TimeControl *tc);
void Display_FormatPausedLine(char *line, Player who, const PlayerTimer_t *t, DisplayRow row);
void Display_FormatGameOver(char *top, char *bottom, Player winner);
void Display_FormatIllegal(char *line);

#endif /* CLOCK_DISPLAY_H */
