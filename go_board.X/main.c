/*
 * go_board.X/main.c — 全組整合主程式：9x9 棋盤（Notion 交接文件 2026-12-08 版）+ 棋鐘模組
 *
 * 跟隊友原檔相比只多了標 [棋鐘] 的 7 處與「棋鐘 reset 時清空棋盤」，燈條組語、搖桿、接線都沒動。
 * 棋鐘模組原始碼在 ../clock/（本專案 include 路徑已設 ../clock），說明見 docs/07。
 *
 * 落子模型 B：按搖桿 = 落子。合法 → 棋鐘換邊；違規 → 棋鐘違規音 + LCD 提示，不換邊。
 * 拍鐘鍵（RB4 黑 / RB1 白）只在設定畫面選值用；RB2 開局 / 回設定，RB3 暫停。
 *
 * - 燈條：RC5（第 24 腳）→ 330Ω → DIN，組語 bit-bang 驅動（不要改回 SPI）
 * - 搖桿：VRx → RA0（第 2 腳）、VRy → RA1（第 3 腳）、SW → RB0/INT0（第 33 腳）
 * - 棋盤：蛇形排列，第 1 列 DIN 在左上角；黑子藍、白子白、游標綠
 */
#include <xc.h>
#include <string.h>
#include "chess_clock.h"                       /* [棋鐘] 1/7 */
#include "rules.h"
#pragma config OSC = INTIO67
#pragma config WDT = OFF
#pragma config LVP = OFF
#pragma config PBADEN = OFF
#pragma config MCLRE = ON
#pragma config PWRT = ON
#pragma config XINST = OFF

#define _XTAL_FREQ 32000000
#define STRIP_LEDS (BOARD_W * BOARD_H)
#define SERPENTINE 1            // 直的燈條 = 0；蛇形棋盤 = 1
#define BRIGHT     20

/* ================= 燈條驅動（組語版，不要動） ================= */
unsigned char fb[STRIP_LEDS * 3];                       // G,R,B
__near volatile unsigned char ws_byte, ws_bits, ws_n;   // access RAM，給組語用

void clock_init(void) {
    OSCCON = 0x70;              // 內部 8MHz
    OSCTUNEbits.PLLEN = 1;      // x4 = 32MHz
    __delay_ms(2);
}

void ws_init(void) {
    SSPCON1 = 0x00;             // 關掉 MSSP，RC5 當一般 I/O（棋鐘的 I2C 會自己重新開啟，不用改）
    LATCbits.LATC5 = 0;
    TRISCbits.TRISC5 = 0;
}

void ws_set(unsigned char idx, unsigned char r, unsigned char g, unsigned char b) {
    unsigned char *q = &fb[idx * 3];
    q[0] = g; q[1] = r; q[2] = b;
}

void ws_show(void) {
    unsigned char gie = INTCONbits.GIE;
    ws_n = sizeof fb;
    ws_byte = 0;
    ws_bits = 0;
    INTCONbits.GIE = 0;
    asm("LFSR 0, _fb");             // FSR0 指向 fb
    asm("ws_byte_loop:");
    asm("MOVF 0xFEE, w");           // W = *FSR0++（POSTINC0）
    asm("MOVWF _ws_byte");
    asm("MOVLW 8");
    asm("MOVWF _ws_bits");
    asm("ws_bit_loop:");
    asm("BSF 0xF8B, 5");            // t0: LATC5 = 1
    asm("NOP");                     // t1
    asm("BTFSS _ws_byte, 7");       // t2: bit 是 1 就跳過下一行
    asm("BCF 0xF8B, 5");            // t3: bit 0 拉低（高 375ns）
    asm("RLNCF _ws_byte, f");       // t4
    asm("NOP");                     // t5
    asm("BCF 0xF8B, 5");            // t6: bit 1 拉低（高 750ns）
    asm("DECFSZ _ws_bits, f");      // t7
    asm("BRA ws_bit_loop");         // t8-t9：週期 10 cycles = 1.25us
    asm("DECFSZ _ws_n, f");
    asm("BRA ws_byte_loop");
    INTCONbits.GIE = gie;
    __delay_us(300);                // 鎖存
}

unsigned char xy_to_idx(unsigned char x, unsigned char y) {
#if SERPENTINE
    if (y & 1) return (unsigned char)(y * BOARD_W + (BOARD_W - 1 - x));
#endif
    return (unsigned char)(y * BOARD_W + x);
}

