/*
 * chess_clock.c — 棋鐘狀態機（docs/03 第一節）
 *
 *   SETTING（RB3 換欄位、RB4/RB1 選值，見 clock_setting.c）--RB2--> BLACK_TURN <--合法拍鐘--> WHITE_TURN
 *   *_TURN --RB3--> PAUSED --RB3--> 暫停前的 *_TURN
 *   PAUSED --長按 RB2--> SETTING
 *   *_TURN --超時--> GAME_OVER --RB2--> SETTING
 *
 * 所有狀態轉換都經過 enter_state()，進入動作（載入時間、音效、取消違規提示、重畫）寫在那裡。
 *
 * 計時：ISR 只累加 tick 數，主迴圈把 tick 記到「當前回合方」；每方各自累積不滿 1 秒的
 * tick，換手時保留，這樣主時間不會因換手而被多扣或少扣。讀秒中合法拍鐘則整段重置。
 */
#include <stdbool.h>
#include "hw_config.h"
#include "clock_config.h"
#include "chess_clock.h"
#include "buttons.h"
#include "buzzer.h"
#include "clock_display.h"
#include "clock_setting.h"
#include "tick_timer.h"

#if CLOCK_HW_PRESENT   /* 沒有棋鐘硬體時改用 chess_clock_headless.c */

static volatile uint8_t s_pending_ticks;      /* ISR 累加、主迴圈取走（飽和不溢位） */

static ClockState     s_state;
static ClockState     s_paused_turn;          /* 暫停前是哪一方的回合 */
static Player         s_winner;
static Player         s_pending_tap;          /* 等待棋盤判斷的拍鐘 */
static TimeControl    s_rules;                /* 開局時從 SETTING 取得的時間設定 */
static PlayerTimer_t  s_timers[PLAYER_SLOT_COUNT];
static uint8_t        s_sub_second_ticks[PLAYER_SLOT_COUNT];
static uint8_t        s_illegal_ticks_left;   /* 0 = 不顯示違規提示 */
static bool           s_needs_redraw;
static uint8_t        s_pass_count;
static bool           s_resign_confirm;
static bool           s_go_mode;
static bool           s_resigned;
static uint8_t s_score_enabled, s_score_ready, s_score_mask, s_scored;
static uint8_t s_score_b2, s_score_w2;
static ClockState s_score_resume;


/* ===================== 小工具 ===================== */
static const TimeControl *current_rules(void)
{
    return &s_rules;
}

static PlayerSlot slot_of(Player p)
{
    return (p == PLAYER_WHITE) ? PLAYER_SLOT_WHITE : PLAYER_SLOT_BLACK;
}

static PlayerTimer_t *timer_of(Player p)
{
    return &s_timers[slot_of(p)];
}

static Player opponent_of(Player p)
{
    return (p == PLAYER_BLACK) ? PLAYER_WHITE : PLAYER_BLACK;
}

static Player player_of_turn(ClockState turn)
{
    switch (turn) {
    case CLOCK_BLACK_TURN: return PLAYER_BLACK;
    case CLOCK_WHITE_TURN: return PLAYER_WHITE;
    default:               return PLAYER_NONE;
    }
}

static ClockState turn_of(Player p)
{
    return (p == PLAYER_WHITE) ? CLOCK_WHITE_TURN : CLOCK_BLACK_TURN;
}

static bool is_running(void)
{
    return s_state == CLOCK_BLACK_TURN || s_state == CLOCK_WHITE_TURN;
}

static Player current_player(void)
{
    return player_of_turn(s_state);
}

static ButtonEvent tap_event_of(Player p)
{
    return (p == PLAYER_WHITE) ? BUTTON_EVENT_WHITE_PRESS : BUTTON_EVENT_BLACK_PRESS;
}

static bool has_event(uint8_t events, ButtonEvent e)
{
    return (events & (uint8_t)e) != 0u;
}

static void request_redraw(void)
{
    s_needs_redraw = true;
}

static void cancel_illegal_notice(void)
{
    s_illegal_ticks_left = 0u;
}

/* SETTING 中也載入，讓 Clock_GetPlayerTimer() 隨時反映目前選的值 */
static void load_time_control(void)
{
    uint8_t slot;
    s_rules = *Setting_TimeControl();
    for (slot = 0u; slot < PLAYER_SLOT_COUNT; slot++) {
        PlayerTimer_Load(&s_timers[slot], current_rules());
        s_sub_second_ticks[slot] = 0u;
    }
    s_winner = PLAYER_NONE;
}

