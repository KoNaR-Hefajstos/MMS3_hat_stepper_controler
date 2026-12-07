/* SPDX-License-Identifier: MIT */
/* Minimal TMC5130A register access over SPI (datasheet rev 1.17). */
#pragma once

#include <stdint.h>
#include <zephyr/drivers/spi.h>

/* Registers used by this example */
#define TMC5130_GCONF      0x00
#define TMC5130_GSTAT      0x01
#define TMC5130_IOIN       0x04
#define TMC5130_IHOLD_IRUN 0x10
#define TMC5130_TPOWERDOWN 0x11
#define TMC5130_TPWMTHRS   0x13
#define TMC5130_RAMPMODE   0x20
#define TMC5130_XACTUAL    0x21
#define TMC5130_VACTUAL    0x22
#define TMC5130_VSTART     0x23
#define TMC5130_A1         0x24
#define TMC5130_V1         0x25
#define TMC5130_AMAX       0x26
#define TMC5130_VMAX       0x27
#define TMC5130_DMAX       0x28
#define TMC5130_D1         0x2A
#define TMC5130_VSTOP      0x2B
#define TMC5130_XTARGET    0x2D
#define TMC5130_RAMP_STAT  0x35
#define TMC5130_CHOPCONF   0x6C
#define TMC5130_DRV_STATUS 0x6F
#define TMC5130_PWMCONF    0x70

#define TMC5130_VERSION            0x11 /* IOIN[31:24] */
#define TMC5130_RAMP_STAT_POS_REACHED BIT(9)

/* SPI status byte (first byte of every reply) */
#define TMC5130_SPI_STATUS_RESET      BIT(0)
#define TMC5130_SPI_STATUS_DRV_ERROR  BIT(1)
#define TMC5130_SPI_STATUS_POS_REACHED BIT(5)

int tmc5130_write(const struct spi_dt_spec *spi, uint8_t reg, uint32_t value);
int tmc5130_read(const struct spi_dt_spec *spi, uint8_t reg, uint32_t *value);
