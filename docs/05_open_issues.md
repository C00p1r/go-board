# 05 待決事項與規格矛盾

整理時發現的問題，寫程式前或整合前要定案。決定後在此打勾並註明結論。
標 **暫定** 者為本模組實作時先採用的做法（程式已照此寫），與隊友 / 組長確認後再改為定案。

## 需與隊友 / 組長確認
- [x] ~~**RB0/INT0 衝突**~~（已解決，見下方「對照隊友交接文件」）：提案說搖桿按鍵觸發 INT0，我們的黑拍鐘也在 RB0/INT0。我們的按鍵是輪詢防彈跳，其實不需要 INT0，可考慮把搖桿留在 INT0、拍鐘鍵改到別的腳（或反之）。
  - **暫定**：按鍵腳位全部集中在 `hw_config.h` 的 `BTN_*_IS_DOWN()` 巨集（預設 RB0..RB3），不使用 INT0/1/2 中斷；整合時改巨集即可搬腳。
- [ ] **落子模型 A / B**（見 04）：拍鐘是否等於確認落子？
  - **暫定**：實作模型 A 的交握（`Clock_PopPressEvent` → `Clock_ConfirmSwitchTurn` / `Clock_RejectMove`）。模型 B 也可直接用：每次 Pop 到事件就呼叫 Confirm。
- [x] **系統時脈 Fosc** — **暫定**：INTOSC 8 MHz + 4x PLL = **32 MHz**（`OSCCON = 0x70`、`OSCTUNEbits.PLLEN = 1`、config `OSC = INTIO67`），`_XTAL_FREQ = 32000000`，定義在 `hw_config.h`。SSPADD（=79）、Timer0 reload、Timer2/PWM 參數全部由此巨集推導。
  - Config：`PBADEN = OFF`、`WDT = OFF`、`LVP = OFF`、`MCLRE = ON`。⚠ `MCLRE = ON` 時 Pin 1 必須有上拉電阻（約 10 kΩ 到 VDD），否則晶片會一直重設（exam_ref 手冊踩雷 #12）。
- [ ] **ISR 統一管理**：誰寫 `interrupt` 函式？我們提供 `Clock_Tick10ms()` 給它呼叫。
  - **暫定**：單機測試的唯一 ISR 放在 `main.c`，內容只有 Timer0 reload + `Clock_Tick10ms()` 與 `Buzzer_ISR()`，方便整段搬進隊友的 ISR（見 07）。
- [ ] **MSSP 只有一個**：I2C LCD 與 SD 卡 SPI 不能同時用（除非 SD 改軟體 SPI 或 LCD 改軟體 I2C）。
- [ ] Timer0 / Timer2 / CCP1 是否有隊友也要用。（本模組佔用：Timer0、Timer2、CCP1、MSSP）
- [x] 違規提示要不要包含 LCD 畫面 → **暫定**：提供 `Clock_RejectMove()`（違規音 + LCD 第 2 行 1.5 s + 不換邊）。`Buzzer_PlayIllegalMove()` 仍保留，只響聲。

