/*
 * i2c_config.h — MSSP I2C master 的參數與暫存器位元遮罩（i2c.c 內部使用）
 */
#ifndef I2C_CONFIG_H
#define I2C_CONFIG_H

#include "hw_config.h"

#ifndef I2C_BAUD
#define I2C_BAUD 100000UL
#endif

/* SSPADD = Fcy / baud - 1 ；32 MHz, 100 kHz → 79 */
#define I2C_SSPADD_CALC        ((INSTRUCTION_CLOCK_HZ / I2C_BAUD) - 1UL)
#define I2C_SSPADD_MIN         3UL       /* datasheet：master 模式 SSPADD 不可小於 3 */
#define I2C_SSPADD_MAX         255UL
#if I2C_SSPADD_CALC > I2C_SSPADD_MAX || I2C_SSPADD_CALC < I2C_SSPADD_MIN
#error "I2C: SSPADD out of range for this _XTAL_FREQ / I2C_BAUD"
#endif
#define I2C_SSPADD_VALUE       ((uint8_t)I2C_SSPADD_CALC)

/* 等待上限 ≈ 1 ms 以上（每圈至少 4 Tcy）；一個 byte 在 100 kHz 只需 ~90 us。 */
#define I2C_LOOPS_PER_MS_DIV   4000UL
#define I2C_CYCLES_PER_LOOP    4UL
#define I2C_TIMEOUT_LOOPS      ((uint16_t)((_XTAL_FREQ / I2C_LOOPS_PER_MS_DIV) / I2C_CYCLES_PER_LOOP))

/* 暫存器設定值與遮罩 */
#define I2C_SSPSTAT_SLEW_OFF   0x80u   /* SMP=1：100 kHz 關閉 slew-rate 控制 */
#define I2C_SSPCON1_MASTER_ON  0x28u   /* SSPEN=1, SSPM=1000（I2C master, Fosc/(4*(SSPADD+1))） */
#define I2C_SSPCON1_MODE_MASK  0x2Fu   /* SSPEN | SSPM3..0：用來確認 MSSP 仍是 I2C master */
#define I2C_SSPCON2_IDLE       0x00u
#define I2C_SSPCON2_BUSY_MASK  0x1Fu   /* SEN | RSEN | PEN | RCEN | ACKEN */
#define I2C_SSPSTAT_RW_MASK    0x04u   /* R/W：master 傳送進行中 */

#define I2C_ADDR_WRITE_SHIFT   1u      /* 7-bit 位址左移 1，R/W=0 為寫入 */

#endif /* I2C_CONFIG_H */
