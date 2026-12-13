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
static int test_score_mode;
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
        unsigned before_state = Clock_GetState(), after_state;
        Clock_Tick10ms(); Clock_Task();
        if(test_go_mode && Clock_ConfirmPass(Clock_PopPressEvent())) rule_pass();
        after_state = Clock_GetState();
        if(test_score_mode && before_state != after_state) {
            if(after_state == CLOCK_SCORING_PENDING) {
                rule_score_begin();
                CHECK(Clock_ScoringUpdate(rule_score_black2(), rule_score_white2()));
            } else if(before_state == CLOCK_SCORING_PENDING) {
                if(Clock_ScoringFinal()) rule_score_commit(); else rule_score_clear();
            }
        }
    }
}
static void press(int b) { host_btn_down[b]=1; step(3); host_btn_down[b]=0; step(3); }
static void hold(int b,unsigned n) { host_btn_down[b]=1; step(n); host_btn_down[b]=0; step(3); }
static void init_mode(int go_mode) {
    memset((void *)host_btn_down,0,sizeof host_btn_down);
    memset(board,0,sizeof board); rule_reset_state();
    timeout_sounds=0; switch_sounds=0; Clock_Init();
    test_go_mode=go_mode; test_score_mode=0;
    if (go_mode) Clock_EnableGoMode();
}
static void init(void) { init_mode(1); Clock_EnableScoring(); test_score_mode=1; }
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

