# rules/ — 規則判斷模組（提子、禁著點、打劫）

> **規則組負責。** 這份是燈條/搖桿組在 Notion「期末專案 - 交接文件」（2026-12-08）寫給規則組的交接內容，已搬進 repo，以後以這裡為準。
> 這裡目前只有說明，程式由規則組放進來。

## 1. 目前完成的部分（`go_board.X/main.c`）
- **燈條：** 81 顆 WS2812B，蛇形排列，第 1 列的 DIN 在左上角。用組語 bit-bang 驅動，時序已驗證穩定。
- **搖桿：** 上下左右移動游標，推住會連續移動，到邊界會停。
- **落子：** 按下搖桿（INT0）就落子。目前只檢查「已有棋子不能下」，輪到誰由棋鐘決定（`Clock_GetTurn()`）。
- **顯示：** 空點不亮、黑子藍色、白子白色、游標綠色閃爍。
- **還沒做：** 提子、禁著點、打劫（← 你的工作），以及虛手（pass）、悔棋、數地。

## 2. 資料與座標
規則只需要讀寫 `board[y][x]`。畫面會在下一次主迴圈自動更新（約每 23 ms 一次），不用自己呼叫顯示函式。

- 座標：`x` 是行（0～8，左到右），`y` 是列（0～8，上到下）。`(0,0)` 是左上角，天元是 `(4,4)`。
- 蛇形排列已由 `xy_to_idx()` 處理，規則只用 `(x, y)`，不用管燈條編號。

| 名稱 | 型別 | 意義 |
| --- | --- | --- |
| `board[BOARD_H][BOARD_W]` | `unsigned char` | 棋盤，注意是 `[y][x]` 順序 |
| `EMPTY` / `BLACK` / `WHITE` | `#define 0 / 1 / 2` | 每格的值（與棋鐘 `Clock_GetTurn()` 數值相同） |
| `cur_x`, `cur_y` | `unsigned char` | 游標位置（玩家要下的那格） |
| `turn` | `unsigned char` | 輪到誰（由棋鐘決定，黑先） |
| `BOARD_W`, `BOARD_H` | `#define 9` | 棋盤大小，測試時可以改小 |

`main.c` 從上到下分四塊：燈條驅動（組語）→ 搖桿（ADC、INT0）→ 棋盤（`board`、`try_place()`、`render()`）→ 主迴圈。

## 3. 你要寫的介面
```c
#define MOVE_OK        0
#define MOVE_OCCUPIED  1   // 已有棋子
#define MOVE_SUICIDE   2   // 禁著點（自殺）
#define MOVE_KO        3   // 打劫，不能立刻提回

unsigned char rule_play(unsigned char x, unsigned char y, unsigned char color);
// 合法：更新 board（含提子），回傳 MOVE_OK
// 不合法：board 完全不變，回傳錯誤碼
```
- `rule_play()` **不能依賴 `cur_x`、`cur_y`**，只用參數。這樣 KataGo 傳回來的落子也能共用同一個函式。
- 提子數要記錄（例如 `captured[BLACK]`、`captured[WHITE]`），數地會用到。

接好以後，`go_board.X/main.c` 的 `try_place()` 改成（棋鐘那幾行保留）：
```c
void try_place(void) {
    if (!Clock_IsRunning()) return;             // 設定 / 暫停 / 終局時不能下
    turn = Clock_GetTurn();
    if (rule_play(cur_x, cur_y, turn) == MOVE_OK) Clock_ConfirmSwitchTurn();   // 合法：換邊
    else Clock_RejectMove();                                                   // 違規：違規音 + LCD 提示
}
```

**放哪裡**：Notion 原本建議直接貼進 main.c 的「棋盤」那一塊。這種做法可以，但建議另外放成 `rules/rules.c` + `rules/rules.h`：
- 好處是可以在電腦上單獨測試，也不會和別人改 main.c 撞到。
- 做法：在 `go_board.X` 專案加入檔案，include 路徑加 `../rules`；`board` 可在 rules.c 用 `extern` 存取。
- 選定後寫進 [docs/05](../docs/05_open_issues.md)。

