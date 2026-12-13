#include <stdio.h>
#include <string.h>
#include "../rules/rules.h"

unsigned char board[BOARD_H][BOARD_W];
/* ===== 2. PC test helpers (not part of the firmware) ===== */
static int failures = 0;
static int cases_passed = 0;
static int cases_total = 0;
static int start_failures;

typedef struct { unsigned char x, y; } Point;

static const char *result_name(unsigned char r) {
    switch (r) {
        case MOVE_OK:       return "MOVE_OK";
        case MOVE_OCCUPIED: return "MOVE_OCCUPIED";
        case MOVE_SUICIDE:  return "MOVE_SUICIDE";
        case MOVE_KO:       return "MOVE_KO";
        default:            return "UNKNOWN";
    }
}

static void check(int condition, const char *message) {
    if (!condition) {
        printf("  [FAIL] %s\n", message);
        failures++;
    }
}

static void reset_board(void) {
    memset(board, 0, sizeof board);
    memset(captured, 0, sizeof captured);
    ko_p = 255;
    grp_n = 0;
}

static void print_board(void) {
    int x, y;
    printf("    ");
    for (x = 0; x < BOARD_W; x++) printf("%d ", x);
    printf("\n");
    for (y = 0; y < BOARD_H; y++) {
        printf(" %d  ", y);
        for (x = 0; x < BOARD_W; x++) {
            unsigned char c = board[y][x];
            printf("%c ", c == EMPTY ? '.' : c == BLACK ? 'B' : c == WHITE ? 'W' : '?');
        }
        printf("\n");
    }
    printf("Captured: B=%u W=%u", (unsigned)captured[BLACK], (unsigned)captured[WHITE]);
    if (ko_p == 255) printf(" | Ko: none\n");
    else printf(" | Ko: (%u,%u)\n", (unsigned)(ko_p % BOARD_W), (unsigned)(ko_p / BOARD_W));
}

static void begin_case(const char *name) {
    cases_total++;
    start_failures = failures;
    reset_board();
    printf("\n===== %02d. %s =====\n", cases_total, name);
}

static void end_case(void) {
    if (failures == start_failures) {
        cases_passed++;
        printf("[PASS] Case %02d\n", cases_total);
    } else {
        printf("[FAIL] Case %02d\n", cases_total);
    }
}

/* Verify the entire board and both capture counters after a move.
 * removed[] lists the enemy stones EXPECTED to be removed (NULL if none).
 * For illegal moves, the board, capture counters and ko point must not change.
 */
static unsigned char expect_move(unsigned char x, unsigned char y,
                                 unsigned char color, unsigned char expected,
                                 const Point *removed, unsigned char nremoved,
                                 unsigned char expected_ko) {
    unsigned char want[BOARD_H][BOARD_W];
    unsigned char want_captured[3];
    unsigned char before_ko = ko_p;
    unsigned char r, i;
    memcpy(want, board, sizeof want);
    memcpy(want_captured, captured, sizeof want_captured);
    if (expected == MOVE_OK) {
        want[y][x] = color;
        for (i = 0; i < nremoved; i++) {
            unsigned char opp = color == BLACK ? WHITE : BLACK;
            check(want[removed[i].y][removed[i].x] == opp,
                  "Test setup: expected captured stone is not an opponent");
            want[removed[i].y][removed[i].x] = EMPTY;
        }
        want_captured[color] += nremoved;
    } else {
        expected_ko = before_ko;
    }
    r = rule_play(x, y, color);
    printf("  %c (%u,%u) -> %u %s (expect %s)\n",
           color == BLACK ? 'B' : 'W', (unsigned)x, (unsigned)y,
           (unsigned)r, result_name(r), result_name(expected));
    check(r == expected, "Wrong return code");
    check(memcmp(board, want, sizeof want) == 0, "Board differs from expected state");
    check(memcmp(captured, want_captured, sizeof want_captured) == 0,
          "Capture counters differ from expected values");
    check(ko_p == expected_ko, "Wrong ko point");
    return r;
}

/* Set up test positions through rule_play(), not by writing board directly.
 * A sequence may use the same color several times because rules do not own turns.
 */
static void place(unsigned char x, unsigned char y, unsigned char color) {
    expect_move(x, y, color, MOVE_OK, NULL, 0, 255);
}

static unsigned char show_move(unsigned char x, unsigned char y,
                               unsigned char color, unsigned char expected,
                               const Point *removed, unsigned char nremoved,
                               unsigned char expected_ko) {
    unsigned char r;
    puts("  Before:");
    print_board();
    r = expect_move(x, y, color, expected, removed, nremoved, expected_ko);
    puts("  After:");
    print_board();
    return r;
}

/* ===== 3. The eleven test cases in README section 6 ===== */

/* 01. Capture a single stone in a corner. */
static void test_corner(void) {
    const Point dead[] = {{0,0}};
    begin_case("Corner capture");
    place(0,0,WHITE);
    place(1,0,BLACK);
    show_move(0,1,BLACK,MOVE_OK,dead,1,255);
    end_case();
}

/* 02. Capture a single stone on an edge. */
static void test_edge(void) {
    const Point dead[] = {{4,0}};
    begin_case("Edge capture");
    place(4,0,WHITE);
    place(3,0,BLACK);
    place(5,0,BLACK);
    show_move(4,1,BLACK,MOVE_OK,dead,1,255);
    end_case();
}

/* 03. Capture a single stone in the center. */
static void test_center(void) {
    const Point dead[] = {{4,4}};
    begin_case("Center capture");
    place(4,4,WHITE);
    place(3,4,BLACK);
    place(5,4,BLACK);
    place(4,3,BLACK);
    show_move(4,5,BLACK,MOVE_OK,dead,1,255);
    end_case();
}

