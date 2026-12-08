# 00 專題總覽與分工範圍

> 來源：組長提供的專題提案（第 38 組）。本檔只保留與本模組相關的事實。

## 專題：PIC18F 智慧 LED 圍棋棋盤
- MCU：**PIC18F4520**（40-pin DIP），編譯器 XC8，IDE MPLAB X（整合專案 `go_board.X`，棋鐘單機測試 `clock_test.X`）
- 9×9 圍棋盤，81 顆 WS2812B RGB LED，搖桿落子，MCU 即時判斷提子／禁著點／打劫
- 進階：UART 連電腦跑 KataGo、SPI 接 SD 卡存 SGF

## 全組功能與負責人

| 功能 | 原理 / 周邊 | 負責 |
| --- | --- | --- |
| RGB LED 棋盤（81 × 3 bytes 色彩陣列） | WS2812B 單線時序 | 隊友 |
| 搖桿落子（X/Y 走 ADC，按下觸發 INT0） | ADC、外部中斷 | 隊友 |
| 規則判斷（81 bytes 盤面，flood fill 算氣） | 軟體 | 隊友 |
| **LCD 棋鐘（倒數、讀秒）** | Timer、I2C LCD | **我們** |
| **提示音（含違規提示）** | CCP1 PWM | **我們**（隊友呼叫我們的 API） |
| AI 對弈（進階） | EUSART | 隊友 |
| 棋譜儲存（進階） | SPI（MSSP） | 隊友 |

## 我們的範圍 = 「棋鐘與提示模組」
1. I2C 1602 LCD（PCF8574 背板）顯示
2. 4 顆按鍵：黑拍鐘、白拍鐘、設定/確認、暫停/調整
3. 棋鐘 FSM + 讀秒（byo-yomi）
4. 蜂鳴器非阻塞提示音（也提供給規則判斷模組用）
5. 對外整合接口（見 [04_integration_interface.md](04_integration_interface.md)）

犯規判斷**不是**我們做；我們只接收「合法／違規」的結果並反應。

## 文件索引
- [01_hardware_pinout.md](01_hardware_pinout.md) — 接線、腳位、暫存器設定注意
- [02_software_architecture.md](02_software_architecture.md) — 檔案模組、ISR/主迴圈、讀秒演算法
- [03_behavior_spec.md](03_behavior_spec.md) — FSM 轉換表、LCD 畫面、蜂鳴器音效（驗收標準）
- [04_integration_interface.md](04_integration_interface.md) — 與隊友的接口與資源衝突
- [05_open_issues.md](05_open_issues.md) — 規格矛盾與待決事項
- [06_test_plan.md](06_test_plan.md) — 分階段實作與 Demo 腳本
- [07_api_usage.md](07_api_usage.md) — 隊友整合：ISR / 主迴圈呼叫方式、腳位巨集、佔用資源
