/*
 * SPDX-License-Identifier: MIT
 *
 * The EC11 driver does not suspend its GPIOs. A closed encoder contact can
 * therefore sink pull-up current even after the MCU enters System OFF.
 * Keep normal EC11 decoding, but release its pins during device suspension.
 */

#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/init.h>
#include <zephyr/pm/device.h>
#include <zephyr/sys/util.h>

#define ENCODER_NODE DT_NODELABEL(left_encoder)

#if DT_NODE_HAS_STATUS(ENCODER_NODE, okay)

BUILD_ASSERT(IS_ENABLED(CONFIG_EC11_TRIGGER_GLOBAL_THREAD),
             "Encoder power management requires EC11's global workqueue trigger");
BUILD_ASSERT(CONFIG_SENSOR_INIT_PRIORITY < 99,
             "Encoder power management must initialize after the EC11 driver");

static const struct device *const encoder = DEVICE_DT_GET(ENCODER_NODE);
static const struct gpio_dt_spec encoder_pins[] = {
    GPIO_DT_SPEC_GET(ENCODER_NODE, a_gpios),
    GPIO_DT_SPEC_GET(ENCODER_NODE, b_gpios),
};

static int encoder_restore(void) {
    int err;

    /* A failed suspend may have disabled only one interrupt. */
    for (size_t i = 0; i < ARRAY_SIZE(encoder_pins); i++) {
        err = gpio_pin_interrupt_configure_dt(&encoder_pins[i], GPIO_INT_DISABLE);
        if (err < 0) {
            return err;
        }
    }
    for (size_t i = 0; i < ARRAY_SIZE(encoder_pins); i++) {
        err = gpio_pin_configure_dt(&encoder_pins[i], GPIO_INPUT);
        if (err < 0) {
            return err;
        }
    }

    /*
     * Device suspension can be rolled back if another device refuses sleep.
     * Reseed EC11's previous AB state and discard the suspension-time delta
     * before rearming interrupts, avoiding a phantom turn on rollback.
     */
    err = sensor_sample_fetch(encoder);
    if (err < 0) {
        return err;
    }
    struct sensor_value discarded;
    err = sensor_channel_get(encoder, SENSOR_CHAN_ROTATION, &discarded);
    if (err < 0) {
        return err;
    }

    for (size_t i = 0; i < ARRAY_SIZE(encoder_pins); i++) {
        err = gpio_pin_interrupt_configure_dt(&encoder_pins[i], GPIO_INT_EDGE_BOTH);
        if (err < 0) {
            return err;
        }
    }

    return 0;
}

static int encoder_power_action(const struct device *dev, enum pm_device_action action) {
    ARG_UNUSED(dev);

    if (action == PM_DEVICE_ACTION_RESUME) {
        return encoder_restore();
    }
    if (action != PM_DEVICE_ACTION_SUSPEND) {
        return -ENOTSUP;
    }

    /* Stop both edge sources before disconnecting either input. */
    for (size_t i = 0; i < ARRAY_SIZE(encoder_pins); i++) {
        int err = gpio_pin_interrupt_configure_dt(&encoder_pins[i], GPIO_INT_DISABLE);
        if (err < 0) {
            int restore_err = encoder_restore();
            return restore_err < 0 ? restore_err : err;
        }
    }
    for (size_t i = 0; i < ARRAY_SIZE(encoder_pins); i++) {
        const struct gpio_dt_spec *pin = &encoder_pins[i];
        /* Do not use configure_dt: it would add GPIO_PULL_UP again. */
        int err = gpio_pin_configure(pin->port, pin->pin, GPIO_DISCONNECTED);
        if (err < 0) {
            int restore_err = encoder_restore();
            return restore_err < 0 ? restore_err : err;
        }
    }

    return 0;
}

static int encoder_power_init(const struct device *dev) {
    ARG_UNUSED(dev);
    return device_is_ready(encoder) ? 0 : -ENODEV;
}

/*
 * Initialize at the end of POST_KERNEL, after EC11/GPIO: suspend before them,
 * and restore after them. EC11 trigger work and ZMK's sleep work both run
 * on the system workqueue, so pin changes cannot race that trigger work.
 */
PM_DEVICE_DEFINE(drift_encoder_power, encoder_power_action);
DEVICE_DEFINE(drift_encoder_power, "drift_encoder_power", encoder_power_init,
              PM_DEVICE_GET(drift_encoder_power), NULL, NULL, POST_KERNEL, 99, NULL);

#endif /* DT_NODE_HAS_STATUS(ENCODER_NODE, okay) */
