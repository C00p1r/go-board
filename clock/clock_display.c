/*
 * clock_display.c — 畫面格式化 + 影子緩衝重畫
 *
 * 不用 sprintf：XC8 的 printf 家族會多佔數 KB flash。
 * 影子緩衝：每秒通常只有正在走的那一行改變，只重寫那一行可把 I2C 時間減半。
 */
#include <string.h>
#include "clock_config.h"
#include "display_config.h"
#include "clock_display.h"

typedef struct {
    char   *text;
    uint8_t col;
} LineWriter;

static char s_lines[DISPLAY_ROW_COUNT][DISPLAY_LINE_SIZE];
static char s_shown[DISPLAY_ROW_COUNT][DISPLAY_LINE_SIZE];
static bool s_shown_valid[DISPLAY_ROW_COUNT];

/* ===================== 逐字寫入一行 ===================== */
static void start_line(LineWriter *w, char *buffer)
{
    uint8_t col;
    for (col = 0u; col < LCD_COLS; col++) {
        buffer[col] = ' ';
    }
    buffer[LCD_COLS] = '\0';
    w->text = buffer;
    w->col = 0u;
}

static void move_to(LineWriter *w, uint8_t col)
{
    w->col = col;
}

static void put_char(LineWriter *w, char c)
{
    if (w->col < LCD_COLS) {
        w->text[w->col] = c;
        w->col++;
    }
}

static void put_text(LineWriter *w, const char *s)
{
    while (*s != '\0') {
        put_char(w, *s);
        s++;
    }
}

static void put_digit(LineWriter *w, uint8_t value)
{
    if (value > DISP_ONE_DIGIT_MAX) {
        value = DISP_ONE_DIGIT_MAX;
    }
    put_char(w, (char)('0' + value));
}

static void put_two_digits(LineWriter *w, uint16_t value)
{
    if (value > DISP_TWO_DIGIT_MAX) {
        value = DISP_TWO_DIGIT_MAX;
    }
    put_digit(w, (uint8_t)(value / DISP_DECIMAL_BASE));
    put_digit(w, (uint8_t)(value % DISP_DECIMAL_BASE));
}

static void put_mmss(LineWriter *w, uint16_t seconds)
{
    put_two_digits(w, (uint16_t)(seconds / SECONDS_PER_MINUTE));
    put_char(w, DISP_TIME_SEPARATOR);
    put_two_digits(w, (uint16_t)(seconds % SECONDS_PER_MINUTE));
}

static char name_of(Player who)
{
    return (who == PLAYER_WHITE) ? DISP_NAME_WHITE : DISP_NAME_BLACK;
}

/* 沒選取時也佔同樣寬度，切換選取時文字不位移 */
static void put_selection_open(LineWriter *w, bool is_selected)
{
    put_char(w, is_selected ? DISP_SELECT_OPEN : DISP_UNSELECTED);
}

static void put_selection_close(LineWriter *w, bool is_selected)
{
    put_char(w, is_selected ? DISP_SELECT_CLOSE : DISP_UNSELECTED);
}

/* "[3x10s]" */
static void put_time_control_rule(LineWriter *w, const PlayerTimer_t *t, const TimeControl *tc)
{
    put_text(w, DISP_TIMES_OPEN);
    put_digit(w, t->byo_times);
    put_text(w, DISP_RULE_TIMES_SEP);
    put_two_digits(w, tc->byo_len_sec);
    put_text(w, DISP_RULE_CLOSE);
}

/* "[2]" */
static void put_remaining_times(LineWriter *w, const PlayerTimer_t *t)
{
    put_text(w, DISP_TIMES_OPEN);
    put_digit(w, t->byo_times);
    put_text(w, DISP_TIMES_CLOSE);
}

