/*
 * buttons.c — 每顆按鍵一個小狀態機：
 *
 *   KEY_UP --down--> KEY_DOWN_CHECK --down--> KEY_DOWN (產生按下事件)
 *                         |--up--> KEY_UP
 *   KEY_DOWN --up--> KEY_UP_CHECK --up--> KEY_UP
 *                         |--down--> KEY_DOWN（短暫彈跳，不算重新按下）
 *
 * 長按用「按住期間的 tick 計數」而不是另一個狀態：KEY_UP_CHECK 期間也要持續計數，
 * 若做成狀態，DOWN/UP_CHECK 都要再複製一份「已長按」版本，反而難讀。
 */
#include <stdbool.h>
#include "hw_config.h"
#include "clock_config.h"
#include "buttons.h"

typedef enum {
    KEY_UP,
    KEY_DOWN_CHECK,
    KEY_DOWN,
    KEY_UP_CHECK
} KeyState;

typedef struct {
    KeyState state;
    uint8_t  held_ticks;
} Key;

#define HELD_TICKS_MAX UINT8_MAX

static Key s_keys[BUTTON_COUNT];
static volatile uint8_t s_events;   /* ISR 寫、主迴圈取走 */

static bool is_down(ButtonId id)
{
    switch (id) {
    case BUTTON_BLACK: return BTN_BLACK_IS_DOWN();
    case BUTTON_WHITE: return BTN_WHITE_IS_DOWN();
    case BUTTON_SET:   return BTN_SET_IS_DOWN();
    case BUTTON_PAUSE: return BTN_PAUSE_IS_DOWN();
    default:           return false;
    }
}

static ButtonEvent press_event_of(ButtonId id)
{
    switch (id) {
    case BUTTON_BLACK: return BUTTON_EVENT_BLACK_PRESS;
    case BUTTON_WHITE: return BUTTON_EVENT_WHITE_PRESS;
    case BUTTON_SET:   return BUTTON_EVENT_SET_PRESS;
    case BUTTON_PAUSE: return BUTTON_EVENT_PAUSE_PRESS;
    default:           return BUTTON_EVENT_NONE;
    }
}

static ButtonEvent long_event_of(ButtonId id)
{
    return (id == BUTTON_SET) ? BUTTON_EVENT_SET_LONG : BUTTON_EVENT_NONE;
}

static void enter_key_state(Key *key, KeyState next)
{
    key->state = next;
    if (next == KEY_UP) {
        key->held_ticks = 0u;
    }
}

static bool is_held(const Key *key)
{
    return key->state == KEY_DOWN || key->state == KEY_UP_CHECK;
}

static void step_key(ButtonId id)
{
    Key *key = &s_keys[id];
    bool down = is_down(id);

    switch (key->state) {
    case KEY_UP:
        if (down) {
            enter_key_state(key, KEY_DOWN_CHECK);
        }
        break;
    case KEY_DOWN_CHECK:
        if (down) {
            enter_key_state(key, KEY_DOWN);
            s_events |= press_event_of(id);
        } else {
            enter_key_state(key, KEY_UP);
        }
        break;
    case KEY_DOWN:
        if (!down) {
            enter_key_state(key, KEY_UP_CHECK);
        }
        break;
    case KEY_UP_CHECK:
        enter_key_state(key, down ? KEY_DOWN : KEY_UP);
        break;
    default:
        enter_key_state(key, KEY_UP);
        break;
    }

    if (is_held(key) && key->held_ticks != HELD_TICKS_MAX) {
        key->held_ticks++;
        if (key->held_ticks == BUTTON_LONG_PRESS_TICKS) {
            s_events |= long_event_of(id);
        }
    }
}

void Buttons_Init(void)
{
    uint8_t g;
    uint8_t id;

    BTN_TRIS_INIT();
    BTN_PULLUP_INIT();
    HW_CRITICAL_BEGIN(g);
    /* 不呼叫 enter_key_state()：它屬於 ISR 呼叫樹，XC8 compiled stack 會把同時被
     * main 與 ISR 呼叫的函式複製一份 */
    for (id = 0u; id < BUTTON_COUNT; id++) {
        s_keys[id].state = KEY_UP;
        s_keys[id].held_ticks = 0u;
    }
    s_events = BUTTON_EVENT_NONE;
    HW_CRITICAL_END(g);
}

void Buttons_Tick10ms(void)
{
    uint8_t id;
    for (id = 0u; id < BUTTON_COUNT; id++) {
        step_key((ButtonId)id);
    }
}

uint8_t Buttons_TakeEvents(void)
{
    uint8_t g;
    uint8_t events;
    HW_CRITICAL_BEGIN(g);
    events = s_events;
    s_events = BUTTON_EVENT_NONE;
    HW_CRITICAL_END(g);
    return events;
}
