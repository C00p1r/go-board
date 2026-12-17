# PIC18F 智慧 LED 圍棋棋盤（微算機期末專題 第 38 組）

PIC18F4520 + XC8。9×9 WS2812B 棋盤、搖桿落子、規則判斷（提子／禁著點／打劫）、I2C LCD 棋鐘與提示音；進階：UART 接 KataGo、SD 卡存棋譜。
<img width="3072" height="4080" alt="image" src="https://github.com/user-attachments/assets/2c740655-5435-479a-a600-217d75e0e66d" />
<img width="2160" height="2881" alt="image" src="https://github.com/user-attachments/assets/cd6f74f7-54b8-422d-ad95-63ad89d3b2cb" />

> **全組只燒 `go_board.X`。** 其他 `.X` 是各模組自己的單機測試專案。

---

## 1. 快速開始（第一次 clone 下來）

需要：
- **MPLAB X IDE** v5.20 以上
- **XC8 v2.46**（free 版即可）
- PICkit 3

步驟：
1. `git clone <repo 網址>`，或用 GitHub Desktop：File → Clone repository。
2. MPLAB X → **File → Open Project** → 選 `go_board.X`。
3. 第一次打開時，MPLAB X 會自動產生 `nbproject/Makefile-*`。這些檔不進 git，所以每台電腦會各自產生，屬於正常現象。
4. 如果編譯器不是 XC8 v2.46，到 Project Properties → Conf → Compiler Toolchain 選擇。
5. **選組態**：MPLAB X 上方工具列的下拉選單（預設顯示 `default`），依手上的材料選，見下表。
6. **Clean and Build** → **Make and Program Device**。

### 手上材料不同，選不同的組態

各組材料分開放，不是每個人都有全套硬體，所以 `go_board.X` 有兩個組態。**`main.c` 完全一樣，不用改程式**，只要切換下拉選單。

| 你手上有 | 選 | 行為 |
| --- | --- | --- |
| 燈條 + 搖桿，**沒有** LCD / 按鍵 / 蜂鳴器 | **`no_clock`** | 開機就能下、黑先，合法換邊、違規不換；沒有計時、畫面和聲音。棋鐘換成替身 `clock/chess_clock_headless.c` |
| 全套（燈條 + 搖桿 + 棋鐘材料） | **`default`** | 完整版：開機進設定畫面，預設 `10 秒 + 10 秒 × 2`，按 RB2 開局，再按搖桿落子，棋鐘自動換邊 |
| 只有棋鐘材料（LCD + 4 鍵 + 蜂鳴器） | 改開 **`clock_test.X`** | 棋鐘單機測試，用 RB4 / RB1 當拍鐘鍵，不需要棋盤 |

- 選了哪個組態只存在自己電腦（`nbproject/private/`），不會進 git，不會影響別人。
- ⚠ 沒有棋鐘材料卻燒 `default`：開機停在設定畫面，沒有 RB2 可以按，**搖桿會下不了子**。這時請改選 `no_clock`。
- 最後 Demo 和整合測試，要把材料接在同一塊板子上，燒 `default`。

專案設定（已存在 `nbproject/configurations.xml`，**請不要改**）：
- 最佳化等級 **2**：燈條組語時序是在這個等級下調好的。
- include 路徑 `../clock`。
- `no_clock` 組態多一個巨集 `CLOCK_HW_PRESENT=0`。

## 2. 資料夾與負責人

| 路徑 | 內容 | 負責 |
| --- | --- | --- |
| `go_board.X/` | **全組整合主程式**（`main.c`：燈條、搖桿、棋盤、主迴圈）+ MPLAB X 專案（組態 `default` 完整版 / `no_clock` 沒有棋鐘材料） | 燈條/搖桿組（整合點大家都會碰，改之前先講） |
| `clock/` | 棋鐘與提示模組：I2C LCD、4 顆按鍵、讀秒狀態機、蜂鳴器 | 棋鐘組 |
| `clock_test.X/` | 棋鐘單機測試專案（含除錯 UART，不接棋盤也能測） | 棋鐘組 |
| `rules/` | 規則判斷：`rule_play()`（提子、禁著點、打劫） | 規則組 |
| `tests/` | 主機（PC）單元測試，目前測 `clock/` | 各模組自己加 |
| `docs/` | 規格、接線、接口、待決事項 | 各模組自己維護自己的那幾份 |

（負責人請各組填上 GitHub 帳號：燈條/搖桿 `@?`、棋鐘 `@?`、規則 `@?`、UART/KataGo `@?`、數地 `@?`）

### 各組現況與待辦：你是哪一組，就看哪一列

原本寫在 Notion「期末專案 - 交接文件」的內容已全部搬進 repo，**以後以 repo 為準**，Notion 不再更新。

