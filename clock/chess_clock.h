/*
 * chess_clock.h — 棋鐘 FSM 與對外交握接口（給隊友用的唯一入口）
 *
 * 整合方式（詳見 docs/07_api_usage.md）：
 *   開機：Clock_Init();               // 按鍵、LCD、蜂鳴器、Timer0 10 ms tick、PEIE；之後由呼叫者開 GIE
 *   ISR：Clock_ISR();                 // Timer0 tick + 蜂鳴器 Timer2，不碰 I2C
 *   主迴圈：Clock_Task();
 *   落子（模型 B，搖桿按下 = 落子）：
 *       if (Clock_IsRunning()) { 合法 ? Clock_ConfirmSwitchTurn() : Clock_RejectMove(); }
 *   拍鐘鍵確認（模型 A）：
 *       ev = Clock_PopPressEvent();
 *       if (ev) { if (棋盤判斷合法) Clock_ConfirmSwitchTurn(); else Clock_RejectMove(); }
 */
#ifndef CHESS_CLOCK_H
#define CHESS_CLOCK_H

#include <stdint.h>
#include "clock_types.h"
#include "player_timer.h"

/* 設 0：沒有棋鐘硬體（LCD / 按鍵 / 蜂鳴器）時改用 chess_clock_headless.c 的替身——
 * 同一組 API，一開機就是黑方回合、合法換邊、違規不換，沒有計時與畫面。
 * 由專案設定 -DCLOCK_HW_PRESENT=0 切換（go_board.X 的 no_clock 組態），程式碼不用改。 */
#ifndef CLOCK_HW_PRESENT
#define CLOCK_HW_PRESENT 1
#endif

/* 設 1：拍鐘事件自動視為合法並換邊（沒有棋盤邏輯時單機測試用）；此時 Pop 永遠回傳 0。 */
#ifndef CLOCK_AUTO_CONFIRM
#define CLOCK_AUTO_CONFIRM 0
#endif

typedef enum {
    CLOCK_SETTING,
    CLOCK_BLACK_TURN,
    CLOCK_WHITE_TURN,
    CLOCK_PAUSED,
    CLOCK_GAME_OVER,
    CLOCK_SCORING_PENDING  /* Two consecutive passes; no winner yet. */
} ClockState;

/* 舊名稱保留給隊友（= Player 的值） */
#define CLOCK_NONE   PLAYER_NONE
#define CLOCK_BLACK  PLAYER_BLACK
#define CLOCK_WHITE  PLAYER_WHITE

void    Clock_Init(void);              /* 會啟動 Timer0 與 PEIE，不開 GIE */
void    Clock_ISR(void);               /* 放進全專案唯一的 __interrupt() 函式 */
void    Clock_Tick10ms(void);          /* ISR-safe；Clock_ISR() 已會呼叫，自備 tick 時才直接用 */
void    Clock_Task(void);              /* 主迴圈 */
uint8_t Clock_PopPressEvent(void);     /* PLAYER_NONE / PLAYER_BLACK / PLAYER_WHITE（只在對應回合產生） */
/* Board calls ConfirmPass with the matching player; returns 1 if accepted.
 * On success, caller must also call rule_pass() to release simple ko. */
uint8_t Clock_ConfirmPass(uint8_t player);
/* Optional: only the integrated board enables this after Clock_Init(),
 * before enabling interrupts. Clock_Init() restores original clock mode. */
void Clock_EnableGoMode(void);
/* Optional scoring mode; only go_board.X enables it after Go mode. */
#define CLOCK_SCORE_BLACK_WIN_MIN 44u
void Clock_EnableScoring(void);
uint8_t Clock_ScoringUpdate(uint8_t black2, uint8_t white2);
uint8_t Clock_ScoringConfirm(uint8_t player);
uint8_t Clock_ScoringResume(void);
uint8_t Clock_ScoringFinal(void);

/* Explicit, already-confirmed resignation (also usable by future UART code). */
uint8_t Clock_Resign(uint8_t player);
uint8_t Clock_GetPassCount(void);
void    Clock_ConfirmSwitchTurn(void); /* 合法：換邊 */
void    Clock_RejectMove(void);        /* 違規：違規音 + LCD 第 2 行 1.5 s，不換邊 */
uint8_t Clock_GetState(void);          /* ClockState */
uint8_t Clock_IsRunning(void);         /* 1 = BLACK/WHITE_TURN（可落子） */
uint8_t Clock_GetTurn(void);           /* Player；PAUSED 時回傳暫停前那方 */
uint8_t Clock_GetWinner(void);         /* GAME_OVER 時的勝方 Player，否則 PLAYER_NONE */
const PlayerTimer_t *Clock_GetPlayerTimer(uint8_t player);   /* PLAYER_BLACK / PLAYER_WHITE */

#endif /* CHESS_CLOCK_H */
