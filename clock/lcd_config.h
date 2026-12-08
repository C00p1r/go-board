/*
 * lcd_config.h — PCF8574 背板 / HD44780 的位址、腳位對應、指令碼與初始化延遲
 */
#ifndef LCD_CONFIG_H
#define LCD_CONFIG_H

/* 7-bit 位址：PCF8574T 多為 0x27，PCF8574AT 多為 0x3F */
#ifndef LCD_I2C_ADDR
#define LCD_I2C_ADDR 0x27u
#endif
#define LCD_I2C_WRITE_ADDR      ((uint8_t)(LCD_I2C_ADDR << 1))   /* R/W bit = 0 */

/* PCF8574 → LCD 腳位：P0=RS, P1=RW, P2=E, P3=背光, P4..P7=D4..D7 */
#define LCD_PCF_RS              0x01u
#define LCD_PCF_RW              0x02u    /* 只寫不讀，永遠 0 */
#define LCD_PCF_E               0x04u
#define LCD_PCF_BACKLIGHT       0x08u
#define LCD_PCF_DATA_MASK       0xF0u    /* D4..D7 在高 nibble */
#define LCD_NIBBLE_SHIFT        4u

/* HD44780 指令 */
#define LCD_CMD_CLEAR           0x01u
#define LCD_CMD_ENTRY_INCREMENT 0x06u    /* 游標右移、不捲動 */
#define LCD_CMD_DISPLAY_OFF     0x08u
#define LCD_CMD_DISPLAY_ON      0x0Cu    /* 無游標、不閃爍 */
#define LCD_CMD_FUNCTION_4BIT_2LINE 0x28u
#define LCD_CMD_SET_DDRAM       0x80u
#define LCD_INIT_NIBBLE_8BIT    0x30u    /* 初始化序列：先強制回 8-bit */
#define LCD_INIT_NIBBLE_4BIT    0x20u

#define LCD_ROW0_DDRAM          0x00u
#define LCD_ROW1_DDRAM          0x40u
#define LCD_COL_MASK            0x0Fu

/* 延遲（只在初始化 / Clear 使用；HD44780 datasheet Figure 24） */
#define LCD_POWER_ON_DELAY_MS   50u      /* > 40 ms */
#define LCD_INIT_FIRST_DELAY_MS 5u       /* > 4.1 ms */
#define LCD_INIT_STEP_DELAY_MS  1u       /* > 100 us */
#define LCD_CLEAR_DELAY_MS      2u       /* > 1.52 ms */

#endif /* LCD_CONFIG_H */