static void passes(void) { press(HOST_BTN_BLACK); press(HOST_BTN_WHITE); CHECK(Clock_GetState()==CLOCK_SCORING_PENDING); }
static void toggle(unsigned char x,unsigned char y) {
    CHECK(rule_score_toggle(x,y)); CHECK(Clock_ScoringUpdate(rule_score_black2(),rule_score_white2())); step(1);
}
int main(void) {
    PlayerTimer_t b,w;
    begin("two passes, frozen clocks, no early reset or ordinary moves"); start(); passes();
    CHECK(strcmp(lcd[0],"MARK DEAD STONES")==0 && shows(1,"OK B:N W:N RB3"));
    b=*Clock_GetPlayerTimer(PLAYER_BLACK); w=*Clock_GetPlayerTimer(PLAYER_WHITE);
    step(300); press(HOST_BTN_SET); CHECK(Clock_GetState()==CLOCK_SCORING_PENDING && play(0,0)==255);
    CHECK(same_timer(&b,Clock_GetPlayerTimer(PLAYER_BLACK))&&same_timer(&w,Clock_GetPlayerTimer(PLAYER_WHITE))); end();
    begin("both confirmations needed; repeated same side is not enough"); start(); passes();
    hold(HOST_BTN_BLACK,220); press(HOST_BTN_BLACK); CHECK(Clock_GetState()==CLOCK_SCORING_PENDING && strcmp(lcd[0],"MARK DEAD STONES")==0 && shows(1,"OK B:Y W:N RB3"));
    press(HOST_BTN_WHITE); CHECK(Clock_ScoringFinal() && Clock_GetWinner()==PLAYER_WHITE && shows(1,"WHITE WINS (RB2)"));
    CHECK(timeout_sounds==0 && !Clock_IsRunning() && !Clock_ScoringResume()); end();
    begin("dead marking invalidates both confirmations; commit only after agreement"); start();
    board[4][4]=WHITE; board[4][5]=WHITE; board[0][0]=BLACK; passes();
    press(HOST_BTN_WHITE); CHECK(shows(1,"OK B:N W:Y")); toggle(4,4);
    CHECK(strcmp(lcd[0],"MARK DEAD STONES")==0 && shows(1,"OK B:N W:N") && board[4][4]==WHITE && board[4][5]==WHITE);
    press(HOST_BTN_BLACK); CHECK(Clock_GetState()==CLOCK_SCORING_PENDING);
    press(HOST_BTN_WHITE); CHECK(Clock_ScoringFinal() && Clock_GetWinner()==PLAYER_BLACK && board[4][4]==EMPTY && board[4][5]==EMPTY && shows(1,"BLACK WINS (RB2)")); end();
    begin("RB3 dispute resumes original board and next turn with original timers"); start();
    CHECK(play(0,0)==MOVE_OK); board[4][4]=WHITE; press(HOST_BTN_WHITE); press(HOST_BTN_BLACK);
    CHECK(Clock_GetState()==CLOCK_SCORING_PENDING); b=*Clock_GetPlayerTimer(PLAYER_BLACK);w=*Clock_GetPlayerTimer(PLAYER_WHITE);
    toggle(4,4); press(HOST_BTN_BLACK); step(200); press(HOST_BTN_PAUSE);
    CHECK(Clock_IsRunning() && Clock_GetTurn()==PLAYER_WHITE && Clock_GetPassCount()==0 && board[4][4]==WHITE && !rule_score_dead(4,4));
    CHECK(same_timer(&b,Clock_GetPlayerTimer(PLAYER_BLACK)) && same_timer(&w,Clock_GetPlayerTimer(PLAYER_WHITE))); end();
    begin("44/37 wins for black; partial counts accepted, invalid counts rejected"); start(); passes();
    CHECK(Clock_ScoringUpdate(80,80) && !Clock_ScoringUpdate(88,76) && !Clock_ScoringUpdate(87,75) && !Clock_ScoringUpdate(0,164));
    CHECK(Clock_ScoringUpdate(88,74)); press(HOST_BTN_BLACK); press(HOST_BTN_WHITE);
    CHECK(Clock_ScoringFinal()&&Clock_GetWinner()==PLAYER_BLACK&&shows(0,"B:44 W:37")&&shows(1,"BLACK WINS (RB2)"));
    press(HOST_BTN_SET); CHECK(Clock_GetState()==CLOCK_SETTING&&!Clock_ScoringFinal());end();
    begin("43/38 is white win despite more black LEDs"); start(); passes();
    CHECK(Clock_ScoringUpdate(86,76)); press(HOST_BTN_WHITE); press(HOST_BTN_BLACK);
    CHECK(Clock_ScoringFinal()&&Clock_GetWinner()==PLAYER_WHITE&&shows(0,"B:43 W:38")&&shows(1,"WHITE WINS (RB2)"));end();
    begin("neutral points not counted on LCD; 44/10 wins black, 43/10 wins white"); start(); passes();
    CHECK(Clock_ScoringUpdate(88,20)); press(HOST_BTN_BLACK); press(HOST_BTN_WHITE);
    CHECK(Clock_ScoringFinal()&&Clock_GetWinner()==PLAYER_BLACK&&shows(0,"B:44 W:10")&&shows(1,"BLACK WINS (RB2)"));
    start(); passes(); CHECK(Clock_ScoringUpdate(86,20)); press(HOST_BTN_BLACK); press(HOST_BTN_WHITE);
    CHECK(Clock_ScoringFinal()&&Clock_GetWinner()==PLAYER_WHITE&&shows(0,"B:43 W:10")&&shows(1,"WHITE WINS (RB2)")); end();
    begin("regular pause and two-press resignation remain unchanged"); start();
    press(HOST_BTN_PAUSE); CHECK(Clock_GetState()==CLOCK_PAUSED); press(HOST_BTN_PAUSE); CHECK(Clock_IsRunning());
    press(HOST_BTN_SET); CHECK(shows(0,"BLACK RESIGN?")); b=*Clock_GetPlayerTimer(PLAYER_BLACK); step(100); CHECK(Clock_GetPlayerTimer(PLAYER_BLACK)->main_sec < b.main_sec);
    press(HOST_BTN_SET); CHECK(Clock_GetWinner()==PLAYER_WHITE&&!Clock_ScoringFinal()&&shows(1,"BY RESIGNATION"));end();
    begin("legacy clock still does not use scoring or resignation"); init_mode(0); Clock_EnableScoring(); press(HOST_BTN_SET);
    CHECK(Clock_IsRunning()&&!Clock_ScoringUpdate(2,3)&&!Clock_ScoringConfirm(PLAYER_BLACK));
    press(HOST_BTN_SET); CHECK(Clock_IsRunning()); press(HOST_BTN_BLACK);
#if CLOCK_AUTO_CONFIRM
    CHECK(Clock_GetTurn()==PLAYER_WHITE);
#else
    CHECK(Clock_PopPressEvent()==PLAYER_BLACK); Clock_ConfirmSwitchTurn(); CHECK(Clock_GetTurn()==PLAYER_WHITE);
#endif
    end();
    printf("SCORING CLOCK: %d/%d cases, %d checks, %d failed.\n",passed_cases,cases,checks,fail); return fail?1:0;
}
