/*
 * config_bits.c — 單機測試用的 config bits（只屬於本專案）
 *
 * 整合進隊友專案時「不要」加入這個檔：全專案只能有一份 #pragma config，
 * 隊友 main.c 已有（OSC=INTIO67、WDT=OFF、LVP=OFF、PBADEN=OFF、MCLRE=ON、PWRT=ON、XINST=OFF），
 * 與本檔一致，其餘位元用預設值即可。
 */
#include <xc.h>

/* ---------------------------------------------------------------------------
 * Config bits（取自 exam_ref/pic_lib.c，依本專題決議改 MCLRE=ON、PWRT=ON）
 * BORV / WDTPS 未列出 → 使用預設值（-mdefault-config-bits）
 * ------------------------------------------------------------------------- */
#pragma config OSC      = INTIO67   /* 內部振盪器，RA6/RA7 當 I/O */
#pragma config FCMEN    = OFF
#pragma config IESO     = OFF
#pragma config PWRT     = ON
#pragma config BOREN    = SBORDIS
#pragma config WDT      = OFF
#pragma config CCP2MX   = PORTC
#pragma config PBADEN   = OFF       /* RB0..RB4 開機為數位 I/O（RB1..RB4 按鍵、RB0 隊友搖桿 SW） */
#pragma config LPT1OSC  = OFF
#pragma config MCLRE    = ON        /* ⚠ Pin 1 必須有上拉（10k 到 VDD），否則晶片一直 reset */
#pragma config STVREN   = ON
#pragma config LVP      = OFF
#pragma config XINST    = OFF
#pragma config DEBUG    = OFF
#pragma config CP0 = OFF, CP1 = OFF, CP2 = OFF, CP3 = OFF, CPB = OFF, CPD = OFF
#pragma config WRT0 = OFF, WRT1 = OFF, WRT2 = OFF, WRT3 = OFF, WRTC = OFF, WRTB = OFF, WRTD = OFF
#pragma config EBTR0 = OFF, EBTR1 = OFF, EBTR2 = OFF, EBTR3 = OFF, EBTRB = OFF
