# 07 隊友整合說明（API 用法）

**最快的路**：直接看 [`go_board.X/main.c`](../go_board.X/main.c)。它是隊友 Notion 交接文件的 9×9 `main.c` 原封不動，只加了標 `[棋鐘]` 的 7 處。已用 XC8 2.46 `-O2` 編譯通過：程式 9.5 KB、RAM 571 B。燈條組語、搖桿、接線一行都沒改。

## 0. 檔案在哪

在這個 repo 裡已經整合好：棋鐘模組全部在 `clock/`，`go_board.X` 專案已把它們加入並設好 include 路徑 `../clock`，**不用複製**。
以下清單只在「另開新的 MPLAB X 專案」時才需要：


- Source Files（10）：`chess_clock_headless.c`（`CLOCK_HW_PRESENT=0` 才有內容）+ `i2c.c` `lcd_i2c.c` `buzzer.c` `buttons.c` `player_timer.c` `clock_display.c` `clock_setting.c` `chess_clock.c` `tick_timer.c`
- Header Files（16）：`hw_config.h` `clock_types.h` `clock_config.h` `display_config.h` `i2c_config.h` `lcd_config.h` `buzzer_config.h`
  `i2c.h` `lcd_i2c.h` `buzzer.h` `buttons.h` `player_timer.h` `clock_display.h` `clock_setting.h` `chess_clock.h` `tick_timer.h`
- **不要帶**（只屬於單機測試）：`main.c` `main_config.h` `config_bits.c` `debug_uart.*` `diag.*`。
  - config bits 用你們 main.c 那份就好，兩邊設定一致。
  - 除錯 UART 會佔 RC6/RC7，那是 KataGo 的 UART，所以不帶。

你只需要 `#include "chess_clock.h"`，其他都是內部模組。

## 1. 佔用資源（已避開你們用的腳位）

| 資源 | 用途 | 備註 |
| --- | --- | --- |
| Timer0 | 10 ms tick（16-bit, 1:2） | `Clock_Init()` 會啟動，`Clock_ISR()` 會處理 |
| Timer2 + CCP1 | 蜂鳴器 | 2 kHz 以上用硬體 PWM；低頻用 Timer2 中斷翻轉 RC2 |
| MSSP | I2C master 100 kHz → LCD | `ws_init()` 的 `SSPCON1 = 0` 不用刪：I2C 每次傳輸前會檢查並自己重新開啟 |
| RB1 / RB2 / RB3 / **RB4** | 白拍鐘 / 設定 / 暫停 / **黑拍鐘**，內部上拉 | **RB0 留給搖桿 SW**；不使用 INT0/1/2 |
| RC2 | 蜂鳴器 I/O | CCP1 固定腳 |
| RC3 / RC4 | I2C SCL / SDA | MSSP 固定腳；RC5 燈條不受影響 |
| 中斷 | Timer0（每 10 ms）、Timer2（只在播放低頻音時） | `Clock_Init()` 會開 `TMR0IE`、`PEIE`；`GIE` 由你開 |

不會動：`ADCON1`、Port A、RC5、RB0 / INT0、EUSART。Config 需要 `PBADEN = OFF`，你們已設。

## 2. 要加的 7 處

```c
#include "chess_clock.h"                       // 1

void __interrupt() isr(void) {
    if (INTCONbits.INT0IE && INTCONbits.INT0IF) { ... }   // 你們原本的
    Clock_ISR();                                // 2：Timer0 tick + 蜂鳴器
}

void try_place(void) {
    if (!Clock_IsRunning()) return;             // 3：設定 / 暫停 / 終局時不能下
    turn = Clock_GetTurn();                     // 4：輪到誰由棋鐘決定（BLACK=1 / WHITE=2 與棋鐘相同）
    if (rule_play(cur_x, cur_y, turn) == MOVE_OK)
        Clock_ConfirmSwitchTurn();              // 5：合法 → 換邊音、對方開始計時（讀秒中重置秒數）
    else
        Clock_RejectMove();                     // 5：違規 → 違規音 + LCD「!! ILLEGAL MOVE!」1.5 s，不換邊
}

void main(void) {
    clock_init(); ws_init(); adc_init(); btn_init();
    Clock_Init();                               // 6：LCD、按鍵、蜂鳴器、Timer0（GIE = 1 之前）
    __delay_ms(50);
    INTCONbits.GIE = 1;
    while (1) {
        Clock_Task();                           // 7：讀秒、按鍵、LCD 更新（I2C 只在這裡）
        ...你們原本的搖桿 / 落子 / render...
    }
}
```