static void clear_scoring(void)
{
    s_score_ready = s_score_mask = s_scored = 0u;
    s_score_b2 = s_score_w2 = 0u;
}

/* ===================== 狀態轉換 ===================== */
static void enter_state(ClockState next)
{
    ClockState previous = s_state;

    s_state = next;
    s_pending_tap = PLAYER_NONE;
    s_resign_confirm = false;
    cancel_illegal_notice();
    request_redraw();

    switch (next) {
    case CLOCK_SETTING:
        clear_scoring();
        s_pass_count = 0u;
        s_resigned = false;
        Setting_Restart();
        load_time_control();
        break;
    case CLOCK_BLACK_TURN:
    case CLOCK_WHITE_TURN:
        if (previous == CLOCK_SETTING) {
            load_time_control();
        }
        if (previous != CLOCK_PAUSED) {     /* 開局與換邊響聲；從暫停恢復不響 */
            Buzzer_PlaySwitch();
        }
        break;
    case CLOCK_PAUSED:
        s_paused_turn = previous;
        break;
    case CLOCK_SCORING_PENDING:
        clear_scoring();
        Buzzer_PlaySwitch();
        break;
    case CLOCK_GAME_OVER:
        if (s_resigned || s_scored) Buzzer_PlaySwitch();
        else Buzzer_PlayTimeout();
        break;
    default:
        break;
    }
}

/* ===================== 計時 ===================== */
static void react_to_timer(TimerResult result)
{
    switch (result) {
    case TIMER_COUNTDOWN:
        Buzzer_PlayCountdown();
        break;
    case TIMER_TIMEOUT:
        s_winner = opponent_of(current_player());
        enter_state(CLOCK_GAME_OVER);
        break;
    default:
        break;
    }
}

static void charge_tick_to(Player p)
{
    uint8_t *sub = &s_sub_second_ticks[slot_of(p)];

    (*sub)++;
    if (*sub < CLOCK_TICKS_PER_SEC) {
        return;
    }
    *sub = 0u;
    request_redraw();
    react_to_timer(PlayerTimer_Tick1s(timer_of(p), current_rules()));
}

static void count_down_illegal_notice(void)
{
    if (s_illegal_ticks_left == 0u) {
        return;
    }
    s_illegal_ticks_left--;
    if (s_illegal_ticks_left == 0u) {
        request_redraw();
    }
}

static void process_tick(void)
{
    count_down_illegal_notice();
    if (is_running()) {
        charge_tick_to(current_player());
    }
}

/* ===================== 各狀態的按鍵處理 ===================== */
static void apply_setting_input(SettingInput input)
{
    Setting_Handle(input);
    load_time_control();
    request_redraw();
}

static void register_tap(Player p)
{
#if CLOCK_AUTO_CONFIRM
    if (s_go_mode) s_pending_tap = p;
    else Clock_ConfirmSwitchTurn();
#else
    s_pending_tap = p;
#endif
}

/* SETTING 中 RB4/RB1 是左右選值，不產生拍鐘事件；調整一律不響聲 */
static void handle_setting(uint8_t events)
{
    if (has_event(events, BUTTON_EVENT_PAUSE_PRESS)) {
        apply_setting_input(SETTING_INPUT_NEXT_FIELD);
    }
    if (has_event(events, BUTTON_EVENT_BLACK_PRESS)) {
        apply_setting_input(SETTING_INPUT_NEXT_VALUE);
    }
    if (has_event(events, BUTTON_EVENT_WHITE_PRESS)) {
        apply_setting_input(SETTING_INPUT_PREVIOUS_VALUE);
    }
    if (has_event(events, BUTTON_EVENT_SET_PRESS)) {
        enter_state(CLOCK_BLACK_TURN);      /* 黑方先 */
    }
}

