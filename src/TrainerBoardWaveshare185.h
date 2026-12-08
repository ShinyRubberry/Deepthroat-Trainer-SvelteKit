#pragma once

/*
 *   Board layer for the Waveshare ESP32-S3-Touch-LCD-1.85 (SKU 28514, touch).
 *
 *   Every number here comes from the vendor's own demo archive
 *   (ESP32-S3-Touch-LCD-1.85-Demo.zip, Arduino/examples/LVGL_Arduino/) and not
 *   from the wiki table, because the two disagree in two places and the demo is
 *   the code that actually runs on the board:
 *
 *     - the card is mounted over SDMMC in 1-bit mode (SD_MMC.setPins(14, 17, 16)),
 *       not over SPI, and EXIO pin 4 releases its D3 line;
 *     - the touch controller is on its own I2C bus (SDA 1, SCL 3), separate from
 *       the header bus that carries the expander, the RTC and the IMU.
 *
 *   This header is included from TrainerConfig.h when the build flag
 *   -DTRAINER_BOARD_WAVESHARE_185 is set, and TrainerConfig.h then leaves its
 *   T-RGB blocks out. Everything the two boards share (palette, sample rates,
 *   sensor and WiFi settings) still comes from TrainerConfig.h.
 */

/* ------------------------------------------------------------------ panel --
 * ST77916, 360x360, 262K colour, QSPI. There is no RGB bus on this board: no
 * pixel clock, no DE/HSYNC/VSYNC, no bounce buffer, and the panel owns its own
 * GRAM, so the PSRAM canvas of the T-RGB has no counterpart here. */

#define TRAINER_BOARD_LABEL "waveshare-185"

#define TRAINER_TFT_WIDTH 360
#define TRAINER_TFT_HEIGHT 360

/* The round window is centred on this panel by construction, unlike the T-RGB
 * where it is glued on by hand and had to be measured. */
#define TRAINER_PANEL_CENTRE_X 180
#define TRAINER_PANEL_CENTRE_Y 180

/* QSPI: command and pixels share these four data lines. */
#define TRAINER_QSPI_CS 21
#define TRAINER_QSPI_SCK 40
#define TRAINER_QSPI_D0 46
#define TRAINER_QSPI_D1 45
#define TRAINER_QSPI_D2 42
#define TRAINER_QSPI_D3 41
#define TRAINER_TFT_TE 18 /* tearing-effect line, not used by the driver */

/* Backlight: a plain GPIO with LEDC, not an expander bit. */
#define TRAINER_TFT_BL 5
#define TRAINER_TFT_BL_PWM_HZ 20000
#define TRAINER_TFT_BL_PWM_BITS 10

/* The RGB-only settings are kept defined at zero, because shared code prints
 * them and the bounce-buffer retry path tests them. Zero means "no such thing
 * on this panel". */
#define TRAINER_TFT_BOUNCE_LINES 0
#define TRAINER_TFT_PCLK_HZ 0

/* -------------------------------------------------------------------- I2C --
 * The external header bus. The expander, the RTC (0x51), the IMU (0x6A) and the
 * ToF sensor (0x29) all answer here. Touch does not: it has its own bus. */
#define TRAINER_I2C_SDA 11
#define TRAINER_I2C_SCL 10
#define TRAINER_I2C_SPEED 400000

/* TCA9554PWR expander. Pins are 1-based in the vendor API and P1 is bit 0. */
#define TRAINER_EXPANDER_ADDR 0x20
#define TRAINER_EXP_LCD_RST 2 /* release this or the panel stays blank */
#define TRAINER_EXP_TP_RST 1
#define TRAINER_EXP_SD_D3 4 /* the demo drives this high before SD_MMC.begin() */

/* ------------------------------------------------------------------ touch --
 * CST816 at 0x15 on Wire1. Same register block as the CST820 the trainer
 * already reads (0x01 gesture, 0x02 points, 0x03..0x06 coordinates), so the
 * existing driver maths stays. */
#define TRAINER_TOUCH_SDA 1
#define TRAINER_TOUCH_SCL 3
#define TRAINER_TOUCH_ADDR 0x15
#define TRAINER_TOUCH_IRQ 4

#define TRAINER_TOUCH_TAP_MS 600
#define TRAINER_TOUCH_LONGPRESS_MS 1500
#define TRAINER_TOUCH_POLL_MS 50
#define TRAINER_TOUCH_FAIL_LIMIT 4

/* ---------------------------------------------------------------- battery --
 * The demo reads the ADC on GPIO8 and divides by 3.0 (its own calibration is
 * 0.990476 on top of that). */
#define TRAINER_BAT_ADC_PIN 8
#define TRAINER_BAT_DIVIDER 3.0f

/* ------------------------------------------------------------------ effects --
 * The burst and the praise words were tuned for a 480 px panel. On 360 px the
 * same proportions are 0.75 of the radius and of the widest line. */
#define TRAINER_FX_BURST_RADIUS 155
#define TRAINER_FX_TEXT_WIDTH 225
