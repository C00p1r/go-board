# 04 與隊友整合的接口

目標：我們的模組只透過一組明確函式與隊友互動；隊友不碰我們的內部狀態，我們也不碰盤面。

## 原計畫中的交握函式（`chess_clock.h`）

```c
// 偵測到有效拍鐘時回傳事件，由主程式決定是否放行
uint8_t Clock_PopPressEvent(void);   // 0: 無事件, 1: 黑方拍鐘, 2: 白方拍鐘

// 主程式驗證落子合法（非禁著點、非打劫）後呼叫，正式換邊計時
void Clock_ConfirmSwitchTurn(void);

// 主程式驗證落子違規時呼叫，低音警示且不換邊
void Buzzer_PlayIllegalMove(void);
```

### 預期流程
```
while(1) {
    Clock_Task();                       // 我們：處理 1s tick、按鍵、LCD 重畫
    ev = Clock_PopPressEvent();
    if (ev) {
        if (Board_TryCommitMove(ev))    // 隊友：規則判斷
            Clock_ConfirmSwitchTurn();
        else
            Buzzer_PlayIllegalMove();   // 規格同時要求 LCD 顯示 ILLEGAL 1.5 s
    }
    ...隊友其他工作（LED 刷新、搖桿）...
}
```

### 建議的調整（尚未與隊友確認）
- `Buzzer_PlayIllegalMove()` 只響聲，但規格同時要 LCD 顯示 `!! ILLEGAL MOVE!` 1.5 s → 建議改成（或另加）`Clock_RejectMove()`，由棋鐘模組一次處理聲音＋畫面。
- `Clock_PopPressEvent()` 只在 BLACK/WHITE_TURN 且按的是當前方的鍵才產生事件，其他狀態一律不產生。
- 實際整合（隊友 9×9 main.c，模型 B）：`Clock_Init()`、ISR 內 `Clock_ISR()`、主迴圈 `Clock_Task()`、落子時 `Clock_IsRunning()` / `Clock_GetTurn()` / `Clock_ConfirmSwitchTurn()` / `Clock_RejectMove()`。完整範例：`go_board.X/main.c`，說明見 07。

## 共用資源與衝突檢查

| 資源 | 我們 | 隊友 | 狀態 |
| --- | --- | --- | --- |
| RB0 / INT0 | （已讓出，黑拍鐘改 RB4） | 搖桿 SW，INT0 下降緣 | ✅ 已解決 |
| MSSP（唯一一個） | I2C → LCD | WS2812B 改用 RC5 組語 bit-bang（`ws_init()` 會清 SSPCON1，I2C 會自動重開）；進階 SD 卡要 SPI | ✅ 燈條無衝突；⚠ SD 卡仍衝突 |
| Timer0 | 10 ms tick | 不用 | ✅ |
| Timer2 + CCP1 | 蜂鳴器 PWM | 不用 | ✅ |
| 中斷向量 / ISR | 需要 Timer0 中斷 | 全專案只有一個高優先 ISR（+ 低優先） | ✅ 隊友的 ISR 加一行 `Clock_ISR()` |
| `PBADEN` / `ADCON1` | RB1~4 需數位 | `PBADEN=OFF`、`ADCON1=0x0D`（只有 AN0/AN1 類比） | ✅ |
| Fosc | 決定 SSPADD、Timer0 reload、PWM 參數 | WS2812B 時序強烈依賴 Fosc | ✅ 兩邊都是 32 MHz |
| EUSART RC6/RC7 | 單機除錯才用（整合不帶 debug_uart） | KataGo UART | ✅ |
| 中斷關閉時間 | Timer0 tick 可容忍延遲 | WS2812B 送 81 顆約需關中斷 ~2.5 ms | 可接受（<10 ms），但 tick 要用「旗標不丟失」寫法 |

## 落子模型（需全組定案）
兩種可能，會改變接口：
- **A. 拍鐘 = 確認落子**：搖桿選點 → 按拍鐘鍵 → 棋盤判斷合法性 → 合法才換邊。（本計畫書的假設）
- **B. 搖桿按下即落子**：棋盤先判斷並落子，之後玩家拍鐘只負責換邊；那合法性判斷就不在拍鐘時發生。
