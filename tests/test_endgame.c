/* Host integration test: real clock FSM, rules, button debounce, timers and LCD
 * formatting, fake PIC inputs / LCD transport / buzzer. No PIC required. */
#include <stdio.h>
#include <string.h>
#include "chess_clock.h"
#include "hw_config.h"
#include "lcd_i2c.h"
#include "buzzer.h"
#include "rules.h"

unsigned char board[BOARD_H][BOARD_W];
static char lcd[2][17];
static int fail, checks, passed_cases, cases, before;
static int timeout_sounds, switch_sounds;
static int test_go_mode;
#define CHECK(x) do { ++checks; if (!(x)) { ++fail; printf("FAIL line %d: %s\n", __LINE__, #x); } } while(0)
static void begin(const char *name) { ++cases; before=fail; printf("%02d %s: ",cases,name); }
static void end(void) { if (fail==before) { ++passed_cases; puts("PASS"); } else puts("FAIL"); }

bool LCD_Init(void) { memset(lcd,0,sizeof lcd); return true; }
bool LCD_WriteLine(uint8_t r,const char *s) { if(r>=2 || strlen(s)!=16) { ++fail; return false; } memcpy(lcd[r],s,17); return true; }
void LCD_Clear(void) {}
void LCD_SetCursor(uint8_t r,uint8_t c) { (void)r; (void)c; }
void LCD_Print(const char *s) { (void)s; }
void Buzzer_Init(void) {}
void Buzzer_Tick10ms(void) {}
void Buzzer_ISR(void) {}
void Buzzer_Stop(void) {}
bool Buzzer_IsBusy(void) { return false; }
void Buzzer_Play(uint16_t f,uint16_t ms) { (void)f; (void)ms; }
void Buzzer_PlaySwitch(void) { ++switch_sounds; }
void Buzzer_PlayCountdown(void) {}
void Buzzer_PlayIllegalMove(void) {}
void Buzzer_PlayTimeout(void) { ++timeout_sounds; }

static void step(unsigned n) {
    while(n--) {
        Clock_Tick10ms(); Clock_Task();
        if(test_go_mode && Clock_ConfirmPass(Clock_PopPressEvent())) rule_pass();
    }
}
static void press(int b) { host_btn_down[b]=1; step(3); host_btn_down[b]=0; step(3); }
static void hold(int b,unsigned n) { host_btn_down[b]=1; step(n); host_btn_down[b]=0; step(3); }
static void init_mode(int go_mode) {
    memset((void *)host_btn_down,0,sizeof host_btn_down);
    memset(board,0,sizeof board); rule_reset_state();
    timeout_sounds=0; switch_sounds=0; Clock_Init();
    test_go_mode=go_mode;
    if (go_mode) Clock_EnableGoMode();
}
static void init(void) { init_mode(1); }
static void start(void) { init(); press(HOST_BTN_SET); CHECK(Clock_GetTurn()==PLAYER_BLACK && Clock_IsRunning()); }
static unsigned char play(unsigned char x,unsigned char y) {
    unsigned char r;
    if(!Clock_IsRunning()) return 255;
    r=rule_play(x,y,Clock_GetTurn());
    if(r==MOVE_OK) Clock_ConfirmSwitchTurn(); else Clock_RejectMove();
    step(1); return r;
}
static int same_timer(const PlayerTimer_t *a,const PlayerTimer_t *b) {
    return a->main_sec==b->main_sec && a->byo_sec==b->byo_sec &&
           a->byo_times==b->byo_times && a->in_byoyomi==b->in_byoyomi;
}
static int shows(int r,const char *s) { return strncmp(lcd[r],s,strlen(s))==0; }

