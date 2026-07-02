=============
RGB Indicator
=============

A Zephyr out-of-tree driver module for the Texas Instruments **LP5817**
3-channel I2C RGB LED controller, used as a status indicator.

Introduction
============

The LP5817 is fitted on the **LooUQ UXplor** development board and on several
LooUQ expansion boards, where it drives a single RGB status LED.

An *RGB indicator* is a small status light that can show a solid color or run a
timer-driven flash sequence. This module implements it as a proper Zephyr
**driver class**: the LP5817 is described in devicetree, bound to the device
model, and driven through a small class API reached via ``struct device``.

Compared to a hand-instantiated helper library, this means:

* The controller is declared in devicetree (``compatible = "ti,lp5817"``) and
  instantiated automatically at boot with ``DEVICE_DT_INST_DEFINE``.
* Hardware settings (chip current, per-channel dot current, and the
  logical-color-to-output wiring) are **devicetree properties**, so each board
  configures its own hardware in the overlay rather than editing driver code.
* Applications obtain the device with ``DEVICE_DT_GET`` and call the class API;
  no application-owned state struct is threaded through every call.

Features
========

* Solid color output (per-channel 0..255 intensity).
* Flash sequences with a fixed pulse count, or continuous flashing until
  cancelled. Timing is driven by ``k_timer`` and serviced on the system
  workqueue, so calls are non-blocking.
* Per-board channel remapping to compensate for how the R/G/B lines are wired
  to the LP5817 outputs.

Module layout
=============

.. code-block:: none

   modules/rgb-indicator/
   |-- CMakeLists.txt
   |-- Kconfig
   |-- zephyr/module.yml
   |-- include/
   |   `-- rgb_indicator.h                 public driver-class API
   |-- drivers/
   |   `-- rgb_indicator/
   |       `-- lp5817.c                     LP5817 driver
   `-- dts/
       `-- bindings/
           `-- rgb-indicator/
               `-- ti,lp5817.yaml           devicetree binding

Enabling the module
===================

Add the module to your application build (path may differ on your system) and
enable the driver in ``prj.conf``:

.. code-block:: cmake

   # CMakeLists.txt, before find_package(Zephyr ...)
   list(APPEND EXTRA_ZEPHYR_MODULES "C:/NCS/loouq/modules/rgb-indicator")

.. code-block:: kconfig

   # prj.conf
   CONFIG_I2C=y
   CONFIG_RGB_INDICATOR=y

Kconfig options
---------------

``CONFIG_RGB_INDICATOR``
    Enable the RGB indicator driver class and the LP5817 driver. Depends on
    ``CONFIG_I2C``.

``CONFIG_RGB_INDICATOR_INIT_PRIORITY``
    ``POST_KERNEL`` initialization priority (default ``90``). Must be greater
    than ``CONFIG_I2C_INIT_PRIORITY`` so the bus is ready at init.

Devicetree
==========

The controller is an I2C device; the binding includes ``i2c-device.yaml`` so a
``reg`` (I2C address) is required.

Properties
----------

``max-current`` (int, default ``1``)
    Value written to the LP5817 ``MAX_CURRENT`` register (chip-level current
    limit). See the LP5817 datasheet for the encoding.

``dot-current`` (uint8-array of 3, default ``[128, 128, 128]``)
    Per-output dot (channel) current -- relative brightness scaling for OUT0,
    OUT1 and OUT2.

``color-mapping`` (uint8-array of 3, default ``[0, 1, 2]``)
    Output index (0..2) driven by each logical color, in the order
    ``[red, green, blue]``. The default ``[0, 1, 2]`` is straight wiring
    (red -> OUT0, green -> OUT1, blue -> OUT2). Override per board when the LED
    channels are wired to different outputs.

Example node
------------

.. code-block:: dts

   &i2c3 {
       rgbctrl: rgb-indicator@2d {
           compatible = "ti,lp5817";
           reg = <0x2d>;
           max-current = <1>;
           dot-current = [80 80 80];        /* 0x80 = 128 per channel */
           color-mapping = [00 01 02];      /* R->OUT0  G->OUT1  B->OUT2 */
       };
   };

API summary
===========

Include ``<rgb_indicator.h>`` and obtain the device with ``DEVICE_DT_GET``.
Colors use Zephyr's ``struct led_rgb`` (``r``, ``g``, ``b``, 0..255); the
``RGB(r, g, b)`` macro is a convenience initializer.

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Function
     - Description
   * - ``int rgbi_set_color(dev, const struct led_rgb *color)``
     - Display a solid color.
   * - ``int rgbi_off(dev)``
     - Turn the indicator off (all channels to 0). No effect while a flash
       sequence is active.
   * - ``int rgbi_flash(dev, const struct led_rgb *color, k_timeout_t on, k_timeout_t off, uint8_t count)``
     - Start a flash sequence. ``count`` ON pulses, or ``0`` for continuous
       flashing until ``rgbi_cancel``.
   * - ``int rgbi_cancel(dev)``
     - Cancel an active flash sequence and turn the indicator off.
   * - ``bool rgbi_is_busy(dev)``
     - ``true`` while a flash sequence (counted or continuous) is underway.

Functions returning ``int`` return ``0`` on success or a negative ``errno`` on
I2C failure.

Usage example
-------------

.. code-block:: c

   #include <zephyr/kernel.h>
   #include <zephyr/device.h>
   #include <rgb_indicator.h>

   static const struct device *const rgbi = DEVICE_DT_GET(DT_NODELABEL(rgbctrl));

   static const struct led_rgb GREEN = RGB(0, 100, 0);
   static const struct led_rgb RED   = RGB(100, 0, 0);

   int main(void)
   {
       if (!device_is_ready(rgbi)) {
           return -ENODEV;
       }

       /* solid green */
       rgbi_set_color(rgbi, &GREEN);
       k_msleep(1000);

       /* three red blinks (200 ms on / 200 ms off), then idle */
       rgbi_flash(rgbi, &RED, K_MSEC(200), K_MSEC(200), 3);
       while (rgbi_is_busy(rgbi)) {
           k_msleep(50);
       }

       /* continuous flash until cancelled */
       rgbi_flash(rgbi, &GREEN, K_MSEC(500), K_MSEC(500), 0);
       k_msleep(5000);
       rgbi_cancel(rgbi);

       return 0;
   }

License
=======

Copyright (c) 2025 LooUQ Incorporated. SPDX-License-Identifier: Apache-2.0.