/* 04. Two connected white stones have six liberties. */
static void test_group(void) {
    const Point dead[] = {{4,4},{5,4}};
    begin_case("Capture an entire two-stone group");
    place(4,4,WHITE);
    place(5,4,WHITE);
    check(group_libs(4,4) == 6 && grp_n == 2, "Two stones should have six liberties");
    place(3,4,BLACK);
    place(6,4,BLACK);
    place(4,3,BLACK);
    place(5,3,BLACK);
    place(4,5,BLACK);
    show_move(5,5,BLACK,MOVE_OK,dead,2,255);
    end_case();
}

/* 05. Two disconnected whites both depend on (1,0). */
static void test_two_groups(void) {
    const Point dead[] = {{0,0},{2,0}};
    begin_case("Capture two separate groups in one move");
    place(0,0,WHITE);
    place(2,0,WHITE);
    place(0,1,BLACK);
    place(3,0,BLACK);
    place(2,1,BLACK);
    show_move(1,0,BLACK,MOVE_OK,dead,2,255);
    end_case();
}

/* 06. Suicide in a corner. */
static void test_suicide(void) {
    begin_case("Suicide is rejected; board is unchanged");
    place(1,0,WHITE);
    place(0,1,WHITE);
    show_move(0,0,BLACK,MOVE_SUICIDE,NULL,0,255);
    end_case();
}

/* 07. Capturing makes an apparently suicidal move legal. */
static void test_capture_priority(void) {
    const Point dead[] = {{1,0}};
    begin_case("Capture takes priority over suicide");
    place(1,0,WHITE);
    place(0,1,WHITE);
    place(2,0,BLACK);
    place(1,1,BLACK);
    show_move(0,0,BLACK,MOVE_OK,dead,1,1);
    end_case();
}

/* 08. Immediate ko recapture is illegal, delayed recapture is legal. */
static void test_ko(void) {
    const Point white_dead[] = {{1,0}};
    const Point black_dead[] = {{0,0}};
    begin_case("Ko: immediate and delayed recapture");
    place(1,0,WHITE);
    place(0,1,WHITE);
    place(2,0,BLACK);
    place(1,1,BLACK);
    show_move(0,0,BLACK,MOVE_OK,white_dead,1,1);
    show_move(1,0,WHITE,MOVE_KO,NULL,0,1);
    place(8,8,WHITE);
    place(7,8,BLACK);
    show_move(1,0,WHITE,MOVE_OK,black_dead,1,0);
    end_case();
}

/* 09. Snapback: after two whites are captured, white can take one black. */
static void test_snapback(void) {
    const Point white_dead[] = {{1,0},{2,0}};
    const Point black_dead[] = {{0,0}};
    begin_case("Snapback is not ko");
    place(1,0,WHITE);
    place(2,0,WHITE);
    place(0,1,WHITE);
    place(3,0,BLACK);
    place(1,1,BLACK);
    place(2,1,BLACK);
    show_move(0,0,BLACK,MOVE_OK,white_dead,2,255);
    show_move(1,0,WHITE,MOVE_OK,black_dead,1,255);
    end_case();
}

/* 10. An occupied point cannot be played again. */
static void test_occupied(void) {
    begin_case("Occupied point is rejected");
    place(4,4,BLACK);
    show_move(4,4,WHITE,MOVE_OCCUPIED,NULL,0,255);
    end_case();
}

/* 11. Simulate try_place() / clock integration on PC.
 * Actual Clock_GetTurn()/Clock_ConfirmSwitchTurn() are NOT linked here.
 * Only the rule-result-to-turn-switch contract is tested.
 */
static void mock_try_place(unsigned char x, unsigned char y,
                           unsigned char *turn, unsigned char expected) {
    unsigned char old_turn = *turn;
    unsigned char result = show_move(x,y,old_turn,expected,NULL,0,255);
    if (result == MOVE_OK) *turn = old_turn == BLACK ? WHITE : BLACK;
    check(*turn == (expected == MOVE_OK ? (old_turn == BLACK ? WHITE : BLACK) : old_turn),
          "Turn changed on an illegal move or did not change on a legal move");
    printf("  Next turn: %c\n", *turn == BLACK ? 'B' : 'W');
}

static void test_turn(void) {
    unsigned char turn = BLACK;
    begin_case("Turn switching (mock clock, not real firmware clock)");
    mock_try_place(4,4,&turn,MOVE_OK);       /* Black -> White */
    mock_try_place(4,4,&turn,MOVE_OCCUPIED); /* White -> White */
    mock_try_place(5,4,&turn,MOVE_OK);       /* White -> Black */
    mock_try_place(5,4,&turn,MOVE_OCCUPIED); /* Black -> Black */
    /* Another illegal move: suicide must not switch the player. */
    reset_board();
    place(1,0,WHITE);
    place(0,1,WHITE);
    mock_try_place(0,0,&turn,MOVE_SUICIDE);  /* Black -> Black */
    mock_try_place(8,8,&turn,MOVE_OK);       /* Black -> White */
    end_case();
}

int main(void) {
    puts("9x9 Go rules - PC tests (B=BLACK, W=WHITE, .=EMPTY)");
    test_corner();
    test_edge();
    test_center();
    test_group();
    test_two_groups();
    test_suicide();
    test_capture_priority();
    test_ko();
    test_snapback();
    test_occupied();
    test_turn();
    printf("\n===== SUMMARY =====\n%d/%d cases passed; %d failed checks.\n",
           cases_passed, cases_total, failures);
    return failures ? 1 : 0;
}
