/**
 * @file    spi_config.c
 * @brief   SPI0 configuration and transfer.
 */

#include <ti/drivers/SPI.h>

#include "ti_drivers_config.h"
#include "spi_config.h"

static SPI_Handle spiHandle = NULL;

/**
 * @brief   Initialize the SPI driver and open SPI0 in controller mode.
 * @return  0 on success, -1 if SPI0 could not be opened.
 */
int32_t Spi_Init(void)
{
    SPI_Params params;

    SPI_init();

    SPI_Params_init(&params);
    params.mode        = SPI_CONTROLLER;
    params.bitRate     = SPI_CFG_BIT_RATE;
    params.dataSize    = SPI_CFG_DATA_SIZE;
    params.frameFormat = SPI_POL0_PHA0;

    spiHandle = SPI_open(CONFIG_SPI_0, &params);

    return (spiHandle != NULL) ? 0 : -1;
}

/**
 * @brief   Send and receive len bytes on SPI0, blocking until done.
 * @param   txBuf  Data to send, or NULL to send the default value.
 * @param   rxBuf  Buffer for received data, or NULL to discard it.
 * @param   len    Number of bytes to transfer.
 * @return  true on success, false on failure.
 */
bool Spi_Transfer(const uint8_t *txBuf, uint8_t *rxBuf, size_t len)
{
    SPI_Transaction transaction;

    if (spiHandle == NULL)
    {
        return false;
    }

    transaction.count = len;
    transaction.txBuf = (void *)txBuf;
    transaction.rxBuf = rxBuf;

    return SPI_transfer(spiHandle, &transaction);
}
