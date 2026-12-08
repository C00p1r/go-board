/*
 * clock_types.h — 棋鐘各模組共用的型別（玩家、時間設定）
 */
#ifndef CLOCK_TYPES_H
#define CLOCK_TYPES_H

#include <stdint.h>

/* 數值是對外接口的一部分：Clock_PopPressEvent / Clock_GetTurn / Clock_GetWinner 回傳這些值 */
typedef enum {
    PLAYER_NONE  = 0,
    PLAYER_BLACK = 1,
    PLAYER_WHITE = 2
} Player;

/* 以玩家為索引的陣列（例如兩方的計時器）用這個，不要用 Player 的數值去減 */
typedef enum {
    PLAYER_SLOT_BLACK,
    PLAYER_SLOT_WHITE,
    PLAYER_SLOT_COUNT
} PlayerSlot;

/* 一組時間設定（預設組合） */
typedef struct {
    uint16_t main_sec;      /* 主時間（秒） */
    uint8_t  byo_len_sec;   /* 每次讀秒秒數 */
    uint8_t  byo_times;     /* 讀秒次數 */
} TimeControl;

#endif /* CLOCK_TYPES_H */
