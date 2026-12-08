# rules/ — 規則判斷模組（提子、禁著點、打劫）

> 規則組負責。這裡目前只有說明，程式由規則組放進來。
> 來源：Notion「期末專案 - 交接文件」（2026-12-08）。

## 接口（已和燈條組約定）

```c
#define MOVE_OK        0
#define MOVE_OCCUPIED  1   // 已有棋子
#define MOVE_SUICIDE   2   // 禁著點（自殺）
#define MOVE_KO        3   // 打劫，不能立刻提回

unsigned char rule_play(unsigned char x, unsigned char y, unsigned char color);
// 合法：更新 board（含提子），回傳 MOVE_OK
// 不合法：board 完全不變，回傳錯誤碼
```

- 盤面是 `go_board.X/main.c` 的 `unsigned char board[9][9]`，以 `board[y][x]` 存取。
- 棋子值：`EMPTY 0` / `BLACK 1` / `WHITE 2`，和棋鐘的 `Clock_GetTurn()` 數值相同。
- 建議放成 `rules/rules.c` + `rules/rules.h`，再到 `go_board.X` 專案加入檔案、在 include 路徑加 `../rules`。
  - 盤面的擁有者要決定：留在 main.c 用 `extern`，或搬進 rules.c 再提供存取函式。
  - 決定後寫進 [docs/05](../docs/05_open_issues.md)。
- 完成後，`go_board.X/main.c` 的 `try_place()` 改成：
  ```c
  if (rule_play(cur_x, cur_y, turn) == MOVE_OK) Clock_ConfirmSwitchTurn();
  else Clock_RejectMove();
  ```

## 必須通過的測試案例
- 單子被提。
- 提整塊：相連的兩子氣全被填滿 → 兩子一起提，`captured` 加 2。
- 一次提兩塊：最後一手同時讓兩塊不相連的棋沒氣 → 兩塊都提。
- 禁著點：角落被對方圍住，自己下進去 → `MOVE_SUICIDE`，盤面不變。
- 提子優先於禁著：下進去會先提掉對方 → 合法。
- 打劫：提一子後，對方立刻提回 → `MOVE_KO`；隔一手再提 → 合法。
- 不是打劫：提兩子後被提回一子（倒撲）→ 合法，不能誤判成劫。
- 下在已有子的位置 → `MOVE_OCCUPIED`。
- 不合法的手不換人，合法的手才換人。換人由棋鐘負責：`Clock_ConfirmSwitchTurn()`。

建議先在電腦上寫好並通過這些測試（可以仿照 `tests/` 的 gcc 主機測試），再放進 `go_board.X` 上機。

## 待確認
- 和 UART（KataGo）組確認：AI 的落子也要經過 `rule_play()`。
- 和數地組確認 `captured[]` 的意義。
