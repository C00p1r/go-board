#!/usr/bin/env python3
"""Run all previous regression suites and the new scoring tests."""
from pathlib import Path
import subprocess, sys, tempfile
root=Path(__file__).resolve().parent.parent
subprocess.run([sys.executable, str(root/'tests/run_endgame_tests.py')],cwd=root,check=True)
base=['gcc','-std=c99','-Wall','-Wextra','-DHOST_TEST','-Iclock','-Itests','-Irules']
clock=['tests/host_sfr.c','tests/host_tick_timer.c','clock/chess_clock.c','clock/player_timer.c','clock/buttons.c','clock/clock_display.c','clock/clock_setting.c','clock/buzzer.c']
suites=[('scoring_rules',[],['tests/test_scoring_rules.c','rules/rules.c']),
 ('scoring_clock_manual',['-DBUZZER_CALC_ONLY','-DCLOCK_AUTO_CONFIRM=0'],['tests/test_scoring_clock.c',*clock,'rules/rules.c']),
 ('scoring_clock_auto',['-DBUZZER_CALC_ONLY','-DCLOCK_AUTO_CONFIRM=1'],['tests/test_scoring_clock.c',*clock,'rules/rules.c']),
 ('scoring_headless',['-DCLOCK_HW_PRESENT=0'],['tests/test_scoring_headless.c','clock/chess_clock_headless.c','clock/chess_clock.c'])]
with tempfile.TemporaryDirectory() as tmp:
    for name,flags,src in suites:
        exe=str(Path(tmp)/(name+'.exe'))
        print('\n=== '+name+' ===',flush=True)
        subprocess.run(base+flags+src+['-o',exe],cwd=root,check=True)
        subprocess.run([exe],cwd=root,check=True)
subprocess.run([sys.executable, str(root/'tests/test_scoring_render.py')],cwd=root,check=True)
print('\nALL 12 TEST SUITES PASSED')