/* ===================== 純格式化 ===================== */
void Display_FormatSetting(char *top, char *bottom, const TimeControl *tc, SettingField selected)
{
    LineWriter w;

    start_line(&w, top);
    put_text(&w, DISP_SET_MAIN_LABEL);
    put_selection_open(&w, selected == SETTING_FIELD_MAIN_TIME);
    put_mmss(&w, tc->main_sec);
    put_selection_close(&w, selected == SETTING_FIELD_MAIN_TIME);

    start_line(&w, bottom);
    put_text(&w, DISP_SET_BYO_LABEL);
    put_selection_open(&w, selected == SETTING_FIELD_BYO_SEC);
    put_two_digits(&w, tc->byo_len_sec);
    put_text(&w, DISP_SECONDS_UNIT);
    put_selection_close(&w, selected == SETTING_FIELD_BYO_SEC);
    put_text(&w, DISP_SET_TIMES_SEP);
    put_selection_open(&w, selected == SETTING_FIELD_BYO_COUNT);
    put_digit(&w, tc->byo_times);
    put_selection_close(&w, selected == SETTING_FIELD_BYO_COUNT);
    put_text(&w, DISP_SET_LINE_END);
}

void Display_FormatPlayerLine(char *line, Player who, bool is_mover,
                              const PlayerTimer_t *t, const TimeControl *tc)
{
    LineWriter w;

    start_line(&w, line);
    put_char(&w, is_mover ? DISP_MARK_MOVER : DISP_MARK_WAITING);
    put_char(&w, name_of(who));
    move_to(&w, DISP_PLAY_TIME_COL);
    if (PlayerTimer_InByoyomi(t)) {
        put_text(&w, DISP_BYO_PREFIX);
        put_two_digits(&w, t->byo_sec);
        put_text(&w, DISP_SECONDS_UNIT);
        move_to(&w, DISP_PLAY_BYO_TIMES_COL);
        put_remaining_times(&w, t);
    } else {
        put_mmss(&w, t->main_sec);
        move_to(&w, DISP_PLAY_RULE_COL);
        put_time_control_rule(&w, t, tc);
    }
}

void Display_FormatPausedLine(char *line, Player who, const PlayerTimer_t *t, DisplayRow row)
{
    LineWriter w;

    start_line(&w, line);
    put_char(&w, name_of(who));
    move_to(&w, DISP_PAUSE_TIME_COL);
    if (PlayerTimer_InByoyomi(t)) {
        put_two_digits(&w, t->byo_sec);
        put_text(&w, DISP_SECONDS_UNIT);
        put_remaining_times(&w, t);
    } else {
        put_mmss(&w, t->main_sec);
    }
    move_to(&w, DISP_PAUSE_LABEL_COL);
    put_text(&w, (row == DISPLAY_ROW_TOP) ? DISP_PAUSED_LABEL : DISP_RESUME_HINT);
}

void Display_FormatGameOver(char *top, char *bottom, Player winner)
{
    LineWriter w;

    start_line(&w, top);
    put_text(&w, DISP_TIMEOUT_LINE);
    start_line(&w, bottom);
    put_text(&w, (winner == PLAYER_BLACK) ? DISP_BLACK_WINS_LINE : DISP_WHITE_WINS_LINE);
}

void Display_FormatIllegal(char *line)
{
    LineWriter w;

    start_line(&w, line);
    put_text(&w, DISP_ILLEGAL_LINE);
}

/* ===================== 輸出到 LCD ===================== */
static void render_lines(void)
{
    uint8_t row;

    for (row = 0u; row < DISPLAY_ROW_COUNT; row++) {
        if (s_shown_valid[row] && memcmp(s_shown[row], s_lines[row], LCD_COLS) == 0) {
            continue;
        }
        s_shown_valid[row] = LCD_WriteLine(row, s_lines[row]);
        if (s_shown_valid[row]) {
            memcpy(s_shown[row], s_lines[row], DISPLAY_LINE_SIZE);
        }
    }
}

void Display_Init(void)
{
    uint8_t row;

    (void)LCD_Init();
    for (row = 0u; row < DISPLAY_ROW_COUNT; row++) {
        s_shown_valid[row] = false;
    }
}

void Display_ShowSetting(const TimeControl *tc, SettingField selected)
{
    Display_FormatSetting(s_lines[DISPLAY_ROW_TOP], s_lines[DISPLAY_ROW_BOTTOM], tc, selected);
    render_lines();
}

