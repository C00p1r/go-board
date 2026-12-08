/*
 * diag.c — 上機除錯報告：開機自我檢查 + 執行中狀態監看（經 debug_uart）
 */
#include <stdbool.h>
#include "diag.h"

#if DIAG_ENABLE

#include "debug_uart.h"
#include "i2c.h"
#include "lcd_config.h"
#include "chess_clock.h"

static const char *const k_state_names[] = DIAG_STATE_NAMES;
#define STATE_NAME_COUNT ((uint8_t)(sizeof(k_state_names) / sizeof(k_state_names[0])))

static uint8_t  s_last_state;
static uint8_t  s_last_buttons;
static uint16_t s_last_heartbeat;
static bool     s_monitor_started;

/* ===================== 開機報告 ===================== */
static bool rcon_flag_cleared(uint8_t rcon, uint8_t mask)
{
    return (rcon & mask) == 0u;
}

static const char *reset_cause(uint8_t rcon, uint8_t stkptr)
{
    if (rcon_flag_cleared(rcon, DIAG_RCON_POR_MASK)) { return "power-on"; }
    if (rcon_flag_cleared(rcon, DIAG_RCON_BOR_MASK)) { return "brown-out (supply dipped)"; }
    if (rcon_flag_cleared(rcon, DIAG_RCON_TO_MASK))  { return "watchdog"; }
    if (rcon_flag_cleared(rcon, DIAG_RCON_RI_MASK))  { return "RESET instruction"; }
    if ((stkptr & DIAG_STKPTR_FAULT_MASK) != 0u)     { return "stack overflow/underflow"; }
    return "MCLR pin";
}

/* POR/BOR 要由軟體設回 1，下一次重置才分得出原因 */
static void arm_reset_flags(void)
{
    RCONbits.POR = 1;
    RCONbits.BOR = 1;
}

void Diag_ReportBoot(void)
{
    uint8_t rcon = RCON;
    uint8_t stkptr = STKPTR;

    arm_reset_flags();
    Debug_NewLine();
    Debug_PrintLine("===== chess clock boot =====");

    Debug_Print("reset: ");
    Debug_Print(reset_cause(rcon, stkptr));
    Debug_Print("  RCON=");
    Debug_PrintHex8(rcon);
    Debug_Print(" STKPTR=");
    Debug_PrintHex8(stkptr);
    Debug_NewLine();

    Debug_Print("osc: OSCCON=");
    Debug_PrintHex8(OSCCON);
    Debug_Print(" IOFS=");
    Debug_PrintDec(OSCCONbits.IOFS);
    Debug_Print(" PLLEN=");
    Debug_PrintDec(OSCTUNEbits.PLLEN);
    Debug_PrintLine(OSCCONbits.IOFS ? "  (INTOSC stable)" : "  (INTOSC NOT stable!)");
}

/* ===================== I2C 報告 ===================== */
static void report_bus_levels(void)
{
    /* 閒置時兩條線都應為 1；0 = 沒有上拉電阻、接反或被拉住 */
    Debug_Print("i2c idle levels: SCL(RC3)=");
    Debug_PrintDec(PORTCbits.RC3);
    Debug_Print(" SDA(RC4)=");
    Debug_PrintDec(PORTCbits.RC4);
    Debug_PrintLine((PORTCbits.RC3 && PORTCbits.RC4) ? "  ok" : "  <-- LINE STUCK LOW");
}

static uint8_t scan_bus(bool *lcd_found)
{
    uint8_t addr;
    uint8_t found = 0u;

    *lcd_found = false;
    Debug_Print("i2c scan:");
    for (addr = DIAG_I2C_FIRST_ADDR; addr <= DIAG_I2C_LAST_ADDR; addr++) {
        if (I2C_Probe(addr)) {
            Debug_Print(" ");
            Debug_PrintHex8(addr);
            found++;
            if (addr == LCD_I2C_ADDR) {
                *lcd_found = true;
            }
        }
    }
    Debug_PrintLine(found == 0u ? " (no device answered)" : "");
    return found;
}

void Diag_ReportI2C(void)
{
    bool lcd_found;
    uint8_t found;

    report_bus_levels();
    found = scan_bus(&lcd_found);

    Debug_Print("lcd expected at ");
    Debug_PrintHex8(LCD_I2C_ADDR);
    if (lcd_found) {
        Debug_PrintLine(": FOUND");
    } else if (found != 0u) {
        Debug_PrintLine(": NOT found -> change LCD_I2C_ADDR in lcd_config.h to the address above");
    } else {
        Debug_PrintLine(": NOT found -> check VCC/GND/SDA/SCL wiring");
    }
}

/* ===================== 執行中監看 ===================== */
static uint8_t read_buttons(void)
{
    return (uint8_t)((PORTB & DIAG_BUTTON_PORT_MASK) >> DIAG_BUTTON_SHIFT);
}

static void print_state_name(uint8_t state)
{
    Debug_Print(state < STATE_NAME_COUNT ? k_state_names[state] : "?");
}

static void print_player_timer(const char *label, uint8_t player)
{
    const PlayerTimer_t *t = Clock_GetPlayerTimer(player);

    Debug_Print(label);
    if (t->in_byoyomi) {
        Debug_Print("byo ");
        Debug_PrintDec(t->byo_sec);
        Debug_Print("s x");
        Debug_PrintDec(t->byo_times);
    } else {
        Debug_PrintDec(t->main_sec);
        Debug_Print("s");
    }
}

static void print_heartbeat(uint16_t uptime_ticks)
{
    Debug_Print("[");
    Debug_PrintDec((uint16_t)(uptime_ticks / DIAG_HEARTBEAT_TICKS));
    Debug_Print("] ");
    print_state_name(Clock_GetState());
    print_player_timer("  B=", PLAYER_BLACK);
    print_player_timer("  W=", PLAYER_WHITE);
    Debug_Print("  RB4..1=");
    Debug_PrintBits4(read_buttons());
    Debug_NewLine();
}

static void report_state_change(uint8_t state)
{
    Debug_Print(">> state -> ");
    print_state_name(state);
    Debug_NewLine();
}

static void report_button_change(uint8_t buttons)
{
    Debug_Print(">> buttons RB4..1=");
    Debug_PrintBits4(buttons);
    Debug_PrintLine("  (0 = pressed)");
}

void Diag_Monitor(uint16_t uptime_ticks)
{
    uint8_t state = Clock_GetState();
    uint8_t buttons = read_buttons();

    if (!s_monitor_started) {
        s_monitor_started = true;
        s_last_state = state;
        s_last_buttons = buttons;
        s_last_heartbeat = uptime_ticks;
        report_state_change(state);
        print_heartbeat(uptime_ticks);
        return;
    }
    if (state != s_last_state) {
        s_last_state = state;
        report_state_change(state);
    }
    if (buttons != s_last_buttons) {
        s_last_buttons = buttons;
        report_button_change(buttons);
    }
    if ((uint16_t)(uptime_ticks - s_last_heartbeat) >= DIAG_HEARTBEAT_TICKS) {
        s_last_heartbeat = uptime_ticks;
        print_heartbeat(uptime_ticks);
    }
}

#endif /* DIAG_ENABLE */
