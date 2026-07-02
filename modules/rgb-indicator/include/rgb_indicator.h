/*
 * Copyright (c) 2025 LooUQ Incorporated
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public API for the RGB indicator driver class.
 *
 * An RGB indicator is a small status light that can display a solid color or
 * run a timer-driven flash sequence (a fixed number of on/off pulses, or a
 * continuous flash until cancelled). Drivers of this class are bound to the
 * Zephyr device model; obtain a device with DEVICE_DT_GET() and drive it
 * through the inline wrappers below.
 */

#ifndef RGB_INDICATOR_H_
#define RGB_INDICATOR_H_

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/led_strip.h>   /* struct led_rgb */

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Convenience initializer for a struct led_rgb. */
#define RGB(_r, _g, _b) { .r = (_r), .g = (_g), .b = (_b) }

/**
 * @brief RGB indicator driver class API.
 *
 * Implemented by each driver; application code should use the inline wrappers
 * (rgbi_set_color(), rgbi_flash(), ...) rather than calling these directly.
 */
__subsystem struct rgbi_driver_api {
	int  (*set_color)(const struct device *dev, const struct led_rgb *color);
	int  (*off)(const struct device *dev);
	int  (*flash)(const struct device *dev, const struct led_rgb *color,
		      k_timeout_t on_duration, k_timeout_t off_duration, uint8_t count);
	int  (*cancel)(const struct device *dev);
	bool (*is_busy)(const struct device *dev);
};

/**
 * @brief Display a solid color on the indicator.
 *
 * @param dev   RGB indicator device.
 * @param color Color to display (channels 0 = off .. 255 = full intensity).
 * @return 0 on success, negative errno otherwise.
 */
static inline int rgbi_set_color(const struct device *dev, const struct led_rgb *color)
{
	const struct rgbi_driver_api *api = (const struct rgbi_driver_api *)dev->api;

	return api->set_color(dev, color);
}

/**
 * @brief Turn the indicator off (all channels to 0).
 *
 * Has no effect while a flash sequence is active.
 *
 * @param dev RGB indicator device.
 * @return 0 on success, negative errno otherwise.
 */
static inline int rgbi_off(const struct device *dev)
{
	const struct rgbi_driver_api *api = (const struct rgbi_driver_api *)dev->api;

	return api->off(dev);
}

/**
 * @brief Start a flash sequence on the indicator.
 *
 * @param dev          RGB indicator device.
 * @param color        Color displayed during the ON phase of each flash.
 * @param on_duration  Time the indicator is ON per flash.
 * @param off_duration Time the indicator is OFF per flash.
 * @param count        Number of ON pulses, or 0 for a continuous flash that
 *                     runs until rgbi_cancel() is called.
 * @return 0 on success, negative errno otherwise.
 */
static inline int rgbi_flash(const struct device *dev, const struct led_rgb *color,
			     k_timeout_t on_duration, k_timeout_t off_duration, uint8_t count)
{
	const struct rgbi_driver_api *api = (const struct rgbi_driver_api *)dev->api;

	return api->flash(dev, color, on_duration, off_duration, count);
}

/**
 * @brief Cancel an active flash sequence and turn the indicator off.
 *
 * Required to end a continuous flash; may also cut a counted flash short.
 *
 * @param dev RGB indicator device.
 * @return 0 on success, negative errno otherwise.
 */
static inline int rgbi_cancel(const struct device *dev)
{
	const struct rgbi_driver_api *api = (const struct rgbi_driver_api *)dev->api;

	return api->cancel(dev);
}

/**
 * @brief Report whether a flash sequence is currently underway.
 *
 * @param dev RGB indicator device.
 * @return true if flashing (counted or continuous), false if idle.
 */
static inline bool rgbi_is_busy(const struct device *dev)
{
	const struct rgbi_driver_api *api = (const struct rgbi_driver_api *)dev->api;

	return api->is_busy(dev);
}

#ifdef __cplusplus
}
#endif

#endif /* RGB_INDICATOR_H_ */
