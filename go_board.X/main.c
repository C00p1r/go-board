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

volatile unsigned char btn_flag = 0;

void __interrupt() isr(void) {
    if (INTCONbits.INT0IE && INTCONbits.INT0IF) {
        INTCONbits.INT0IF = 0;
        btn_flag = 1;           // 只設旗標，防彈跳在主迴圈處理
    }
    Clock_ISR();                // [棋鐘] 2/7：Timer0 10 ms tick + 蜂鳴器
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

    if (rule_play(cur_x, cur_y, turn) == MOVE_OK)
        Clock_ConfirmSwitchTurn();   // [棋鐘] 5/7：合法 → 換邊音、對方開始計時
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
    if (state == CLOCK_SETTING && last_state != CLOCK_SETTING) clear_board();
    last_state = state;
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
            /* During the on phase, dead stones use the same color as live stones. */
            if (scoring && board[y][x] == EMPTY) {
                unsigned char owner = rule_score_owner(x, y);
                if (owner == BLACK) ws_set(idx, 0, 0, 3);
                else if (owner == WHITE) ws_set(idx, 3, 3, 3);
                else ws_set(idx, 0, 0, 0);
                continue;
            }
            switch (board[y][x]) {
                case BLACK: ws_set(idx, 0, 0, BRIGHT); break;   // 黑子：藍
                case WHITE: ws_set(idx, 12, 12, 12);   break;   // 白子：白
                default:    ws_set(idx, 0, 0, 0);      break;
            }
        }
    }
    if (cursor_on) ws_set(xy_to_idx(cur_x, cur_y), 0, BRIGHT, 0);   // 游標：綠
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
    __delay_ms(50);
    INTCONbits.GIE = 1;

    while (1) {
        unsigned char previous_state = Clock_GetState();
        unsigned char was_running = Clock_IsRunning();
        unsigned char previous_turn = Clock_GetTurn();
        unsigned char pass_done, state;
        Clock_Task();           // [棋鐘] 7/7：讀秒、按鍵、LCD 更新
        clear_board_on_clock_reset();
        /* Clock button has priority over a simultaneous joystick press. */
        pass_done = Clock_ConfirmPass(Clock_PopPressEvent());
        if (pass_done) rule_pass();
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