/* ================= 搖桿 ================= */
void adc_init(void) {
    TRISAbits.TRISA0 = 1;       // RA0 = VRx
    TRISAbits.TRISA1 = 1;       // RA1 = VRy
    ADCON1 = 0x0D;              // AN0、AN1 類比，其餘數位；參考電壓 VDD/VSS
    ADCON2 = 0x9A;              // 右對齊、6 TAD、Fosc/32（TAD = 1us）
    ADCON0 = 0x01;              // 開 ADC
}

unsigned int adc_read(unsigned char ch) {
    ADCON0 = (unsigned char)((ch << 2) | 0x01);
    __delay_us(5);
    ADCON0bits.GO = 1;
    while (ADCON0bits.GO);
    return ((unsigned int)ADRESH << 8) | ADRESL;    // 0 ~ 1023
}

/* 往左／往上 = 數值變小 → -1；往右／往下 = 數值變大 → +1 */
signed char axis(unsigned int v) {
    if (v < 300) return -1;
    if (v > 724) return 1;
    return 0;
}

/* ================= UART（RC6 = TX、RC7 = RX，9600 8N1） ================= */
#define UART_BRG     832            // 32 MHz / (4 * (832 + 1)) = 9604 bps
#define RX_RING_SIZE 32             // 必須是 2 的次方

/* 主迴圈一圈超過 20 ms，9600 bps 每 1 ms 就來一個字元，所以 ISR 要先存起來 */
volatile unsigned char rx_ring[RX_RING_SIZE];
volatile unsigned char rx_head = 0;
unsigned char rx_tail = 0;

void uart_init(void) {
    TRISCbits.TRISC6 = 1;           // PIC18F4520：兩腳都設 1，由 EUSART 接管
    TRISCbits.TRISC7 = 1;
    BAUDCONbits.BRG16 = 1;
    SPBRGH = UART_BRG >> 8;
    SPBRG = UART_BRG & 0xFF;
    TXSTA = 0x24;                   // TXEN = 1、BRGH = 1、非同步
    RCSTA = 0x90;                   // SPEN = 1、CREN = 1
    PIE1bits.RCIE = 1;
    INTCONbits.PEIE = 1;            // no_clock 組態的 Clock_Init() 不會開
}

void uart_isr(void) {
    if (PIE1bits.RCIE && PIR1bits.RCIF) {
        unsigned char c = RCREG;    // 讀走就會清 RCIF
        unsigned char next = (unsigned char)((rx_head + 1) & (RX_RING_SIZE - 1));
        if (RCSTAbits.OERR) {       // 溢位後不重開 CREN 就永遠收不到
            RCSTAbits.CREN = 0;
            RCSTAbits.CREN = 1;
        }
        if (next != rx_tail) {
            rx_ring[rx_head] = c;
            rx_head = next;
        }
    }
}

void uart_putc(char c) {
    while (!TXSTAbits.TRMT);
    TXREG = (unsigned char)c;
}

void uart_puts(const char *s) {
    while (*s) uart_putc(*s++);
}

volatile unsigned char btn_flag = 0;

void __interrupt() isr(void) {
    if (INTCONbits.INT0IE && INTCONbits.INT0IF) {
        INTCONbits.INT0IF = 0;
        btn_flag = 1;           // 只設旗標，防彈跳在主迴圈處理
    }
    Clock_ISR();                // [棋鐘] 2/7：Timer0 10 ms tick + 蜂鳴器
    uart_isr();                 // [KataGo] 收電腦傳來的字元
}

void btn_init(void) {
    TRISBbits.TRISB0 = 1;       // RB0 = SW
    INTCON2bits.RBPU = 0;       // PORTB 內部上拉
    INTCON2bits.INTEDG0 = 0;    // 下降緣觸發（按下的瞬間）
    INTCONbits.INT0IF = 0;
    INTCONbits.INT0IE = 1;
}

/* ================= 棋盤 ================= */

unsigned char board[BOARD_H][BOARD_W];  // board[y][x]
unsigned char cur_x = BOARD_W / 2, cur_y = BOARD_H / 2;
unsigned char turn = BLACK;

/* ================= KataGo 提示（電腦端程式：C:\katago\uart.c） =================
 * 雙人對下；按 RB5 就請 KataGo 推薦「輪到的那一方」下一手，用紅燈閃爍顯示，不會代下。
 *   PIC → 電腦：clear_board / play B E5 / play W pass / genmove B
 *   電腦 → PIC：hello（程式剛啟動）/ ready（棋盤已清空，可以開始）/ D4、pass（genmove 的答案）
 * 電腦算完會 undo，所以問提示不會改變任何一邊的棋盤。 */
