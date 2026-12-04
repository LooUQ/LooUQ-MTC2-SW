.. _nrf9151dk_nrf9151:

nRF9151 DK
##########

Overview
********

The nRF9151 DK (PCA10171) is a single-board development kit for evaluation and
development on the nRF9151 SiP for DECT NR+ and LTE-M/NB-IoT with GNSS. The ``nrf9151dk/nrf9151``
board configuration provides support for the Nordic Semiconductor nRF9151 ARM
Cortex-M33F CPU with ARMv8-M Security Extension and the following devices:

* :abbr:`ADC (Analog to Digital Converter)`
* CLOCK
* FLASH
* :abbr:`GPIO (General Purpose Input Output)`
* :abbr:`I2C (Inter-Integrated Circuit)`
* :abbr:`MPU (Memory Protection Unit)`
* :abbr:`NVIC (Nested Vectored Interrupt Controller)`
* :abbr:`PWM (Pulse Width Modulation)`
* :abbr:`RTC (nRF RTC System Clock)`
* Segger RTT (RTT Console)
* :abbr:`SPI (Serial Peripheral Interface)`
* :abbr:`UARTE (Universal asynchronous receiver-transmitter with EasyDMA)`
* :abbr:`WDT (Watchdog Timer)`
* :abbr:`IDAU (Implementation Defined Attribution Unit)`

More information about the board can be found at the `nRF9151 website`_.


Hardware
********

nRF9151 DK has two external oscillators. The frequency of
the slow clock is 32.768 kHz. The frequency of the main clock
is 32 MHz.

Supported Features
==================

The ``nrf9151dk/nrf9151`` board configuration supports the following
hardware features:

+-----------+------------+----------------------+
| Interface | Controller | Driver/Component     |
+===========+============+======================+
| ADC       | on-chip    | adc                  |
+-----------+------------+----------------------+
| CLOCK     | on-chip    | clock_control        |
+-----------+------------+----------------------+
| FLASH     | on-chip    | flash                |
+-----------+------------+----------------------+
| FLASH     | external   | spi                  |
+-----------+------------+----------------------+
| GPIO      | on-chip    | gpio                 |
+-----------+------------+----------------------+
| GPIO      | external   | i2c                  |
+-----------+------------+----------------------+
| I2C(M)    | on-chip    | i2c                  |
+-----------+------------+----------------------+
| MPU       | on-chip    | arch/arm             |
+-----------+------------+----------------------+
| NVIC      | on-chip    | arch/arm             |
+-----------+------------+----------------------+
| PWM       | on-chip    | pwm                  |
+-----------+------------+----------------------+
| RTC       | on-chip    | system clock         |
+-----------+------------+----------------------+
| RTT       | nRF53      | console              |
+-----------+------------+----------------------+
| SPI(M/S)  | on-chip    | spi                  |
+-----------+------------+----------------------+
| SPU       | on-chip    | system protection    |
+-----------+------------+----------------------+
| UARTE     | on-chip    | serial               |
+-----------+------------+----------------------+
| WDT       | on-chip    | watchdog             |
+-----------+------------+----------------------+


.. _nrf9151dk_additional_hardware:

Other hardware features have not been enabled yet for this board.
See the `nRF9151 website`_ for more information.

Connections and IOs
===================

LED
---

* LED1 (green) = P0.0
* LED2 (green) = P0.1
* LED3 (green) = P0.4
* LED4 (green) = P0.5

Push buttons and Switches
-------------------------

* BUTTON1 = P0.8
* BUTTON2 = P0.9
* SWITCH1 = P0.18
* SWITCH2 = P0.19
* BOOT = SW5 = boot/reset

Security components
===================

- Implementation Defined Attribution Unit (`IDAU`_).  The IDAU is implemented
  with the System Protection Unit and is used to define secure and non-secure
  memory maps.  By default, all of the memory space  (Flash, SRAM, and
  peripheral address space) is defined to be secure accessible only.
- Secure boot.


Programming and Debugging
*************************

``nrf9151dk/nrf9151`` supports the Armv8m Security Extension, and by default boots
in the Secure state.

Building Secure/Non-Secure Zephyr applications with Arm |reg| TrustZone |reg|
=============================================================================

The process requires the following steps:

1. Build the Secure Zephyr application using ``-DBOARD=nrf9151dk/nrf9151`` and
   ``CONFIG_TRUSTED_EXECUTION_SECURE=y`` in the application project configuration file.
2. Build the Non-Secure Zephyr application using ``-DBOARD=nrf9151dk/nrf9151/ns``.
3. Merge the two binaries together.

When building a Secure/Non-Secure application, the Secure application will
have to set the IDAU (SPU) configuration to allow Non-Secure access to all
CPU resources utilized by the Non-Secure application firmware. SPU
configuration shall take place before jumping to the Non-Secure application.

Building a Secure only application
==================================

Build the Zephyr app in the usual way (see :ref:`build_an_application`
and :ref:`application_run`), using ``-DBOARD=nrf9151dk/nrf9151``.

