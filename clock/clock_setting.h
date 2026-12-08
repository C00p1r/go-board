/*
 * clock_setting.h — SETTING 畫面的選值子狀態機（純邏輯，不碰硬體）
 *
 *   選取欄位：MAIN TIME → BYO SEC → BYO COUNT → MAIN TIME …（SETTING_INPUT_NEXT_FIELD）
 *   選取欄位的值：SETTING_INPUT_NEXT_VALUE / PREVIOUS_VALUE，兩端循環
 * 可選值與開機預設在 clock_config.h。
 */
#ifndef CLOCK_SETTING_H
#define CLOCK_SETTING_H

#include "clock_types.h"

typedef enum {
    SETTING_FIELD_MAIN_TIME,
    SETTING_FIELD_BYO_SEC,
    SETTING_FIELD_BYO_COUNT,
    SETTING_FIELD_COUNT
} SettingField;

typedef enum {
    SETTING_INPUT_NEXT_FIELD,      /* RB3 */
    SETTING_INPUT_NEXT_VALUE,      /* RB4 = 右 */
    SETTING_INPUT_PREVIOUS_VALUE   /* RB1 = 左 */
} SettingInput;

void               Setting_Init(void);       /* 開機：預設值、選取 MAIN TIME */
void               Setting_Restart(void);    /* 回到 SETTING：保留上次的值、選取 MAIN TIME */
void               Setting_Handle(SettingInput input);
SettingField       Setting_SelectedField(void);
const TimeControl *Setting_TimeControl(void);

#endif /* CLOCK_SETTING_H */