int main(void) {
    PlayerTimer_t b,w;
    unsigned char snapshot[BOARD_H][BOARD_W];
    begin("pass clears ko, preserves board and captures"); start();
    board[1][2]=WHITE; captured[BLACK]=3; ko_p=18; memcpy(snapshot,board,sizeof board);
    press(HOST_BTN_BLACK);
    CHECK(Clock_GetTurn()==PLAYER_WHITE && Clock_GetPassCount()==1);
    CHECK(ko_p==RULE_NO_KO && captured[BLACK]==3 && !memcmp(board,snapshot,sizeof board)); end();

    begin("opponent key ignored, held key emits only one pass"); start();
    press(HOST_BTN_WHITE); CHECK(Clock_GetPassCount()==0 && Clock_GetTurn()==PLAYER_BLACK);
    hold(HOST_BTN_BLACK,300); CHECK(Clock_GetPassCount()==1 && Clock_GetTurn()==PLAYER_WHITE); end();

    begin("legal move resets consecutive passes; illegal move does not"); start();
    board[0][0]=BLACK; press(HOST_BTN_BLACK);
    CHECK(play(0,0)==MOVE_OCCUPIED && Clock_GetPassCount()==1 && Clock_GetTurn()==PLAYER_WHITE);
    CHECK(play(1,1)==MOVE_OK && Clock_GetPassCount()==0 && Clock_GetTurn()==PLAYER_BLACK); end();

    begin("two passes freeze clocks and preserve board, no winner"); start();
    CHECK(play(4,4)==MOVE_OK); press(HOST_BTN_WHITE); press(HOST_BTN_BLACK);
    CHECK(Clock_GetState()==CLOCK_SCORING_PENDING && !Clock_IsRunning());
    CHECK(Clock_GetWinner()==PLAYER_NONE && Clock_GetPassCount()==2 && board[4][4]==BLACK);
    b=*Clock_GetPlayerTimer(PLAYER_BLACK); w=*Clock_GetPlayerTimer(PLAYER_WHITE);
    step(500); press(HOST_BTN_BLACK); press(HOST_BTN_WHITE); press(HOST_BTN_PAUSE);
    CHECK(same_timer(&b,Clock_GetPlayerTimer(PLAYER_BLACK)));
    CHECK(same_timer(&w,Clock_GetPlayerTimer(PLAYER_WHITE)));
    CHECK(play(0,0)==255 && Clock_GetState()==CLOCK_SCORING_PENDING && shows(0,"WAIT FOR SCORE"));
    CHECK(!Clock_ConfirmPass(PLAYER_BLACK) && !Clock_Resign(PLAYER_BLACK));
    press(HOST_BTN_SET); CHECK(Clock_GetState()==CLOCK_SETTING && Clock_GetPassCount()==0); end();

    begin("pass in byo-yomi resets period as a legal turn"); start(); step(1200);
    b=*Clock_GetPlayerTimer(PLAYER_BLACK); CHECK(b.in_byoyomi && b.byo_sec<10);
    press(HOST_BTN_BLACK); CHECK(Clock_GetPlayerTimer(PLAYER_BLACK)->byo_sec==10);
    CHECK(Clock_GetPlayerTimer(PLAYER_BLACK)->byo_times==b.byo_times); end();

    begin("initial start hold ignored; first RB2 press opens prompt; hold never confirms"); init();
    hold(HOST_BTN_SET,220); CHECK(Clock_IsRunning() && Clock_GetTurn()==PLAYER_BLACK);
    host_btn_down[HOST_BTN_SET]=1; step(3);
    CHECK(!Clock_IsRunning() && shows(0,"BLACK RESIGN?") && Clock_GetWinner()==PLAYER_NONE);
    step(220); CHECK(Clock_GetState()==CLOCK_BLACK_TURN && Clock_GetWinner()==PLAYER_NONE);
    host_btn_down[HOST_BTN_SET]=0; step(3);
    CHECK(shows(0,"BLACK RESIGN?") && Clock_GetWinner()==PLAYER_NONE);
    press(HOST_BTN_PAUSE); CHECK(Clock_IsRunning()); end();

    begin("black resign prompt, cancel, timer continues, no move during prompt"); start();
    press(HOST_BTN_SET); CHECK(!Clock_IsRunning() && Clock_GetState()==CLOCK_BLACK_TURN);
    CHECK(shows(0,"BLACK RESIGN?") && shows(1,"RB2 OK RB3 BACK"));
    b=*Clock_GetPlayerTimer(PLAYER_BLACK); step(100);
    CHECK(Clock_GetPlayerTimer(PLAYER_BLACK)->main_sec<b.main_sec);
    CHECK(play(2,2)==255 && !Clock_ConfirmPass(PLAYER_BLACK));
    press(HOST_BTN_PAUSE); CHECK(Clock_IsRunning() && Clock_GetTurn()==PLAYER_BLACK && Clock_GetWinner()==PLAYER_NONE); end();

    begin("confirmed black resignation: white wins, frozen clocks, LCD"); start();
    press(HOST_BTN_SET); press(HOST_BTN_SET);
    CHECK(Clock_GetState()==CLOCK_GAME_OVER && Clock_GetWinner()==PLAYER_WHITE && !Clock_IsRunning());
    CHECK(shows(0,"WHITE WINS") && shows(1,"BY RESIGNATION") && timeout_sounds==0);
    b=*Clock_GetPlayerTimer(PLAYER_BLACK); w=*Clock_GetPlayerTimer(PLAYER_WHITE); step(500);
    CHECK(same_timer(&b,Clock_GetPlayerTimer(PLAYER_BLACK)));
    CHECK(same_timer(&w,Clock_GetPlayerTimer(PLAYER_WHITE)));
    CHECK(play(1,1)==255 && !Clock_ConfirmPass(PLAYER_WHITE));
    press(HOST_BTN_SET); CHECK(Clock_GetState()==CLOCK_SETTING && Clock_GetWinner()==PLAYER_NONE); end();

    begin("confirmed white resignation: black wins"); start(); CHECK(play(4,4)==MOVE_OK);
    press(HOST_BTN_SET); CHECK(shows(0,"WHITE RESIGN?")); press(HOST_BTN_SET);
    CHECK(Clock_GetWinner()==PLAYER_BLACK && shows(0,"BLACK WINS")); end();

    begin("timeout during resignation prompt remains timeout"); start();
    press(HOST_BTN_SET); step(3500);
    CHECK(Clock_GetState()==CLOCK_GAME_OVER && Clock_GetWinner()==PLAYER_WHITE && timeout_sounds==1);
    CHECK(shows(0,"** TIME OUT!") && !shows(1,"BY RESIGNATION")); end();

    begin("pause/resume preserves pass count; reset clears state"); start();
    press(HOST_BTN_BLACK); press(HOST_BTN_PAUSE);
    CHECK(Clock_GetState()==CLOCK_PAUSED && Clock_GetPassCount()==1);
    press(HOST_BTN_WHITE); CHECK(Clock_GetPassCount()==1);
    press(HOST_BTN_PAUSE); CHECK(Clock_IsRunning() && Clock_GetTurn()==PLAYER_WHITE);
    press(HOST_BTN_PAUSE); hold(HOST_BTN_SET,220);
    CHECK(Clock_GetState()==CLOCK_SETTING && Clock_GetPassCount()==0);
    ko_p=9; captured[BLACK]=9; captured[WHITE]=2; rule_reset_state();
    CHECK(ko_p==RULE_NO_KO && !captured[BLACK] && !captured[WHITE]); end();

    begin("wrong player and stale long event after cancellation"); start();
    CHECK(!Clock_Resign(PLAYER_WHITE) && !Clock_ConfirmPass(PLAYER_WHITE));
    host_btn_down[HOST_BTN_SET]=1; step(5); CHECK(!Clock_IsRunning() && shows(0,"BLACK RESIGN?"));
    press(HOST_BTN_PAUSE); CHECK(Clock_IsRunning());
    CHECK(play(0,0)==MOVE_OK); step(220);
    CHECK(Clock_IsRunning() && Clock_GetTurn()==PLAYER_WHITE && Clock_GetWinner()==PLAYER_NONE);
    host_btn_down[HOST_BTN_SET]=0; step(3);
    press(HOST_BTN_SET); CHECK(shows(0,"WHITE RESIGN?")); end();

    begin("legacy clock: RB2 press and hold do not enter resign prompt"); init_mode(0);
    press(HOST_BTN_SET); press(HOST_BTN_SET); hold(HOST_BTN_SET,220);
    CHECK(Clock_IsRunning() && Clock_GetTurn()==PLAYER_BLACK && Clock_GetWinner()==PLAYER_NONE);
    CHECK(!shows(0,"BLACK RESIGN?") && !Clock_Resign(PLAYER_BLACK));
    CHECK(!Clock_ConfirmPass(PLAYER_BLACK) && Clock_GetPassCount()==0); end();

    begin("legacy clock: matching tap retains manual or automatic confirm contract"); init_mode(0);
    press(HOST_BTN_SET); press(HOST_BTN_WHITE);
    CHECK(Clock_GetTurn()==PLAYER_BLACK && Clock_PopPressEvent()==PLAYER_NONE);
    press(HOST_BTN_BLACK);
#if CLOCK_AUTO_CONFIRM
    CHECK(Clock_GetTurn()==PLAYER_WHITE && Clock_PopPressEvent()==PLAYER_NONE);
    press(HOST_BTN_WHITE);
#else
    CHECK(Clock_GetTurn()==PLAYER_BLACK && Clock_PopPressEvent()==PLAYER_BLACK);
    Clock_RejectMove(); CHECK(Clock_GetTurn()==PLAYER_BLACK);
    press(HOST_BTN_BLACK); CHECK(Clock_PopPressEvent()==PLAYER_BLACK);
    Clock_ConfirmSwitchTurn(); CHECK(Clock_GetTurn()==PLAYER_WHITE);
    press(HOST_BTN_WHITE); CHECK(Clock_PopPressEvent()==PLAYER_WHITE);
    Clock_ConfirmSwitchTurn();
#endif
    CHECK(Clock_GetTurn()==PLAYER_BLACK && Clock_GetPassCount()==0); end();

    begin("legacy clock: pause/resume and long reset unchanged"); init_mode(0);
    press(HOST_BTN_SET); press(HOST_BTN_PAUSE); CHECK(Clock_GetState()==CLOCK_PAUSED);
    press(HOST_BTN_SET); CHECK(Clock_GetState()==CLOCK_PAUSED);
    press(HOST_BTN_PAUSE); CHECK(Clock_GetTurn()==PLAYER_BLACK && Clock_IsRunning());
    press(HOST_BTN_PAUSE); hold(HOST_BTN_SET,220); CHECK(Clock_GetState()==CLOCK_SETTING);
    press(HOST_BTN_SET); CHECK(Clock_GetTurn()==PLAYER_BLACK && Clock_IsRunning()); end();

    printf("ENDGAME: %d/%d cases passed; %d checks, %d failed.\n",passed_cases,cases,checks,fail);
    return fail?1:0;
}
