#pragma once

/*
 *   VL53L4CD time-of-flight distance sensor on the header I2C bus (SDA 47,
 *   SCL 48, address 0x29).
 *
 *   The Waveshare AMOLED-1.32 board itself carries no ranging chip: its docs list
 *   the CO5300 panel, the CST820 touch controller and the ES8311 codec. The device
 *   at 0x29 is the external sensor on the 12-pin header, and its identification
 *   register 0x010F reads 0xEBAA, which is the VL53L4CD model id. Do not test for
 *   the part with register 0x000: on this part that is SOFT_RESET, it reads a
 *   device-info block, and a VL6180X-style probe there reports a wrong id.
 *
 *   The sensor reports a distance in millimetres over I2C; it does not report a
 *   depth. "Depth" is the trainer's own idea and lives in src/trainer_math.h.
 *
 *   The measurements come from Pololu's VL53L4CD library: its init() runs ST's
 *   Ultra Lite Driver default configuration, which the part needs before it ranges
 *   at all, and its readResults() applies ST's status decoding. This class adds
 *   what the trainer needs on top - a non-blocking poll(), detection retry for a
 *   sensor that is plugged in later, a stall restart, suspend/resume, and sample
 *   counters - so the rest of the firmware is unchanged from the earlier board.
 *
 *   poll() never blocks: it asks the sensor whether a sample is ready and only
 *   reads when one is. Continuous mode is used, at the sample period below the
 *   requested rate, so a sample is always waiting when the trainer task asks.
 */

#include <Arduino.h>
#include <Wire.h>

#include <VL53L4CD.h>

#include "TrainerConfig.h"

class TrainerSensor
{
public:
    enum class Mode : uint8_t
    {
        absent,     /* nothing usable answered on the bus */
        continuous, /* free running at the inter-measurement period */
        singleShot  /* unused on this part; kept so callers keep compiling */
    };

    /* Takes the bus, checks the model id and configures the part. Returns false
     * when nothing usable answered; poll() keeps retrying, so a sensor connected
     * later starts to work. */
    bool begin(TwoWire &wire, uint8_t address = TRAINER_SENSOR_ADDR);

    /* One non-blocking step. Call it from a single task, at the sample rate.
     * Returns true when this call produced a new sample. */
    bool poll();

    bool present() const { return _present; }
    TrainerSensor::Mode mode() const { return _mode; }
    const char *modeName() const;

    /* Range of the newest sample in millimetres; NAN when there is none yet. */
    float rangeMm() const { return _rangeMm; }
    /* What the chip measured, valid sample or not; NAN before the first sample. */
    float rawRangeMm() const { return _rawRangeMm; }
    /* Status of the newest sample, 0 = the chip is happy with the measurement. */
    uint8_t status() const { return _status; }
    const char *statusText() const;
    /* 0xEBAA on a VL53L4CD; 0 when nothing answered. */
    uint16_t modelId() const { return _modelId; }
    const char *modelName() const;

    uint32_t goodSamples() const { return _goodSamples; }
    uint32_t badSamples() const { return _badSamples; }
    /* Milliseconds since the newest sample. */
    uint32_t sampleAgeMs() const;

    void setSamplePeriodMs(uint16_t periodMs);

    /* Stop ranging while nothing runs. The chip keeps its configuration; the cost
     * is the first sample's latency after the next wake-up, which is why this is
     * for idle minutes rather than for a pause. Suspended, poll() does no I2C
     * traffic at all. */
    void suspend();
    void resume();
    bool suspended() const { return _suspended; }

    /* A host task that was blocked (a panel repaint, a WiFi scan) is not a sensor
     * that stopped delivering. Shift the stall reference by the gap so continuous
     * mode is not abandoned because of it. */
    void accountHostGap(uint32_t gapMs);

private:
    bool detect();
    bool sample();

    VL53L4CD _chip;
    TwoWire *_wire = nullptr;
    bool _started = false;

    uint8_t _address = TRAINER_SENSOR_ADDR;
    bool _present = false;
    /* True while ranging is stopped on purpose: no I2C traffic, no samples. */
    bool _suspended = false;
    Mode _mode = Mode::absent;

    float _rangeMm = NAN;
    float _rawRangeMm = NAN;
    uint8_t _status = 0xFF;
    uint16_t _modelId = 0;

    uint32_t _goodSamples = 0;
    uint32_t _badSamples = 0;
    uint32_t _lastSampleMs = 0;
    uint32_t _lastDetectMs = 0;
    uint16_t _periodMs = 25;
};