void Display_ShowPlaying(const PlayerTimer_t *black, const PlayerTimer_t *white,
                         Player mover, const TimeControl *tc, bool show_illegal)
{
    if (show_illegal) {
        /* 第 1 行換成正在下的那一方，讓違規者的時間仍看得到（暫定，docs/05） */
        const PlayerTimer_t *mover_timer = (mover == PLAYER_WHITE) ? white : black;
        Display_FormatPlayerLine(s_lines[DISPLAY_ROW_TOP], mover, true, mover_timer, tc);
        Display_FormatIllegal(s_lines[DISPLAY_ROW_BOTTOM]);
    } else {
        Display_FormatPlayerLine(s_lines[DISPLAY_ROW_TOP], PLAYER_BLACK, mover == PLAYER_BLACK, black, tc);
        Display_FormatPlayerLine(s_lines[DISPLAY_ROW_BOTTOM], PLAYER_WHITE, mover == PLAYER_WHITE, white, tc);
    }
    render_lines();
}

void Display_ShowPaused(const PlayerTimer_t *black, const PlayerTimer_t *white)
{
    Display_FormatPausedLine(s_lines[DISPLAY_ROW_TOP], PLAYER_BLACK, black, DISPLAY_ROW_TOP);
    Display_FormatPausedLine(s_lines[DISPLAY_ROW_BOTTOM], PLAYER_WHITE, white, DISPLAY_ROW_BOTTOM);
    render_lines();
}

void Display_ShowGameOver(Player winner)
{
    Display_FormatGameOver(s_lines[DISPLAY_ROW_TOP], s_lines[DISPLAY_ROW_BOTTOM], winner);
    render_lines();
}

/* Endgame screens use the existing padded shadow-buffer writer. */
static void show_endgame_lines(const char *top, const char *bottom)
{
    LineWriter w;
    start_line(&w, s_lines[DISPLAY_ROW_TOP]);
    put_text(&w, top);
    start_line(&w, s_lines[DISPLAY_ROW_BOTTOM]);
    put_text(&w, bottom);
    render_lines();
}

void Display_ShowResignConfirm(Player mover)
{
    show_endgame_lines(mover == PLAYER_BLACK ? "BLACK RESIGN?" : "WHITE RESIGN?",
                       "RB2 OK RB3 BACK");
}

void Display_ShowResigned(Player winner)
{
    show_endgame_lines(winner == PLAYER_BLACK ? "BLACK WINS (RB2)" : "WHITE WINS (RB2)",
                       "BY RESIGNATION");
}

void Display_ShowScoringPending(void)
{
    show_endgame_lines("WAIT FOR SCORE", "RB2: NEW GAME");
}

/* Display actual LED counts, not komi-adjusted scores. */
static void put_count_score(LineWriter *w, uint8_t score2)
{
    put_two_digits(w, (uint16_t)(score2 / 2u));
}
static void score_top(uint8_t b, uint8_t w)
{
    LineWriter line;
    start_line(&line, s_lines[DISPLAY_ROW_TOP]);
    put_text(&line, "B:"); put_count_score(&line, b);
    put_text(&line, " W:"); put_count_score(&line, w);
}
void Display_ShowScoring(uint8_t black2, uint8_t white2, uint8_t mask)
{
    LineWriter line;
    (void)black2;
    (void)white2;
    start_line(&line, s_lines[DISPLAY_ROW_TOP]);
    put_text(&line, "MARK DEAD STONES");
    start_line(&line, s_lines[DISPLAY_ROW_BOTTOM]);
    put_text(&line, "OK B:"); put_char(&line, (mask & 1u) ? 'Y' : 'N');
    put_text(&line, " W:"); put_char(&line, (mask & 2u) ? 'Y' : 'N');
    put_text(&line, " RB3");
    render_lines();
}
void Display_ShowScoreResult(uint8_t black2, uint8_t white2, Player winner)
{
    LineWriter line;
    score_top(black2, white2);
    start_line(&line, s_lines[DISPLAY_ROW_BOTTOM]);
    put_text(&line, winner == PLAYER_BLACK ? "BLACK WINS (RB2)" :
                    winner == PLAYER_WHITE ? "WHITE WINS (RB2)" : "NO RESULT");
    render_lines();
}