static void handle_turn(uint8_t events)
{
    Player mover = current_player();

    if (s_go_mode && s_resign_confirm) {
        /* RB3 cancels; a new debounced RB2 press confirms. Timer still runs. */
        if (has_event(events, BUTTON_EVENT_PAUSE_PRESS)) {
            s_resign_confirm = false;
            request_redraw();
        } else if (has_event(events, BUTTON_EVENT_SET_PRESS)) {
            (void)Clock_Resign((uint8_t)mover);
        }
        return;
    }
    if (has_event(events, BUTTON_EVENT_PAUSE_PRESS)) {
        enter_state(CLOCK_PAUSED);
        return;
    }
    /* First press opens confirmation. Held-key LONG events do nothing here. */
    if (s_go_mode && has_event(events, BUTTON_EVENT_SET_PRESS)) {
        s_resign_confirm = true;
        s_pending_tap = PLAYER_NONE;
        cancel_illegal_notice();
        request_redraw();
        return;
    }
    if (has_event(events, tap_event_of(mover))) {
        register_tap(mover);
    }
}

static void handle_paused(uint8_t events)
{
    if (has_event(events, BUTTON_EVENT_PAUSE_PRESS)) {
        enter_state(s_paused_turn);
    } else if (has_event(events, BUTTON_EVENT_SET_LONG)) {
        enter_state(CLOCK_SETTING);
    }
}

static void handle_scoring(uint8_t events)
{
    if (has_event(events, BUTTON_EVENT_PAUSE_PRESS)) {
        (void)Clock_ScoringResume();
        return;
    }
    if (has_event(events, BUTTON_EVENT_BLACK_PRESS)) (void)Clock_ScoringConfirm(PLAYER_BLACK);
    if (has_event(events, BUTTON_EVENT_WHITE_PRESS)) (void)Clock_ScoringConfirm(PLAYER_WHITE);
    /* RB2 intentionally cannot reset an unfinished scoring session. */
}

static void handle_game_over(uint8_t events)
{
    if (has_event(events, BUTTON_EVENT_SET_PRESS)) {
        enter_state(CLOCK_SETTING);
    }
}

static void handle_buttons(uint8_t events)
{
    switch (s_state) {
    case CLOCK_SETTING:    handle_setting(events);   break;
    case CLOCK_BLACK_TURN:
    case CLOCK_WHITE_TURN: handle_turn(events);      break;
    case CLOCK_PAUSED:     handle_paused(events);    break;
    case CLOCK_SCORING_PENDING:
        if (s_score_enabled) handle_scoring(events);
        else handle_game_over(events);
        break;
    case CLOCK_GAME_OVER:  handle_game_over(events); break;
    default:               enter_state(CLOCK_SETTING); break;
    }
}

/* ===================== 畫面 ===================== */
static void redraw(void)
{
    const PlayerTimer_t *black = timer_of(PLAYER_BLACK);
    const PlayerTimer_t *white = timer_of(PLAYER_WHITE);

    s_needs_redraw = false;
    switch (s_state) {
    case CLOCK_SETTING:
        Display_ShowSetting(current_rules(), Setting_SelectedField());
        break;
    case CLOCK_BLACK_TURN:
    case CLOCK_WHITE_TURN:
        if (s_resign_confirm) Display_ShowResignConfirm(current_player());
        else Display_ShowPlaying(black, white, current_player(), current_rules(), s_illegal_ticks_left != 0u);
        break;
    case CLOCK_PAUSED:
        Display_ShowPaused(black, white);
        break;
    case CLOCK_SCORING_PENDING:
        if (s_score_enabled && s_score_ready) Display_ShowScoring(s_score_b2, s_score_w2, s_score_mask);
        else Display_ShowScoringPending();
        break;
    default:
        if (s_scored) Display_ShowScoreResult(s_score_b2, s_score_w2, s_winner);
        else if (s_resigned) Display_ShowResigned(s_winner);
        else Display_ShowGameOver(s_winner);
        break;
    }
}

/* ===================== 對外接口 ===================== */
void Clock_Init(void)
{
    uint8_t g;

    s_score_enabled = 0u;
    s_go_mode = false; /* Keep original clock-test behavior by default. */
    Buttons_Init();
    Buzzer_Init();
    Display_Init();

    HW_CRITICAL_BEGIN(g);
    s_pending_ticks = 0u;
    HW_CRITICAL_END(g);

    Setting_Init();
    s_paused_turn = CLOCK_BLACK_TURN;
    enter_state(CLOCK_SETTING);
    redraw();

    TickTimer_Init();               /* GIE 留給呼叫者開 */
}

void Clock_ISR(void)
{
    if (TickTimer_TakeInterrupt()) {
        Clock_Tick10ms();
    }
    Buzzer_ISR();                   /* 沒有在響低頻音就直接返回 */
}