Flash layout and bootloader (NCS v3.4.x)
========================================

.. note::

   An application built for ``mtc2n9151/nrf9151/ns`` **with no bootloader**
   does not boot unless it overrides the flash layout. Read this before you
   build an application without MCUboot (test, bring-up or power-measurement
   firmware).

In NCS v3.4.x the Partition Manager is deprecated and off by default, so the
flash layout comes from devicetree. This board includes the stock
``nordic/nrf91xx_partition.dtsi`` (see ``mtc2n9151_nrf9151_common.dtsi``),
which matches the TF-M reference layout:

=========== ======= =========================================
Address     Size    Partition
=========== ======= =========================================
0x00000     64 KB   ``boot_partition``: MCUboot
0x10000     256 KB  ``slot0_s_partition``: TF-M (secure)
0x50000     192 KB  ``slot0_ns_partition``: application
0x80000     448 KB  ``slot1_partition``: secondary (update) slot
0xF0000     32 KB   TF-M protected storage, ITS, OTP, NS storage
=========== ======= =========================================

0x0 is reserved for MCUboot whether or not MCUboot is built. Sysbuild
defaults to ``SB_CONFIG_BOOTLOADER_NONE``, so a default build writes nothing
at 0x0. ``west flash`` erases only the pages it programs, so the device then
runs whatever an earlier project left at 0x0 (for example a stale
bootloader), or nothing if that area is erased. The symptom is no output at
all, not even the TF-M boot banner.

Applications with MCUboot
   Set ``SB_CONFIG_BOOTLOADER_MCUBOOT=y`` (for example in ``sysbuild.conf``).
   The stock layout is correct as is. Production firmware is expected to use
   this layout.

Applications without a bootloader
   Override the layout in the application's board overlay
   (``boards/mtc2n9151_nrf9151_ns.overlay``) so that the primary slot starts
   at 0x0. Keep the partition labels, because the board's
   ``zephyr,code-partition`` refers to ``slot0_ns_partition``:

   .. code-block:: devicetree

      /delete-node/ &boot_partition;
      /delete-node/ &slot0_partition;

      &flash0 {
          partitions {
              slot0_partition: partition@0 {
                  compatible = "zephyr,mapped-partition";
                  label = "image-0";
                  reg = <0x00000000 0x80000>;
                  ranges = <0x0 0x0 0x80000>;
                  #address-cells = <1>;
                  #size-cells = <1>;

                  slot0_s_partition: partition@0 {
                      compatible = "zephyr,mapped-partition";
                      label = "image-0-secure";
                      reg = <0x00000000 0x40000>;
                  };

                  slot0_ns_partition: partition@40000 {
                      compatible = "zephyr,mapped-partition";
                      label = "image-0-nonsecure";
                      reg = <0x00040000 0x40000>;
                  };
              };
          };
      };

   TF-M follows the devicetree layout: after a pristine build, ``tfm_s.elf``
   links at 0x0 and ``zephyr.elf`` at 0x40000.

Do not change the layout in this board definition. Once devices ship, the
deployed bootloader fixes the slot and storage addresses; a board-level change
would silently move them for every application built afterwards, and update
images would no longer match devices in the field.

Flashing
========

Follow the instructions in the :ref:`nordic_segger` page to install
and configure all the necessary software. Further information can be
found in :ref:`nordic_segger_flashing`. Then build and flash
applications as usual (see :ref:`build_an_application` and
:ref:`application_run` for more details).

Here is an example for the :zephyr:code-sample:`hello_world` application.

First, run your favorite terminal program to listen for output.

.. code-block:: console

   $ minicom -D <tty_device> -b 115200

Replace :code:`<tty_device>` with the port where the nRF9151 DK
can be found. For example, under Linux, :code:`/dev/ttyACM0`.

Then build and flash the application in the usual way.

.. zephyr-app-commands::
   :zephyr-app: samples/hello_world
   :board: nrf9151dk/nrf9151
   :goals: build flash

Debugging
=========

Refer to the :ref:`nordic_segger` page to learn about debugging Nordic boards with a
Segger IC.


Testing the LEDs and buttons in the nRF9151 DK
**********************************************

There are 2 samples that allow you to test that the buttons (switches) and LEDs on
the board are working properly with Zephyr:

* :zephyr:code-sample:`blinky`
* :zephyr:code-sample:`button`

You can build and flash the examples to make sure Zephyr is running correctly on
your board. The button and LED definitions can be found in
:zephyr_file:`boards/nordic/nrf9151dk/nrf9151dk_nrf9151_common.dtsi`.

References
**********

.. target-notes::

.. _IDAU:
   https://developer.arm.com/docs/100690/latest/attribution-units-sau-and-idau
.. _nRF9151 website: https://www.nordicsemi.com/Products/nRF9151
.. _Nordic Semiconductor TechDocs: https://docs.nordicsemi.com/
.. _Trusted Firmware M: https://www.trustedfirmware.org/projects/tf-m/
