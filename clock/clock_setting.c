/*
 * clock_setting.c — SETTING 選值子狀態機
 *
 * 狀態 = 目前選取的欄位（SettingField）；欄位切換集中在 enter_field()。
 * 每個欄位只記「選到清單第幾個」，TimeControl 由索引組出來，值永遠在清單內。
 */
#include <stdbool.h>
#include "clock_config.h"
#include "clock_setting.h"

static const uint16_t k_main_time_options[] = CLOCK_MAIN_TIME_OPTIONS;
static const uint8_t  k_byo_sec_options[]   = CLOCK_BYO_SEC_OPTIONS;
static const uint8_t  k_byo_count_options[] = CLOCK_BYO_COUNT_OPTIONS;

#define OPTION_COUNT(list) ((uint8_t)(sizeof(list) / sizeof((list)[0])))

static SettingField s_field;
static uint8_t      s_main_time_index;
static uint8_t      s_byo_sec_index;
static uint8_t      s_byo_count_index;
static TimeControl  s_time_control;

/* ===================== 清單索引 ===================== */
static uint8_t next_index(uint8_t index, uint8_t count)
{
    return (index + 1u >= count) ? 0u : (uint8_t)(index + 1u);
}

static uint8_t previous_index(uint8_t index, uint8_t count)
{
    return (index == 0u) ? (uint8_t)(count - 1u) : (uint8_t)(index - 1u);
}

static uint8_t stepped_index(uint8_t index, uint8_t count, SettingInput input)
{
    return (input == SETTING_INPUT_NEXT_VALUE) ? next_index(index, count) : previous_index(index, count);
}

static uint8_t index_of_main_time(uint16_t seconds)
{
    uint8_t i;
    for (i = 0u; i < OPTION_COUNT(k_main_time_options); i++) {
        if (k_main_time_options[i] == seconds) {
            return i;
        }
    }
    return 0u;
}

static uint8_t index_of_byte_option(const uint8_t *options, uint8_t count, uint8_t value)
{
    uint8_t i;
    for (i = 0u; i < count; i++) {
        if (options[i] == value) {
            return i;
        }
    }
    return 0u;
}

static void rebuild_time_control(void)
{
    s_time_control.main_sec = k_main_time_options[s_main_time_index];
    s_time_control.byo_len_sec = k_byo_sec_options[s_byo_sec_index];
    s_time_control.byo_times = k_byo_count_options[s_byo_count_index];
}

/* ===================== 子狀態機 ===================== */
static void enter_field(SettingField next)
{
    s_field = (next < SETTING_FIELD_COUNT) ? next : SETTING_FIELD_MAIN_TIME;
}

static SettingField field_after(SettingField field)
{
    switch (field) {
    case SETTING_FIELD_MAIN_TIME: return SETTING_FIELD_BYO_SEC;
    case SETTING_FIELD_BYO_SEC:   return SETTING_FIELD_BYO_COUNT;
    default:                      return SETTING_FIELD_MAIN_TIME;
    }
}

static void step_selected_value(SettingInput input)
{
    switch (s_field) {
    case SETTING_FIELD_MAIN_TIME:
        s_main_time_index = stepped_index(s_main_time_index, OPTION_COUNT(k_main_time_options), input);
        break;
    case SETTING_FIELD_BYO_SEC:
        s_byo_sec_index = stepped_index(s_byo_sec_index, OPTION_COUNT(k_byo_sec_options), input);
        break;
    case SETTING_FIELD_BYO_COUNT:
    default:
        s_byo_count_index = stepped_index(s_byo_count_index, OPTION_COUNT(k_byo_count_options), input);
        break;
    }
    rebuild_time_control();
}

/* ===================== 對外接口 ===================== */
void Setting_Init(void)
{
    s_main_time_index = index_of_main_time(CLOCK_DEFAULT_MAIN_SEC);
    s_byo_sec_index = index_of_byte_option(k_byo_sec_options, OPTION_COUNT(k_byo_sec_options),
                                           CLOCK_DEFAULT_BYO_SEC);
    s_byo_count_index = index_of_byte_option(k_byo_count_options, OPTION_COUNT(k_byo_count_options),
                                             CLOCK_DEFAULT_BYO_COUNT);
    rebuild_time_control();
    enter_field(SETTING_FIELD_MAIN_TIME);
}

void Setting_Restart(void)
{
    enter_field(SETTING_FIELD_MAIN_TIME);
}

void Setting_Handle(SettingInput input)
{
    switch (input) {
    case SETTING_INPUT_NEXT_FIELD:
        enter_field(field_after(s_field));
        break;
    case SETTING_INPUT_NEXT_VALUE:
    case SETTING_INPUT_PREVIOUS_VALUE:
        step_selected_value(input);
        break;
    default:
        break;
    }
}

SettingField Setting_SelectedField(void)
{
    return s_field;
}

const TimeControl *Setting_TimeControl(void)
{
    return &s_time_control;
}
