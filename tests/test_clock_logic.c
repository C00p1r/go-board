/*
 * tests/test_clock_logic.c — 在 PC 上以 gcc 測試棋鐘純邏輯與 FSM（硬體以 stub 取代）
 *
 * 編譯/執行：sh tests/run_tests.sh
 *
 * 測試直接呼叫真正的 Clock_Tick10ms()/Clock_Task()（含按鍵防彈跳），
 * LCD_WriteLine / Buzzer_* 由本檔的 stub 記錄下來比對。
 */
#include <stdio.h>
#include <string.h>
#include "hw_config.h"
#include "chess_clock.h"
#include "player_timer.h"
#include "clock_display.h"
#include "clock_setting.h"
#include "buttons.h"
#include "lcd_i2c.h"
#include "buzzer.h"

/* ------------------------------------------------------------------ stubs */
static char     lcd[2][17];
static int      lcd_bad_len;
static int      lcd_writes[2];
static uint16_t last_freq, last_ms;
static int      n_switch, n_countdown, n_illegal, n_timeout;

bool LCD_Init(void) { memset(lcd, ' ', sizeof(lcd)); lcd[0][16] = lcd[1][16] = 0; return true; }
void LCD_Clear(void) {}
void LCD_SetCursor(uint8_t r, uint8_t c) { (void)r; (void)c; }
void LCD_Print(const char *s) { (void)s; }
bool LCD_WriteLine(uint8_t row, const char *t)
{
    lcd_writes[row & 1u]++;
    if (strlen(t) != 16u) {
        lcd_bad_len++;
    }
    memcpy(lcd[row & 1u], t, 16);
    lcd[row & 1u][16] = 0;
    return true;
}
void Buzzer_Init(void) {}
void Buzzer_Tick10ms(void) {}
void Buzzer_ISR(void) {}
void Buzzer_Stop(void) {}
bool Buzzer_IsBusy(void) { return false; }
void Buzzer_Play(uint16_t f, uint16_t ms) { last_freq = f; last_ms = ms; }
void Buzzer_PlaySwitch(void)      { n_switch++;    Buzzer_Play(2000, 80); }
void Buzzer_PlayCountdown(void)   { n_countdown++; Buzzer_Play(1500, 100); }
void Buzzer_PlayIllegalMove(void) { n_illegal++;   Buzzer_Play(500, 150); }
void Buzzer_PlayTimeout(void)     { n_timeout++;   Buzzer_Play(400, 1500); }

