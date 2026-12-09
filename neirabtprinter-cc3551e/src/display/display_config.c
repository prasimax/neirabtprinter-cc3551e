/**
 * @file    display_config.c
 * @brief   ILI9341 TFT driver over SPI0 and LVGL display setup.
 */

#include <string.h>

#include <FreeRTOS.h>
#include <task.h>
#include <semphr.h>

#include <ti/drivers/GPIO.h>

#include "ti_drivers_config.h"
#include "lvgl/lvgl.h"

#include "board/spi_config.h"
#include "display_config.h"
#include "ui_layout.h"

/* ILI9341 commands */
#define ILI9341_SWRESET   0x01U
#define ILI9341_SLPOUT    0x11U
#define ILI9341_DISPON    0x29U
#define ILI9341_CASET     0x2AU
#define ILI9341_PASET     0x2BU
#define ILI9341_RAMWR     0x2CU
#define ILI9341_INIT_END  0xFFU

#define DISPLAY_CMD_MAX_PARAMS  15U

/* Panel init command: opcode, parameter count, parameters, delay after it */
typedef struct
{
    uint8_t  cmd;
    uint8_t  len;
    uint8_t  data[DISPLAY_CMD_MAX_PARAMS];
    uint16_t delayMs;
} Display_InitCmd_t;

static const Display_InitCmd_t initSequence[] =
{
    { ILI9341_SWRESET, 0,  { 0 },                                    150 },
    { 0xCF, 3,  { 0x00, 0xC1, 0x30 },                                  0 },
    { 0xED, 4,  { 0x64, 0x03, 0x12, 0x81 },                            0 },
    { 0xE8, 3,  { 0x85, 0x00, 0x78 },                                  0 },
    { 0xCB, 5,  { 0x39, 0x2C, 0x00, 0x34, 0x02 },                      0 },
    { 0xF7, 1,  { 0x20 },                                              0 },
    { 0xEA, 2,  { 0x00, 0x00 },                                        0 },
    { 0xC0, 1,  { 0x23 },                                              0 },  /* Power control 1 */
    { 0xC1, 1,  { 0x10 },                                              0 },  /* Power control 2 */
    { 0xC5, 2,  { 0x3E, 0x28 },                                        0 },  /* VCOM control 1 */
    { 0xC7, 1,  { 0x86 },                                              0 },  /* VCOM control 2 */
    { 0x36, 1,  { 0x48 },                                              0 },  /* Memory access: portrait, BGR */
    { 0x3A, 1,  { 0x55 },                                              0 },  /* Pixel format: 16 bits */
    { 0xB1, 2,  { 0x00, 0x18 },                                        0 },  /* Frame rate */
    { 0xB6, 3,  { 0x08, 0x82, 0x27 },                                  0 },  /* Display function control */
    { 0xF2, 1,  { 0x00 },                                              0 },  /* 3-gamma off */
    { 0x26, 1,  { 0x01 },                                              0 },  /* Gamma curve */
    { 0xE0, 15, { 0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1,
                  0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00 },          0 },  /* Positive gamma */
    { 0xE1, 15, { 0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1,
                  0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F },          0 },  /* Negative gamma */
    { ILI9341_SLPOUT, 0, { 0 },                                      120 },
    { ILI9341_DISPON, 0, { 0 },                                       20 },
    { ILI9341_INIT_END, 0, { 0 },                                      0 },
};

/* SPI DMA cannot read external flash: send through internal RAM buffers */
static uint8_t cmdBuf[DISPLAY_CMD_MAX_PARAMS] __attribute__((section(".internalRAM.bss"), aligned(4)));
static uint8_t drawBuf1[DISPLAY_HOR_RES * DISPLAY_BUF_LINES * 2U] __attribute__((section(".internalRAM.bss"), aligned(4)));
static uint8_t drawBuf2[DISPLAY_HOR_RES * DISPLAY_BUF_LINES * 2U] __attribute__((section(".internalRAM.bss"), aligned(4)));

static SemaphoreHandle_t lvglMutex = NULL;

/**
 * @brief   Send a command byte to the panel.
 * @param   cmd  ILI9341 command.
 */
static void Display_WriteCommand(uint8_t cmd)
{
    GPIO_write(CONFIG_GPIO_TFT_DC, 0);
    cmdBuf[0] = cmd;
    Spi_Transfer(cmdBuf, NULL, 1);
}

/**
 * @brief   Send parameter or pixel bytes to the panel.
 * @param   data  Bytes to send; must be in internal RAM.
 * @param   len   Number of bytes.
 */
static void Display_WriteData(const uint8_t *data, size_t len)
{
    GPIO_write(CONFIG_GPIO_TFT_DC, 1);
    Spi_Transfer(data, NULL, len);
}

