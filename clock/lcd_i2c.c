/*
 * lcd_i2c.c — PCF8574 -> HD44780 4-bit 驅動
 *
 * 一個 I2C byte 在 100 kHz 約 90 us，遠大於 HD44780 的 E 脈寬與 37 us 執行時間，
 * 所以一般字元/指令不需延遲；只有 Clear 與初始化需要 delay。
 */
#include "hw_config.h"
#include "i2c.h"
#include "lcd_config.h"
#include "lcd_i2c.h"

typedef enum {
    LCD_REG_COMMAND,
    LCD_REG_DATA
} LcdRegister;

static bool s_transfer_ok;    /* 目前這筆 I2C 交易是否還成功 */

/* ---- 一筆交易：Start/位址 → 多個 byte → Stop ---- */
static void begin_transfer(void)
{
    s_transfer_ok = I2C_Start();
    if (s_transfer_ok) {
        s_transfer_ok = I2C_Write(LCD_I2C_WRITE_ADDR);
    }
}

static void send_expander_byte(uint8_t value)
{
    if (s_transfer_ok) {
        s_transfer_ok = I2C_Write(value);
    }
}

static bool end_transfer(void)
{
    I2C_Stop();
    return s_transfer_ok;
}

static uint8_t rs_bits_of(LcdRegister reg)
{
    return (reg == LCD_REG_DATA) ? LCD_PCF_RS : 0u;
}

/* E 下降緣鎖存，所以同一個 nibble 先送 E=1 再送 E=0 */
static void send_nibble(uint8_t high_nibble, LcdRegister reg)
{
    uint8_t value = (uint8_t)((high_nibble & LCD_PCF_DATA_MASK) | LCD_PCF_BACKLIGHT | rs_bits_of(reg));
    send_expander_byte((uint8_t)(value | LCD_PCF_E));
    send_expander_byte(value);
}

static void send_byte(uint8_t value, LcdRegister reg)
{
    send_nibble(value, reg);
    send_nibble((uint8_t)(value << LCD_NIBBLE_SHIFT), reg);
}

static void send_command(uint8_t command)
{
    begin_transfer();
    send_byte(command, LCD_REG_COMMAND);
    (void)end_transfer();
}

static void send_init_nibble(uint8_t high_nibble)
{
    begin_transfer();
    send_nibble(high_nibble, LCD_REG_COMMAND);
    (void)end_transfer();
}

static uint8_t ddram_address_of(uint8_t row, uint8_t col)
{
    uint8_t row_base = row ? LCD_ROW1_DDRAM : LCD_ROW0_DDRAM;
    return (uint8_t)(LCD_CMD_SET_DDRAM | (uint8_t)(row_base + (col & LCD_COL_MASK)));
}

bool LCD_Init(void)
{
    bool present;

    I2C_Init();
    __delay_ms(LCD_POWER_ON_DELAY_MS);

    begin_transfer();
    send_expander_byte(LCD_PCF_BACKLIGHT);
    present = end_transfer();

    send_init_nibble(LCD_INIT_NIBBLE_8BIT);
    __delay_ms(LCD_INIT_FIRST_DELAY_MS);
    send_init_nibble(LCD_INIT_NIBBLE_8BIT);
    __delay_ms(LCD_INIT_STEP_DELAY_MS);
    send_init_nibble(LCD_INIT_NIBBLE_8BIT);
    __delay_ms(LCD_INIT_STEP_DELAY_MS);
    send_init_nibble(LCD_INIT_NIBBLE_4BIT);
    __delay_ms(LCD_INIT_STEP_DELAY_MS);

    send_command(LCD_CMD_FUNCTION_4BIT_2LINE);
    send_command(LCD_CMD_DISPLAY_OFF);
    LCD_Clear();
    send_command(LCD_CMD_ENTRY_INCREMENT);
    send_command(LCD_CMD_DISPLAY_ON);
    return present;
}

void LCD_Clear(void)
{
    send_command(LCD_CMD_CLEAR);
    __delay_ms(LCD_CLEAR_DELAY_MS);
}

void LCD_SetCursor(uint8_t row, uint8_t col)
{
    send_command(ddram_address_of(row, col));
}

void LCD_Print(const char *str)
{
    begin_transfer();
    while (*str != '\0' && s_transfer_ok) {
        send_byte((uint8_t)*str, LCD_REG_DATA);
        str++;
    }
    (void)end_transfer();
}

bool LCD_WriteLine(uint8_t row, const char *text16)
{
    uint8_t col;
    bool reached_end = false;
    char c;

    begin_transfer();
    send_byte(ddram_address_of(row, 0u), LCD_REG_COMMAND);
    for (col = 0u; col < LCD_COLS && s_transfer_ok; col++) {
        c = reached_end ? ' ' : text16[col];
        if (c == '\0') {
            reached_end = true;
            c = ' ';
        }
        send_byte((uint8_t)c, LCD_REG_DATA);
    }
    return end_transfer();
}
