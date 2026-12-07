/**
 * main.c
 */
#include <FreeRTOS.h>
#include <task.h>

#include "board/board.h"
#include "wifi_module/wifi_config.h"

int main(void)
{
	if (Board_Init() != 0)
	{
		/* Board peripherals could not be initialized */
		while (1) {}
	}

	if (Wifi_Init() != 0)
	{
		/* Wi-Fi task could not be created */
		while (1) {}
	}

	/* Start the FreeRTOS scheduler; does not return */
	vTaskStartScheduler();

	return 0;
}