/**
 * @brief   Send a command followed by its parameters.
 * @param   cmd   ILI9341 command.
 * @param   data  Parameters (any memory, copied to internal RAM).
 * @param   len   Number of parameter bytes, at most DISPLAY_CMD_MAX_PARAMS.
 */
static void Display_WriteCommandData(uint8_t cmd, const uint8_t *data, size_t len)
{
    Display_WriteCommand(cmd);
    if (len > 0U)
    {
        memcpy(cmdBuf, data, len);
        Display_WriteData(cmdBuf, len);
    }
}

/**
 * @brief   Hardware-reset the panel and run the init sequence.
 */
static void Display_PanelInit(void)
{
    const Display_InitCmd_t *entry;

    GPIO_write(CONFIG_GPIO_TFT_RESET, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    GPIO_write(CONFIG_GPIO_TFT_RESET, 1);
    vTaskDelay(pdMS_TO_TICKS(150));

    for (entry = initSequence; entry->cmd != ILI9341_INIT_END; entry++)
    {
        Display_WriteCommandData(entry->cmd, entry->data, entry->len);
        if (entry->delayMs > 0U)
        {
            vTaskDelay(pdMS_TO_TICKS(entry->delayMs));
        }
    }

    GPIO_write(CONFIG_GPIO_TFT_LED, 1);
}

/**
 * @brief   Set the panel area that the next pixel data fills.
 * @param   area  Area in display coordinates.
 */
static void Display_SetWindow(const lv_area_t *area)
{
    uint8_t col[4];
    uint8_t row[4];

    col[0] = (uint8_t)(area->x1 >> 8);
    col[1] = (uint8_t)(area->x1);
    col[2] = (uint8_t)(area->x2 >> 8);
    col[3] = (uint8_t)(area->x2);

    row[0] = (uint8_t)(area->y1 >> 8);
    row[1] = (uint8_t)(area->y1);
    row[2] = (uint8_t)(area->y2 >> 8);
    row[3] = (uint8_t)(area->y2);

    Display_WriteCommandData(ILI9341_CASET, col, sizeof(col));
    Display_WriteCommandData(ILI9341_PASET, row, sizeof(row));
    Display_WriteCommand(ILI9341_RAMWR);
}

/**
 * @brief   LVGL flush callback: send a rendered area to the panel.
 * @param   disp    LVGL display.
 * @param   area    Area that was rendered.
 * @param   pxMap   RGB565 pixels of the area.
 */
static void Display_Flush(lv_display_t *disp, const lv_area_t *area, uint8_t *pxMap)
{
    uint32_t pixelCount = (uint32_t)lv_area_get_width(area) * (uint32_t)lv_area_get_height(area);

    /* ILI9341 expects the high byte of each pixel first */
    lv_draw_rgb565_swap(pxMap, pixelCount);

    Display_SetWindow(area);
    Display_WriteData(pxMap, pixelCount * 2U);

    lv_display_flush_ready(disp);
}

/**
 * @brief   LVGL tick source.
 * @return  Milliseconds since the scheduler started.
 */
static uint32_t Display_GetTickMs(void)
{
    return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
}

/**
 * @brief   Initialize the panel and LVGL, build the UI, then run LVGL.
 * @param   arg  Unused.
 */
static void Display_Task(void *arg)
{
    lv_display_t *display;

    (void)arg;

    Display_PanelInit();

    lv_init();
    lv_tick_set_cb(Display_GetTickMs);

    display = lv_display_create(DISPLAY_HOR_RES, DISPLAY_VER_RES);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(display, Display_Flush);
    lv_display_set_buffers(display, drawBuf1, drawBuf2, sizeof(drawBuf1),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);

    Display_Lock();
    Ui_Create();
    Display_Unlock();

    for (;;)
    {
        Display_Lock();
        lv_timer_handler();
        Display_Unlock();
        vTaskDelay(pdMS_TO_TICKS(DISPLAY_REFRESH_MS));
    }
}

/**
 * @brief   Create the LVGL lock and the display task.
 * @return  0 on success, -1 if the lock or task could not be created.
 */
int32_t Display_Init(void)
{
    BaseType_t ret;

    lvglMutex = xSemaphoreCreateMutex();
    if (lvglMutex == NULL)
    {
        return -1;
    }

    ret = xTaskCreate(Display_Task, "display",
                      DISPLAY_TASK_STACK_SIZE / sizeof(StackType_t),
                      NULL, DISPLAY_TASK_PRIORITY, NULL);

    return (ret == pdPASS) ? 0 : -1;
}

/**
 * @brief   Take the LVGL lock.
 */
void Display_Lock(void)
{
    xSemaphoreTake(lvglMutex, portMAX_DELAY);
}

/**
 * @brief   Release the LVGL lock.
 */
void Display_Unlock(void)
{
    xSemaphoreGive(lvglMutex);
}