## 對照隊友交接文件（Notion「期末專案 - 交接文件」，2026-12-08 版 main.c）
隊友實際用：WS2812B → RC5（pin 24）組語 bit-bang；搖桿 VRx/VRy → RA0/RA1（ADCON1 = 0x0D）；搖桿 SW → **RB0/INT0（pin 33）** 下降緣中斷；32 MHz INTOSC、PBADEN=OFF、MCLRE=ON（與我們相同）；不用任何 Timer；XC8 最佳化 2。
規則接口：`rule_play(x, y, color)` 回傳 `MOVE_OK / MOVE_OCCUPIED / MOVE_SUICIDE / MOVE_KO`，`EMPTY/BLACK/WHITE = 0/1/2`（與 `PLAYER_*` 數值相同）。
我們這邊已配合完成（2026-12-08）；完整整合範例 `go_board.X/main.c` 已用 `-O2` 編譯通過，說明見 07。
- [x] **RB0 腳位衝突** → 我們讓出：黑方鍵改 **RB4（pin 37）**，只改 `hw_config.h`。RB0 留給搖桿 SW。⚠ 實機要把黑方鍵那條線從 pin 33 移到 pin 37。
- [x] **`ws_init()` 的 `SSPCON1 = 0x00`** → 我們配合：`I2C_Start()` 每次先檢查 MSSP 是否還是 I2C master，不是就重新 `I2C_Init()`。隊友不用改，呼叫順序也不限。
- [x] **ISR 只能有一個** → 我們把 Timer0 reload、tick、蜂鳴器包成 `Clock_ISR()`（新模組 `tick_timer.c`），`Clock_Init()` 會自己啟動 Timer0 並開 PEIE。隊友的 ISR 只要加一行。
- [x] **`#pragma config` 只能一份** → 我們的移到 `config_bits.c`，整合時不帶；用隊友那份（內容一致）。
- [x] **EUSART（KataGo 用 RC6/RC7）** → `debug_uart.*`、`diag.*` 只有單機 main.c 會用，整合時不帶。
- [ ] **落子模型 B**（按搖桿 = 落子）→ 隊友的 `try_place()` 要加 3 處（見 07 第 2 節），需組員同意。
- [ ] ⚠ `ws_show()` 關中斷約 2.4 ms：tick 不受影響；1500/500/400 Hz 音有約 10% 斷續，音色略沙。可接受；要改善就讓 `render()` 只在畫面變化時呼叫（隊友的事，選配）。
- [x] 隊友主迴圈的 `__delay_ms(20)` / `__delay_ms(15)`：`Clock_Task()` 約每 25 ms 跑一次，計時會補算，不受影響。
- [x] 最佳化 2 下 `TICK_TIMER0_COMP` 略偏，誤差約 0.02%，可不理。
- [x] 無衝突：RA0/RA1、RC5 vs 我們 RC2/RC3/RC4；Timer0/Timer2/CCP1 隊友沒用；RBPU 兩邊都開；函式/變數名無撞名；RAM（fb 243 B + board 81 B + 我們 ~240 B）足夠。

## 新發現（實作時）
- [ ] **⚠ 32 MHz 下硬體 PWM 產生不了 1500 / 500 / 400 Hz**：Timer2 PWM 最低頻率 = Fosc / (4 × 16 × 256) = **1953 Hz**。
  - **暫定**：`buzzer.c` 對 ≥ 1953 Hz（換邊音 2000 Hz）用 CCP1 硬體 PWM；低於此頻率改用 **Timer2 週期中斷翻轉 RC2**（CCP1 關閉）產生 50% 方波，ISR 需呼叫 `Buzzer_ISR()`。只在響聲期間有中斷，頻率 2f（400 Hz 音 → 800 次/秒，1500 Hz → 3000 次/秒）。
  - 實際頻率：2000.0 / 1502.6 / 500.0 / 400.0 Hz。
  - 替代方案：`BUZZER_SOFT_TONE = 0` → 不用中斷，但低頻音被夾到 1953 Hz；或把提示音全部改為 ≥ 2 kHz。WS2812B 關中斷期間軟體方波會短暫停頓（音色微變，可接受）。
- [x] **Timer0 10 ms**：16-bit、prescaler 1:2（40000 counts），ISR 內用「TMR0 加上 reload」而非覆寫，中斷延遲（例如 WS2812B 關中斷 ~2.5 ms）不會造成漂移或丟 tick（延遲 < 10 ms 即可）。讀寫 TMR0 之間的固定損失（約 20 Tcy + 寫入後停 2 Tcy + prescaler 清除）以 `hw_config.h` 的 `TICK_TIMER0_COMP = 11` counts 補回（依 XC8 2.46 `-O0` 組語估算；改最佳化等級需重算）。殘差 < 1 Tcy / 10 ms，遠小於 INTOSC ±1% 誤差。
- [x] **1 秒更新的實作**：ISR 只累計 10 ms tick 數（不是 `flag_1s`），主迴圈依「當前回合方」累積 10 ms，滿 100 才扣 1 秒。這樣換手時不足 1 秒的時間會保留給該玩家（主時間不會被多扣或少扣）；讀秒中合法拍鐘則整段重置為 N 秒。
- [ ] 雙方「主時間 vs 讀秒」並列時欄位不對齊（`[3x10s]` 在第 9..15 欄，讀秒的 `[2]` 在第 11..13 欄）— 照 docs/03 畫面原樣輸出，未調整。

