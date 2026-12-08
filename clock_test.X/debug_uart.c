/*
 * debug_uart.c — 除錯訊息輸出（EUSART，只送不收）
 */
#include "debug_uart.h"

#if DEBUG_UART_ENABLE

#define BITS4_COUNT 4u

static void send_char(char c)
{
    uint16_t loops = DEBUG_UART_TX_TIMEOUT_LOOPS;
    while (!PIR1bits.TXIF) {
        if (--loops == 0u) {
            return;                     /* UART 異常時丟掉字元，不讓主程式卡住 */
        }
    }
    TXREG = (uint8_t)c;
}

static char hex_digit(uint8_t nibble)
{
    if (nibble < DEBUG_HEX_ALPHA_START) {
        return (char)('0' + nibble);
    }
    return (char)('A' + (nibble - DEBUG_HEX_ALPHA_START));
}

void Debug_Init(void)
{
    TRISCbits.TRISC6 = 1;               /* PIC18F4520：TRISC<7:6> 都要設 1，由 EUSART 接管 */
    TRISCbits.TRISC7 = 1;
    BAUDCON = DEBUG_UART_BAUDCON_INIT;
    SPBRGH  = (uint8_t)(DEBUG_UART_BRG_VALUE >> BYTE_SHIFT);
    SPBRG   = (uint8_t)(DEBUG_UART_BRG_VALUE & BYTE_MASK);
    TXSTA   = DEBUG_UART_TXSTA_INIT;
    RCSTA   = DEBUG_UART_RCSTA_INIT;
}

void Debug_Print(const char *text)
{
    while (*text != '\0') {
        send_char(*text);
        text++;
    }
}

void Debug_NewLine(void)
{
    send_char('\r');
    send_char('\n');
}

void Debug_PrintLine(const char *text)
{
    Debug_Print(text);
    Debug_NewLine();
}

void Debug_PrintDec(uint16_t value)
{
    char digits[DEBUG_U16_MAX_DIGITS];
    uint8_t count = 0u;

    do {
        digits[count] = (char)('0' + (value % DEBUG_DEC_BASE));
        value /= DEBUG_DEC_BASE;
        count++;
    } while (value != 0u);

    while (count != 0u) {
        count--;
        send_char(digits[count]);
    }
}

void Debug_PrintHex8(uint8_t value)
{
    send_char('0');
    send_char('x');
    send_char(hex_digit((uint8_t)(value >> DEBUG_HEX_NIBBLE_BITS)));
    send_char(hex_digit((uint8_t)(value & DEBUG_HEX_NIBBLE_MASK)));
}

void Debug_PrintBits4(uint8_t value)
{
    uint8_t bit = BITS4_COUNT;
    while (bit != 0u) {
        bit--;
        send_char(((value >> bit) & 1u) ? '1' : '0');
    }
}

#endif /* DEBUG_UART_ENABLE */
