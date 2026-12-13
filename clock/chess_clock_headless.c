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
static uint8_t s_pass_count;
static uint8_t s_go_mode;
static Player s_winner;
static uint8_t s_score_enabled, s_score_ready, s_score_mask, s_scored;
static uint8_t s_score_b2, s_score_w2;
static ClockState s_score_resume;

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

static void clear_scoring(void)
{
    s_score_ready = s_score_mask = s_scored = 0u;
    s_score_b2 = s_score_w2 = 0u;
}

void Clock_Init(void)
{
    s_score_enabled = 0u;
    clear_scoring();
    s_state = CLOCK_BLACK_TURN;
    s_go_mode = 0u;
    s_pass_count = 0u;
    s_winner = PLAYER_NONE;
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
    if (!Clock_IsRunning()) return;
    s_pass_count = 0u;
    s_state = turn_after(s_state);
}

uint8_t Clock_ConfirmPass(uint8_t player)
{
    if (!s_go_mode || !Clock_IsRunning() || player != Clock_GetTurn()) return 0u;
    s_pass_count++;
    if (s_pass_count >= 2u) {
        s_score_resume = turn_after(s_state);
        clear_scoring();
        s_state = CLOCK_SCORING_PENDING;
    }
    else s_state = turn_after(s_state);
    return 1u;
}

uint8_t Clock_Resign(uint8_t player)
{
    if (!s_go_mode || !Clock_IsRunning() || player != Clock_GetTurn()) return 0u;
    s_winner = player == PLAYER_BLACK ? PLAYER_WHITE : PLAYER_BLACK;
    s_state = CLOCK_GAME_OVER;
    return 1u;
}

void Clock_EnableGoMode(void)
{
    s_go_mode = 1u;
}

void Clock_EnableScoring(void)
{
    if (s_go_mode) s_score_enabled = 1u;
}

uint8_t Clock_ScoringUpdate(uint8_t black2, uint8_t white2)
{
    if (!s_score_enabled || s_state != CLOCK_SCORING_PENDING || black2 > 162u || white2 > 162u ||
        (black2 & 1u) || (white2 & 1u) || (unsigned int)black2 + white2 > 162u) return 0u;
    s_score_b2 = black2;
    s_score_w2 = white2;
    s_score_mask = 0u; /* Any change requires BOTH players to confirm again. */
    s_score_ready = 1u;
    return 1u;
}

uint8_t Clock_ScoringConfirm(uint8_t player)
{
    if (!s_score_enabled || !s_score_ready || s_state != CLOCK_SCORING_PENDING) return 0u;
    if (player == PLAYER_BLACK) s_score_mask |= 1u;
    else if (player == PLAYER_WHITE) s_score_mask |= 2u;
    else return 0u;
    if (s_score_mask == 3u) {
        s_winner = s_score_b2 >= 2u * CLOCK_SCORE_BLACK_WIN_MIN ? PLAYER_BLACK : PLAYER_WHITE;
        s_scored = 1u;
        s_state = CLOCK_GAME_OVER;
    }
    return 1u;
}

uint8_t Clock_ScoringResume(void)
{
    if (!s_score_enabled || s_state != CLOCK_SCORING_PENDING) return 0u;
    clear_scoring();
    s_pass_count = 0u;
    s_winner = PLAYER_NONE;
    s_state = s_score_resume;
    return 1u;
}

uint8_t Clock_ScoringFinal(void)
{
    return (s_state == CLOCK_GAME_OVER && s_scored) ? 1u : 0u;
}

uint8_t Clock_GetPassCount(void)
{
    return s_pass_count;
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
    return (s_state == CLOCK_BLACK_TURN || s_state == CLOCK_WHITE_TURN) ? 1u : 0u;
}

uint8_t Clock_GetTurn(void)
{
    return Clock_IsRunning() ? (uint8_t)player_of_turn(s_state) : (uint8_t)PLAYER_NONE;
}

uint8_t Clock_GetWinner(void)
{
    return (uint8_t)s_winner;
}

const PlayerTimer_t *Clock_GetPlayerTimer(uint8_t player)
{
    (void)player;
    return &s_untimed;
}

#endif /* !CLOCK_HW_PRESENT */
