#pragma once

/*
 *   Board and build configuration for the DTT-Trainer on the Waveshare
 *   ESP32-S3 round AMOLED boards.
 *
 *   Every pin, panel and power fact comes from the board header, and every
 *   number in those headers is the vendor demo's own table:
 *   TrainerBoardAmoled132.h or TrainerBoardAmoled175.h. The env decides which
 *   one: amoled-132 (default) or amoled-175, which defines
 *   TRAINER_BOARD_AMOLED_175. The LilyGo T-RGB and the earlier LCD-1.85 target
 *   are frozen on branch t-rgb-legacy (tag t-rgb-0.41.0).
 *
 *   What this header carries is everything the board does not decide: the
 *   palette, the sample rates, the session and sensor behaviour, and the radio
 *   settings.
 */
#if defined(TRAINER_BOARD_AMOLED_175)
#include "TrainerBoardAmoled175.h"
#else
#include "TrainerBoardAmoled132.h"
#endif

/* Touch is mapped from panel space into UI space with the display rotation plus
 * the board's controller offset: the two controllers do not share an origin. */
#define TRAINER_TOUCH_ROTATION ((TRAINER_PANEL_ROTATION + TRAINER_TOUCH_ROTATION_OFFSET) & 3)

/* Rep mode: the depth must come back to this before the next rep can count. "Fully
 * back to 0" in practice, with room for the sensor's own noise floor. */
#define TRAINER_REP_RELEASE_MM 8.0f

/* -------------------------------------------------------------------- palette ----
 * The panel's ten colours, as the settings hold them. They used to be compile-time constants in
 * the display; they are the operator's now. The names in the display stay macros pointing into
 * this struct, which is why not one draw call had to change when they stopped being constant. */
struct TrainerColours
{
    uint16_t bg = 0x0000;
    uint16_t track = 0x2104;
    uint16_t accent = 0x07FF; /* cyan */
    uint16_t zone = 0x07E0;   /* green: the goal is held */
    uint16_t done = 0xFFFF;   /* white: hold complete */
    uint16_t goal = 0xFD20;   /* orange tick: the goal of the selected level */
    uint16_t peak = 0x7BEF;   /* light grey tick: the peak of the session */
    uint16_t text = 0xFFFF;
    uint16_t dim = 0x9CF3;
    uint16_t warn = 0xF800;
};

/* Nothing running and nobody touching the panel for this long: stop ranging. The sensor costs
 * power, shares the one I2C bus with the touch controller and the expander, and has nothing to
 * say while no play is on. Any touch, and starting a play, wakes it again. */
#define TRAINER_SENSOR_IDLE_MS 90000
/* A controller that went to sleep wakes on a touch, and a reset through the
 * expander wakes it as well. This is the fallback interval for a board whose
 * interrupt line is not connected; the expander answers, so it costs no NACK. */
#define TRAINER_TOUCH_ASLEEP_PROBE_MS 60000
#define TRAINER_TOUCH_ASLEEP_BACKOFF_MS 60000

/* ---------------------------------------------------------------- battery -- */


/* ----------------------------------------------------------------- sensor -- */

#define TRAINER_SENSOR_ADDR 0x29

/* ---------------------------------------------------------------- samples -- */

/* One task owns every I2C access (sensor and touch), because the Arduino Wire
 * library is not thread safe and all three devices share one bus. */
#define TRAINER_SENSOR_TASK_HZ 25
#define TRAINER_DISPLAY_TASK_HZ 10
#define TRAINER_TOUCH_EVERY_N 2 /* touch is polled every second sensor tick */

/* Longest interval the session integration accepts in one step. A blocked task
 * must not be able to add a minute of depth time in one go. */
#define TRAINER_MAX_STEP_SECONDS 0.5f

/* -------------------------------------------------------------------- WiFi -- */

/* The country the device is operated in. It decides which channels and which
 * transmit power are legal, and an ESP32 that never got a real country code runs
 * as "01", the worldwide safe set, which is the lowest common denominator of
 * every regulation. Change it to your own country if you are not in Germany. */
#ifndef TRAINER_WIFI_COUNTRY
#define TRAINER_WIFI_COUNTRY "DE"
#endif

/* 19.5 dBm in quarter-dBm units, the ceiling of the ESP32-S3 radio. The IDF
 * accepts 8 .. 84, which is 2 .. 21 dBm. */
#define TRAINER_WIFI_TX_POWER_QUARTER_DBM 78

/* How long after boot the radio report is written to the serial port. It scans
 * when the device is not connected, which costs the radio about a second, so it
 * happens once and only once. */
#define TRAINER_WIFI_REPORT_MS 12000

/* A depth reading is a measurement, not a state. When nothing is in front of the
 * sensor, the last value is not the truth, so the readout falls back to 0 after
 * this long instead of holding a number from a minute ago. */
#define TRAINER_DEPTH_HOLD_MS 2000

/* One status line every minute, so a serial terminal that was opened late still
 * shows what the board is doing. */
#define TRAINER_STATUS_INTERVAL_MS 60000

/* The first radio report waits this much longer when the device is not connected, so
 * its scan cannot collide with the framework's own join attempts. */
#define TRAINER_WIFI_REPORT_GRACE_MS 45000

/* Panel effects. The trainer task starts one, the display task runs it to the end of
 * its duration, so an animation can never get stuck on with a client that is gone.
 *
 * Everything an animation draws lives in the ring band (between R_IN and R_OUT) and in the
 * words in the middle: the band writes are a few thousand pixels, the words are redrawn
 * only when they change. Nothing clears the whole screen while an animation runs, because
 * this panel scans its framebuffer out while it is written and a full clear every frame is
 * visible as the whole panel flashing. */
#define TRAINER_REP_FX_MS 2600     /* a rep counted: the count, and the way back out */
#define TRAINER_MENU_NOTICE_MS 2500 /* how long a refused menu tap shows its reason */
#define TRAINER_PRAISE_FX_MS 8000  /* the set is finished: the praise animation */
#define TRAINER_FX_RINGS 3         /* rings in the burst, each a little later than the last */
