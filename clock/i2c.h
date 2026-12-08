/*
 * i2c.h — MSSP I2C master（輪詢、100 kHz、所有等待迴圈皆有 timeout）
 * 腳位：SCL = RC3, SDA = RC4（MSSP 固定腳）。參數見 i2c_config.h。
 * 只能在主迴圈呼叫，不可在 ISR 內呼叫。
 */
#ifndef I2C_H
#define I2C_H

#include <stdint.h>
#include <stdbool.h>

void I2C_Init(void);
bool I2C_Start(void);              /* false = timeout / bus collision */
void I2C_Stop(void);
bool I2C_Write(uint8_t data);      /* true = slave ACK */

/* Start + 位址(寫) + data[0..len-1] + Stop；true = 全部 ACK */
bool I2C_WriteBytes(uint8_t addr7, const uint8_t *data, uint8_t len);

/* Start + 位址(寫) + Stop；true = 該位址有裝置回 ACK（I2C 掃描用） */
bool I2C_Probe(uint8_t addr7);

#endif /* I2C_H */
