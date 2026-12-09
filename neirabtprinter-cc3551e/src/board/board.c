/**
 * @file    board.c
 * @brief   Board-level initialization.
 */

#include <ti/drivers/Board.h>
#include <ti/drivers/GPIO.h>

#include "board.h"
#include "spi_config.h"

/**
 * @brief   Initialize the chip and board peripherals.
 * @return  0 on success, a negative value if a peripheral failed to initialize.
 */
int32_t Board_Init(void)
{
    Board_init();
    GPIO_init();

    if (Spi_Init() != 0)
    {
        return -1;
    }

    return 0;
}
