#!/bin/sh
# 用主機 gcc 編譯並執行棋鐘模組（clock/）的單元測試（在 repo 根目錄或 tests/ 執行皆可）
cd "$(dirname "$0")/.." || exit 1
CFLAGS="-std=c99 -Wall -Wextra -DHOST_TEST -Iclock -Itests"
CLOCK_SRC="clock/chess_clock.c clock/player_timer.c clock/buttons.c clock/clock_display.c clock/clock_setting.c clock/buzzer.c"
status=0

echo "=== test_clock_logic (FSM / player_timer / buttons / display) ==="
gcc $CFLAGS -DBUZZER_CALC_ONLY tests/test_clock_logic.c tests/host_sfr.c tests/host_tick_timer.c $CLOCK_SRC \
    -o tests/test_clock_logic.exe || exit 1
./tests/test_clock_logic.exe || status=1

echo "=== test_buzzer (register calc / pattern state machine) ==="
gcc $CFLAGS tests/test_buzzer.c tests/host_sfr.c clock/buzzer.c -o tests/test_buzzer.exe || exit 1
./tests/test_buzzer.exe || status=1

echo "=== test_clock_headless (CLOCK_HW_PRESENT=0, go_board.X no_clock) ==="
gcc $CFLAGS -DCLOCK_HW_PRESENT=0 tests/test_clock_headless.c clock/chess_clock_headless.c clock/chess_clock.c \
    -o tests/test_clock_headless.exe || exit 1
./tests/test_clock_headless.exe || status=1

rm -f tests/test_clock_logic.exe tests/test_buzzer.exe tests/test_clock_headless.exe
exit $status
