/*
 * debug_uart_config.h — 除錯用 EUSART（只送不收）的參數
 *
 * 接線：PIC Pin 25 (RC6/TX) → USB-TTL 的 RXD；GND 共地。（Pin 26 RC7/RX 目前不用）
 * 終端機（PuTTY 等）：DEBUG_UART_BAUD、8 data bits、無同位、1 stop bit、無流量控制。
 *
 * 9600 是刻意選的：內部振盪器有 ±1~2% 誤差，低鮑率較不怕；
 * 若看到亂碼且換成 2400 鮑反而正常 → 代表 PLL 沒開成功，晶片實際跑 8 MHz。
 */
#ifndef DEBUG_UART_CONFIG_H
#define DEBUG_UART_CONFIG_H

#include "hw_config.h"

/* 0：所有 Debug_* 變成空巨集，完全不佔程式空間（交件 / 整合時關掉） */
#ifndef DEBUG_UART_ENABLE
#define DEBUG_UART_ENABLE 1
#endif

#ifndef DEBUG_UART_BAUD
#define DEBUG_UART_BAUD 9600UL
#endif

/* BRG16=1、BRGH=1：SPBRGH:SPBRG = Fosc / (4 * baud) - 1（四捨五入） */
#define DEBUG_UART_BRG_DIVISOR   4UL
#define DEBUG_UART_BRG_CALC      (((_XTAL_FREQ / DEBUG_UART_BRG_DIVISOR) + (DEBUG_UART_BAUD / 2UL)) / DEBUG_UART_BAUD - 1UL)
#define DEBUG_UART_BRG_MAX       0xFFFFUL
#if DEBUG_UART_BRG_CALC > DEBUG_UART_BRG_MAX
#error "DEBUG_UART: baud too low for this _XTAL_FREQ"
#endif
#define DEBUG_UART_BRG_VALUE     ((uint16_t)DEBUG_UART_BRG_CALC)

/* 暫存器設定值 */
#define DEBUG_UART_TXSTA_INIT    0x24u   /* TXEN=1, SYNC=0, BRGH=1 */
#define DEBUG_UART_RCSTA_INIT    0x80u   /* SPEN=1（不開 CREN：不接收） */
#define DEBUG_UART_BAUDCON_INIT  0x08u   /* BRG16=1 */

/* 送出等待上限：9600 鮑一個字元約 1 ms，給足夠餘裕；逾時就丟棄，不讓除錯卡死主程式 */
#define DEBUG_UART_TX_TIMEOUT_LOOPS 0xFFFFu

/* 數字轉字串 */
#define DEBUG_DEC_BASE        10u
#define DEBUG_U16_MAX_DIGITS  5u
#define DEBUG_HEX_NIBBLE_BITS 4u
#define DEBUG_HEX_NIBBLE_MASK 0x0Fu
#define DEBUG_HEX_ALPHA_START 10u

#endif /* DEBUG_UART_CONFIG_H */
