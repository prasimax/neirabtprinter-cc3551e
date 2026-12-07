/**
 * @file    ui_layout.c
 * @brief   UI layout: current weather screen.
 */

#include <stdlib.h>

#include "lvgl/lvgl.h"

#include "display_config.h"
#include "ui_layout.h"

#define UI_COLOR_BACKGROUND  0x101820
#define UI_COLOR_HEADER      0x1E3A5F
#define UI_COLOR_TEXT        0xFFFFFF
#define UI_COLOR_SUBTEXT     0x9FB3C8
#define UI_COLOR_ACCENT      0xFFB347

#define UI_DEGREE_SIGN       "\xC2\xB0"

static lv_obj_t *locationLabel = NULL;
static lv_obj_t *tempLabel     = NULL;
static lv_obj_t *humidityLabel = NULL;
static lv_obj_t *windLabel     = NULL;
static lv_obj_t *timeLabel     = NULL;
static lv_obj_t *statusLabel   = NULL;

/**
 * @brief   Create a label with the given font, color and position.
 * @param   parent  Parent object.
 * @param   font    Font to use.
 * @param   color   Text color (0xRRGGBB).
 * @param   align   Alignment relative to the parent.
 * @param   yOfs    Vertical offset in pixels.
 * @param   text    Initial text.
 * @return  The new label.
 */
static lv_obj_t *Ui_CreateLabel(lv_obj_t *parent, const lv_font_t *font, uint32_t color,
                                lv_align_t align, int32_t yOfs, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);

    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_label_set_text(label, text);
    lv_obj_align(label, align, 0, yOfs);

    return label;
}

/**
 * @brief   Build the weather screen.
 */
void Ui_Create(void)
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_t *header;

    lv_obj_set_style_bg_color(screen, lv_color_hex(UI_COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    header = lv_obj_create(screen);
    lv_obj_remove_style_all(header);
    lv_obj_set_size(header, DISPLAY_HOR_RES, 64);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(UI_COLOR_HEADER), 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_COVER, 0);

    Ui_CreateLabel(header, &lv_font_montserrat_20, UI_COLOR_TEXT, LV_ALIGN_TOP_MID, 8, "Weather");
    locationLabel = Ui_CreateLabel(header, &lv_font_montserrat_14, UI_COLOR_SUBTEXT, LV_ALIGN_TOP_MID, 38, "-");

    tempLabel     = Ui_CreateLabel(screen, &lv_font_montserrat_40, UI_COLOR_ACCENT, LV_ALIGN_TOP_MID, 100,
                                   "--.-" UI_DEGREE_SIGN "C");
    humidityLabel = Ui_CreateLabel(screen, &lv_font_montserrat_20, UI_COLOR_TEXT, LV_ALIGN_TOP_MID, 170,
                                   "Humidity: --%");
    windLabel     = Ui_CreateLabel(screen, &lv_font_montserrat_20, UI_COLOR_TEXT, LV_ALIGN_TOP_MID, 205,
                                   "Wind: --.- km/h");
    timeLabel     = Ui_CreateLabel(screen, &lv_font_montserrat_14, UI_COLOR_SUBTEXT, LV_ALIGN_TOP_MID, 245,
                                   "Updated: -");
    statusLabel   = Ui_CreateLabel(screen, &lv_font_montserrat_14, UI_COLOR_SUBTEXT, LV_ALIGN_BOTTOM_MID, -10,
                                   "Starting...");
}

/**
 * @brief   Show the location name under the title.
 * @param   name  Location name.
 */
void Ui_SetLocation(const char *name)
{
    Display_Lock();
    if (locationLabel != NULL)
    {
        lv_label_set_text(locationLabel, name);
    }
    Display_Unlock();
}

/**
 * @brief   Show a status line at the bottom of the screen.
 * @param   text  Status text.
 */
void Ui_SetStatus(const char *text)
{
    Display_Lock();
    if (statusLabel != NULL)
    {
        lv_label_set_text(statusLabel, text);
    }
    Display_Unlock();
}

/**
 * @brief   Show the current weather values.
 * @param   tempTenths  Temperature in tenths of a degree Celsius.
 * @param   humidity    Relative humidity in percent.
 * @param   windTenths  Wind speed in tenths of km/h.
 * @param   time        Local time of the reading.
 */
void Ui_SetWeather(int32_t tempTenths, int32_t humidity, int32_t windTenths, const char *time)
{
    const char *sign = (tempTenths < 0) ? "-" : "";

    Display_Lock();
    if (tempLabel != NULL)
    {
        lv_label_set_text_fmt(tempLabel, "%s%d.%d" UI_DEGREE_SIGN "C", sign,
                              (int)(abs(tempTenths) / 10), (int)(abs(tempTenths) % 10));
        lv_label_set_text_fmt(humidityLabel, "Humidity: %d%%", (int)humidity);
        lv_label_set_text_fmt(windLabel, "Wind: %d.%d km/h",
                              (int)(windTenths / 10), (int)(windTenths % 10));
        lv_label_set_text_fmt(timeLabel, "Updated: %s", time);
    }
    Display_Unlock();
}
