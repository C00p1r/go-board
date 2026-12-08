/* tests/host_sfr.c — 假暫存器本體（見 host_sfr.h） */
#include "host_sfr.h"

volatile uint8_t host_btn_down[HOST_BTN_COUNT];
volatile uint8_t host_buzzer_pin;
volatile uint8_t T2CON, PR2, TMR2, CCP1CON, CCPR1L;
volatile HostPie1Bits PIE1bits;
volatile HostPir1Bits PIR1bits;
