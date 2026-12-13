#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "rules.h"
unsigned char board[BOARD_H][BOARD_W];
static int fails, checks, cases, passed, prior;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; if(fails < 25) printf("FAIL line %d: %s\n",__LINE__,#x); } } while(0)
static void begin(const char *s) { ++cases; prior=fails; printf("%02d %s: ",cases,s); }
static void end(void) { if(fails==prior) { ++passed; puts("PASS"); } else puts("FAIL"); }
static void reset(void) { memset(board,0,sizeof board); rule_reset_state(); }
static void scores(unsigned b,unsigned w) { CHECK(rule_score_black2()==2*b); CHECK(rule_score_white2()==2*w); }
static void border(void) { unsigned x,y; for(y=0;y<9;y++) for(x=0;x<9;x++) if(x==0||x==8||y==0||y==8) board[y][x]=BLACK; }
/* Independent iterative-label relaxation oracle for arbitrary effective boards.
 * Not the production queue-based algorithm. */
static void compare_oracle(void) {
    int a[81], label[81], mask[81]={0}, change, p, d, b=0,w=0, neutral=0;
    int dx[]={1,-1,0,0},dy[]={0,0,1,-1};
    for(p=0;p<81;p++) { a[p]=rule_score_dead(p%9,p/9)?0:board[p/9][p%9]; label[p]=a[p]? -1:p; }
    do { change=0; for(p=0;p<81;p++) if(!a[p]) for(d=0;d<4;d++) {
        int x=p%9+dx[d],y=p/9+dy[d],q=y*9+x;
        if(x>=0&&x<9&&y>=0&&y<9&&!a[q]&&label[q]<label[p]) { label[p]=label[q];change=1; }
    }} while(change);
    for(p=0;p<81;p++) if(!a[p]) for(d=0;d<4;d++) {
        int x=p%9+dx[d],y=p/9+dy[d]; if(x>=0&&x<9&&y>=0&&y<9) mask[label[p]]|=a[y*9+x];
    }
    for(p=0;p<81;p++) { int c=a[p]?a[p]:mask[label[p]]; if(c==3 || c==0) { c=EMPTY; ++neutral; } CHECK(rule_score_owner(p%9,p/9)==c); b+=c==BLACK;w+=c==WHITE; }
    scores(b,w); CHECK(b+w+neutral==81);
}
int main(void) {
    unsigned x,y,i,j; unsigned char snapshot[9][9];
    begin("empty board: no owned points");reset();rule_score_begin();scores(0,0);for(y=0;y<9;y++)for(x=0;x<9;x++)CHECK(rule_score_owner(x,y)==EMPTY);end();
    begin("single-color boundary owns empty region, captures not counted");reset();board[0][0]=BLACK;captured[BLACK]=40;captured[WHITE]=17;rule_score_begin();scores(81,0);CHECK(captured[BLACK]==40&&captured[WHITE]==17);end();
    begin("black and white territories separated by neutral region");reset();for(y=0;y<9;y++){board[y][2]=BLACK;board[y][6]=WHITE;}rule_score_begin();scores(27,27);CHECK(rule_score_owner(0,4)==BLACK&&rule_score_owner(4,4)==EMPTY&&rule_score_owner(8,4)==WHITE);end();
    begin("whole dead group toggles without changing board");reset();border();board[4][4]=board[4][5]=WHITE;memcpy(snapshot,board,sizeof board);rule_score_begin();scores(32,2);CHECK(rule_score_toggle(4,4));scores(81,0);CHECK(rule_score_dead(4,4)&&rule_score_dead(5,4)&&!rule_score_dead(0,0));CHECK(!memcmp(board,snapshot,sizeof board));CHECK(rule_score_toggle(5,4));scores(32,2);CHECK(!rule_score_dead(4,4)&&!rule_score_dead(5,4));CHECK(!memcmp(board,snapshot,sizeof board));end();
    begin("diagonal stones are not one group; edge coordinates safe");reset();board[0][0]=WHITE;board[1][1]=WHITE;board[8][8]=BLACK;rule_score_begin();CHECK(rule_score_toggle(0,0));CHECK(rule_score_dead(0,0)&&!rule_score_dead(1,1));CHECK(!rule_score_toggle(255,0)&&!rule_score_toggle(0,9)&&!rule_score_toggle(3,3));CHECK(!rule_score_dead(9,9)&&!rule_score_owner(9,9));end();
    begin("cancel keeps original stones and metadata");reset();border();board[4][4]=WHITE;ko_p=19;captured[BLACK]=7;memcpy(snapshot,board,sizeof board);rule_score_begin();CHECK(rule_score_toggle(4,4));rule_score_clear();CHECK(!memcmp(board,snapshot,sizeof board)&&!rule_score_dead(4,4)&&ko_p==19&&captured[BLACK]==7);rule_score_begin();scores(32,1);end();
    begin("commit removes only marked stones and preserves ownership");reset();border();board[4][4]=board[4][5]=WHITE;captured[BLACK]=9;rule_score_begin();CHECK(rule_score_toggle(4,4));rule_score_commit();CHECK(board[4][4]==0&&board[4][5]==0&&board[0][0]==BLACK);CHECK(!rule_score_dead(4,4)&&rule_score_owner(4,4)==BLACK&&captured[BLACK]==9);scores(81,0);rule_score_commit();scores(81,0);end();
    begin("reset and score again after normal move");reset();board[4][4]=WHITE;rule_score_begin();CHECK(rule_score_toggle(4,4));rule_reset_state();CHECK(!rule_score_dead(4,4)&&rule_score_white2()==0);CHECK(rule_play(0,0,BLACK)==MOVE_OK);rule_score_begin();scores(1,1);end();
    begin("exact 44/37 and 43/38 raw counts; no extra komi");reset();for(i=0;i<81;i++)board[i/9][i%9]=i<44?BLACK:WHITE;rule_score_begin();scores(44,37);board[43/9][43%9]=WHITE;rule_score_begin();scores(43,38);end();
    begin("all stones marked dead leaves an unowned board");reset();board[4][4]=BLACK;rule_score_begin();CHECK(rule_score_toggle(4,4));scores(0,0);CHECK(rule_score_owner(4,4)==EMPTY&&rule_score_dead(4,4));rule_score_commit();CHECK(board[4][4]==EMPTY);scores(0,0);end();
    begin("1000 random boards plus three proposed-dead toggles each vs oracle");srand(5312);for(i=0;i<1000;i++){reset();for(y=0;y<9;y++)for(x=0;x<9;x++)board[y][x]=(unsigned char)(rand()%3);memcpy(snapshot,board,sizeof board);rule_score_begin();compare_oracle();for(j=0;j<3;j++){x=rand()%9;y=rand()%9;(void)rule_score_toggle(x,y);compare_oracle();}CHECK(!memcmp(board,snapshot,sizeof board));}end();
    printf("SCORING RULES: %d/%d cases, %d checks, %d failed.\n",passed,cases,checks,fails);return fails?1:0;
}
