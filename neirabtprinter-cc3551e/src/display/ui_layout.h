// UI layout: current weather screen

#ifndef UI_LAYOUT_H_
#define UI_LAYOUT_H_

#include <stdint.h>

void Ui_Create(void);                    // Build the screen; call from the display task only
void Ui_SetLocation(const char *name);   // Show the location name under the title
void Ui_SetStatus(const char *text);     // Show a status line at the bottom
void Ui_SetWeather(int32_t tempTenths, int32_t humidity, int32_t windTenths, const char *time);  // Show weather values

#endif // UI_LAYOUT_H_
