#!/usr/bin/env python3
"""Run both the original clock tests and the Go-mode integration tests with GCC."""
from pathlib import Path
import subprocess, tempfile
root = Path(__file__).resolve().parent.parent
base = ['gcc', '-std=c99', '-Wall', '-Wextra', '-DHOST_TEST', '-Iclock', '-Itests', '-Irules']
clock = ['tests/host_sfr.c', 'tests/host_tick_timer.c', 'clock/chess_clock.c', 'clock/player_timer.c', 'clock/buttons.c', 'clock/clock_display.c', 'clock/clock_setting.c', 'clock/buzzer.c']
headless = ['clock/chess_clock_headless.c', 'clock/chess_clock.c']
suites = [
    ('original_clock_logic', ['-DBUZZER_CALC_ONLY'], ['tests/test_clock_logic.c', *clock]),
    ('original_buzzer', [], ['tests/test_buzzer.c', 'tests/host_sfr.c', 'clock/buzzer.c']),
    ('original_headless', ['-DCLOCK_HW_PRESENT=0'], ['tests/test_clock_headless.c', *headless]),
    ('endgame_manual', ['-DBUZZER_CALC_ONLY', '-DCLOCK_AUTO_CONFIRM=0'], ['tests/test_endgame.c', *clock, 'rules/rules.c']),
    ('endgame_auto', ['-DBUZZER_CALC_ONLY', '-DCLOCK_AUTO_CONFIRM=1'], ['tests/test_endgame.c', *clock, 'rules/rules.c']),
    ('endgame_headless', ['-DCLOCK_HW_PRESENT=0'], ['tests/test_endgame_headless.c', *headless]),
    ('rules', [], ['tests/test_rules.c', 'rules/rules.c']),
]
with tempfile.TemporaryDirectory() as tmp:
    for name, flags, src in suites:
        exe = str(Path(tmp) / (name + '.exe'))
        print('\n=== ' + name + ' ===', flush=True)
        subprocess.run(base + flags + src + ['-o', exe], cwd=root, check=True)
        subprocess.run([exe], cwd=root, check=True)
print('\nALL 7 TEST SUITES PASSED')
