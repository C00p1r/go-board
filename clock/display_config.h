/*
 * display_config.h — LCD 畫面版面（欄位位置）與顯示字串（docs/03 第二節）
 *
 * 版面以「從某欄開始依序寫入」描述，以下欄位位置都是 0 起算。
 */
#ifndef DISPLAY_CONFIG_H
#define DISPLAY_CONFIG_H

/* ---- 共用 ---- */
#define DISP_DECIMAL_BASE       10u
#define DISP_ONE_DIGIT_MAX      9u
#define DISP_TWO_DIGIT_MAX      99u
#define DISP_TIME_SEPARATOR     ':'
#define DISP_NAME_BLACK         'B'
#define DISP_NAME_WHITE         'W'
#define DISP_SECONDS_UNIT       "s"
#define DISP_TIMES_OPEN         "["
#define DISP_TIMES_CLOSE        "]"

/* ---- 1. 設定畫面 ----
 * 選取中的值用 [ ] 包住，沒選取的位置放空白，所以切換選取時文字不會位移：
 * "MAIN TIME[05:00]"   主時間選取中       "MAIN TIME 05:00 "
 * "BYO [10s] x  2  "   讀秒秒數選取中     "BYO  10s  x [2] "   讀秒次數選取中  */
#define DISP_SET_MAIN_LABEL     "MAIN TIME"
#define DISP_SET_BYO_LABEL      "BYO "
#define DISP_SET_TIMES_SEP      " x "
#define DISP_SET_LINE_END       " "
#define DISP_SELECT_OPEN        '['
#define DISP_SELECT_CLOSE       ']'
#define DISP_UNSELECTED         ' '

/* ---- 2/3. 對弈中 ----
 * ">B 04:52 [3x10s]"   主時間
 * ">B BYO:07s [2]  "   讀秒                            */
#define DISP_MARK_MOVER         '>'
#define DISP_MARK_WAITING       ' '
#define DISP_PLAY_TIME_COL      3u
#define DISP_PLAY_RULE_COL      9u      /* "[3x10s]" */
#define DISP_RULE_TIMES_SEP     "x"
#define DISP_RULE_CLOSE         "s]"
#define DISP_BYO_PREFIX         "BYO:"
#define DISP_PLAY_BYO_TIMES_COL 11u     /* "[2]" */

/* ---- 4. 違規提示（第 2 行） ---- */
#define DISP_ILLEGAL_LINE       "!! ILLEGAL MOVE!"

/* ---- 5. 暫停 ----
 * "B 04:45  PAUSED "   主時間
 * "B 07s[2] PAUSED "   讀秒中（暫定，docs/05）
 * "W 05:00  RB3:GO "                                   */
#define DISP_PAUSE_TIME_COL     2u
#define DISP_PAUSE_LABEL_COL    9u
#define DISP_PAUSED_LABEL       "PAUSED"
#define DISP_RESUME_HINT        "RB3:GO"

/* ---- 6. 超時判負 ---- */
#define DISP_TIMEOUT_LINE       "** TIME OUT! **"
#define DISP_WHITE_WINS_LINE    "WHITE WINS (RB2)"
#define DISP_BLACK_WINS_LINE    "BLACK WINS (RB2)"

#endif /* DISPLAY_CONFIG_H */
