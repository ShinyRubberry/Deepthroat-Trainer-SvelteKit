#pragma once

/*
 *   Board layer for the Waveshare ESP32-S3-Touch-AMOLED-1.75.
 *
 *   Every number here comes from the vendor's own demo repository
 *   (github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.75): pin_config.h of the
 *   Arduino examples, HARDWARE_REFERENCE.md and the schematic. The 1.75 is a
 *   different PCB from the 1.32:
 *
 *     - the QSPI panel bus moved: CS 12, SCK 38, data 4/5/6/7, reset 39, TE 13
 *       (the 1.32 has CS 10, SCK 11, data 12..15, reset 8, TE 9).
 *     - the I2C bus is SDA 15 / SCL 14 (the 1.32 has 47/48).
 *     - the touch controller is a CST9217 at 0x5A with reset 40 and interrupt
 *       11. It does NOT share the CST816 register map: it speaks the CST92xx
 *       protocol (two-byte command 0xD000), which TrainerTouch.cpp implements
 *       behind TRAINER_TOUCH_CST9217.
 *     - there is no GPIO power latch. An AXP2101 PMIC (0x34) owns the power
 *       path, the PWR button and the battery telemetry, so TRAINER_POWER_LATCH
 *       and TRAINER_POWER_KEY are -1 and the battery ADC is read by the PMIC
 *       over I2C, not by analogRead.
 *     - 16 MB flash instead of 8 MB; see boards/waveshare-amoled-175.json.
 */

#define TRAINER_BOARD_LABEL "amoled-175"

/* The board's flash size: the merged image is board-specific, so the firmware
 * warns when it finds itself on the other board (see setup()). */
#define TRAINER_EXPECTED_FLASH_MB 16

/* ------------------------------------------------------------------ panel --
 * CO5300 AMOLED, 466x466, QSPI, no backlight pin: brightness is a panel
 * register (0x51), not a PWM line. Same driver and same GRAM geometry as the
 * 1.32, only the pins differ. */

#define TRAINER_TFT_WIDTH 466
#define TRAINER_TFT_HEIGHT 466

/* The visible round window fills the panel. */
#define TRAINER_PANEL_CENTRE_X 233
#define TRAINER_PANEL_CENTRE_Y 233

/* Software UI rotation in quarter turns clockwise (0..3): 0 none, 1 = 90
 * degrees clockwise, 2 = 180, 3 = 90 counter-clockwise. Touch is mapped back
 * with the same value.
 *
 * The CST9217 reports its points 180 degrees from the panel orientation, so
 * its touch offset is 2: a tap at the top of the glass arrives at the bottom. */
#define TRAINER_PANEL_ROTATION 0
#define TRAINER_TOUCH_ROTATION_OFFSET 2

/* QSPI: command and pixels share these four data lines. */
#define TRAINER_QSPI_CS 12
#define TRAINER_QSPI_SCK 38
#define TRAINER_QSPI_D0 4
#define TRAINER_QSPI_D1 5
#define TRAINER_QSPI_D2 6
#define TRAINER_QSPI_D3 7
#define TRAINER_TFT_RST 39
#define TRAINER_TFT_TE 13 /* tearing-effect line, not used by the driver */
#define TRAINER_QSPI_HZ 40000000

/* The panel's column offset inside its 480x480 GRAM (the vendor demo passes 6
 * as col_offset1 to Arduino_CO5300). */
#define TRAINER_TFT_COL_OFFSET 6
#define TRAINER_TFT_GRAM_SIZE 480

/* No backlight pin on this board. -1 means "the panel sets its own brightness". */
#define TRAINER_TFT_BL (-1)

/* RGB-only settings stay defined at zero, because shared code prints them and
 * the bounce-buffer retry path tests them. */
#define TRAINER_TFT_BOUNCE_LINES 0
#define TRAINER_TFT_PCLK_HZ 0

/* -------------------------------------------------------------------- I2C --
 * One bus carries the CST9217 touch (0x5A), the AXP2101 PMIC (0x34), the
 * TCA9554 expander (0x20), the QMI8658 IMU (0x6B), the PCF85063 RTC (0x51) and
 * the external ToF sensor (0x29) on the header. */
#define TRAINER_I2C_SDA 15
#define TRAINER_I2C_SCL 14
#define TRAINER_I2C_SPEED 400000

/* ------------------------------------------------------------------ touch --
 * CST9217 at 0x5A, reset 40, interrupt 11. It uses the CST92xx command
 * protocol, not the CST816 register map. */
#define TRAINER_TOUCH_SDA TRAINER_I2C_SDA
#define TRAINER_TOUCH_SCL TRAINER_I2C_SCL
#define TRAINER_TOUCH_ADDR 0x5A
#define TRAINER_TOUCH_RST 40
#define TRAINER_TOUCH_IRQ 11
#define TRAINER_TOUCH_CST9217 1

#define TRAINER_TOUCH_POLL_MS 50
#define TRAINER_TOUCH_FAIL_LIMIT 4

/* ------------------------------------------------------------------- power --
 * No GPIO latch: the AXP2101 PMIC owns the power path and the PWR button.
 * -1 tells main.cpp to leave both alone. */
#define TRAINER_POWER_LATCH (-1)
#define TRAINER_POWER_KEY (-1)

/* ---------------------------------------------------------------- battery --
 * No ADC divider on a GPIO: the AXP2101 reports the cell over I2C, which this
 * firmware does not implement yet, so the battery shows as unknown. */
#define TRAINER_BAT_ADC_PIN (-1)
#define TRAINER_BAT_DIVIDER 1.0f

/* ------------------------------------------------------------------ effects --
 * The burst and the praise words are sized to the 466 px window: a ring may
 * reach the glass edge without leaving it. */
#define TRAINER_FX_BURST_RADIUS 200
#define TRAINER_FX_TEXT_WIDTH 280

/* ------------------------------------------------------------- header pins --
 * The 8-pin 2.54 mm header carries GPIO16, GPIO17 and GPIO18 (plus power and
 * UART0). On the -G GNSS variant GPIO17/18 may be the LC76G UART, so check the
 * fitted variant before using them there.
 *
 * The 433 MHz transmitter data line goes to GP1 (GPIO17). */
#define TRAINER_HEADER_GP0 16
#define TRAINER_HEADER_GP1 17
#define TRAINER_HEADER_GP2 18
#define TRAINER_SHOCK_TX_PIN TRAINER_HEADER_GP1