## 規格內部不一致（自己決定即可，記下結論）
- [x] 超時音：FSM 表寫「長音 2 秒」，音效表寫 `400 Hz 1500 ms`。→ **暫定**：`400 Hz 1500 ms`（以音效表為準）。
- [x] ~~Demo 預設組合 `15 秒 + 10 秒×2` 無法用 `SET MAIN: 05 min` 格式顯示~~ → **已被下一項取代**：設定畫面改為 `MAIN TIME[mm:ss]` / `BYO [NNs] x [N] `，主時間一律 `mm:ss`（見 docs/03）。
- [x] ~~預設組合清單（RB3 循環 4 組）~~ → **決定（上機後由使用者指定，取代預設組合）**：SETTING 改為逐欄調整。RB3 切換欄位（主時間 → 讀秒秒數 → 讀秒次數），RB0 = 下一個值、RB1 = 上一個值（兩端循環），調整時不響聲。可選值：主時間 10 秒 / 1 分 / 5 分 / 10 分 / 20 分；讀秒 10 / 20 / 30 秒；次數 1 / 2 / 3。開機預設 10 秒 + 10 秒 × 2。回到 SETTING 時保留上次的值、選取回主時間。SETTING 中 RB0/RB1 不產生拍鐘事件。清單與預設在 `clock_config.h`，選值子狀態機在 `clock_setting.c`。
- [x] 讀秒「最後 5 秒」提示音 → **暫定**：只在讀秒階段剩 5、4、3、2、1 秒各響一次（1500 Hz 100 ms）；主時間最後 5 秒不響。
- [x] 讀秒畫面 `[2]` 只顯示剩餘次數 — OK，照 docs/03（對齊問題見上）。
- [x] 違規提示 1.5 s 期間又有其他事件 → **暫定**：提示期間第 1 行持續更新；任何會改變畫面的事件（換邊、暫停、超時終局、回設定）都會立即取消提示。再次違規則重新計 1.5 s。
- [x] 暫停時「長按 RB2 > 2 s」→ **暫定**：防彈跳後持續按住 200 個 tick（2 s）觸發一次，回 SETTING（保留目前設定值、時間重置）；暫停中短按 RB2 無反應。GAME_OVER 只有 RB2 能回 SETTING。開局按 RB2 會響換邊音。
- [x] 違規時 LCD 第 1 行 → **暫定**：顯示「正在下的那一方」（含 `>`），例如白方違規時第 1 行為 `>W 04:48 [3x10s]`。
- [x] 暫停畫面在讀秒中的格式（docs/03 未定義）→ **暫定**：`B 07s[2] PAUSED `（秒數 + 剩餘次數），`PAUSED` / `RB3:GO` 與主時間格式同欄位。

## 圍棋規則模組整合（2026-12-11）

- [x] **規則模組放置方式** → 採用獨立的 `rules/rules.c` + `rules/rules.h`，不直接將規則實作放入 `main.c`。
  - 使用 `extern` 共用 `main.c` 的 `board[BOARD_H][BOARD_W]`。
  - `BOARD_W`、`BOARD_H`、`EMPTY`、`BLACK`、`WHITE` 統一由 `rules.h` 定義。
  - MPLAB X 的 `default` 與 `no_clock` 皆加入規則模組及 `../rules` include 路徑。
- [x] **規則判斷** → 採用非遞迴 flood fill，以全域陣列 `mark[81]`、`stk[81]`、`grp[81]` 實作提子、禁著點及打劫。
- [x] **落子整合** → `main.c` 的 `try_place()` 呼叫 `rule_play(x, y, color)`，合法時呼叫 `Clock_ConfirmSwitchTurn()`，違規時呼叫 `Clock_RejectMove()`。
- [x] **清盤整合** → `clear_board()` 同時重設 `ko_p = 255` 及雙方 `captured[]` 提子紀錄。
- [x] **PC 端測試** → `tests/test_rules.c` 與 `rules/rules.c` 使用 GCC 聯合編譯，README 第 6 節共 11 項測試全部通過（11/11，0 failed checks）。
- [x] **PIC 編譯驗證** → 使用 XC8 v3.00、-O2，兩種組態皆 BUILD SUCCESSFUL。
  - `default`：Program 10488 B（32.0%），RAM 820 B（53.4%）。
  - `no_clock`：Program 2192 B（6.7%），RAM 733 B（47.7%）。
  - 共用專案保留原本 XC8 v2.46 設定，v2.46 尚未驗證。
- [ ] **實體棋盤測試** → 尚未接線及燒錄，待上機確認提子、禁著點、打劫、合法換手及清盤功能。
- [ ] **UART / KataGo 組介面確認** → AI 落子同樣透過 `rule_play(x, y, color)` 判斷。
- [ ] **數地組介面確認** → `captured[BLACK]` 為黑方提掉的白子數，`captured[WHITE]` 為白方提掉的黑子數。目前使用 `unsigned char`，需注意累計超過 255 的情況。