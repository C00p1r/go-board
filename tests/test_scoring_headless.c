#include <stdio.h>
#include "chess_clock.h"
static int fail,checks;
#define CHECK(x) do{++checks;if(!(x)){++fail;printf("FAIL line %d: %s\n",__LINE__,#x);}}while(0)
int main(void) {
    Clock_Init(); Clock_EnableGoMode();Clock_EnableScoring();
    CHECK(!Clock_ScoringConfirm(PLAYER_BLACK));
    CHECK(Clock_ConfirmPass(PLAYER_BLACK));CHECK(Clock_ConfirmPass(PLAYER_WHITE));
    CHECK(Clock_GetState()==CLOCK_SCORING_PENDING&&!Clock_IsRunning());CHECK(!Clock_ScoringConfirm(PLAYER_BLACK));
    CHECK(Clock_ScoringUpdate(80,82));CHECK(Clock_ScoringConfirm(PLAYER_WHITE));CHECK(Clock_ScoringUpdate(82,80));
    CHECK(Clock_ScoringConfirm(PLAYER_BLACK));CHECK(!Clock_ScoringFinal());CHECK(Clock_ScoringResume());
    CHECK(Clock_GetTurn()==PLAYER_BLACK&&Clock_GetPassCount()==0&&Clock_IsRunning());
    Clock_ConfirmSwitchTurn();CHECK(Clock_ConfirmPass(PLAYER_WHITE));CHECK(Clock_ConfirmPass(PLAYER_BLACK));CHECK(Clock_ScoringResume());CHECK(Clock_GetTurn()==PLAYER_WHITE);
    CHECK(Clock_ConfirmPass(PLAYER_WHITE));CHECK(Clock_ConfirmPass(PLAYER_BLACK));CHECK(Clock_ScoringUpdate(88,74));
    CHECK(Clock_ScoringConfirm(PLAYER_WHITE));CHECK(Clock_ScoringConfirm(PLAYER_BLACK));CHECK(Clock_ScoringFinal()&&Clock_GetWinner()==PLAYER_BLACK);CHECK(!Clock_ScoringResume());
    Clock_Init(); Clock_EnableGoMode(); Clock_EnableScoring();
    CHECK(Clock_ConfirmPass(PLAYER_BLACK));CHECK(Clock_ConfirmPass(PLAYER_WHITE));
    CHECK(Clock_ScoringUpdate(80,80)); CHECK(!Clock_ScoringUpdate(88,76)); CHECK(!Clock_ScoringUpdate(87,75));
    CHECK(Clock_ScoringUpdate(86,20)); CHECK(Clock_ScoringConfirm(PLAYER_BLACK));CHECK(Clock_ScoringConfirm(PLAYER_WHITE));
    CHECK(Clock_ScoringFinal()&&Clock_GetWinner()==PLAYER_WHITE);
    Clock_Init();CHECK(!Clock_ScoringFinal()&&Clock_GetWinner()==PLAYER_NONE&&Clock_IsRunning());
    Clock_EnableGoMode(); CHECK(Clock_ConfirmPass(PLAYER_BLACK));CHECK(Clock_ConfirmPass(PLAYER_WHITE));CHECK(!Clock_ScoringUpdate(2,13));
    printf("SCORING HEADLESS: %d checks, %d failed.\n",checks,fail);return fail?1:0;
}
