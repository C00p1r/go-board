#include <assert.h>
#include <stdio.h>
#include "chess_clock.h"
int main(void) {
    Clock_Init(); Clock_EnableGoMode(); assert(Clock_GetTurn()==PLAYER_BLACK);
    assert(!Clock_ConfirmPass(PLAYER_WHITE));
    assert(Clock_ConfirmPass(PLAYER_BLACK));
    assert(Clock_GetPassCount()==1 && Clock_GetTurn()==PLAYER_WHITE);
    Clock_RejectMove(); assert(Clock_GetPassCount()==1);
    Clock_ConfirmSwitchTurn(); assert(Clock_GetPassCount()==0 && Clock_GetTurn()==PLAYER_BLACK);
    assert(Clock_ConfirmPass(PLAYER_BLACK) && Clock_ConfirmPass(PLAYER_WHITE));
    assert(Clock_GetState()==CLOCK_SCORING_PENDING && !Clock_IsRunning() && Clock_GetWinner()==PLAYER_NONE);
    Clock_ConfirmSwitchTurn(); assert(Clock_GetState()==CLOCK_SCORING_PENDING);
    assert(!Clock_Resign(PLAYER_BLACK));
    puts("PASS headless pass / scoring pending");
    Clock_Init(); Clock_EnableGoMode(); assert(!Clock_Resign(PLAYER_WHITE));
    assert(Clock_Resign(PLAYER_BLACK));
    assert(Clock_GetState()==CLOCK_GAME_OVER && Clock_GetWinner()==PLAYER_WHITE && !Clock_IsRunning());
    Clock_ConfirmSwitchTurn(); assert(Clock_GetWinner()==PLAYER_WHITE);
    Clock_Init(); Clock_EnableGoMode(); Clock_ConfirmSwitchTurn(); assert(Clock_Resign(PLAYER_WHITE) && Clock_GetWinner()==PLAYER_BLACK);
    puts("PASS headless resign / reset");
    Clock_Init(); /* Default restored, even after an earlier enabled game. */
    assert(!Clock_ConfirmPass(PLAYER_BLACK) && !Clock_Resign(PLAYER_BLACK));
    Clock_ConfirmSwitchTurn(); assert(Clock_GetTurn()==PLAYER_WHITE);
    assert(Clock_IsRunning() && Clock_GetWinner()==PLAYER_NONE && !Clock_GetPassCount());
    puts("PASS headless legacy mode / init isolation");
    return 0;
}
