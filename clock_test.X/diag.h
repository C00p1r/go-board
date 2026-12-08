/*
 * diag.h — 上機除錯報告（經 debug_uart 輸出）
 *
 *   開機：Diag_ReportBoot()   重置原因、振盪器狀態（在 start_oscillator 之後、其他初始化之前）
 *         Diag_ReportI2C()    SCL/SDA 電位 + 全位址掃描（在 I2C 初始化之後）
 *   主迴圈：Diag_Monitor(t)   狀態切換、按鍵變化立即印；每秒一行心跳
 *
 * 只能在主迴圈呼叫。DIAG_ENABLE = 0 時全部變成空巨集。
 */
#ifndef DIAG_H
#define DIAG_H

#include <stdint.h>
#include "diag_config.h"

#if DIAG_ENABLE
void Diag_ReportBoot(void);
void Diag_ReportI2C(void);
void Diag_Monitor(uint16_t uptime_ticks);
#else
#define Diag_ReportBoot()       do { } while (0)
#define Diag_ReportI2C()        do { } while (0)
#define Diag_Monitor(ticks)     do { (void)(ticks); } while (0)
#endif

#endif /* DIAG_H */
