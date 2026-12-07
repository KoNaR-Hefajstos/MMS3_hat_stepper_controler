/* SPDX-License-Identifier: MIT */
/*
 * MMS3 TMC5130A stepper HAT example.
 *
 * - checks the TMC5130 answers on SPI (IOIN version = 0x11)
 * - configures current, chopper and the internal ramp generator
 * - moves the motor 1 turn forward / 1 turn back forever, logging the position
 * - blinks baseboard led0 as a heartbeat
 *
 * The motor only moves with motor power on VS (jumper J8: buck or XT60).
 */
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "tmc5130.h"

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

/* ---- settings ------------------------------------------------------------ */

/* Motor current, 0..31. With 0.15R sense resistors and VSENSE=1 (see CHOPCONF):
 * I_rms ~= (CS + 1) / 32 * 0.18 V / 0.17 R / sqrt(2)  ->  16 = ~0.4 A, 31 = ~0.75 A.
 * For up to ~1.35 A rms clear CHOPCONF_VSENSE. */
#define IRUN  16
#define IHOLD 8

/* 1 = current scaled by the RV1 trimmer (AIN_IREF), 0 = internal reference only.
 * Start with 0: with RV1 turned to 0 V the motor gets no current at all. */
#define USE_RV1_CURRENT_SCALE 0

#define STEPS_PER_REV  200            /* 1.8 deg motor */
#define MICROSTEPS     256            /* CHOPCONF MRES = 0 */
#define MOVE_USTEPS    (STEPS_PER_REV * MICROSTEPS) /* one turn */

/* Top speed. Internal clock ~13 MHz: v[usteps/s] = VMAX * (fCLK / 2 / 2^23) ~= VMAX * 0.77
 * 100000 -> ~77k usteps/s -> ~1.5 rev/s */
#define VMAX 100000

/* ---- hardware ------------------------------------------------------------ */

static const struct spi_dt_spec tmc =
    SPI_DT_SPEC_GET(DT_NODELABEL(tmc5130), SPI_OP_MODE_CONTROLLER | SPI_TRANSFER_MSB |
                                               SPI_WORD_SET(8) | SPI_MODE_CPOL | SPI_MODE_CPHA);
static const struct gpio_dt_spec led0 = GPIO_DT_SPEC_GET(DT_NODELABEL(led0), gpios);

#define GCONF_I_SCALE_ANALOG BIT(0)
#define GCONF_EN_PWM_MODE    BIT(2) /* stealthChop (quiet) below TPWMTHRS */
#define CHOPCONF_VSENSE      BIT(17)

static int tmc_setup(void)
{
    uint32_t ioin, gstat;
    int ret;

    ret = tmc5130_read(&tmc, TMC5130_IOIN, &ioin);
    if (ret < 0) {
        LOG_ERR("SPI error %d", ret);
        return ret;
    }
    LOG_INF("IOIN = 0x%08x, version 0x%02x", ioin, ioin >> 24);
    if ((ioin >> 24) != TMC5130_VERSION) {
        LOG_ERR("TMC5130 not found (expected version 0x%02x). Wrong slot? "
                "No motor power (VS)? The chip's logic runs from VS.",
                TMC5130_VERSION);
        return -ENODEV;
    }

    tmc5130_read(&tmc, TMC5130_GSTAT, &gstat); /* reading clears it */
    LOG_INF("GSTAT = 0x%x (bit0 reset, bit1 drv_err, bit2 uv_cp)", gstat);

    /* Register values from the datasheet "getting started" example */
    const struct {
        uint8_t reg;
        uint32_t val;
    } init[] = {
        {TMC5130_GCONF, GCONF_EN_PWM_MODE |
                            (USE_RV1_CURRENT_SCALE ? GCONF_I_SCALE_ANALOG : 0)},
        /* TOFF=3, HSTRT=4, HEND=1, TBL=2, spreadCycle, MRES=0 (256 usteps) */
        {TMC5130_CHOPCONF, 0x000100C3 | CHOPCONF_VSENSE},
        {TMC5130_IHOLD_IRUN, (6 << 16) | (IRUN << 8) | IHOLD}, /* IHOLDDELAY=6 */
        {TMC5130_TPOWERDOWN, 10},     /* ~160 ms standstill -> hold current */
        {TMC5130_TPWMTHRS, 500},      /* stealthChop below this speed, spreadCycle above */
        {TMC5130_PWMCONF, 0x000401C8}, /* stealthChop autoscale, datasheet default */
        /* Ramp generator */
        {TMC5130_VSTART, 0},
        {TMC5130_A1, 1000},   /* accel up to V1 */
        {TMC5130_V1, 50000},
        {TMC5130_AMAX, 500},  /* accel from V1 to VMAX */
        {TMC5130_VMAX, VMAX},
        {TMC5130_DMAX, 700},  /* decel from VMAX to V1 */
        {TMC5130_D1, 1400},   /* decel below V1 */
        {TMC5130_VSTOP, 10},
        {TMC5130_RAMPMODE, 0}, /* positioning mode */
        {TMC5130_XACTUAL, 0},
        {TMC5130_XTARGET, 0},
    };

    for (size_t i = 0; i < ARRAY_SIZE(init); i++) {
        ret = tmc5130_write(&tmc, init[i].reg, init[i].val);
        if (ret < 0) {
            LOG_ERR("write 0x%02x failed: %d", init[i].reg, ret);
            return ret;
        }
    }

    /* Read one back to make sure writes land */
    uint32_t chop;
    tmc5130_read(&tmc, TMC5130_CHOPCONF, &chop);
    LOG_INF("CHOPCONF readback 0x%08x", chop);
    return 0;
}

static void move_to(int32_t target)
{
    uint32_t stat, xactual, drv;

    tmc5130_write(&tmc, TMC5130_XTARGET, (uint32_t)target);
    LOG_INF("-> moving to %d", target);

    do {
        k_msleep(100);
        gpio_pin_toggle_dt(&led0);
        tmc5130_read(&tmc, TMC5130_XACTUAL, &xactual);
        tmc5130_read(&tmc, TMC5130_RAMP_STAT, &stat);
        LOG_INF("   XACTUAL = %d", (int32_t)xactual);
    } while (!(stat & TMC5130_RAMP_STAT_POS_REACHED));

    tmc5130_read(&tmc, TMC5130_DRV_STATUS, &drv);
    LOG_INF("   reached, DRV_STATUS = 0x%08x (bit25 ot, bit26 otpw, bit27-28 short, bit29-30 open load)",
            drv);
}

int main(void)
{
    if (!spi_is_ready_dt(&tmc)) {
        LOG_ERR("SPI bridge %s not ready", tmc.bus->name);
        return 0;
    }
    if (!gpio_is_ready_dt(&led0)) {
        LOG_ERR("LED not ready");
        return 0;
    }
    gpio_pin_configure_dt(&led0, GPIO_OUTPUT_INACTIVE);

    /* Retry, so the motor supply can be switched on after the board */
    while (tmc_setup() < 0) {
        gpio_pin_toggle_dt(&led0);
        k_msleep(1000);
    }

    while (1) {
        move_to(MOVE_USTEPS);
        k_msleep(500);
        move_to(0);
        k_msleep(500);
    }
    return 0;
}
