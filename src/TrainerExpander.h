#pragma once

/*
 *   TCA9554PWR I2C expander on the Waveshare ESP32-S3-Touch-LCD-1.85.
 *
 *   On this board the expander is a boot dependency: it holds the LCD reset, the
 *   touch reset and the card's D3 line, and none of those three is a free ESP32
 *   pin. Nothing inits until the expander answers, which is why this is a small
 *   class of its own rather than a detail inside the display.
 *
 *   The register map is the vendor's (Arduino/examples/LVGL_Arduino/TCA9554PWR.h
 *   in ESP32-S3-Touch-LCD-1.85-Demo.zip): 0x00 input, 0x01 output, 0x02
 *   polarity, 0x03 configuration. Configuration bit 1 means INPUT, so 0x00 makes
 *   every pin an output. Pins are numbered 1..8 in the vendor API and P1 is bit
 *   0; that mapping is kept, so the vendor demo's numbers read the same here.
 *
 *   Written with the Arduino Wire library. It must run on the same task as every
 *   other device on that bus, for the same reason the touch driver does: Wire is
 *   not thread safe.
 */

#include <Arduino.h>
#include <Wire.h>

#include "TrainerConfig.h"

/* The T-RGB build compiles this class too (the display header includes it), and that
 * board has no TCA9554 and no board layer, so the address needs a fallback. Both boards
 * put an expander at 0x20; only the register layout differs, and this class is the
 * 8-bit layout. */
#ifndef TRAINER_EXPANDER_ADDR
#define TRAINER_EXPANDER_ADDR 0x20
#endif

class TrainerExpander
{
public:
    /* Brings up the bus side of the chip: all pins output, all low. Returns
     * false when nothing acknowledges the address, which on this board means the
     * display, the touch controller and the card are all unreachable. */
    bool begin(TwoWire &wire, uint8_t address = TRAINER_EXPANDER_ADDR);

    bool present() const { return _present; }
    uint8_t address() const { return _address; }

    /* pin 1..8. A write reads the current output register first, so setting one
     * pin never disturbs the others. */
    bool setPin(uint8_t pin, bool level);
    bool getPin(uint8_t pin, bool &level);
    bool setDirection(uint8_t pin, bool input);

    /* The reset shape the vendor demo uses for both the panel and the touch
     * controller: drive low, wait, drive high, wait. Pass the idle level the
     * chip expects (both are active low). */
    bool pulse(uint8_t pin, uint16_t lowMs = 10, uint16_t settleMs = 50, bool idleLevel = true);

    bool readReg(uint8_t reg, uint8_t &value);
    bool writeReg(uint8_t reg, uint8_t value);

    /* The last output byte, for the boot log: it shows which lines were released. */
    uint8_t outputs() const { return _out; }

    /* True when the chip is present but a write did not land. */
    uint32_t failures() const { return _failures; }

private:
    TwoWire *_wire = nullptr;
    uint8_t _address = TRAINER_EXPANDER_ADDR;
    uint8_t _out = 0x00;
    bool _present = false;
    uint32_t _failures = 0;
};
