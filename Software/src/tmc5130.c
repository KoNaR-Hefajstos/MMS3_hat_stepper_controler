/* SPDX-License-Identifier: MIT */
#include "tmc5130.h"

/*
 * Every TMC5130 SPI access is one 40-bit datagram: 1 address byte (bit 7 = write)
 * + 32 data bits, MSB first, SPI mode 3. The reply to a datagram carries the
 * status byte + the data of the register addressed in the PREVIOUS datagram,
 * so a read needs two datagrams.
 */
static int tmc5130_xfer(const struct spi_dt_spec *spi, uint8_t addr, uint32_t tx_data,
                        uint32_t *rx_data)
{
    uint8_t tx[5] = {addr, tx_data >> 24, tx_data >> 16, tx_data >> 8, tx_data};
    uint8_t rx[5] = {0};
    const struct spi_buf tx_buf = {.buf = tx, .len = sizeof(tx)};
    const struct spi_buf rx_buf = {.buf = rx, .len = sizeof(rx)};
    const struct spi_buf_set tx_set = {.buffers = &tx_buf, .count = 1};
    const struct spi_buf_set rx_set = {.buffers = &rx_buf, .count = 1};

    int ret = spi_transceive_dt(spi, &tx_set, &rx_set);
    if (ret == 0 && rx_data != NULL) {
        *rx_data = ((uint32_t)rx[1] << 24) | ((uint32_t)rx[2] << 16) |
                   ((uint32_t)rx[3] << 8) | rx[4];
    }
    return ret;
}

int tmc5130_write(const struct spi_dt_spec *spi, uint8_t reg, uint32_t value)
{
    return tmc5130_xfer(spi, reg | 0x80, value, NULL);
}

int tmc5130_read(const struct spi_dt_spec *spi, uint8_t reg, uint32_t *value)
{
    int ret = tmc5130_xfer(spi, reg & 0x7F, 0, NULL); /* request */
    if (ret < 0) {
        return ret;
    }
    return tmc5130_xfer(spi, reg & 0x7F, 0, value); /* collect */
}
