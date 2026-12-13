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
    rule_score_clear();
    ko_p = RULE_NO_KO;
    captured[0] = captured[BLACK] = captured[WHITE] = 0u;
}

/* Area count excluding shared/unowned points, with mutually agreed dead stones. Only used after two passes.
 * Each cell stores its proposed owner (low bits) and a dead flag (high bit).
 * Reuse the existing flood-fill work arrays; no recursion or second board. */
#define SCORE_DEAD 128u
#define SCORE_OWNER 3u
static unsigned char score_map[CELLS];
static unsigned char score_b2, score_w2;

static unsigned char score_effective(unsigned char p)
{
    if (score_map[p] & SCORE_DEAD) return EMPTY;
    return board[p / BOARD_W][p % BOARD_W];
}

static void score_recount(void)
{
    unsigned char p, q, head, n, d, c, borders, black = 0, white = 0;
    for (p = 0; p < CELLS; ++p) {
        mark[p] = 0;
        score_map[p] &= SCORE_DEAD;
        c = score_effective(p);
        if (c == BLACK || c == WHITE) {
            score_map[p] |= c;
            if (c == BLACK) ++black; else ++white;
        }
    }
    for (p = 0; p < CELLS; ++p) {
        if (mark[p] || score_effective(p) != EMPTY) continue;
        head = 0; n = 1; borders = 0;
        stk[0] = p; mark[p] = 1;
        while (head < n) {
            unsigned char at = stk[head++];
            unsigned char x = at % BOARD_W, y = at / BOARD_W;
            for (d = 0; d < 4; ++d) {
                signed char nx = (signed char)x + DX[d];
                signed char ny = (signed char)y + DY[d];
                if (nx < 0 || ny < 0 || nx >= BOARD_W || ny >= BOARD_H) continue;
                q = (unsigned char)(ny * BOARD_W + nx);
                c = score_effective(q);
                if (c == BLACK || c == WHITE) borders |= c;
                else if (!mark[q]) { mark[q] = 1; stk[n++] = q; }
            }
        }
        if (borders == BLACK || borders == WHITE) {
            if (borders == BLACK) black += n; else white += n;
            for (q = 0; q < n; ++q) score_map[stk[q]] |= borders;
        }
    }
    /* Shared/unowned points retain EMPTY ownership; do not award them. */
    /* Keep the previous doubled-integer API; both counts are even. */
    score_b2 = (unsigned char)(2u * black);
    score_w2 = (unsigned char)(2u * white);
}

void rule_score_clear(void)
{
    unsigned char p;
    for (p = 0; p < CELLS; ++p) score_map[p] = 0;
    score_b2 = score_w2 = 0;
}

void rule_score_begin(void)
{
    rule_score_clear();
    score_recount();
}

unsigned char rule_score_toggle(unsigned char x, unsigned char y)
{
    unsigned char i, dead;
    if (x >= BOARD_W || y >= BOARD_H || board[y][x] == EMPTY) return 0;
    dead = (unsigned char)(score_map[y * BOARD_W + x] & SCORE_DEAD);
    /* group_libs searches the original board, not the provisional board. */
    (void)group_libs(x, y);
    for (i = 0; i < grp_n; ++i) {
        if (dead) score_map[grp[i]] &= SCORE_OWNER;
        else score_map[grp[i]] |= SCORE_DEAD;
    }
    score_recount();
    return 1;
}

unsigned char rule_score_owner(unsigned char x, unsigned char y)
{
    if (x >= BOARD_W || y >= BOARD_H) return EMPTY;
    return (unsigned char)(score_map[y * BOARD_W + x] & SCORE_OWNER);
}

unsigned char rule_score_dead(unsigned char x, unsigned char y)
{
    if (x >= BOARD_W || y >= BOARD_H) return 0;
    return (score_map[y * BOARD_W + x] & SCORE_DEAD) ? 1u : 0u;
}

unsigned char rule_score_black2(void) { return score_b2; }
unsigned char rule_score_white2(void) { return score_w2; }

/* Call once, only after both players have confirmed. This count does not
 * add prisoners; keep captured[] as the count of captures during play. */
void rule_score_commit(void)
{
    unsigned char p;
    for (p = 0; p < CELLS; ++p) {
        if (score_map[p] & SCORE_DEAD) board[p / BOARD_W][p % BOARD_W] = EMPTY;
        score_map[p] &= SCORE_OWNER;
    }
}
