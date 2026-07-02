/*
 * Copyright (c) 2025 LooUQ Incorporated
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Driver for the Texas Instruments LP5817 3-channel I2C RGB LED controller,
 * implemented as an RGB indicator driver class device.
 */

#define DT_DRV_COMPAT ti_lp5817

#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include <rgb_indicator.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(lp5817, CONFIG_RGB_INDICATOR_LOG_LEVEL);

/* LP5817 register map */
#define LP5817_REG_CHIPENABLE   0x00
#define LP5817_REG_MAXCURRENT   0x01
#define LP5817_REG_OUTENABLE    0x02
#define LP5817_REG_UPDATE       0x0f
#define LP5817_REG_DOTCURRENT_0 0x14
#define LP5817_REG_INTENSITY_0  0x18

/* LP5817 command / register values */
#define LP5817_CMD_CHIPENABLE   0x01
#define LP5817_CMD_OUTENABLE    0x07
#define LP5817_CMD_UPDATE       0x55

struct lp5817_config {
	struct i2c_dt_spec i2c;
	uint8_t max_current;
	uint8_t dot_current[3];
	uint8_t color_map[3];   /* output index driven by [red, green, blue] */
};

struct lp5817_data {
	const struct device *dev;
	struct led_rgb pixels;          /* color shown during flash ON phase */
	uint8_t flashesAsked;
	uint8_t flashesPerformed;
	uint8_t flashState;
	k_timeout_t onDuration;
	k_timeout_t offDuration;
	struct k_timer flashTimer;
	struct k_work flashWork;
};

/* -------------------------------------------------------------------------
 * Low-level LP5817 access
 * ------------------------------------------------------------------------- */

static int lp5817_write_reg(const struct device *dev, uint8_t reg, uint8_t val)
{
	const struct lp5817_config *cfg = dev->config;
	uint8_t cmd[2] = { reg, val };

	return i2c_write_dt(&cfg->i2c, cmd, sizeof(cmd));
}

static int lp5817_write_color(const struct device *dev, uint8_t red, uint8_t green, uint8_t blue)
{
	const struct lp5817_config *cfg = dev->config;
	const uint8_t values[3] = { red, green, blue };
	int ret = 0;

	/* route each logical color to its wired output via color_map */
	for (size_t color = 0; color < 3; color++) {
		ret = lp5817_write_reg(dev, LP5817_REG_INTENSITY_0 + cfg->color_map[color],
				       values[color]);
		if (ret != 0) {
			LOG_ERR("Could not update indicator (color %u, err %d)", (unsigned)color,
				ret);
			return ret;
		}
	}

	return 0;
}

static inline bool lp5817_is_flashing(const struct lp5817_data *data)
{
	return data->onDuration.ticks > 0;
}

/* -------------------------------------------------------------------------
 * Flash sequence (timer + workqueue)
 * ------------------------------------------------------------------------- */

/* ISR context: hand off to the system workqueue for the I2C work */
static void lp5817_flash_timer_expiry(struct k_timer *timer)
{
	struct lp5817_data *data = CONTAINER_OF(timer, struct lp5817_data, flashTimer);

	k_work_submit(&data->flashWork);
}

/* workqueue context: advance the flash state machine (ON <-> OFF) */
static void lp5817_flash_work(struct k_work *work)
{
	struct lp5817_data *data = CONTAINER_OF(work, struct lp5817_data, flashWork);
	const struct device *dev = data->dev;

	if (data->onDuration.ticks == 0) {
		return;                                 /* sequence cancelled */
	}

	if (data->flashState) {                         /* currently ON -> go OFF */
		lp5817_write_color(dev, 0, 0, 0);
		data->flashState = 0;
		data->flashesPerformed++;

		if (data->flashesPerformed < data->flashesAsked ||
		    data->flashesAsked == 0) {          /* more pulses, or continuous */
			k_timer_start(&data->flashTimer, data->offDuration, K_NO_WAIT);
		} else {                                /* sequence complete, go idle */
			data->flashesAsked = 0;
			data->flashesPerformed = 0;
			data->onDuration = K_NO_WAIT;   /* onDuration == 0 signals idle */
		}
	} else {                                        /* currently OFF -> go ON */
		data->flashState = 1;
		if (data->flashesPerformed < data->flashesAsked || data->flashesAsked == 0) {
			lp5817_write_color(dev, data->pixels.r, data->pixels.g, data->pixels.b);
			k_timer_start(&data->flashTimer, data->onDuration, K_NO_WAIT);
		}
	}
}

/* -------------------------------------------------------------------------
 * Driver class API
 * ------------------------------------------------------------------------- */

static int lp5817_api_set_color(const struct device *dev, const struct led_rgb *color)
{
	return lp5817_write_color(dev, color->r, color->g, color->b);
}

