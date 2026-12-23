#pragma once

/*
 *   Board layer for the Waveshare ESP32-S3-Touch-AMOLED-1.32.
 *
 *   Every number here comes from the vendor's own demo repository
 *   (github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.32, Example/Arduino/),
 *   not from a wiki table and not from the LCD-1.85 board this tree used to
 *   target. The two boards are different PCBs: the 1.85 has an ST77916 LCD, a
 *   TCA9554 expander on the header bus and touch on its own I2C pins, while this
 *   one has a CO5300 AMOLED, no expander at all, and every I2C part on one bus.
 *
 *   The three facts that cost the most time to find:
 *
 *     - GPIO18 is the power latch enable. The vendor demo drives it HIGH in its
 *       first setup() line (src/vbat_bsp, Set_VbatPowerON). Leave it low and the
 *       ESP32 still runs from USB while the panel, the touch controller and the
 *       I2C parts stay unpowered - which reads exactly like a dead I2C bus.
 *     - the I2C bus is SDA 47 / SCL 48, not the 11/10 of the 1.85.
 *     - the panel is 466x466 inside a 480x480 GRAM, so the drawing starts at
 *       column 6 (the demo adds 0x06 to every x in its flush callback).
 */

#define TRAINER_BOARD_LABEL "amoled-132"

/* The board's flash size: the merged image is board-specific, so the firmware
 * warns when it finds itself on the other board (see setup()). */
#define TRAINER_EXPECTED_FLASH_MB 8

/* ------------------------------------------------------------------ panel --
 * CO5300 AMOLED, 466x466, QSPI, no backlight pin: brightness is a panel
 * register (0x51), not a PWM line. */

#define TRAINER_TFT_WIDTH 466
#define TRAINER_TFT_HEIGHT 466

/* The visible round window fills the panel. */
#define TRAINER_PANEL_CENTRE_X 233
#define TRAINER_PANEL_CENTRE_Y 233

/* Software UI rotation in quarter turns clockwise (0..3). The board is mounted
 * 90 degrees clockwise from upright, so the UI is drawn rotated 90 degrees
 * counter-clockwise (3) to read upright in the mount; touch is mapped back. */
#define TRAINER_PANEL_ROTATION 3

/* The controller's native orientation relative to the panel, in quarter turns:
 * the CST820 reports in the panel's own orientation. */
#define TRAINER_TOUCH_ROTATION_OFFSET 0

/* QSPI: command and pixels share these four data lines. */
#define TRAINER_QSPI_CS 10
#define TRAINER_QSPI_SCK 11
#define TRAINER_QSPI_D0 12
#define TRAINER_QSPI_D1 13
#define TRAINER_QSPI_D2 14
#define TRAINER_QSPI_D3 15
#define TRAINER_TFT_RST 8
#define TRAINER_TFT_TE 9  /* tearing-effect line, not used by the driver */
#define TRAINER_QSPI_HZ 40000000

/* The panel's column offset inside its 480x480 GRAM. */
#define TRAINER_TFT_COL_OFFSET 6
#define TRAINER_TFT_GRAM_SIZE 480

/* No backlight pin on this board. -1 means "the panel sets its own brightness". */
#define TRAINER_TFT_BL (-1)

/* RGB-only settings stay defined at zero, because shared code prints them and
 * the bounce-buffer retry path tests them. */
#define TRAINER_TFT_BOUNCE_LINES 0
#define TRAINER_TFT_PCLK_HZ 0

/* -------------------------------------------------------------------- I2C --
 * One bus carries everything: the CST820 touch controller (0x15), the QMI8658
 * IMU (0x6A) and the external ToF sensor (0x29) on the 12-pin header. There is
 * no expander and no RTC on this board. */
#define TRAINER_I2C_SDA 47
#define TRAINER_I2C_SCL 48
#define TRAINER_I2C_SPEED 400000

/* ------------------------------------------------------------------ touch --
 * CST820 at 0x15, its own reset GPIO (7) and interrupt line (6). The register
 * block matches the CST816 family, so the existing frame reader stays. */
#define TRAINER_TOUCH_SDA TRAINER_I2C_SDA
#define TRAINER_TOUCH_SCL TRAINER_I2C_SCL
#define TRAINER_TOUCH_ADDR 0x15
#define TRAINER_TOUCH_RST 7
#define TRAINER_TOUCH_IRQ 6

#define TRAINER_TOUCH_POLL_MS 50
#define TRAINER_TOUCH_FAIL_LIMIT 4

/* ------------------------------------------------------------------- power --
 * GPIO18 latches the board on (the vendor demo's very first act), GPIO17 reads
 * the PWR key. Release the latch and the board powers down by itself. */
#define TRAINER_POWER_LATCH 18
#define TRAINER_POWER_KEY 17

/* ---------------------------------------------------------------- battery --
 * ADC1 channel 3 (GPIO4) behind a 1:2 divider, per the vendor demo's
 * BatteryMonitor(ADC_CHANNEL_3, 18, 17). */
#define TRAINER_BAT_ADC_PIN 4
#define TRAINER_BAT_DIVIDER 2.0f

/* ------------------------------------------------------------------ effects --
 * The burst and the praise words are sized to the 466 px window: a ring may
 * reach the glass edge without leaving it. */
#define TRAINER_FX_BURST_RADIUS 200
#define TRAINER_FX_TEXT_WIDTH 280

/* ------------------------------------------------------------- header pins --
 * The 12 pin SH1.0 header (J1) is the only place a wire can leave the board. Its
 * nets, read from the schematic's own text layer, are:
 *
 *   pin 1  GND          pin 7  ESP_I2C_SCL (GPIO48)
 *   pin 2  VSYS         pin 8  ESP_I2C_SDA (GPIO47)
 *   pin 3  VCC3V3       pin 9  D_N   (native USB)
 *   pin 4  GP0  (GPIO0) pin 10 D_P   (native USB)
 *   pin 5  GP1  (GPIO1) pin 11 U0TXD
 *   pin 6  GP2  (GPIO2) pin 12 U0RXD
 *
 * Only three pins are general purpose: GP0, GP1 and GP2. GP0 is the IO0 strap
 * shared with the BOOT button, so it is not a usable output. GP1 and GP2 are not
 * claimed by the vendor demo or by this board layer. The schematic's own GPIO
 * allocation table was not read column by column, so GP1 and GP2 are free by
 * elimination, not by a written statement; check against the glass before
 * trusting them with something that must not glitch.
 *
 * The 433 MHz transmitter data line goes to GP1 (pin 5) on this board's wiring.
 * The module is powered from pin 3 (VCC3V3) or pin 2 (VSYS): VSYS is the cell,
 * so it holds the peak current better and gives the module its full range.
 * GP2 (pin 6) is free for a receiver module later. */
#define TRAINER_HEADER_GP0 0
#define TRAINER_HEADER_GP1 1
#define TRAINER_HEADER_GP2 2
#define TRAINER_SHOCK_TX_PIN TRAINER_HEADER_GP1

