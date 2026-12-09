/**
 * @file    main.c
 * @brief   Start-up and the weather routine: fetch over HTTP, show on the TFT.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <FreeRTOS.h>
#include <task.h>

#include "board/board.h"
#include "bluetooth_module/bluetooth_config.h"
#include "display/display_config.h"
#include "display/ui_layout.h"
#include "wifi_module/wifi_config.h"
#include "wifi_module/http_client.h"

#define APP_LOCATION_NAME     "Jakarta"
#define APP_LATITUDE          "-6.2088"
#define APP_LONGITUDE         "106.8456"

#define APP_HOST              "api.open-meteo.com"
#define APP_PATH              "/v1/forecast?latitude=" APP_LATITUDE "&longitude=" APP_LONGITUDE \
                              "&current=temperature_2m,relative_humidity_2m,wind_speed_10m&timezone=auto"

#define APP_REFRESH_MS        (10U * 60U * 1000U)  /* Time between successful updates */
#define APP_RETRY_MS          (30U * 1000U)        /* Time before retrying after an error */
#define APP_IP_POLL_MS        (500U)               /* Poll period while waiting for an IP */
#define APP_RESPONSE_SIZE     (2048U)
#define APP_TASK_PRIORITY     (4U)
#define APP_TASK_STACK_SIZE   (4096U)              /* bytes */

static char response[APP_RESPONSE_SIZE];

/**
 * @brief   Read a JSON number after "key": and convert it to tenths.
 * @param   json    JSON text to search.
 * @param   key     Key name without quotes.
 * @param   tenths  Output value in tenths (e.g. 28.4 -> 284).
 * @return  true if the key was found, false otherwise.
 */
static bool App_ParseTenths(const char *json, const char *key, int32_t *tenths)
{
    char        pattern[40];
    const char *p;
    bool        negative = false;
    int32_t     whole = 0;
    int32_t     fraction = 0;

    snprintf(pattern, sizeof(pattern), "\"%s\":", key);
    p = strstr(json, pattern);
    if (p == NULL)
    {
        return false;
    }
    p += strlen(pattern);

    if (*p == '-')
    {
        negative = true;
        p++;
    }
    while ((*p >= '0') && (*p <= '9'))
    {
        whole = (whole * 10) + (*p - '0');
        p++;
    }
    if ((*p == '.') && (p[1] >= '0') && (p[1] <= '9'))
    {
        fraction = p[1] - '0';
    }

    *tenths = (whole * 10) + fraction;
    if (negative)
    {
        *tenths = -*tenths;
    }
    return true;
}

/**
 * @brief   Copy a JSON string value after "key": into a buffer.
 * @param   json     JSON text to search.
 * @param   key      Key name without quotes.
 * @param   out      Output buffer.
 * @param   outSize  Size of the output buffer.
 * @return  true if the key was found, false otherwise.
 */
static bool App_ParseString(const char *json, const char *key, char *out, size_t outSize)
{
    char        pattern[40];
    const char *start;
    const char *end;
    size_t      len;

    snprintf(pattern, sizeof(pattern), "\"%s\":\"", key);
    start = strstr(json, pattern);
    if (start == NULL)
    {
        return false;
    }
    start += strlen(pattern);
    end = strchr(start, '"');
    if (end == NULL)
    {
        return false;
    }

    len = (size_t)(end - start);
    if (len >= outSize)
    {
        len = outSize - 1U;
    }
    memcpy(out, start, len);
    out[len] = '\0';
    return true;
}

/**
 * @brief   Fetch the current weather and show it on the display.
 * @return  true on success, false on a network or parse error.
 */
static bool App_UpdateWeather(void)
{
    const char *current;
    int32_t     length;
    int32_t     temperature;
    int32_t     humidity;
    int32_t     wind;
    char        time[20];
    char        status[40];

    Ui_SetStatus("Fetching weather...");

    length = Http_Get(APP_HOST, APP_PATH, response, sizeof(response));
    if (length < 0)
    {
        snprintf(status, sizeof(status), "HTTP error %d", (int)length);
        Ui_SetStatus(status);
        return false;
    }

    /* Skip "current_units" and read the values inside "current" */
    current = strstr(response, "\"current\":{");
    if ((current == NULL) ||
        !App_ParseTenths(current, "temperature_2m", &temperature) ||
        !App_ParseTenths(current, "relative_humidity_2m", &humidity) ||
        !App_ParseTenths(current, "wind_speed_10m", &wind) ||
        !App_ParseString(current, "time", time, sizeof(time)))
    {
        Ui_SetStatus("Unexpected response");
        return false;
    }

    /* "2026-12-07T10:45" -> "2026-12-07 10:45" */
    if (time[10] == 'T')
    {
        time[10] = ' ';
    }

    Ui_SetWeather(temperature, humidity / 10, wind, time);
    Ui_SetStatus("Source: open-meteo.com");
    return true;
}

/**
 * @brief   Wait for an IP address, then keep the weather screen up to date.
 * @param   arg  Unused.
 */
static void App_Task(void *arg)
{
    (void)arg;

    Ui_SetLocation(APP_LOCATION_NAME);

    for (;;)
    {
        if (!Wifi_HasIp())
        {
            Ui_SetStatus("Connecting to Wi-Fi...");
            while (!Wifi_HasIp())
            {
                vTaskDelay(pdMS_TO_TICKS(APP_IP_POLL_MS));
            }
        }

        if (App_UpdateWeather())
        {
            vTaskDelay(pdMS_TO_TICKS(APP_REFRESH_MS));
        }
        else
        {
            vTaskDelay(pdMS_TO_TICKS(APP_RETRY_MS));
        }
    }
}

/**
 * @brief   Initialize the board, display and Wi-Fi, then start the scheduler.
 * @return  Never returns.
 */
int main(void)
{
    if (Board_Init() != 0)
    {
        while (1) {}
    }

    if ((Display_Init() != 0) || (Wifi_Init() != 0) || (Ble_Init() != 0))
    {
        while (1) {}
    }

    if (xTaskCreate(App_Task, "app", APP_TASK_STACK_SIZE / sizeof(StackType_t),
                    NULL, APP_TASK_PRIORITY, NULL) != pdPASS)
    {
        while (1) {}
    }

    vTaskStartScheduler();

    return 0;
}