| 組別 | 現況 | 你要做的 | 先看 |
| --- | --- | --- | --- |
| **燈條/搖桿** | ✅ 9×9 顯示、搖桿移動、落子都能用；已接上棋鐘 | 維護 `go_board.X/main.c`；整合點（`try_place()`、ISR、主迴圈）有人改時幫忙看 PR | [docs/08](docs/08_board_led_joystick.md)（含 `MAP_TEST` 硬體自我測試） |
| **規則** | ⬜ 還沒開始：目前只檢查「已有棋子不能下」 | 寫 `rule_play()`：提子、禁著點、打劫、記錄 `captured[]`。先在電腦上通過測試案例再上機 | **[rules/README.md](rules/README.md)**（接口、PIC 限制、參考程式、測試案例、交接清單） |
| **UART / KataGo**（進階） | ⬜ 未開始 | EUSART（RC6/RC7）收送落子。**AI 的落子也要經過 `rule_play()`**，合法後呼叫 `Clock_ConfirmSwitchTurn()` | [rules/README.md](rules/README.md) 第 3 節、本頁第 5 節 |
| **數地** | ⬜ 未開始 | 終局數地；和規則組確認 `captured[]` 的意義（`captured[BLACK]` = 黑方提掉的子數） | [rules/README.md](rules/README.md) 第 5 節 |
| **棋鐘與提示** | ✅ LCD 棋鐘、讀秒、按鍵、蜂鳴器完成，已實機驗證 | 協助整合；違規提示已接 `Clock_RejectMove()` | [docs/07](docs/07_api_usage.md)（API）、[docs/03](docs/03_behavior_spec.md)（行為規格） |
| **未分配** | ⬜ | 虛手（pass，要把打劫點 `ko_p` 清掉）、悔棋、新局清盤、SD 卡存棋譜（會和 LCD 搶 MSSP，見 [docs/05](docs/05_open_issues.md)） | 認領的人在這裡填上組別 |

## 3. 全組接線總表（PIC18F4520 DIP-40）

**新增或改接線前先改這張表，再開 PR**。這張表是腳位分配的唯一依據。

| PIC 腳 | 名稱 | 接到 | 模組 | 備註 |
| --- | --- | --- | --- | --- |
| 1 | MCLR | 10 kΩ → VDD | 全組 | `MCLRE = ON`，沒有上拉會一直重置 |
| 2 | RA0 / AN0 | 搖桿 VRx | 燈條/搖桿 | `ADCON1 = 0x0D` |
| 3 | RA1 / AN1 | 搖桿 VRy | 燈條/搖桿 | |
| 11, 32 | VDD | +5V | 全組 | 每組電源腳各一顆 0.1 µF |
| 12, 31 | VSS | GND | 全組 | **所有模組共地** |
| 17 | RC2 / CCP1 | 蜂鳴器 I/O | 棋鐘 | 5V 無源蜂鳴器模組 |
| 18 | RC3 / SCL | LCD SCL | 棋鐘 | MSSP I2C |
| 23 | RC4 / SDA | LCD SDA | 棋鐘 | MSSP I2C |
| 24 | RC5 | 330 Ω → WS2812B DIN | 燈條 | 組語 bit-bang；燈條入口 470 µF |
| 25 | RC6 / TX | USB-TTL RX | UART/KataGo | `clock_test.X` 的除錯 UART 也用這腳，整合版不用 |
| 26 | RC7 / RX | USB-TTL TX | UART/KataGo | |
| 33 | RB0 / INT0 | 搖桿 SW（另一端 GND） | 燈條/搖桿 | 下降緣中斷 |
| 34 | RB1 | 白方鍵（另一端 GND） | 棋鐘 | 設定時 = 上一個值（左） |
| 35 | RB2 | 設定/確認鍵 | 棋鐘 | 開局；暫停中長按 2 秒 = 中止 |
| 36 | RB3 | 暫停鍵 | 棋鐘 | 設定時 = 換欄位 |
| 37 | RB4 | 黑方鍵 | 棋鐘 | 設定時 = 下一個值（右） |
| 38 | RB5 | AI 提示鍵（另一端 GND） | UART/KataGo | 按一下 = 顯示 KataGo 推薦的下一手（紅燈） |
| 39, 40 | RB6 / RB7 | PICkit PGC / PGD | 燒錄 | **不要接其他東西** |

- **LCD 背板的 LED 兩根針一定要插短路帽**，不插的話背光不亮，關燈就看不到字。
- 81 顆 WS2812B 全亮可能超過 1 A，燈條要用獨立 5V 電源，和 PIC 共地。
- 按鍵和搖桿 SW 都用 Port B 內部上拉，不用外接電阻。
- 還沒用到的腳：RA2–RA5、RC0、RC1、RD0–RD7、RE0–RE2。

## 4. 共用資源（誰用了什麼）

| 資源 | 使用者 | 說明 |
| --- | --- | --- |
| 時脈 | 全組 | INTOSC 8 MHz × PLL = **32 MHz**；燈條時序依賴它，**不能改** |
| `#pragma config` | `go_board.X/main.c` | 全專案只能一份 |
| 中斷函式 | `go_board.X/main.c` | 全專案只能有一個 `__interrupt()`，各模組提供函式讓它呼叫：INT0（搖桿）、`Clock_ISR()`（棋鐘） |
| Timer0 | 棋鐘 | 10 ms tick |
| Timer2 + CCP1 | 棋鐘 | 蜂鳴器 |
| Timer1 / Timer3 | 空 | 要用的人先登記在這裡 |
| MSSP | 棋鐘（I2C LCD） | 進階 SD 卡要 SPI，會撞到 → 見 `docs/05` |
| EUSART | UART/KataGo | |
| ADC | 搖桿 | |
| 關中斷 | 燈條 `ws_show()` 約 2.4 ms | 棋鐘可容忍（< 10 ms） |

