/* Panel bring-up probe for the Waveshare ESP32-S3-Touch-AMOLED-1.32.
 *
 * This sketch exists to split one question into two: what the glass can show at
 * all (driver, offsets, brightness), and which drawing primitives the trainer
 * relies on are broken. Everything below stays on the panel, so the result can
 * be read without a stopwatch.
 *
 *   1. a magenta bar across the middle      - plain fillRect in the centre
 *   2. a full ring, 135 to 405 degrees      - fillArc whose end passes 360
 *   3. a 90 degree arc, 135 to 225 degrees  - fillArc control, known good
 *   4. text in FreeSansBold24pt7b           - the GFXfont the trainer uses
 *   5. text in the built-in 5x7 font        - control for comparison
 *
 * Pins come from the vendor demo (04_BATT_PWR_Test/user_config.h): QSPI on
 * 10/11/12-15, panel reset 8, power latch 18.
 */

#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include "fonts/FreeSansBold24pt7b.h"

#define PIN_LATCH 18
#define PIN_CS 10
#define PIN_SCK 11
#define PIN_D0 12
#define PIN_D1 13
#define PIN_D2 14
#define PIN_D3 15
#define PIN_RST 8

Arduino_ESP32QSPI *bus;
Arduino_CO5300 *panel;

void setup()
{
    Serial.begin(115200);
    delay(1500);

    pinMode(PIN_LATCH, OUTPUT);
    digitalWrite(PIN_LATCH, HIGH);
    delay(100);

    Serial.printf("\n[pt] %s rev %d, flash %u MB, psram %u MB\n", ESP.getChipModel(),
                  (int)ESP.getChipRevision(),
                  (unsigned)(ESP.getFlashChipSize() / (1024 * 1024)),
                  (unsigned)(ESP.getPsramSize() / (1024 * 1024)));

    bus = new Arduino_ESP32QSPI(PIN_CS, PIN_SCK, PIN_D0, PIN_D1, PIN_D2, PIN_D3);
    panel = new Arduino_CO5300(bus, PIN_RST, 0, 466, 466, 6, 0, 0, 0);
    const bool ok = panel->begin(40000000);
    Serial.printf("[pt] begin() -> %s, panel %dx%d\n", ok ? "true" : "false",
                  (int)panel->width(), (int)panel->height());

    panel->setBrightness(255);
    panel->fillScreen(RGB565_BLACK);
    panel->setTextWrap(false);

    /* 1: plain fill in the middle of the glass. */
    Serial.println("[pt] 1 magenta bar");
    panel->fillRect(123, 180, 220, 40, RGB565_MAGENTA);

    /* 2: the trainer's ring, drawn with an end angle of 405 degrees. */
    Serial.println("[pt] 2 ring 135..405");
    panel->fillArc(233, 233, 206, 178, 135.0f, 405.0f, RGB565_GREEN);

    /* 3: a 90 degree arc as the control. */
    Serial.println("[pt] 3 arc 135..225");
    panel->fillArc(233, 233, 150, 130, 135.0f, 225.0f, RGB565_CYAN);

    /* 4: the GFXfont the trainer's readout uses. */
    Serial.println("[pt] 4 FreeSansBold24pt7b");
    panel->setFont(&FreeSansBold24pt7b);
    panel->setTextColor(RGB565_WHITE);
    panel->setCursor(140, 330);
    panel->print("123");

    /* 5: the built-in font, as a control. */
    Serial.println("[pt] 5 built-in font");
    panel->setFont();
    panel->setTextColor(RGB565_ORANGE);
    panel->setTextSize(4);
    panel->setCursor(150, 350);
    panel->print("plain");

    Serial.println("[pt] static frame done");
}

void loop()
{
    delay(5000);
    Serial.println("[pt] alive");
}
