#!/usr/bin/env python3
"""Compile actual render() and xy_to_idx() from main.c with fake RGB output."""
import re, subprocess, tempfile
from pathlib import Path
root=Path(__file__).resolve().parent.parent
main=(root/'go_board.X/main.c').read_text(encoding='utf-8-sig')
def function(name):
    m=re.search(r'(?m)^(?:void|unsigned char)\s+'+name+r'\s*\([^)]*\)\s*\{',main)
    if not m: raise ValueError('Cannot find '+name)
    depth=1; i=m.end()
    while depth and i<len(main):
        if main[i]=='{': depth+=1
        if main[i]=='}': depth-=1
        i+=1
    if depth: raise ValueError('Unbalanced braces in '+name)
    return main[m.start():i]
bright=re.search(r'(?m)^#define\s+BRIGHT\s+(\d+)',main)
if not bright: raise ValueError('Missing numeric BRIGHT definition')
serp=re.search(r'(?m)^#define\s+SERPENTINE\s+(\d+)',main)
phase_start=main.index('        if (Clock_GetState() != CLOCK_SCORING_PENDING) scoring_blink_tick = 0u;')
phase_end=main.index('            scoring_blink_tick = 0u;', phase_start)+len('            scoring_blink_tick = 0u;')
frame=main[phase_start:phase_end]
source=r'''
#include <stdio.h>
#include <string.h>
#include "rules.h"
#include "chess_clock.h"
unsigned char board[BOARD_H][BOARD_W],cur_x=8,cur_y=8;
static unsigned char rgb[81][3],state,final_flag;
static int fails,checks;
#define CHECK(x) do {++checks;if(!(x)){++fails;printf("FAIL line %d: %s\n",__LINE__,#x);}}while(0)
uint8_t Clock_GetState(void){return state;}
uint8_t Clock_ScoringFinal(void){return final_flag;}
uint8_t Clock_IsRunning(void){return state==CLOCK_BLACK_TURN || state==CLOCK_WHITE_TURN;}
void ws_set(unsigned char i,unsigned char r,unsigned char g,unsigned char b){CHECK(i<81);if(i<81){rgb[i][0]=r;rgb[i][1]=g;rgb[i][2]=b;}}
void ws_show(void){}
void hint_draw(void){} /* AI hint overlay: only drawn while a game is running. */
'''+f'\n#define BRIGHT {bright.group(1)}\n#define SERPENTINE {serp.group(1) if serp else 1}\n'+function('xy_to_idx')+'\n'+function('render')+'\nstatic unsigned char frame_step(unsigned char tick,unsigned char scoring_blink_tick){\n'+frame+'\nreturn scoring_blink_tick;\n}\n'+r'''
static int color(unsigned x,unsigned y,unsigned r,unsigned g,unsigned b){unsigned i=xy_to_idx(x,y);return rgb[i][0]==r&&rgb[i][1]==g&&rgb[i][2]==b;}
static void check_final(void){unsigned x,y,b=0,w=0,neutral=0;final_flag=1;state=CLOCK_GAME_OVER;render(1,49);for(y=0;y<9;y++)for(x=0;x<9;x++){unsigned owner=rule_score_owner(x,y);if(color(x,y,0,0,BRIGHT)){++b;CHECK(owner==BLACK);}else if(color(x,y,12,12,12)){++w;CHECK(owner==WHITE);}else if(color(x,y,0,0,0)){++neutral;CHECK(owner==EMPTY);}else CHECK(0);}CHECK(b+w+neutral==81);CHECK(2*b==rule_score_black2()&&2*w==rule_score_white2());}
int main(void){unsigned i;unsigned char phase=0;state=CLOCK_BLACK_TURN;board[0][0]=BLACK;board[1][1]=WHITE;board[5][5]=BLACK;board[6][6]=WHITE;render(0,0);CHECK(color(0,0,0,0,BRIGHT)&&color(1,1,12,12,12)&&color(2,2,0,0,0));
state=CLOCK_SCORING_PENDING;rule_score_begin();CHECK(rule_score_toggle(0,0)&&rule_score_toggle(1,1));
/* All 50 phases: original colors during on, true off during off, live stones unchanged. */
for(i=0;i<50;i++) {
    render(0,(unsigned char)i);
    CHECK(color(0,0,0,0,i<25?BRIGHT:0));
    CHECK(color(1,1,i<25?12:0,i<25?12:0,i<25?12:0));
    CHECK(color(5,5,0,0,BRIGHT)&&color(6,6,12,12,12));
}
CHECK(board[0][0]==BLACK&&board[1][1]==WHITE);
/* The selected dead stone still has a brief green locator, plus on and off phases. */
cur_x=0;cur_y=0;
for(i=0;i<50;i++) {
    render(1,(unsigned char)i);
    CHECK(i<5?color(0,0,0,BRIGHT,0):color(0,0,0,0,i<25?BRIGHT:0));
    CHECK(color(1,1,i<25?12:0,i<25?12:0,i<25?12:0));
}
cur_x=1;cur_y=1;
for(i=0;i<50;i++) {
    render(0,(unsigned char)i);
    CHECK(i<5?color(1,1,0,BRIGHT,0):color(1,1,i<25?12:0,i<25?12:0,i<25?12:0));
}
cur_x=8;cur_y=8;
/* Unmark immediately restores steady original color; re-mark for final test. */
CHECK(rule_score_toggle(0,0)&&rule_score_toggle(1,1));render(0,35);
CHECK(color(0,0,0,0,BRIGHT)&&color(1,1,12,12,12));
CHECK(rule_score_toggle(0,0)&&rule_score_toggle(1,1));
/* Ordinary play must not blink even if proposed marks remain in this test fixture. */
state=CLOCK_BLACK_TURN;render(0,35);CHECK(color(0,0,0,0,BRIGHT)&&color(1,1,12,12,12));
state=CLOCK_SCORING_PENDING;
for(i=0;i<100;i++) {
    phase=frame_step(0,phase); /* Joystick tick constantly reset by movement. */
    CHECK(phase==(i+1)%50);
    CHECK(color(0,0,0,0,(i%50)<25?BRIGHT:0));
}
state=CLOCK_BLACK_TURN;CHECK(frame_step(0,31)==0);
state=CLOCK_SCORING_PENDING;CHECK(frame_step(0,0)==1);
rule_score_commit();check_final();CHECK(board[0][0]==EMPTY&&board[1][1]==EMPTY);
memset(board,0,sizeof board);rule_score_begin();check_final();CHECK(rule_score_black2()==0&&rule_score_white2()==0);
/* A board with 27 black, 27 white, 27 shared points; test both preview and final. */
for(i=0;i<9;i++){board[i][2]=BLACK;board[i][6]=WHITE;}
state=CLOCK_SCORING_PENDING;final_flag=0;rule_score_begin();render(0,0);
CHECK(color(4,4,0,0,0)&&color(0,4,0,0,0)&&color(8,4,0,0,0)); /* No territory before confirm. */
CHECK(color(2,4,0,0,BRIGHT)&&color(6,4,12,12,12));
check_final();CHECK(rule_score_black2()==54&&rule_score_white2()==54);
for(i=0;i<81;i++) { board[i/9][i%9]=i<44?BLACK:WHITE; }
rule_score_begin();check_final();CHECK(rule_score_black2()==88&&rule_score_white2()==74);
printf("SCORING RENDER: %d checks, %d failed.\n",checks,fails);return fails?1:0;}
'''
with tempfile.TemporaryDirectory() as d:
    f=Path(d)/'render_test.c';f.write_text(source,encoding='utf-8')
    exe=Path(d)/'render_test.exe'
    subprocess.run(['gcc','-std=c99','-Wall','-Wextra','-Irules','-Iclock',str(f),'rules/rules.c','-o',str(exe)],cwd=root,check=True)
    subprocess.run([str(exe)],cwd=root,check=True)