**落子模型（B）**
- 按搖桿就是落子，棋鐘跟著換邊。
- `Clock_ConfirmSwitchTurn()` 不需要先有人按拍鐘鍵，可以直接呼叫。
- 拍鐘鍵（RB4 黑 / RB1 白）只用在設定畫面選值。
- 對局中不用呼叫 `Clock_PopPressEvent()`。

**KataGo**
- AI 落子也走同一段：`rule_play()` 合法 → `Clock_ConfirmSwitchTurn()`。

**時序**
- 你們主迴圈約 25 ms 一圈（`__delay_ms(20)` + `ws_show` + ADC）。`Clock_Task()` 跟著跑就夠，tick 會累積補算，計時不受影響。
- LCD 有變化時，每改一行約 7 ms（I2C）。
- `ws_show()` 關中斷約 2.4 ms 沒關係：
  - Timer0 用「加 reload」的寫法，中斷晚到 < 10 ms 不丟 tick、不漂移。
  - 只有 1500 / 500 / 400 Hz 提示音會有一點斷續。

**選配**
- 新一局要清盤時，偵測 `Clock_GetState()` 從 `CLOCK_SETTING` 變成 `CLOCK_BLACK_TURN`，就清 `board[][]`。

## 3. 可調參數
硬體相關在 **`hw_config.h`**：
- `_XTAL_FREQ`：改了以後，I2C SSPADD、Timer0 reload、蜂鳴器暫存器值都會自動重算。
- `BTN_*_IS_DOWN()` + `BTN_TRIS_INIT()` + `BTN_PULLUP_INIT()`：按鍵腳位。
- `TICK_TIMER0_COMP`（預設 11）：依 `-O0` 組語估算。你們用 `-O2`，誤差約 0.02%，遠小於 INTOSC ±1%，可不理。

其他：
- LCD 位址：`lcd_config.h` 的 `LCD_I2C_ADDR`（預設 `0x27`）。
- 設定選單的可選值與開機預設：`clock_config.h`。
- 音效：`buzzer_config.h`。
- 畫面字串：`display_config.h`。

編譯選項：
- `CLOCK_HW_PRESENT=0`：沒有棋鐘硬體時改用 `chess_clock_headless.c` 替身。API 完全相同：開機就是黑方回合，`Clock_IsRunning()` 永遠為 1，合法換邊、違規不換，沒有計時和畫面。`go_board.X` 的 `no_clock` 組態已設好。
- `CLOCK_AUTO_CONFIRM=1`：拍鐘直接換邊（單機測試用）。
- `BUZZER_SOFT_TONE=0`：不用 Timer2 中斷，低頻音改成 1953 Hz。

## 4. 查詢函式

| 函式 | 說明 |
| --- | --- |
| `Clock_IsRunning()` | 1 = 黑/白回合計時中（可落子）；暫停、設定、終局 = 0 |
| `Clock_GetTurn()` | 1 黑 / 2 白（暫停時回傳暫停前那方），其他 0 |
| `Clock_GetState()` | `CLOCK_SETTING` / `CLOCK_BLACK_TURN` / `CLOCK_WHITE_TURN` / `CLOCK_PAUSED` / `CLOCK_GAME_OVER` |
| `Clock_GetWinner()` | 終局時 1 黑勝 / 2 白勝 |
| `Clock_GetPlayerTimer(player)` | 某方剩餘時間（唯讀，`PlayerTimer_t` 在 `player_timer.h`） |
| `Clock_PopPressEvent()` | 模型 A 用（拍鐘鍵 = 確認落子）；模型 B 不需要 |
| `Buzzer_Play(freq, ms)` | 任意非阻塞音（主迴圈呼叫） |

**不可在 ISR 呼叫**：
- `Clock_Task`、`Clock_Confirm*`、`Clock_RejectMove`
- 所有 `LCD_*` / `I2C_*`、`Buzzer_Play*`

ISR 裡只能放 `Clock_ISR()`。

## 5. 單元測試（PC）
`sh tests/run_tests.sh`（需 gcc）：
- `test_clock_logic.c`：棋鐘 FSM、`player_timer`、`buttons`、`clock_display`。Timer0 用 `tests/host_tick_timer.c` 替身。
- `test_buzzer.c`：蜂鳴器暫存器計算與音型狀態機。