void Clock_Tick10ms(void)
{
    if (s_pending_ticks != UINT8_MAX) {
        s_pending_ticks++;
    }
    Buttons_Tick10ms();
    Buzzer_Tick10ms();
}

void Clock_Task(void)
{
    uint8_t g;
    uint8_t ticks;
    uint8_t events;
    ClockState state_before;

    HW_CRITICAL_BEGIN(g);
    ticks = s_pending_ticks;
    s_pending_ticks = 0u;
    HW_CRITICAL_END(g);
    events = Buttons_TakeEvents();

    state_before = s_state;
    while (ticks != 0u) {
        process_tick();
        ticks--;
    }
    /* 計時已讓狀態改變（例如超時）時，同一批按鍵作廢，避免誤觸發新狀態的動作 */
    if (events != BUTTON_EVENT_NONE && s_state == state_before) {
        handle_buttons(events);
    }
    if (s_needs_redraw) {
        redraw();
    }
}

uint8_t Clock_PopPressEvent(void)
{
    Player tap = s_pending_tap;

    s_pending_tap = PLAYER_NONE;
    if (Clock_IsRunning() && tap != PLAYER_NONE && tap == current_player()) {
        return (uint8_t)tap;
    }
    return (uint8_t)PLAYER_NONE;
}

/* Complete the mover's turn, including normal byo-yomi reset. */
static void finish_turn(Player mover)
{
    PlayerTimer_OnLegalMove(timer_of(mover), current_rules());
    if (PlayerTimer_InByoyomi(timer_of(mover))) {
        s_sub_second_ticks[slot_of(mover)] = 0u;
    }
}

void Clock_ConfirmSwitchTurn(void)
{
    Player mover;
    if (!Clock_IsRunning()) return;
    mover = current_player();
    s_pass_count = 0u;
    finish_turn(mover);
    enter_state(turn_of(opponent_of(mover)));
}

uint8_t Clock_ConfirmPass(uint8_t player)
{
    Player mover;
    if (!s_go_mode || !Clock_IsRunning() || player != (uint8_t)current_player()) return 0u;
    mover = current_player();
    finish_turn(mover);
    s_pass_count++;
    if (s_pass_count >= 2u) {
        s_winner = PLAYER_NONE;
        s_score_resume = turn_of(opponent_of(mover));
        enter_state(CLOCK_SCORING_PENDING);
    } else {
        enter_state(turn_of(opponent_of(mover)));
    }
    return 1u;
}

uint8_t Clock_Resign(uint8_t player)
{
    if (!s_go_mode || !is_running() || player != (uint8_t)current_player()) return 0u;
    s_resigned = true;
    s_winner = opponent_of(current_player());
    enter_state(CLOCK_GAME_OVER);
    return 1u;
}

void Clock_EnableGoMode(void)
{
    /* Only called by board at boot, not during a game. */
    s_go_mode = true;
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
    request_redraw();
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
        enter_state(CLOCK_GAME_OVER);
    }
    request_redraw();
    return 1u;
}

uint8_t Clock_ScoringResume(void)
{
    if (!s_score_enabled || s_state != CLOCK_SCORING_PENDING) return 0u;
    clear_scoring();
    s_pass_count = 0u;
    s_winner = PLAYER_NONE;
    enter_state(s_score_resume);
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
    if (!Clock_IsRunning()) {
        return;
    }
    s_pending_tap = PLAYER_NONE;
    s_illegal_ticks_left = CLOCK_ILLEGAL_SHOW_TICKS;
    Buzzer_PlayIllegalMove();
    request_redraw();
}

uint8_t Clock_GetState(void)
{
    return (uint8_t)s_state;
}

uint8_t Clock_IsRunning(void)
{
    return (is_running() && !s_resign_confirm) ? 1u : 0u;
}

uint8_t Clock_GetTurn(void)
{
    if (s_state == CLOCK_PAUSED) {
        return (uint8_t)player_of_turn(s_paused_turn);
    }
    return (uint8_t)current_player();
}

uint8_t Clock_GetWinner(void)
{
    return (uint8_t)((s_state == CLOCK_GAME_OVER) ? s_winner : PLAYER_NONE);
}

const PlayerTimer_t *Clock_GetPlayerTimer(uint8_t player)
{
    return timer_of((Player)player);
}

#endif /* CLOCK_HW_PRESENT */
