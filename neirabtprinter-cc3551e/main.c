/**
 * @file    main.c
 * @brief   Start-up: board, display, Wi-Fi and Bluetooth, then the scheduler.
 */

#include <FreeRTOS.h>
#include <task.h>

#include "board/board.h"
#include "bluetooth_module/bluetooth_config.h"
#include "display/display_config.h"
#include "wifi_module/wifi_config.h"

/**
 * @brief   Initialize the board, display, Wi-Fi and Bluetooth, then start the scheduler.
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

    vTaskStartScheduler();

    return 0;
}
