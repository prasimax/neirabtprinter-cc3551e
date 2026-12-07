// SPI configuration (SPI0: SCK GPIO17, MISO GPIO18, MOSI GPIO19, CS GPIO16)

#ifndef SPI_CONFIG_H_
#define SPI_CONFIG_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define SPI_CFG_BIT_RATE    (12000000U) // SPI clock in Hz (12 MHz is the controller maximum)
#define SPI_CFG_DATA_SIZE   (8U)        // Frame size in bits

int32_t Spi_Init(void);                                                // Open SPI0 in controller mode
bool    Spi_Transfer(const uint8_t *txBuf, uint8_t *rxBuf, size_t len);  // Blocking full-duplex transfer

#endif // SPI_CONFIG_H_