#define HINT_KEY_DOWN()    (!PORTBbits.RB5)
#define HINT_TIMEOUT_LOOPS 1500     // 主迴圈一圈 20 ms 以上 → 至少 30 秒沒回應就放棄
#define PC_LINE_MAX        12

enum { HINT_NONE, HINT_MOVE, HINT_PASS };

unsigned char hint = HINT_NONE, hint_x, hint_y;     // 正在顯示的推薦
unsigned char hint_asked = 0;       // 按了 RB5，還沒送出
unsigned char hint_waiting = 0;     // 已送出 genmove，還沒收到答案
unsigned char hint_stale = 0;       // 等答案時棋盤變了，收到要丟掉
unsigned int  hint_wait_loops;
unsigned char pc_ready = 0;         // 1 = 電腦端的棋盤和這一局一致
unsigned char game_started = 0;     // 這一局已經有人下過（含 pass）
char pc_line[PC_LINE_MAX];
unsigned char pc_line_len = 0;

const char GTP_COLS[] = "ABCDEFGHJ";    // GTP 座標沒有 I

void hint_key_init(void) {
    TRISBbits.TRISB5 = 1;           // 上拉由 btn_init() 的 RBPU 統一開啟
}

/* 每一手（含 pass）都要呼叫：舊的推薦已經不適用 */
void hint_cancel(void) {
    hint = HINT_NONE;
    hint_asked = 0;
    hint_stale = hint_waiting;
}

void pc_send_color(unsigned char color) {
    uart_puts(color == BLACK ? "play B " : "play W ");
    game_started = 1;
    hint_cancel();
}

void pc_send_play(unsigned char color, unsigned char x, unsigned char y) {
    pc_send_color(color);
    uart_putc(GTP_COLS[x]);
    uart_putc((char)('0' + BOARD_H - y));
    uart_puts("\r\n");
}

void pc_send_pass(unsigned char color) {
    pc_send_color(color);
    uart_puts("pass\r\n");
}

/* 收到 ready 之前不理會其他訊息，上一局還沒回來的答案才不會混進來 */
void pc_new_game(void) {
    pc_ready = 0;
    game_started = 0;
    hint_waiting = 0;
    hint_cancel();
    uart_puts("clear_board\r\n");
}

void hint_receive(void) {
    unsigned char i;
    hint_waiting = 0;
    if (hint_stale) return;
    if (strcmp(pc_line, "pass") == 0) {
        hint = HINT_PASS;
        return;
    }
    if (pc_line[1] < '1' || pc_line[1] > '9' || pc_line[2] != '\0') return;
    for (i = 0; i < BOARD_W; i++) {
        if (GTP_COLS[i] == pc_line[0]) {
            hint_x = i;
            hint_y = (unsigned char)(BOARD_H - (pc_line[1] - '0'));
            hint = HINT_MOVE;
        }
    }
}

void pc_handle_line(void) {
    if (strcmp(pc_line, "hello") == 0) {
        if (!game_started) pc_new_game();   // 已經下到一半就等下一局，兩邊棋盤才會一致
    } else if (strcmp(pc_line, "ready") == 0) {
        pc_ready = 1;
    } else if (pc_ready && hint_waiting) {
        hint_receive();
    }
}

void pc_receive(void) {
    while (rx_tail != rx_head) {
        char c = (char)rx_ring[rx_tail];
        rx_tail = (unsigned char)((rx_tail + 1) & (RX_RING_SIZE - 1));
        if (c == '\r' || c == '\n') {
            pc_line[pc_line_len] = '\0';
            if (pc_line_len) pc_handle_line();
            pc_line_len = 0;
        } else if (pc_line_len < PC_LINE_MAX - 1) {
            pc_line[pc_line_len++] = c;
        }
    }
}

/* 主迴圈每圈呼叫一次；連續 2 圈（40 ms 以上）都按著才算一次，按住不會重複 */
void hint_key_task(void) {
    static unsigned char held = 0;
    if (!HINT_KEY_DOWN()) {
        held = 0;
    } else if (held < 2) {
        if (++held == 2 && pc_ready && Clock_IsRunning() && (!hint_waiting || hint_stale))
            hint_asked = 1;
    }
}

/* 不會等待，所以 AI 思考時棋鐘照走、也可以照常落子 */
void hint_task(void) {
    pc_receive();
    hint_key_task();
    if (hint_waiting) {
        if (++hint_wait_loops >= HINT_TIMEOUT_LOOPS) {  // 線掉了或電腦程式關了
            hint_waiting = 0;
            hint_asked = 0;
            pc_ready = 0;
        }
    } else if (hint_asked && Clock_IsRunning()) {
        hint_asked = 0;
        hint = HINT_NONE;
        hint_stale = 0;
        hint_waiting = 1;
        hint_wait_loops = 0;
        uart_puts(Clock_GetTurn() == BLACK ? "genmove B\r\n" : "genmove W\r\n");
    }
}

