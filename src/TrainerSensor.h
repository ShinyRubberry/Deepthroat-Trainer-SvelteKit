#pragma once

/*
 *   Distance sensor placeholder.
 *
 *   This board carries a VL53L4CD (1..1300 mm, 18 degree field of view, 0x29 on
 *   the header I2C bus). Its driver is not written yet, so this class holds the
 *   interface the trainer code already uses and reports "absent": no I2C
 *   traffic, no samples, and the serial report says the sensor is missing rather
 *   than pretending. The VL53L4CD port replaces the bodies, and nothing that
 *   calls this class has to change.
 *
 *   The retired LilyGo T-RGB board used a VL6180X; that driver lives on branch
 *   t-rgb-legacy (tag t-rgb-0.41.0).
 */

#include <Arduino.h>
#include <Wire.h>

#include "TrainerConfig.h"

class TrainerSensor
{
public:
    enum class Mode : uint8_t
    {
        absent,
        continuous,
        singleShot
    };

    /* No driver: the bus is not touched. Returns false, always. */
    bool begin(TwoWire &wire, uint8_t address = TRAINER_SENSOR_ADDR)
    {
        (void)wire;
        (void)address;
        return false;
    }

    bool poll() { return false; }
    bool present() const { return false; }
    Mode mode() const { return Mode::absent; }
    const char *modeName() const { return "absent"; }

    float rangeMm() const { return NAN; }
    uint8_t status() const { return 0xFF; }
    const char *statusText() const { return "no sensor driver"; }
    uint8_t modelId() const { return 0; }
    const char *modelName() const { return "none"; }

    uint32_t goodSamples() const { return 0; }
    uint32_t badSamples() const { return 0; }
    uint32_t sampleAgeMs() const { return 0; }

    void setSamplePeriodMs(uint16_t) {}
    void suspend() {}
    void resume() {}
    bool suspended() const { return false; }
    void accountHostGap(uint32_t) {}
};
