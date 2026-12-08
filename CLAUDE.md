# go-board — PIC18F4520 智慧 LED 圍棋棋盤（全組 repo）

PIC18F4520 + XC8 v2.46（MPLAB X）。全組說明、接線總表、協作規則在 `README.md`，動手前先讀。

- `go_board.X/`：全組整合主程式（燈條、搖桿、棋盤、主迴圈），-O2。**`ws_show()` 組語、`__near` 宣告、32 MHz、-O2 不准動。**
- `clock/`：棋鐘與提示模組（I2C LCD、按鍵、讀秒 FSM、蜂鳴器）；單機測試專案 `clock_test.X/`。
- `rules/`：規則判斷 `rule_play()`（規則組）。
- `docs/`：00–07 規格；`docs/05_open_issues.md` 待決事項（決定後更新）。

只改使用者負責的資料夾；要動別人的檔、接線或共用資源（Timer、中斷、MSSP、腳位），先更新 README 第 3、4 節並告知使用者。

## Code 規範（`clock/` 必須遵守；其他資料夾由該組決定）
1. **細節設定放 header**：腳位、頻率、時長、LCD 欄位、顯示字串、暫存器遮罩等可調參數，以具名巨集定義在 `.h`（硬體相關集中在 `clock/hw_config.h`，模組參數放 `<module>_config.h`）。`.c` 內不出現 0/1 以外的裸數字。
2. **模組化**：一個模組一個職責，`.h` 只公開必要 API，內部變數與函式一律 `static`；模組之間只透過 API 溝通。
3. **程式自己說明自己**：`enum` 表示狀態／事件／玩家，函式用動詞命名、短小單一用途；註解只寫「為什麼」。
4. **盡量用狀態機**：`enum` 狀態 + 事件 → `switch(state)`；狀態轉換集中在 `enter_state()`。

硬規則：
- 全專案只有一個 `__interrupt()`（在 `go_board.X/main.c`）；ISR 內不得呼叫 I2C/LCD，只設旗標；提示音不得用 `__delay_ms()`。
- 改完 `clock/` 要跑 `sh tests/run_tests.sh`，並確認 `go_board.X`（`default` 與 `no_clock` 兩個組態）與 `clock_test.X` 都能用 XC8 編譯。
- 各組材料分開：燈條組只有燈條 + 搖桿（用 `no_clock`），棋鐘組只有 LCD + 按鍵 + 蜂鳴器（用 `clock_test.X`）；改 API 時兩種模式都要能用（`chess_clock.c` 與 `chess_clock_headless.c` 同步）。
