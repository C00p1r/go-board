#ifndef RULES_H
#define RULES_H

#define BOARD_W 9
#define BOARD_H 9

#define EMPTY 0
#define BLACK 1
#define WHITE 2

#define MOVE_OK 0
#define MOVE_OCCUPIED 1
#define MOVE_SUICIDE 2
#define MOVE_KO 3
#define RULE_NO_KO 255u

extern unsigned char board[BOARD_H][BOARD_W];
extern unsigned char captured[3];
extern unsigned char ko_p;

unsigned char rule_play(
    unsigned char x,
    unsigned char y,
    unsigned char color);
/* Only call after an accepted pass; does not touch stones or captures. */
void rule_pass(void);
/* Reset metadata when main clears the board for a new game. */
void rule_reset_state(void);
/* Area count excluding neutral points. Both scores are doubled integers; no extra komi. */
#if BOARD_W != 9 || BOARD_H != 9
#error This scoring mode requires a 9x9 board
#endif
void rule_score_begin(void);
void rule_score_clear(void);
unsigned char rule_score_toggle(unsigned char x, unsigned char y);
unsigned char rule_score_owner(unsigned char x, unsigned char y);
unsigned char rule_score_dead(unsigned char x, unsigned char y);
unsigned char rule_score_black2(void);
unsigned char rule_score_white2(void);
void rule_score_commit(void);


extern unsigned char grp_n;

unsigned char group_libs(unsigned char x0, unsigned char y0);

#endif