/* Board owns dead marks and the score; the clock only owns game state. */
static void publish_score(void) {
    (void)Clock_ScoringUpdate(rule_score_black2(), rule_score_white2());
}
void try_place(void) {
    if (Clock_GetState() == CLOCK_SCORING_PENDING) {
        if (rule_score_toggle(cur_x, cur_y)) publish_score();
        return;
    }
    if (!Clock_IsRunning()) return;  // [棋鐘] 3/7：設定 / 暫停 / 終局時不能下

    turn = Clock_GetTurn();          // [棋鐘] 4/7：輪到誰由棋鐘決定（BLACK/WHITE 數值相同）

    if (rule_play(cur_x, cur_y, turn) == MOVE_OK) {
        Clock_ConfirmSwitchTurn();   // [棋鐘] 5/7：合法 → 換邊音、對方開始計時
        pc_send_play(turn, cur_x, cur_y);       // [KataGo] 雙方每一手都要讓電腦知道
    }
    else
        Clock_RejectMove();          // [棋鐘] 5/7：違規音 + LCD 提示，不換邊
}

void clear_board(void) {
    for (unsigned char y = 0; y < BOARD_H; y++)
        for (unsigned char x = 0; x < BOARD_W; x++)
            board[y][x] = EMPTY;
    cur_x = BOARD_W / 2;
    cur_y = BOARD_H / 2;
    turn = BLACK;
    ko_p = 255;
    captured[BLACK] = 0;
    captured[WHITE] = 0;
    rule_reset_state();
}

/* [棋鐘] 棋鐘一回到設定畫面（暫停時長按 RB2、終局後按 RB2）就清空棋盤，準備下一局 */
void clear_board_on_clock_reset(void) {
    static unsigned char last_state = CLOCK_SETTING;
    unsigned char state = Clock_GetState();
    if (state == CLOCK_SETTING && last_state != CLOCK_SETTING) {
        clear_board();
        pc_new_game();          // [KataGo] 電腦端的棋盤也要清空
    }
    last_state = state;
}

/* 紅燈 = AI 推薦的位置；四個角落一起亮 = AI 建議虛手（pass） */
void hint_draw(void) {
    if (!Clock_IsRunning()) return;
    if (hint == HINT_MOVE) {
        ws_set(xy_to_idx(hint_x, hint_y), BRIGHT, 0, 0);
    } else if (hint == HINT_PASS) {
        ws_set(xy_to_idx(0, 0), BRIGHT, 0, 0);
        ws_set(xy_to_idx(BOARD_W - 1, 0), BRIGHT, 0, 0);
        ws_set(xy_to_idx(0, BOARD_H - 1), BRIGHT, 0, 0);
        ws_set(xy_to_idx(BOARD_W - 1, BOARD_H - 1), BRIGHT, 0, 0);
    }
}

void render(unsigned char cursor_on, unsigned char dead_tick) {
    unsigned char final_score = Clock_ScoringFinal();
    unsigned char scoring = (Clock_GetState() == CLOCK_SCORING_PENDING || final_score);
    if (final_score) cursor_on = 0; /* Final colors must match the counted points; neutral LEDs stay off. */
    else if (scoring && rule_score_dead(cur_x, cur_y))
        cursor_on = (dead_tick < 5u); /* Brief green cursor pulse on selected dead stone. */
    for (unsigned char y = 0; y < BOARD_H; y++) {
        for (unsigned char x = 0; x < BOARD_W; x++) {
            unsigned char idx = xy_to_idx(x, y);
            if (final_score) {
                /* Final display: owner map, identical colors to normal stones. */
                unsigned char owner = rule_score_owner(x, y);
                if (owner == BLACK) ws_set(idx, 0, 0, BRIGHT);
                else if (owner == WHITE) ws_set(idx, 12, 12, 12);
                else ws_set(idx, 0, 0, 0); /* Shared/unowned point: not counted. */
                continue;
            }
            if (scoring && rule_score_dead(x, y) && dead_tick >= 25u) {
                ws_set(idx, 0, 0, 0); /* Dead stone: off for second half of cycle. */
                continue;
            }
            /* During the on phase, dead stones use the same color as live stones.
             * Territory stays dark until both players confirm, so marking isn't
             * swayed by a provisional count. */
            switch (board[y][x]) {
                case BLACK: ws_set(idx, 0, 0, BRIGHT); break;   // 黑子：藍
                case WHITE: ws_set(idx, 12, 12, 12);   break;   // 白子：白
                default:    ws_set(idx, 0, 0, 0);      break;
            }
        }
    }
    if (cursor_on) ws_set(xy_to_idx(cur_x, cur_y), 0, BRIGHT, 0);   // 游標：綠
    else hint_draw();           // 和游標輪流亮，游標停在推薦點上也看得到紅燈
    ws_show();
}

