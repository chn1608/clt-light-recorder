#ifndef APP_SYSTEM_H
#define APP_SYSTEM_H

/* 上电初始化：BSP、数据、Flash 恢复、RTC、OLED 启动画面 */
void App_Init(void);

/* 创建除 UI 之外的 FreeRTOS 任务（UI 使用 CubeMX 的 defaultTask） */
void App_CreateTasks(void);

#endif /* APP_SYSTEM_H */