## 4. PIC18F4520 的限制（很重要）
- **不能用遞迴。**
  - 算「氣」最直覺的是遞迴 flood fill，但 PIC18 的硬體返回堆疊只有 31 層，一塊大棋會超過。
  - XC8 預設的 compiled stack 也不支援遞迴。
  - 要改用自己管理的陣列當堆疊。
- **RAM 總共 1536 bytes。** 整合版目前用 571 B（燈條 `fb` 243 + `board` 81 + 棋鐘 ~240），還夠放 `mark[81]`、`stk[81]`、`grp[81]` 和打劫用的資料。
- 大陣列宣告成**全域變數**，不要放在函式裡當區域變數。XC8 的區域變數空間很小。
- 座標和計數都用 `unsigned char`。不要用 `malloc` 和浮點數。
- **時間：** 對 81 格做幾次 flood fill 不到 1 ms，不用優化。
- **中斷：** `ws_show()` 會關中斷約 2.5 ms。規則程式跑在主迴圈，不受影響。

## 5. 建議實作
核心只有一個工具：找出某顆子所在的整塊棋，並算出它有幾口氣。提子、禁著點、打劫都是用它組合出來的。

`rule_play()` 流程：
1. 那格有子 → `MOVE_OCCUPIED`
2. 那格是打劫點 → `MOVE_KO`
3. 先把子放上去
4. 檢查上下左右的對方棋塊，氣為 0 就整塊提掉，並記下提了幾子
5. 沒有提任何子，而且自己這塊氣為 0 → 把子拿回來，回傳 `MOVE_SUICIDE`
6. 只提一子、自己是單子而且只剩 1 口氣 → 記下打劫點（對方下一手不能馬上提回）；否則清除打劫點
7. 回傳 `MOVE_OK`

參考程式碼（非遞迴，陣列都是全域；可以直接用，也可以改寫）：
```c
#define CELLS (BOARD_W * BOARD_H)
const signed char DX[4] = {-1, 1, 0, 0};
const signed char DY[4] = { 0, 0,-1, 1};

unsigned char mark[CELLS];      // flood fill 看過的格子
unsigned char stk[CELLS];       // 自己管理的堆疊（每格最多推一次）
unsigned char grp[CELLS];       // 這一塊棋的格子
unsigned char grp_n;            // 這一塊棋有幾子
unsigned char ko_p = 255;       // 打劫點（y*9+x），255 = 沒有
unsigned char captured[3];      // captured[BLACK] = 黑方提掉的子數

/* 找出 (x0,y0) 所在的整塊棋，結果放在 grp[]，回傳氣數 */
unsigned char group_libs(unsigned char x0, unsigned char y0) {
    unsigned char color = board[y0][x0];
    unsigned char sp = 0, libs = 0, i, d;
    for (i = 0; i < CELLS; i++) mark[i] = 0;
    grp_n = 0;
    stk[sp++] = (unsigned char)(y0 * BOARD_W + x0);
    mark[y0 * BOARD_W + x0] = 1;
    while (sp) {
        unsigned char p = stk[--sp];
        unsigned char x = p % BOARD_W, y = p / BOARD_W;
        grp[grp_n++] = p;
        for (d = 0; d < 4; d++) {
            signed char nx = (signed char)x + DX[d];
            signed char ny = (signed char)y + DY[d];
            unsigned char q;
            if (nx < 0 || ny < 0 || nx >= BOARD_W || ny >= BOARD_H) continue;
            q = (unsigned char)(ny * BOARD_W + nx);
            if (mark[q]) continue;
            if (board[ny][nx] == EMPTY)      { mark[q] = 1; libs++; }          // 每口氣只算一次
            else if (board[ny][nx] == color) { mark[q] = 1; stk[sp++] = q; }   // 同色就加入這塊
        }
    }
    return libs;
}

/* 把 group_libs() 剛找到的那塊棋拿掉 */
void remove_group(void) {
    for (unsigned char i = 0; i < grp_n; i++)
        board[grp[i] / BOARD_W][grp[i] % BOARD_W] = EMPTY;
}

unsigned char rule_play(unsigned char x, unsigned char y, unsigned char color) {
    unsigned char opp = (color == BLACK) ? WHITE : BLACK;
    unsigned char p = (unsigned char)(y * BOARD_W + x);
    unsigned char cap = 0, cap_p = 255, d;

    if (board[y][x] != EMPTY) return MOVE_OCCUPIED;
    if (p == ko_p)            return MOVE_KO;

    board[y][x] = color;
    for (d = 0; d < 4; d++) {                       // 提掉沒氣的對方棋塊
        signed char nx = (signed char)x + DX[d];
        signed char ny = (signed char)y + DY[d];
        if (nx < 0 || ny < 0 || nx >= BOARD_W || ny >= BOARD_H) continue;
        if (board[ny][nx] != opp) continue;
        if (group_libs((unsigned char)nx, (unsigned char)ny) == 0) {
            if (grp_n == 1) cap_p = grp[0];
            cap += grp_n;
            remove_group();
        }
    }

    if (cap == 0 && group_libs(x, y) == 0) {       // 禁著點（自殺）
        board[y][x] = EMPTY;
        return MOVE_SUICIDE;
    }

    if (cap == 1 && group_libs(x, y) == 1 && grp_n == 1) ko_p = cap_p;   // 打劫
    else ko_p = 255;

    captured[color] += cap;
    return MOVE_OK;
}
```
- 之後如果加虛手（pass），虛手時要把 `ko_p` 設回 255。
- 對方嘗試提劫被擋下（回傳 `MOVE_KO`）時 `ko_p` 不變，他下別處之後才會清掉。

