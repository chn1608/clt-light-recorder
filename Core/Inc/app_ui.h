#ifndef APP_UI_H
#define APP_UI_H

#include <stdint.h>

typedef struct
{
    uint8_t screen;       /* SCREEN_* 枚举值 */
    uint8_t menu_sel;     /* 当前菜单项 0~10 */
    uint8_t hist_index;   /* 历史记录索引 */
    uint8_t calib_phase;  /* 0 等待/完成，1 弱光平均，2 等待强光，3 强光平均 */
} ui_remote_state_t;

void UI_Init(void);
void UI_BootSplash(void);
void UI_Task(void *argument);

/* 蓝牙远程控制：和实体按键共用同一套 UI 状态机 */
void UI_GetRemoteState(ui_remote_state_t *out);
void UI_RemoteMenuSelect(uint8_t idx);
void UI_RemoteMenuEnter(uint8_t idx);
void UI_SetLanguage(uint8_t lang);
void UI_RemoteCalibStart(uint8_t phase);

#endif /* APP_UI_H */