static int lp5817_api_off(const struct device *dev)
{
	struct lp5817_data *data = dev->data;

	if (lp5817_is_flashing(data)) {
		return 0;                               /* leave flash sequence undisturbed */
	}

	return lp5817_write_color(dev, 0, 0, 0);
}

static int lp5817_api_flash(const struct device *dev, const struct led_rgb *color,
			    k_timeout_t on_duration, k_timeout_t off_duration, uint8_t count)
{
	struct lp5817_data *data = dev->data;
	int ret;

	data->onDuration = on_duration;
	data->offDuration = off_duration;
	data->flashesAsked = count;                     /* number of ON pulses, or 0 = continuous */
	data->flashesPerformed = 0;
	data->pixels = *color;

	ret = lp5817_write_color(dev, color->r, color->g, color->b);   /* start ON phase */
	data->flashState = 1;
	k_timer_start(&data->flashTimer, on_duration, K_NO_WAIT);

	return ret;
}

static int lp5817_api_cancel(const struct device *dev)
{
	struct lp5817_data *data = dev->data;

	k_timer_stop(&data->flashTimer);
	data->onDuration = K_NO_WAIT;                   /* mark idle before turning off */
	data->flashState = 0;

	return lp5817_write_color(dev, 0, 0, 0);
}

static bool lp5817_api_is_busy(const struct device *dev)
{
	struct lp5817_data *data = dev->data;

	return lp5817_is_flashing(data);
}

static const struct rgbi_driver_api lp5817_api = {
	.set_color = lp5817_api_set_color,
	.off = lp5817_api_off,
	.flash = lp5817_api_flash,
	.cancel = lp5817_api_cancel,
	.is_busy = lp5817_api_is_busy,
};

/* -------------------------------------------------------------------------
 * Initialization
 * ------------------------------------------------------------------------- */

static int lp5817_init(const struct device *dev)
{
	const struct lp5817_config *cfg = dev->config;
	struct lp5817_data *data = dev->data;
	int ret;

	if (!i2c_is_ready_dt(&cfg->i2c)) {
		LOG_ERR("I2C bus %s not ready", cfg->i2c.bus->name);
		return -ENODEV;
	}

	data->dev = dev;
	k_timer_init(&data->flashTimer, lp5817_flash_timer_expiry, NULL);
	k_work_init(&data->flashWork, lp5817_flash_work);

	ret = lp5817_write_reg(dev, LP5817_REG_CHIPENABLE, LP5817_CMD_CHIPENABLE);
	if (ret != 0) {
		LOG_ERR("Failed to enable LP5817@0x%02x (err %d)", cfg->i2c.addr, ret);
		return ret;
	}

	ret = lp5817_write_reg(dev, LP5817_REG_MAXCURRENT, cfg->max_current);
	if (ret != 0) {
		LOG_ERR("Failed to set LP5817 max current (err %d)", ret);
		return ret;
	}

	for (size_t i = 0; i < 3; i++) {
		ret = lp5817_write_reg(dev, LP5817_REG_DOTCURRENT_0 + i, cfg->dot_current[i]);
		if (ret != 0) {
			LOG_ERR("Failed to set LP5817 dot current %u (err %d)", (unsigned)i, ret);
			return ret;
		}
	}

	ret = lp5817_write_reg(dev, LP5817_REG_OUTENABLE, LP5817_CMD_OUTENABLE);
	if (ret != 0) {
		LOG_ERR("Failed to enable LP5817 outputs (err %d)", ret);
		return ret;
	}

	lp5817_write_color(dev, 0, 0, 0);               /* start dark */

	ret = lp5817_write_reg(dev, LP5817_REG_UPDATE, LP5817_CMD_UPDATE);
	if (ret != 0) {
		LOG_ERR("Failed to apply LP5817 settings (err %d)", ret);
		return ret;
	}

	return 0;
}

#define LP5817_DEFINE(inst)                                                              \
	BUILD_ASSERT(DT_INST_PROP_LEN(inst, dot_current) == 3,                            \
		     "dot-current must have exactly 3 entries");                         \
	BUILD_ASSERT(DT_INST_PROP_LEN(inst, color_mapping) == 3,                          \
		     "color-mapping must have exactly 3 entries");                       \
	static struct lp5817_data lp5817_data_##inst;                                    \
	static const struct lp5817_config lp5817_config_##inst = {                        \
		.i2c = I2C_DT_SPEC_INST_GET(inst),                                       \
		.max_current = DT_INST_PROP(inst, max_current),                          \
		.dot_current = DT_INST_PROP(inst, dot_current),                          \
		.color_map = DT_INST_PROP(inst, color_mapping),                          \
	};                                                                               \
	DEVICE_DT_INST_DEFINE(inst, lp5817_init, NULL,                                    \
			      &lp5817_data_##inst, &lp5817_config_##inst,                \
			      POST_KERNEL, CONFIG_RGB_INDICATOR_INIT_PRIORITY,           \
			      &lp5817_api);

DT_INST_FOREACH_STATUS_OKAY(LP5817_DEFINE)
