// TFT display (ILI9341, 240x320, SPI0) and LVGL setup

#ifndef DISPLAY_CONFIG_H_
#define DISPLAY_CONFIG_H_

#include <stdint.h>

#define DISPLAY_HOR_RES          (240U)   // Width in pixels (portrait)
#define DISPLAY_VER_RES          (320U)   // Height in pixels (portrait)
#define DISPLAY_BUF_LINES        (20U)    // Lines per LVGL draw buffer
#define DISPLAY_REFRESH_MS       (10U)    // LVGL handler period in ms
#define DISPLAY_TASK_PRIORITY    (3U)     // Display task priority
#define DISPLAY_TASK_STACK_SIZE  (8192U)  // Display task stack size in bytes

int32_t Display_Init(void);    // Create the display task (panel, LVGL and UI start there)
void    Display_Lock(void);    // Take the LVGL lock before calling LVGL from another task
void    Display_Unlock(void);  // Release the LVGL lock

#endif // DISPLAY_CONFIG_H_
