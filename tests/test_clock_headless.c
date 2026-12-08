/*
 * tests/test_clock_headless.c — 沒有棋鐘硬體時的替身（CLOCK_HW_PRESENT=0）
 * 確認燈條/搖桿組單獨測試時：一開機就能下、黑先、合法換邊、違規不換。
 */
#include <stdio.h>
#include "chess_clock.h"

static int s_pass;
static int s_fail;

static void check(int ok, const char *what)
{
    if (ok) {
        s_pass++;
    } else {
        s_fail++;
        printf("  FAIL: %s\n", what);
    }
}

int main(void)
{
    printf("[unit] headless clock stand-in\n");
    Clock_Init();
    check(Clock_IsRunning() == 1u, "running right after init (no RB2 needed)");
    check(Clock_GetTurn() == PLAYER_BLACK, "black moves first");
    check(Clock_GetState() == CLOCK_BLACK_TURN, "state = BLACK_TURN");

    Clock_RejectMove();
    check(Clock_GetTurn() == PLAYER_BLACK, "illegal move keeps the turn");

    Clock_ConfirmSwitchTurn();
    check(Clock_GetTurn() == PLAYER_WHITE, "legal move -> white");
    Clock_Task();
    Clock_ISR();
    check(Clock_GetTurn() == PLAYER_WHITE, "Task/ISR do not change the turn");

    Clock_ConfirmSwitchTurn();
    check(Clock_GetTurn() == PLAYER_BLACK, "legal move -> black");
    check(Clock_PopPressEvent() == PLAYER_NONE, "no tap events");
    check(Clock_GetWinner() == PLAYER_NONE, "never game over");
    check(Clock_IsRunning() == 1u, "still running");

    printf("\n%d passed, %d failed\n", s_pass, s_fail);
    return s_fail == 0 ? 0 : 1;
}
