/*
 * diag_config.h — 上機除錯報告（diag.c）的參數與字串
 */
#ifndef DIAG_CONFIG_H
#define DIAG_CONFIG_H

#include "debug_uart_config.h"

/* 跟著 DEBUG_UART_ENABLE：除錯 UART 關掉時，診斷也全部關掉 */
#define DIAG_ENABLE DEBUG_UART_ENABLE

/* 心跳：每隔多少個 10 ms tick 印一次狀態（100 = 1 秒） */
#define DIAG_HEARTBEAT_TICKS 100u

/* I2C 掃描範圍（7-bit 位址，0x00~0x07 與 0x78~0x7F 為保留位址） */
#define DIAG_I2C_FIRST_ADDR  0x08u
#define DIAG_I2C_LAST_ADDR   0x77u

/* RCON 重置原因位元（0 = 該原因發生） */
#define DIAG_RCON_RI_MASK    0x10u
#define DIAG_RCON_TO_MASK    0x08u
#define DIAG_RCON_POR_MASK   0x02u
#define DIAG_RCON_BOR_MASK   0x01u
#define DIAG_STKPTR_FAULT_MASK 0xC0u   /* STKFUL | STKUNF */

/* 按鍵：RB4..RB1 右移 1 後成為 4 bit，1 = 放開（上拉）、0 = 按下 */
#define DIAG_BUTTON_PORT_MASK 0x1Eu
#define DIAG_BUTTON_SHIFT     1u

/* ClockState 的名稱，順序必須與 chess_clock.h 的 enum 相同 */
#define DIAG_STATE_NAMES { "SETTING", "BLACK_TURN", "WHITE_TURN", "PAUSED", "GAME_OVER" }

#endif /* DIAG_CONFIG_H */
