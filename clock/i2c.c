/*
 * i2c.c — MSSP I2C master（PIC18F4520），輪詢式。
 * 每個等待都有上限：LCD 沒接或匯流排卡死時幾 ms 內就放棄，MCU 不會卡死。
 */
#include "i2c_config.h"
#include "i2c.h"

static bool is_bus_busy(void)
{
    return ((SSPCON2 & I2C_SSPCON2_BUSY_MASK) != 0u) || ((SSPSTAT & I2C_SSPSTAT_RW_MASK) != 0u);
}

/* 關閉再開啟 MSSP 是 datasheet 建議的錯誤恢復方式 */
static void recover_bus(void)
{
    SSPCON1bits.SSPEN = 0;
    PIR2bits.BCLIF = 0;
    SSPCON1bits.WCOL = 0;
    SSPCON1bits.SSPEN = 1;
}

static bool wait_until_idle(void)
{
    uint16_t loops = I2C_TIMEOUT_LOOPS;
    while (is_bus_busy()) {
        if (--loops == 0u) {
            recover_bus();
            return false;
        }
    }
    return true;
}

void I2C_Init(void)
{
    TRISCbits.TRISC3 = 1;           /* 開汲極由 MSSP 硬體控制，腳必須是輸入 */
    TRISCbits.TRISC4 = 1;
    SSPSTAT = I2C_SSPSTAT_SLEW_OFF;
    SSPCON1 = I2C_SSPCON1_MASTER_ON;
    SSPCON2 = I2C_SSPCON2_IDLE;
    SSPADD  = I2C_SSPADD_VALUE;
    PIR1bits.SSPIF = 0;
    PIR2bits.BCLIF = 0;
}

/* 隊友的 ws_init() 會寫 SSPCON1 = 0 關掉 MSSP；呼叫順序不對也能自己恢復 */
static bool is_master_mode(void)
{
    return (SSPCON1 & I2C_SSPCON1_MODE_MASK) == I2C_SSPCON1_MASTER_ON;
}

bool I2C_Start(void)
{
    uint16_t loops = I2C_TIMEOUT_LOOPS;
    if (!is_master_mode()) {
        I2C_Init();
    }
    if (!wait_until_idle()) {
        return false;
    }
    PIR2bits.BCLIF = 0;
    SSPCON2bits.SEN = 1;
    while (SSPCON2bits.SEN) {
        if (--loops == 0u) {
            recover_bus();
            return false;
        }
    }
    if (PIR2bits.BCLIF) {           /* SDA/SCL 被別人拉住 */
        recover_bus();
        return false;
    }
    return true;
}

void I2C_Stop(void)
{
    uint16_t loops = I2C_TIMEOUT_LOOPS;
    if (!wait_until_idle()) {
        return;
    }
    SSPCON2bits.PEN = 1;
    while (SSPCON2bits.PEN) {
        if (--loops == 0u) {
            recover_bus();
            return;
        }
    }
}

bool I2C_Write(uint8_t data)
{
    uint16_t loops = I2C_TIMEOUT_LOOPS;
    if (!wait_until_idle()) {
        return false;
    }
    SSPCON1bits.WCOL = 0;
    SSPBUF = data;
    if (SSPCON1bits.WCOL) {
        SSPCON1bits.WCOL = 0;
        return false;
    }
    while (SSPSTATbits.BF) {
        if (--loops == 0u) {
            recover_bus();
            return false;
        }
    }
    if (!wait_until_idle()) {       /* 等第 9 個 clock（ACK）結束 */
        return false;
    }
    return SSPCON2bits.ACKSTAT == 0u;
}

bool I2C_Probe(uint8_t addr7)
{
    return I2C_WriteBytes(addr7, (const uint8_t *)0, 0u);
}

bool I2C_WriteBytes(uint8_t addr7, const uint8_t *data, uint8_t len)
{
    bool ok;
    uint8_t i;
    if (!I2C_Start()) {
        return false;
    }
    ok = I2C_Write((uint8_t)(addr7 << I2C_ADDR_WRITE_SHIFT));
    for (i = 0u; ok && i < len; i++) {
        ok = I2C_Write(data[i]);
    }
    I2C_Stop();
    return ok;
}