/* ------------------------------------------------------------------ mini test framework */
static int g_pass, g_fail;
#define CHECK(cond) do { if (cond) { g_pass++; } else { g_fail++; \
    printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_STR(a, b) do { if (strcmp((a), (b)) == 0) { g_pass++; } else { g_fail++; \
    printf("  FAIL %s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, (a), (b)); } } while (0)

/* ------------------------------------------------------------------ harness */
enum { B_BLACK = HOST_BTN_BLACK, B_WHITE = HOST_BTN_WHITE, B_SET = HOST_BTN_SET, B_PAUSE = HOST_BTN_PAUSE };
static int board_illegal_next;   /* 1：下一次拍鐘判違規 */
static long g_ticks;
static int  g_taps_popped;

static void step(int n)
{
    while (n-- > 0) {
        uint8_t ev;
        Clock_Tick10ms();        /* 模擬 ISR */
        Clock_Task();            /* 模擬主迴圈 */
        ev = Clock_PopPressEvent();
        if (ev) {
            g_taps_popped++;
            if (board_illegal_next) {
                board_illegal_next = 0;
                Clock_RejectMove();
            } else {
                Clock_ConfirmSwitchTurn();
            }
        }
        g_ticks++;
    }
}

/* 按下 3 tick（第 2 個 tick 防彈跳成立）、放開 3 tick；共 60 ms */
static void press(int b)
{
    host_btn_down[b] = 1;
    step(3);
    host_btn_down[b] = 0;
    step(3);
}

static void hold(int b, int ticks)
{
    host_btn_down[b] = 1;
    step(ticks);
    host_btn_down[b] = 0;
    step(3);
}

static void reset_all(void)
{
    memset((void *)host_btn_down, 0, sizeof(host_btn_down));
    n_switch = n_countdown = n_illegal = n_timeout = 0;
    board_illegal_next = 0;
    Clock_Init();
    step(3);
}

/* 在 SETTING（選取 MAIN TIME）時，從目前值往右按指定次數設定三個欄位，最後回到 MAIN TIME。
 * 開機預設 10 s / 10 s / 2；主時間清單 10s,1m,5m,10m,20m；秒數 10,20,30；次數 1,2,3 */
static void configure(int main_steps, int byo_sec_steps, int count_steps)
{
    int i;
    for (i = 0; i < main_steps; i++) press(B_BLACK);
    press(B_PAUSE);
    for (i = 0; i < byo_sec_steps; i++) press(B_BLACK);
    press(B_PAUSE);
    for (i = 0; i < count_steps; i++) press(B_BLACK);
    press(B_PAUSE);
}

/* 5 分 + 10 秒 x3（原本測試用的組合） */
static void select_five_minutes(void)
{
    configure(2, 0, 1);
}

/* ------------------------------------------------------------------ tests */
static void test_pure_timer(void)
{
    static const TimeControl demo = { .main_sec = 3u, .byo_len_sec = 10u, .byo_times = 2u };
    static const TimeControl five = { .main_sec = 300u, .byo_len_sec = 10u, .byo_times = 3u };
    static const TimeControl no_byo = { .main_sec = 1u, .byo_len_sec = 10u, .byo_times = 0u };
    PlayerTimer_t t;
    int i;
    TimerResult r;
    printf("[pure] PlayerTimer\n");

    PlayerTimer_Load(&t, &demo);
    CHECK(PlayerTimer_Tick1s(&t, &demo) == TIMER_NO_EVENT && t.main_sec == 2);
    CHECK(PlayerTimer_Tick1s(&t, &demo) == TIMER_NO_EVENT && t.main_sec == 1);
    r = PlayerTimer_Tick1s(&t, &demo);
    CHECK(r == TIMER_ENTERED_BYOYOMI && PlayerTimer_InByoyomi(&t) && t.byo_sec == 10 && t.byo_times == 2);

    for (i = 9; i >= 6; i--) {
        CHECK(PlayerTimer_Tick1s(&t, &demo) == TIMER_NO_EVENT && t.byo_sec == i);
    }
    for (i = 5; i >= 1; i--) {
        CHECK(PlayerTimer_Tick1s(&t, &demo) == TIMER_COUNTDOWN && t.byo_sec == i);
    }
    r = PlayerTimer_Tick1s(&t, &demo);
    CHECK(r == TIMER_PERIOD_USED && t.byo_times == 1 && t.byo_sec == 10);

    PlayerTimer_Tick1s(&t, &demo);
    PlayerTimer_Tick1s(&t, &demo);
    CHECK(t.byo_sec == 8);
    PlayerTimer_OnLegalMove(&t, &demo);
    CHECK(t.byo_sec == 10 && t.byo_times == 1);

    for (i = 0; i < 9; i++) {
        PlayerTimer_Tick1s(&t, &demo);
    }
    CHECK(t.byo_sec == 1);
    CHECK(PlayerTimer_Tick1s(&t, &demo) == TIMER_TIMEOUT);

    PlayerTimer_Load(&t, &five);
    PlayerTimer_OnLegalMove(&t, &five);
    CHECK(t.main_sec == 300 && !PlayerTimer_InByoyomi(&t));

    PlayerTimer_Load(&t, &no_byo);
    CHECK(PlayerTimer_Tick1s(&t, &no_byo) == TIMER_TIMEOUT);
}

static void test_format_examples(void)
{
    static const TimeControl five = { .main_sec = 300u, .byo_len_sec = 10u, .byo_times = 3u };
    static const TimeControl demo = { .main_sec = 15u, .byo_len_sec = 10u, .byo_times = 2u };
    static const TimeControl at292 = { .main_sec = 292u, .byo_len_sec = 10u, .byo_times = 3u };
    static const TimeControl at195 = { .main_sec = 195u, .byo_len_sec = 10u, .byo_times = 3u };
    static const TimeControl at285 = { .main_sec = 285u, .byo_len_sec = 10u, .byo_times = 3u };
    char a[DISPLAY_LINE_SIZE], b[DISPLAY_LINE_SIZE];
    PlayerTimer_t blk, wht;
    printf("[pure] LCD formats vs docs/03\n");

    Display_FormatSetting(a, b, &five, SETTING_FIELD_MAIN_TIME);
    CHECK_STR(a, "MAIN TIME[05:00]");
    CHECK_STR(b, "BYO  10s  x  3  ");
    Display_FormatSetting(a, b, &demo, SETTING_FIELD_BYO_SEC);
    CHECK_STR(a, "MAIN TIME 00:15 ");
    CHECK_STR(b, "BYO [10s] x  2  ");
    Display_FormatSetting(a, b, &demo, SETTING_FIELD_BYO_COUNT);
    CHECK_STR(b, "BYO  10s  x [2] ");
    {
        static const TimeControl twenty = { .main_sec = 1200u, .byo_len_sec = 30u, .byo_times = 1u };
        Display_FormatSetting(a, b, &twenty, SETTING_FIELD_MAIN_TIME);
        CHECK_STR(a, "MAIN TIME[20:00]");
        CHECK_STR(b, "BYO  30s  x  1  ");
    }

    PlayerTimer_Load(&blk, &at292);
    PlayerTimer_Load(&wht, &five);
    Display_FormatPlayerLine(a, PLAYER_BLACK, true, &blk, &five);
    Display_FormatPlayerLine(b, PLAYER_WHITE, false, &wht, &five);
    CHECK_STR(a, ">B 04:52 [3x10s]");
    CHECK_STR(b, " W 05:00 [3x10s]");

    blk.in_byoyomi = 1; blk.main_sec = 0; blk.byo_sec = 7; blk.byo_times = 2;
    PlayerTimer_Load(&wht, &at195);
    Display_FormatPlayerLine(a, PLAYER_BLACK, true, &blk, &five);
    Display_FormatPlayerLine(b, PLAYER_WHITE, false, &wht, &five);
    CHECK_STR(a, ">B BYO:07s [2]  ");
    CHECK_STR(b, " W 03:15 [3x10s]");

    Display_FormatIllegal(b);
    CHECK_STR(b, "!! ILLEGAL MOVE!");

    PlayerTimer_Load(&blk, &at285);
    PlayerTimer_Load(&wht, &five);
    Display_FormatPausedLine(a, PLAYER_BLACK, &blk, DISPLAY_ROW_TOP);
    Display_FormatPausedLine(b, PLAYER_WHITE, &wht, DISPLAY_ROW_BOTTOM);
    CHECK_STR(a, "B 04:45  PAUSED ");
    CHECK_STR(b, "W 05:00  RB3:GO ");
    blk.in_byoyomi = 1; blk.byo_sec = 7; blk.byo_times = 2;
    Display_FormatPausedLine(a, PLAYER_BLACK, &blk, DISPLAY_ROW_TOP);
    CHECK_STR(a, "B 07s[2] PAUSED ");

    Display_FormatGameOver(a, b, PLAYER_WHITE);
    CHECK_STR(a, "** TIME OUT! ** ");
    CHECK_STR(b, "WHITE WINS (RB2)");
    Display_FormatGameOver(a, b, PLAYER_BLACK);
    CHECK_STR(b, "BLACK WINS (RB2)");
}

/* 按鍵模組直接測（不經過棋鐘） */
static int take_after(int ticks)
{
    int i;
    uint8_t ev = 0;
    for (i = 0; i < ticks; i++) {
        Buttons_Tick10ms();
        ev |= Buttons_TakeEvents();
    }
    return ev;
}

static void test_buttons(void)
{
    int ev;
    printf("[unit] buttons debounce / long press\n");
    memset((void *)host_btn_down, 0, sizeof(host_btn_down));
    Buttons_Init();

    host_btn_down[B_BLACK] = 1;                   /* 只按 1 個取樣：彈跳，不算 */
    ev = take_after(1);
    host_btn_down[B_BLACK] = 0;
    ev |= take_after(3);
    CHECK(ev == BUTTON_EVENT_NONE);

    host_btn_down[B_BLACK] = 1;                   /* 2 個取樣 → 一次按下事件，按住不重複 */
    ev = take_after(1);
    CHECK(ev == BUTTON_EVENT_NONE);
    ev = take_after(1);
    CHECK(ev == BUTTON_EVENT_BLACK_PRESS);
    ev = take_after(50);
    CHECK(ev == BUTTON_EVENT_NONE);               /* 黑鍵沒有長按事件 */
    CHECK(take_after(250) == BUTTON_EVENT_NONE);

    host_btn_down[B_BLACK] = 0;                   /* 放開 1 個取樣又按回：不算新的按下 */
    ev = take_after(1);
    host_btn_down[B_BLACK] = 1;
    ev |= take_after(5);
    CHECK(ev == BUTTON_EVENT_NONE);
    host_btn_down[B_BLACK] = 0;                   /* 真正放開再按 → 新事件 */
    take_after(2);
    host_btn_down[B_BLACK] = 1;
    CHECK(take_after(2) == BUTTON_EVENT_BLACK_PRESS);
    host_btn_down[B_BLACK] = 0;
    take_after(3);

    host_btn_down[B_SET] = 1;                     /* 長按：第 200 個按住 tick 觸發一次 */
    CHECK(take_after(2) == BUTTON_EVENT_SET_PRESS);
    CHECK(take_after(198) == BUTTON_EVENT_NONE);
    CHECK(take_after(1) == BUTTON_EVENT_SET_LONG);
    CHECK(take_after(300) == BUTTON_EVENT_NONE);
    host_btn_down[B_SET] = 0;
    take_after(3);

    host_btn_down[B_WHITE] = 1;                   /* 同時按兩顆 → 兩個事件 */
    host_btn_down[B_PAUSE] = 1;
    CHECK(take_after(2) == (BUTTON_EVENT_WHITE_PRESS | BUTTON_EVENT_PAUSE_PRESS));
    host_btn_down[B_WHITE] = 0;
    host_btn_down[B_PAUSE] = 0;
    take_after(3);
}

static void test_setting_pure(void)
{
    const TimeControl *tc;
    int i;
    printf("[unit] clock_setting sub-state machine\n");

    Setting_Init();
    tc = Setting_TimeControl();
    CHECK(Setting_SelectedField() == SETTING_FIELD_MAIN_TIME);
    CHECK(tc->main_sec == 10 && tc->byo_len_sec == 10 && tc->byo_times == 2);

    /* 欄位循環 */
    Setting_Handle(SETTING_INPUT_NEXT_FIELD);
    CHECK(Setting_SelectedField() == SETTING_FIELD_BYO_SEC);
    Setting_Handle(SETTING_INPUT_NEXT_FIELD);
    CHECK(Setting_SelectedField() == SETTING_FIELD_BYO_COUNT);
    Setting_Handle(SETTING_INPUT_NEXT_FIELD);
    CHECK(Setting_SelectedField() == SETTING_FIELD_MAIN_TIME);

    /* 主時間：右 10s→1m→5m→10m→20m→10s，左反向 */
    {
        static const uint16_t right[] = { 60, 300, 600, 1200, 10, 60 };
        for (i = 0; i < 6; i++) {
            Setting_Handle(SETTING_INPUT_NEXT_VALUE);
            CHECK(tc->main_sec == right[i]);
        }
        Setting_Handle(SETTING_INPUT_PREVIOUS_VALUE);
        CHECK(tc->main_sec == 10);
        Setting_Handle(SETTING_INPUT_PREVIOUS_VALUE);
        CHECK(tc->main_sec == 1200);                  /* 左端繞回右端 */
    }
    CHECK(tc->byo_len_sec == 10 && tc->byo_times == 2); /* 其他欄位不動 */

    /* 讀秒秒數 */
    Setting_Handle(SETTING_INPUT_NEXT_FIELD);
    Setting_Handle(SETTING_INPUT_NEXT_VALUE);
    CHECK(tc->byo_len_sec == 20);
    Setting_Handle(SETTING_INPUT_NEXT_VALUE);
    CHECK(tc->byo_len_sec == 30);
    Setting_Handle(SETTING_INPUT_NEXT_VALUE);
    CHECK(tc->byo_len_sec == 10);                     /* 右端繞回 */
    Setting_Handle(SETTING_INPUT_PREVIOUS_VALUE);
    CHECK(tc->byo_len_sec == 30);                     /* 左端繞回 */

    /* 讀秒次數 */
    Setting_Handle(SETTING_INPUT_NEXT_FIELD);
    Setting_Handle(SETTING_INPUT_NEXT_VALUE);
    CHECK(tc->byo_times == 3);
    Setting_Handle(SETTING_INPUT_NEXT_VALUE);
    CHECK(tc->byo_times == 1);
    Setting_Handle(SETTING_INPUT_PREVIOUS_VALUE);
    CHECK(tc->byo_times == 3);
    Setting_Handle(SETTING_INPUT_PREVIOUS_VALUE);
    CHECK(tc->byo_times == 2);
    CHECK(tc->main_sec == 1200 && tc->byo_len_sec == 30);

    /* Restart：值保留、選取回 MAIN */
    Setting_Restart();
    CHECK(Setting_SelectedField() == SETTING_FIELD_MAIN_TIME);
    CHECK(tc->main_sec == 1200 && tc->byo_len_sec == 30 && tc->byo_times == 2);
}

static void test_setting_screen_and_keys(void)
{
    printf("[fsm] SETTING screen, field cycling, left/right, start loads values\n");
    reset_all();
    CHECK(Clock_GetState() == CLOCK_SETTING);
    CHECK_STR(lcd[0], "MAIN TIME[00:10]");
    CHECK_STR(lcd[1], "BYO  10s  x  2  ");

    press(B_BLACK);                                   /* 右：1 分 */
    CHECK_STR(lcd[0], "MAIN TIME[01:00]");
    press(B_WHITE); press(B_WHITE);                   /* 左兩次：10 s → 20 分（繞回） */
    CHECK_STR(lcd[0], "MAIN TIME[20:00]");
    press(B_BLACK); press(B_BLACK);                   /* 右：10 s → 1 分 */
    CHECK_STR(lcd[0], "MAIN TIME[01:00]");

    press(B_PAUSE);                                   /* 換到讀秒秒數 */
    CHECK_STR(lcd[0], "MAIN TIME 01:00 ");
    CHECK_STR(lcd[1], "BYO [10s] x  2  ");
    press(B_WHITE);                                   /* 左：10 → 30（繞回） */
    CHECK_STR(lcd[1], "BYO [30s] x  2  ");

    press(B_PAUSE);                                   /* 換到讀秒次數 */
    CHECK_STR(lcd[1], "BYO  30s  x [2] ");
    press(B_WHITE);                                   /* 左：2 → 1 */
    CHECK_STR(lcd[1], "BYO  30s  x [1] ");

    press(B_PAUSE);                                   /* 繞回主時間 */
    CHECK_STR(lcd[0], "MAIN TIME[01:00]");
    CHECK_STR(lcd[1], "BYO  30s  x  1  ");

    /* SETTING 中 RB4/RB1 不產生拍鐘事件、不響聲、不開局 */
    CHECK(g_taps_popped == 0);
    CHECK(n_switch == 0 && n_countdown == 0 && n_illegal == 0);
    CHECK(Clock_GetState() == CLOCK_SETTING);
    CHECK(Clock_GetTurn() == CLOCK_NONE);

    /* RB2 開局：載入 1 分 / 30 s / 1 次 */
    press(B_SET);
    CHECK(Clock_GetState() == CLOCK_BLACK_TURN);
    CHECK(n_switch == 1);
    CHECK(Clock_GetPlayerTimer(CLOCK_WHITE)->main_sec == 60);
    CHECK(Clock_GetPlayerTimer(CLOCK_WHITE)->byo_times == 1);
    CHECK_STR(lcd[1], " W 01:00 [1x30s]");
    while (!Clock_GetPlayerTimer(CLOCK_BLACK)->in_byoyomi) {
        step(1);
    }
    CHECK(Clock_GetPlayerTimer(CLOCK_BLACK)->byo_sec == 30);
    CHECK_STR(lcd[0], ">B BYO:30s [1]  ");
    while (Clock_GetState() == CLOCK_BLACK_TURN) {    /* 只有 1 次讀秒：30 s 後超時 */
        step(1);
    }
    CHECK(Clock_GetWinner() == CLOCK_WHITE);

    /* 終局 → RB2 回 SETTING：保留上次的值，選取回 MAIN */
    press(B_SET);
    CHECK(Clock_GetState() == CLOCK_SETTING);
    CHECK_STR(lcd[0], "MAIN TIME[01:00]");
    CHECK_STR(lcd[1], "BYO  30s  x  1  ");
    press(B_PAUSE);                                   /* 換到秒數後中止對局再回來，選取要回 MAIN */
    press(B_SET);
    press(B_PAUSE);                                   /* 暫停 */
    hold(B_SET, 205);                                 /* 長按中止 */
    CHECK(Clock_GetState() == CLOCK_SETTING);
    CHECK_STR(lcd[0], "MAIN TIME[01:00]");
    CHECK_STR(lcd[1], "BYO  30s  x  1  ");
    CHECK(g_taps_popped == 0);
}

static void test_main_time_play_and_switch(void)
{
    long start;
    printf("[fsm] start, main time, switch, ignored keys\n");
    reset_all();
    select_five_minutes();                        /* 5 分 + 10 秒 x3 */
    host_btn_down[B_SET] = 1;
    step(2);                                      /* 第 2 tick 生效 */
    CHECK(Clock_GetState() == CLOCK_BLACK_TURN);
    CHECK(n_switch == 1 && last_freq == 2000 && last_ms == 80);
    start = g_ticks;
    host_btn_down[B_SET] = 0;
    while (Clock_GetPlayerTimer(CLOCK_BLACK)->main_sec > 292) {
        step(1);
    }
    CHECK(g_ticks - start == 800);                /* 8 s = 800 tick，精確 */
    CHECK_STR(lcd[0], ">B 04:52 [3x10s]");
    CHECK_STR(lcd[1], " W 05:00 [3x10s]");

    press(B_WHITE); press(B_SET);                 /* 黑方回合：RB1 / RB2 無反應 */
    CHECK(Clock_GetState() == CLOCK_BLACK_TURN);
    CHECK(n_switch == 1);

    press(B_BLACK);                               /* 合法拍鐘 */
    CHECK(Clock_GetState() == CLOCK_WHITE_TURN);
    CHECK(Clock_GetTurn() == CLOCK_WHITE);
    CHECK(n_switch == 2);
    CHECK(lcd[0][0] == ' ' && lcd[1][0] == '>');
    press(B_BLACK);                               /* 白方回合：RB4 無反應 */
    CHECK(Clock_GetState() == CLOCK_WHITE_TURN);
    step(300);
    CHECK(Clock_GetPlayerTimer(CLOCK_WHITE)->main_sec < 300);
    CHECK(Clock_GetPlayerTimer(CLOCK_BLACK)->main_sec == 292);   /* 黑方停止 */

    /* Pop 在非回合狀態不產生事件、Confirm 被忽略 */
    press(B_PAUSE);
    CHECK(Clock_PopPressEvent() == 0);
    Clock_ConfirmSwitchTurn();
    CHECK(Clock_GetState() == CLOCK_PAUSED);
}

static void test_pause_resume_longpress(void)
{
    PlayerTimer_t before;
    printf("[fsm] pause / resume / long press\n");
    reset_all();
    select_five_minutes();
    press(B_SET);
    step(1500);                                   /* 黑 15 s 左右 */
    press(B_PAUSE);
    CHECK(Clock_GetState() == CLOCK_PAUSED);
    CHECK(Clock_IsRunning() == 0);
    CHECK(Clock_GetTurn() == CLOCK_BLACK);
    before = *Clock_GetPlayerTimer(CLOCK_BLACK);
    CHECK(lcd[0][0] == 'B' && strcmp(lcd[0] + 7, "  PAUSED ") == 0);
    CHECK_STR(lcd[1], "W 05:00  RB3:GO ");
    step(1000);                                   /* 暫停 10 s：時間凍結 */
    CHECK(Clock_GetPlayerTimer(CLOCK_BLACK)->main_sec == before.main_sec);
    press(B_SET);                                 /* 短按 RB2 無反應 */
    press(B_BLACK); press(B_WHITE);
    CHECK(Clock_GetState() == CLOCK_PAUSED);
    hold(B_SET, 150);                             /* 1.5 s 不夠長 */
    CHECK(Clock_GetState() == CLOCK_PAUSED);
    press(B_PAUSE);                               /* 恢復暫停前那一方 */
    CHECK(Clock_GetState() == CLOCK_BLACK_TURN);
    CHECK(lcd[0][0] == '>');
    press(B_BLACK);
    CHECK(Clock_GetState() == CLOCK_WHITE_TURN);
    press(B_PAUSE);
    CHECK(Clock_GetTurn() == CLOCK_WHITE);
    hold(B_SET, 205);                             /* 長按 > 2 s → SETTING */
    CHECK(Clock_GetState() == CLOCK_SETTING);
    CHECK_STR(lcd[0], "MAIN TIME[05:00]");        /* 設定值保留、時間重置 */
    CHECK_STR(lcd[1], "BYO  10s  x  3  ");
}

static void test_byoyomi_and_timeout(void)
{
    int sec_seen[11] = {0};
    int countdown_before;
    printf("[fsm] default 10s+10sx2: main->byo, countdown, byo reset, byo_times--, timeout\n");
    reset_all();                                  /* 開機預設：10 s + 10 s x2 */
    press(B_SET);
    CHECK(Clock_GetState() == CLOCK_BLACK_TURN);
    while (!Clock_GetPlayerTimer(CLOCK_BLACK)->in_byoyomi) {
        step(1);
    }
    CHECK(Clock_GetPlayerTimer(CLOCK_BLACK)->byo_sec == 10);
    CHECK(Clock_GetPlayerTimer(CLOCK_BLACK)->byo_times == 2);
    CHECK_STR(lcd[0], ">B BYO:10s [2]  ");
    CHECK(n_countdown == 0);                      /* 主時間最後 5 秒不響 */

    /* 讀到 7 秒 */
    while (Clock_GetPlayerTimer(CLOCK_BLACK)->byo_sec > 7) {
        step(1);
    }
    CHECK_STR(lcd[0], ">B BYO:07s [2]  ");
    CHECK_STR(lcd[1], " W 00:10 [2x10s]");
    press(B_BLACK);                               /* 合法：讀秒重置、不扣次數 */
    CHECK(Clock_GetState() == CLOCK_WHITE_TURN);
    CHECK(Clock_GetPlayerTimer(CLOCK_BLACK)->byo_sec == 10);
    CHECK(Clock_GetPlayerTimer(CLOCK_BLACK)->byo_times == 2);
    CHECK_STR(lcd[0], " B BYO:10s [2]  ");
    press(B_WHITE);                               /* 換回黑 */
    CHECK(Clock_GetState() == CLOCK_BLACK_TURN);

    /* 故意不拍：倒數 5..1 每秒一聲，0 時扣次數 */
    countdown_before = n_countdown;
    while (Clock_GetPlayerTimer(CLOCK_BLACK)->byo_times == 2) {
        uint8_t s = Clock_GetPlayerTimer(CLOCK_BLACK)->byo_sec;
        sec_seen[s]++;
        step(1);
    }
    CHECK(n_countdown - countdown_before == 5);
    CHECK(Clock_GetPlayerTimer(CLOCK_BLACK)->byo_sec == 10);
    CHECK_STR(lcd[0], ">B BYO:10s [1]  ");

    /* 最後一次也用完 → 超時，白勝 */
    while (Clock_GetState() == CLOCK_BLACK_TURN) {
        step(1);
    }
    CHECK(Clock_GetState() == CLOCK_GAME_OVER);
    CHECK(Clock_GetWinner() == CLOCK_WHITE);
    CHECK(n_timeout == 1 && last_freq == 400 && last_ms == 1500);
    CHECK_STR(lcd[0], "** TIME OUT! ** ");
    CHECK_STR(lcd[1], "WHITE WINS (RB2)");
    press(B_BLACK); press(B_WHITE); press(B_PAUSE);
    CHECK(Clock_GetState() == CLOCK_GAME_OVER);
    CHECK_STR(lcd[1], "WHITE WINS (RB2)");
    press(B_SET);
    CHECK(Clock_GetState() == CLOCK_SETTING);
    CHECK_STR(lcd[0], "MAIN TIME[00:10]");

    /* 白方超時 → 黑勝 */
    press(B_SET);
    press(B_BLACK);
    while (Clock_GetState() == CLOCK_WHITE_TURN) {
        step(1);
    }
    CHECK(Clock_GetWinner() == CLOCK_BLACK);
    CHECK_STR(lcd[1], "BLACK WINS (RB2)");
}

static void test_illegal(void)
{
    char line1_before[17];
    printf("[fsm] illegal move overlay\n");
    reset_all();
    select_five_minutes();
    press(B_SET);
    step(200);
    board_illegal_next = 1;
    press(B_BLACK);
    CHECK(Clock_GetState() == CLOCK_BLACK_TURN);  /* 不換邊 */
    CHECK(n_illegal == 1 && last_freq == 500);
    CHECK(n_switch == 1);
    CHECK_STR(lcd[1], "!! ILLEGAL MOVE!");
    CHECK(lcd[0][0] == '>' && lcd[0][1] == 'B');
    strcpy(line1_before, lcd[0]);
    step(100);                                    /* 第 1 行持續更新、黑繼續計時 */
    CHECK(strcmp(line1_before, lcd[0]) != 0);
    CHECK_STR(lcd[1], "!! ILLEGAL MOVE!");
    step(60);                                     /* 1.5 s 後自動恢復 */
    CHECK_STR(lcd[1], " W 05:00 [3x10s]");

    /* 白方違規：第 1 行顯示 >W；換邊會取消提示 */
    press(B_BLACK);
    board_illegal_next = 1;
    press(B_WHITE);
    CHECK(Clock_GetState() == CLOCK_WHITE_TURN);
    CHECK(lcd[0][0] == '>' && lcd[0][1] == 'W');
    CHECK_STR(lcd[1], "!! ILLEGAL MOVE!");
    press(B_WHITE);                               /* 合法 → 換邊，取消提示 */
    CHECK(Clock_GetState() == CLOCK_BLACK_TURN);
    CHECK(lcd[0][0] == '>' && lcd[0][1] == 'B');
    CHECK(lcd[1][1] == 'W' && lcd[1][0] == ' ');

    /* 暫停取消提示 */
    board_illegal_next = 1;
    press(B_BLACK);
    CHECK_STR(lcd[1], "!! ILLEGAL MOVE!");
    press(B_PAUSE);
    CHECK(strcmp(lcd[1] + 7, "  RB3:GO ") == 0);
    press(B_PAUSE);
    CHECK(lcd[1][1] == 'W');                      /* 恢復後不再顯示違規 */
}

static void test_subsecond_kept(void)
{
    printf("[fsm] sub-second time kept across switch / pause\n");
    reset_all();
    select_five_minutes();
    press(B_SET);
    /* 黑方每次用 0.6 s（含按鍵 60 ms）→ 10 次 ≈ 6 s */
    {
        int i;
        for (i = 0; i < 10; i++) {
            step(54);
            press(B_BLACK);           /* 黑拍 */
            press(B_WHITE);           /* 白立刻拍回 */
        }
    }
    /* 黑方共用：每輪 54 + 3(按下到生效前) ...約 0.57~0.6 s；只確認有被扣（沒有因換手而歸零） */
    CHECK(Clock_GetPlayerTimer(CLOCK_BLACK)->main_sec <= 295);
    CHECK(Clock_GetPlayerTimer(CLOCK_BLACK)->main_sec >= 293);
}

static void test_display_shadow(void)
{
    int w0, w1;
    printf("[unit] display only rewrites changed rows\n");
    reset_all();
    select_five_minutes();
    press(B_SET);
    step(100);
    w0 = lcd_writes[0];
    w1 = lcd_writes[1];
    step(100);                                    /* 黑方走 1 秒：只有第 1 行變 */
    CHECK(lcd_writes[0] == w0 + 1);
    CHECK(lcd_writes[1] == w1);
    step(50);                                     /* 秒數沒變：不寫 */
    CHECK(lcd_writes[0] == w0 + 1);
}

int main(void)
{
    test_pure_timer();
    test_format_examples();
    test_setting_pure();
    test_setting_screen_and_keys();
    test_main_time_play_and_switch();
    test_pause_resume_longpress();
    test_byoyomi_and_timeout();
    test_illegal();
    test_subsecond_kept();
    test_buttons();
    test_display_shadow();
    CHECK(lcd_bad_len == 0);                      /* 每次寫 LCD 都恰 16 字元 */
    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
