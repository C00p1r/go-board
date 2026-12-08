/*
 * debug_uart.h — 除錯訊息輸出（EUSART TX on RC6，阻塞式送出）
 * 只能在主迴圈呼叫，不可在 ISR 內呼叫（9600 鮑一個字元約 1 ms）。
 * DEBUG_UART_ENABLE = 0 時全部變成空巨集。
 */
#ifndef DEBUG_UART_H
#define DEBUG_UART_H

#include <stdint.h>
#include "debug_uart_config.h"

#if DEBUG_UART_ENABLE
void Debug_Init(void);
void Debug_Print(const char *text);
void Debug_PrintLine(const char *text);   /* text + "\r\n" */
void Debug_PrintDec(uint16_t value);
void Debug_PrintHex8(uint8_t value);      /* 例：0x3F */
void Debug_PrintBits4(uint8_t value);     /* 低 4 bit，高位在左，例：1011 */
void Debug_NewLine(void);
#else
#define Debug_Init()           do { } while (0)
#define Debug_Print(text)      do { (void)(text); } while (0)
#define Debug_PrintLine(text)  do { (void)(text); } while (0)
#define Debug_PrintDec(value)  do { (void)(value); } while (0)
#define Debug_PrintHex8(value) do { (void)(value); } while (0)
#define Debug_PrintBits4(value) do { (void)(value); } while (0)
#define Debug_NewLine()        do { } while (0)
#endif

#endif /* DEBUG_UART_H */