## 6. 測試方法
先在電腦上測，再燒進 PIC。規則程式是純 C，不碰任何暫存器，可以直接用 gcc 編譯、用 `printf` 印棋盤，比每次燒錄再用搖桿擺子快很多。
1. 在電腦上寫一個測試程式，例如 `tests/test_rules.c`，可以仿照 `tests/run_tests.sh` 的寫法。用一串 `rule_play()` 擺出下面的局面，印出結果碼和棋盤。
2. 全部通過後再放進 `go_board.X`，用搖桿實測幾個。
3. PIC 上的棋盤大小由 `BOARD_W`、`BOARD_H` 決定，小棋盤也能測角落和邊上的情況。

**測試案例**（座標是 `(x,y)`）：
- [ ] 角落提一子：白 (0,0)，黑 (1,0)、(0,1) → 白子被提，`captured[BLACK] = 1`
- [ ] 邊上提一子：白 (4,0)，黑 (3,0)、(5,0)、(4,1) → 白子被提
- [ ] 中間提一子：白 (4,4)，黑在它上下左右 → 白子被提
- [ ] 提整塊：白 (4,4)、(5,4) 連在一起，黑把 6 口氣都填滿 → 兩子一起被提，`captured` 加 2
- [ ] 一次提兩塊：最後一手同時讓兩塊不相連的白棋沒氣 → 兩塊都被提
- [ ] 禁著點：白 (1,0)、(0,1) 圍住角落，黑下 (0,0) → `MOVE_SUICIDE`，棋盤不變
- [ ] 提子優先於禁著：同上，再加黑 (2,0)、(1,1)，讓白 (1,0) 只剩 (0,0) 一口氣 → 黑下 (0,0) 合法，提掉白 (1,0)
- [ ] 打劫：擺出劫的形狀，黑提一子後白立刻提回 → `MOVE_KO`；白先下別處、黑應一手後，白再提 → 合法
- [ ] 不是打劫：提兩子後對方提回一子（倒撲）→ 合法，不能誤判成劫
- [ ] 下在已有子的位置 → `MOVE_OCCUPIED`
- [ ] 黑白輪流：不合法的手不換人，合法的手才換（換人由棋鐘負責）

## 7. 交接清單
- [ ] clone 這個 repo，用 MPLAB X 開 `go_board.X`
- [ ] 確認自己的電腦能編譯、燒錄，燈、搖桿、LCD 都正常
- [ ] 在電腦上寫好並通過所有測試案例（第 6 節）
- [ ] 把規則接進 `go_board.X`（第 3 節），開分支、發 PR，上機實測
- [ ] 和 UART（KataGo）組確認 `rule_play()` 的介面：KataGo 的落子也要經過它
- [ ] 和數地組確認 `captured[]` 的意義
