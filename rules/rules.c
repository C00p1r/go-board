#include "rules.h"
#define CELLS (BOARD_W * BOARD_H)
const signed char DX[4] = {-1, 1, 0, 0};
const signed char DY[4] = {0, 0, -1, 1};

unsigned char mark[CELLS]; // flood fill 看過的格子
unsigned char stk[CELLS];  // 自己管理的堆疊（每格最多推一次）
unsigned char grp[CELLS];  // 這一塊棋的格子
unsigned char grp_n;       // 這一塊棋有幾子
unsigned char ko_p = 255;  // 打劫點（y*9+x），255 = 沒有
unsigned char captured[3]; // captured[BLACK] = 黑方提掉的子數

/* 找出 (x0,y0) 所在的整塊棋，結果放在 grp[]，回傳氣數 */
unsigned char group_libs(unsigned char x0, unsigned char y0)
{
    unsigned char color = board[y0][x0];
    unsigned char sp = 0, libs = 0, i, d;
    for (i = 0; i < CELLS; i++)
        mark[i] = 0;
    grp_n = 0;
    stk[sp++] = (unsigned char)(y0 * BOARD_W + x0);
    mark[y0 * BOARD_W + x0] = 1;
    while (sp)
    {
        unsigned char p = stk[--sp];
        unsigned char x = p % BOARD_W, y = p / BOARD_W;
        grp[grp_n++] = p;
        for (d = 0; d < 4; d++)
        {
            signed char nx = (signed char)x + DX[d];
            signed char ny = (signed char)y + DY[d];
            unsigned char q;
            if (nx < 0 || ny < 0 || nx >= BOARD_W || ny >= BOARD_H)
                continue;
            q = (unsigned char)(ny * BOARD_W + nx);
            if (mark[q])
                continue;
            if (board[ny][nx] == EMPTY)
            {
                mark[q] = 1;
                libs++;
            } // 每口氣只算一次
            else if (board[ny][nx] == color)
            {
                mark[q] = 1;
                stk[sp++] = q;
            } // 同色就加入這塊
        }
    }
    return libs;
}

/* 把 group_libs() 剛找到的那塊棋拿掉 */
void remove_group(void)
{
    for (unsigned char i = 0; i < grp_n; i++)
        board[grp[i] / BOARD_W][grp[i] % BOARD_W] = EMPTY;
}

unsigned char rule_play(unsigned char x, unsigned char y, unsigned char color)
{
    unsigned char opp = (color == BLACK) ? WHITE : BLACK;
    unsigned char p = (unsigned char)(y * BOARD_W + x);
    unsigned char cap = 0, cap_p = 255, d;

    if (board[y][x] != EMPTY)
        return MOVE_OCCUPIED;
    if (p == ko_p)
        return MOVE_KO;

    board[y][x] = color;
    for (d = 0; d < 4; d++)
    { // 提掉沒氣的對方棋塊
        signed char nx = (signed char)x + DX[d];
        signed char ny = (signed char)y + DY[d];
        if (nx < 0 || ny < 0 || nx >= BOARD_W || ny >= BOARD_H)
            continue;
        if (board[ny][nx] != opp)
            continue;
        if (group_libs((unsigned char)nx, (unsigned char)ny) == 0)
        {
            if (grp_n == 1)
                cap_p = grp[0];
            cap += grp_n;
            remove_group();
        }
    }

    if (cap == 0 && group_libs(x, y) == 0)
    { // 禁著點（自殺）
        board[y][x] = EMPTY;
        return MOVE_SUICIDE;
    }

    if (cap == 1 && group_libs(x, y) == 1 && grp_n == 1)
        ko_p = cap_p; // 打劫
    else
        ko_p = 255;

    captured[color] += cap;
    return MOVE_OK;
}

void rule_pass(void)
{
    ko_p = RULE_NO_KO;
}

void rule_reset_state(void)
{
    ko_p = RULE_NO_KO;
    captured[0] = captured[BLACK] = captured[WHITE] = 0u;
}
