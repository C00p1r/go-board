/*
 * lcd_i2c.h — PCF8574 背板 -> HD44780 16x2，4-bit 模式（位址與腳位見 lcd_config.h）
 * 所有函式只能在主迴圈呼叫（會走 I2C，數 ms），絕不可在 ISR 內呼叫。
 */
#ifndef LCD_I2C_H
#define LCD_I2C_H

#include <stdint.h>
#include <stdbool.h>

#define LCD_COLS 16u
#define LCD_ROWS 2u

/* 初始化 I2C 與 LCD。內含 __delay_ms（約 60 ms），只在開機時於主程式呼叫。
 * 回傳 false = 找不到 LCD（之後其他函式也只會快速失敗返回）。 */
bool LCD_Init(void);

/* 清除畫面，內含 __delay_ms（HD44780 需 1.52 ms）；平常更新請用 LCD_WriteLine。 */
void LCD_Clear(void);
void LCD_SetCursor(uint8_t row, uint8_t col);
void LCD_Print(const char *str);

/* 從 (row, 0) 寫滿 16 字元：不足補空白、超過截斷，一次 I2C 交易。true = 成功。 */
bool LCD_WriteLine(uint8_t row, const char *text16);

#endif /* LCD_I2C_H */
