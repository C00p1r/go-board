# 02 軟體架構（XC8）

## 模組拆分（各自可獨立測試、方便合併進隊友專案）

位置：模組檔都在 repo 的 `clock/`；單機測試用的 `main.c`、`config_bits.c`、`debug_uart.*`、`diag.*` 在 `clock_test.X/`；全組主程式在 `go_board.X/main.c`。

規範見根目錄 `CLAUDE.md`「Code 規範」：可調參數一律放 header，`.c` 內除 0/1 外不出現裸數字；內部一律 `static`；有狀態的模組寫成 enum 狀態機。

| 檔案 | 職責 | 關鍵 |
| --- | --- | --- |
| `hw_config.h` | 硬體設定集中處 | `_XTAL_FREQ`、按鍵/蜂鳴器腳位巨集、Timer0 tick 參數、臨界區 |
| `i2c.h / i2c.c` + `i2c_config.h` | MSSP I2C master 底層 | 100 kHz、輪詢、每個等待都有 timeout；暫存器遮罩在 config |
| `lcd_i2c.h / lcd_i2c.c` + `lcd_config.h` | PCF8574 → HD44780 4-bit 驅動 | 每 byte 拆高/低 nibble，E 下降緣鎖存；位址、指令碼、延遲在 config |
| `buzzer.h / buzzer.c` + `buzzer_config.h` | 非阻塞提示音 | Timer2 + CCP1 PWM（低頻改 Timer2 中斷翻轉 RC2）；音型狀態機 `IDLE → FIRST_TONE → GAP → SECOND_TONE`；**不准用 `__delay_ms()`** |
| `buttons.h / buttons.c` | 4 顆按鍵防彈跳 + RB2 長按（ISR 端） | 每鍵狀態機 `UP → DOWN_CHECK → DOWN → UP_CHECK`；事件位元 `ButtonEvent` |
| `player_timer.h / player_timer.c` | 單一玩家主時間 + 讀秒純邏輯 | 下方「讀秒資料結構」；回傳 `TimerResult` |
| `clock_display.h / clock_display.c` + `display_config.h` | 畫面格式化 + 影子緩衝（只重寫有變的行） | 欄位位置、顯示字串在 `display_config.h` |
| `chess_clock.h / chess_clock.c` + `clock_config.h` | 棋鐘 FSM 與對外接口 | `switch(state)` 分派到各狀態 handler，轉換集中在 `enter_state()`；時間參數在 `clock_config.h` |
| `clock_setting.h / clock_setting.c` | SETTING 選值子狀態機（純邏輯） | 狀態 = 選取欄位 `SettingField`（MAIN_TIME → BYO_SEC → BYO_COUNT），`Setting_Handle(SettingInput)`；可選值清單與開機預設在 `clock_config.h` |
| `tick_timer.h / tick_timer.c` | Timer0 10 ms tick | `Clock_Init()` 啟動、`Clock_ISR()` 處理；reload 用「加」的不漂移；參數在 `hw_config.h` 的 `TICK_*` |
| `clock_types.h` | 共用型別 | `Player`、`PlayerSlot`、`TimeControl` |
| `main.c` + `main_config.h` + `config_bits.c` | 單機測試用（時脈、ISR、假棋盤、config bits） | 整合時不用搬；整合範例見 `go_board.X/main.c` |
| `debug_uart.*` + `diag.*` | 單機除錯（UART RC6，9600） | 整合時不用搬（RC6/RC7 給 KataGo） |

相依方向：`chess_clock` → `tick_timer` / `buttons` / `player_timer` / `clock_setting` / `clock_display` / `buzzer`；`clock_display` → `clock_setting`（只用 `SettingField` 型別）、`lcd_i2c` → `i2c`。下層不知道上層。

## 鐵則
**Timer ISR 內絕不呼叫 I2C / LCD 函式。** I2C 傳輸數 ms，會阻塞其他中斷，也會破壞 WS2812B 的微秒級時序。ISR 只設旗標。

## Timer0 ISR（每 10 ms，`Clock_Tick10ms()`）
1. 待處理 tick 數 +1（實作上不是 `flag_1s`：主迴圈把 tick 記到當前回合方，滿 100 才扣 1 秒，換手時保留不足 1 秒的部分，見 05）
2. 掃描 RB1~RB4；連續 2 次（20 ms）為 Low 才算有效按下（軟體防彈跳）。需支援**長按**偵測（RB2 > 2 s，暫停中中止對局用）。
3. 蜂鳴器發聲中 → 遞減剩餘時間，歸零關 PWM（音型多段者也在此推進，例如違規音 2 聲）。

## 主迴圈 `while(1)`
1. `flag_1s` → 清旗標，更新當前玩家時間／讀秒；讀秒最後 5 秒觸發短音；`lcd_dirty = 1`
2. 處理按鍵事件 → 狀態轉換，或交給棋盤邏輯（拍鐘事件）
3. `lcd_dirty` → 才經 I2C 重畫 LCD（正常約每秒一次；事件觸發時也會）

## 讀秒資料結構

```c
typedef struct {              // player_timer.h
    uint16_t main_sec;    // 剩餘主時間（秒）
    uint8_t  byo_sec;     // 當前讀秒倒數（秒）
    uint8_t  byo_times;   // 剩餘讀秒次數
    uint8_t  in_byoyomi;  // 0: 主時間, 1: 讀秒
} PlayerTimer_t;
```

### 每秒更新（只更新當前回合方）
- `in_byoyomi == 0`：`main_sec--`；歸零 → `in_byoyomi = 1`，`byo_sec = 設定讀秒秒數`
- `in_byoyomi == 1`：`byo_sec--`；
  - 歸零且 `byo_times > 1` → `byo_times--`，`byo_sec` 重置
  - 歸零且 `byo_times == 1` → **超時負** → `CLOCK_GAME_OVER`

### 合法拍鐘換手
- 若拍鐘方 `in_byoyomi == 1` → `byo_sec` 重置為設定值，`byo_times` 不變
- 換對方開始計時

## FSM 狀態
`CLOCK_SETTING` → `CLOCK_BLACK_TURN` ⇄ `CLOCK_WHITE_TURN`，任一回合可進 `CLOCK_PAUSED`，超時進 `CLOCK_GAME_OVER`。詳細轉換表見 [03_behavior_spec.md](03_behavior_spec.md)。
