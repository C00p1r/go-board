/*
 * chess_clock_headless.c — 沒有棋鐘硬體時的替身（CLOCK_HW_PRESENT = 0）
 *
 * 為什麼存在：燈條/搖桿組手上沒有 LCD、按鍵、蜂鳴器，但 go_board.X/main.c 的呼叫要和
 * 完整版一模一樣（不用 #if），所以保留同一組 API，只做「輪到誰」：
 *   開機 = 黑方回合 --合法落子--> 白方回合 --合法落子--> 黑方回合 …；違規不換邊。
 * 沒有計時、設定、暫停、終局、畫面與聲音；Clock_IsRunning() 永遠為 1。
 */
#include "chess_clock.h"

#if !CLOCK_HW_PRESENT

static ClockState    s_state;
static PlayerTimer_t s_untimed;        /* 沒有計時：全部為 0 */

static ClockState turn_after(ClockState state)
{
    switch (state) {
    case CLOCK_BLACK_TURN:
        return CLOCK_WHITE_TURN;
    default:
        return CLOCK_BLACK_TURN;
    }
}

static Player player_of_turn(ClockState state)
{
    switch (state) {
    case CLOCK_WHITE_TURN:
        return PLAYER_WHITE;
    default:
        return PLAYER_BLACK;
    }
}

void Clock_Init(void)
{
    s_state = CLOCK_BLACK_TURN;
}

void Clock_ISR(void)
{
}

void Clock_Tick10ms(void)
{
}

void Clock_Task(void)
{
}

uint8_t Clock_PopPressEvent(void)
{
    return (uint8_t)PLAYER_NONE;
}

void Clock_ConfirmSwitchTurn(void)
{
    s_state = turn_after(s_state);
}

void Clock_RejectMove(void)
{
}

uint8_t Clock_GetState(void)
{
    return (uint8_t)s_state;
}

uint8_t Clock_IsRunning(void)
{
    return 1u;
}

uint8_t Clock_GetTurn(void)
{
    return (uint8_t)player_of_turn(s_state);
}

uint8_t Clock_GetWinner(void)
{
    return (uint8_t)PLAYER_NONE;
}

const PlayerTimer_t *Clock_GetPlayerTimer(uint8_t player)
{
    (void)player;
    return &s_untimed;
}

#endif /* !CLOCK_HW_PRESENT */