## 5. 模組之間的接口

**棋鐘**（`#include "chess_clock.h"`，詳見 [docs/07](docs/07_api_usage.md)）：
```c
Clock_Init();                 // main 開頭、開 GIE 之前
Clock_ISR();                  // 放在唯一的中斷函式裡
Clock_Task();                 // 主迴圈每圈呼叫
Clock_IsRunning();            // 1 = 對局中可落子（設定 / 暫停 / 終局時 = 0）
Clock_GetTurn();              // 1 黑 / 2 白（與棋盤的 BLACK / WHITE 數值相同）
Clock_ConfirmSwitchTurn();    // 落子合法 → 換邊
Clock_RejectMove();           // 落子違規 → 違規音 + LCD 提示，不換邊
```

**規則**（`rules/`，見 [rules/README.md](rules/README.md)）：
```c
unsigned char rule_play(unsigned char x, unsigned char y, unsigned char color);
// 回傳 MOVE_OK / MOVE_OCCUPIED / MOVE_SUICIDE / MOVE_KO；不合法時 board 完全不變
```

**落子流程**（`go_board.X/main.c` 的 `try_place()`，搖桿按下 = 落子；KataGo 的落子也走這裡）：
```c
if (!Clock_IsRunning()) return;
turn = Clock_GetTurn();
if (rule_play(cur_x, cur_y, turn) == MOVE_OK) Clock_ConfirmSwitchTurn();
else Clock_RejectMove();
```

## 6. 不要動的地方

- **`ws_show()` 和裡面的組合語言**：時序精確到每個指令週期。不要改回 SPI，也不要在裡面加任何程式碼。
- `ws_byte`、`ws_bits`、`ws_n` 的 `__near` 宣告。
- 最佳化等級 2、32 MHz 時脈。
- `STRIP_LEDS` 最多 85（9×9 = 81）。
- `clock/` 的參數改 header 就好（`*_config.h`、`hw_config.h`），不要在 `.c` 裡寫死數字。

## 7. 協作規則（git）

1. **`main` 分支隨時都要能編譯、能燒錄。** 不要直接 push 到 `main`。
2. 每個人開自己的分支，例如 `rules/ko-check`、`clock/fix-beep`。改完開 **Pull Request**，請至少一位組員看過再 merge。
3. **只改自己負責的資料夾。**
   - 要改別人的檔或 `go_board.X/main.c` 的整合點，先在 PR 或群組標對方。
   - 要改接線或共用資源，先改上面第 3、4 節的表。
4. 開 PR 之前：
   - `go_board.X` 的 **`default` 和 `no_clock` 兩個組態**都要能 Clean and Build。手上沒有的材料不用上機測，但要能編譯。
   - 有碰到 `clock/` 的話，跑一次 `sh tests/run_tests.sh`（Git Bash，需要 gcc）。
   - 最好上機試一次。
5. 不熟 git 的話用 **GitHub Desktop**：
   - 開工前先 **Fetch / Pull**。
   - 改完 **Commit**，再 **Push**。
   - 到網頁按 **Create Pull Request**。
6. 不要 commit 的東西（已寫在 `.gitignore`）：`build/`、`dist/`、`nbproject/private/`、`nbproject/Makefile-*`、`.hex`。

## 8. 文件索引

| 文件 | 內容 |
| --- | --- |
| [docs/00_project_overview.md](docs/00_project_overview.md) | 全組分工與範圍 |
| [docs/01_hardware_pinout.md](docs/01_hardware_pinout.md) | 棋鐘模組接線細節、LCD 背板、暫存器設定 |
| [docs/02_software_architecture.md](docs/02_software_architecture.md) | 棋鐘模組拆分、ISR / 主迴圈分工、讀秒演算法 |
| [docs/03_behavior_spec.md](docs/03_behavior_spec.md) | 棋鐘狀態機、LCD 畫面、蜂鳴器（驗收標準） |
| [docs/04_integration_interface.md](docs/04_integration_interface.md) | 對外接口與資源衝突檢查 |
| [docs/05_open_issues.md](docs/05_open_issues.md) | **待決事項**（決定後打勾、寫結論） |
| [docs/06_test_plan.md](docs/06_test_plan.md) | 分階段測試與 Demo 腳本 |
| [docs/07_api_usage.md](docs/07_api_usage.md) | 棋鐘 API 用法（整合必看） |
| [docs/08_board_led_joystick.md](docs/08_board_led_joystick.md) | LED 棋盤與搖桿：規格、不要動的地方、`MAP_TEST` 硬體自我測試 |
| [rules/README.md](rules/README.md) | 規則模組交接：接口、PIC 限制、參考程式、測試案例 |