/* ================= 主程式 ================= */
void main(void) {
    unsigned char hold = 0, tick = 0, btn_lock = 0, rel = 0;

    clock_init();
    ws_init();
    adc_init();
    btn_init();
    Clock_Init();               // [棋鐘] 6/7：LCD、按鍵 RB1~RB4、蜂鳴器、Timer0（要在 GIE = 1 之前）
    Clock_EnableGoMode(); /* This project interprets clock taps as Pass. */
    unsigned char scoring_blink_tick = 0u;
    Clock_EnableScoring();
    uart_init();                // [KataGo] 要在 GIE = 1 之前
    hint_key_init();
    __delay_ms(50);
    INTCONbits.GIE = 1;
    pc_new_game();              // [KataGo] 電腦端已經開著的話會回 ready

    while (1) {
        unsigned char previous_state = Clock_GetState();
        unsigned char was_running = Clock_IsRunning();
        unsigned char previous_turn = Clock_GetTurn();
        unsigned char pass_done, state, tapped;
        Clock_Task();           // [棋鐘] 7/7：讀秒、按鍵、LCD 更新
        clear_board_on_clock_reset();
        /* Clock button has priority over a simultaneous joystick press. */
        tapped = Clock_PopPressEvent();
        pass_done = Clock_ConfirmPass(tapped);
        if (pass_done) {
            rule_pass();
            pc_send_pass(tapped);
        }
        hint_task();            // [KataGo] RB5 提示鍵、收電腦的答案
        state = Clock_GetState();
        if (state == CLOCK_SCORING_PENDING && previous_state != state) {
            rule_score_begin();
            publish_score();
        } else if (previous_state == CLOCK_SCORING_PENDING && state != previous_state) {
            if (Clock_ScoringFinal()) rule_score_commit();
            else rule_score_clear(); /* Resume: original board is untouched. */
        }
        if (pass_done || previous_state != state || was_running != Clock_IsRunning() ||
            (!Clock_IsRunning() && state != CLOCK_SCORING_PENDING) ||
            previous_turn != Clock_GetTurn()) {
            btn_flag = 0;
            btn_lock = 1;
            rel = 0;
        }

        /* --- 搖桿移動：推一下移一格，推住約 0.35 秒後連續移動 --- */
        signed char dx = axis(adc_read(0));
        signed char dy = axis(adc_read(1));
        if (dx || dy) {
            if (hold == 0 || hold >= 15) {
                if (dx < 0 && cur_x > 0)           cur_x--;
                if (dx > 0 && cur_x < BOARD_W - 1) cur_x++;
                if (dy < 0 && cur_y > 0)           cur_y--;
                if (dy > 0 && cur_y < BOARD_H - 1) cur_y++;
                if (hold >= 15) hold = 10;      // 之後每 5 個迴圈移一格
                tick = 0;                       // 移動後游標立刻亮
            }
            hold++;
        } else {
            hold = 0;
        }

        /* --- 按鈕落子（INT0 + 防彈跳） --- */
        if (btn_flag) {
            btn_flag = 0;
            if (!btn_lock) {
                __delay_ms(15);
                if (!PORTBbits.RB0) {           // 15ms 後還按著才算數
                    try_place();
                    btn_lock = 1;
                }
            }
        }
        if (btn_lock) {                         // 放開超過 3 個迴圈才解鎖
            if (PORTBbits.RB0) { if (++rel >= 3) { btn_lock = 0; rel = 0; } }
            else rel = 0;
        }

        /* --- 畫面：游標約 1 秒閃一次 --- */
        if (Clock_GetState() != CLOCK_SCORING_PENDING) scoring_blink_tick = 0u;
        render(tick < 25 && (Clock_IsRunning() || Clock_GetState() == CLOCK_SCORING_PENDING),
               scoring_blink_tick);
        if (Clock_GetState() == CLOCK_SCORING_PENDING && ++scoring_blink_tick >= 50u)
            scoring_blink_tick = 0u;
        if (++tick >= 50) tick = 0;
        __delay_ms(20);
    }
}
