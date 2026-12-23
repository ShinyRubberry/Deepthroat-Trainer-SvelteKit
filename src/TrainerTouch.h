#pragma once

/*
 *   Capacitive touch on the Waveshare AMOLED boards: CST820 on the 1.32
 *   (CST816 register map), CST9217 on the 1.75 (CST92xx command protocol).
 *
 *   The touch controller shares the I2C bus with the distance sensor and the
 *   IMU, and it must be polled from the same task as the sensor: the Arduino
 *   Wire library has no locking, so two tasks on one bus corrupt each other's
 *   transactions.
 *
 *   The controller has its own reset GPIO (TRAINER_TOUCH_RST) and its own
 *   interrupt line (TRAINER_TOUCH_IRQ).
 *
 *   Two behaviours of this chip family shape the driver:
 *
 *   1. The controller falls asleep when nobody touches the panel for a while,
 *      and a sleeping chip stops answering I2C. Every poll of a sleeping chip is
 *      a NACK, and the ESP32 core logs five error lines per NACK, so a plain
 *      12 Hz poll fills the serial port with noise and hides everything else.
 *      This driver notices the sleep, wakes the controller with a reset on its
 *      reset line, and keeps quiet while it is asleep.
 *   2. The interrupt line goes low for a touch, so the I2C traffic is
 *      gated on it. A slow poll stays in place as a fallback for a board whose
 *      interrupt line is not connected.
 *
 *   Each press is classified once on release and reported once: a tap, or a
 *   horizontal swipe left/right. There is no long press; every action is a
 *   visible tap target and swipes are optional shortcuts.
 */

#include <Arduino.h>
#include <Wire.h>

#include <Arduino_GFX_Library.h>

#include "TrainerConfig.h"

class TrainerTouch
{
public:
    enum class Event : uint8_t
    {
        none,
        tap,
        swipeLeft,
        swipeRight
    };

    /* The controller is reset on its own GPIO, so no external expander handle is
     * needed: begin() pulses the line itself before the first probe. */
    bool begin(TwoWire &wire, uint8_t address = TRAINER_TOUCH_ADDR);

    /* One non-blocking read of the controller, gated on the interrupt line. */
    void poll();

    bool present() const { return _present; }
    bool asleep() const { return _asleep; }
    bool pressed() const { return _pressed; }
    int16_t x() const { return _x; }
    int16_t y() const { return _y; }
    uint32_t presses() const { return _presses; }
    uint8_t chipId() const { return _chipId; }
    uint32_t wakeups() const { return _wakeups; }
    const char *stateName() const;

    /* Diagnostics: what the controller really answered, for a panel whose touch
     * does nothing. Visible in the trainer state as touch_block and touch_* . */
    uint8_t irqLevel() const { return _irqLevel; }
    uint32_t reads() const { return _reads; }
    uint32_t readFailures() const { return _readFailures; }
    const uint8_t *lastBlock() const { return _lastBlock; }
    const uint8_t *dump() const { return _dump; }
    const uint8_t *dumpChanged() const { return _dumpChanged; }
    uint32_t dumpChanges() const { return _dumpChanges; }
    uint8_t autoSleepDisabled() const { return _autoSleepDisabled; }

    /* The interrupt line is the only proof that the pin and the wiring are right:
     * if this stays 0 while a finger is on the panel, nothing else matters. */
    uint32_t irqPulses() const { return _irqPulses; }

    /* The last frame in which the controller reported a real point, and how many
     * such frames have arrived since boot. */
    const uint8_t *touchFrame() const { return _touchFrame; }
    uint32_t touchFrames() const { return _touchFrames; }

    /* Called from the interrupt: sets a flag and counts. No I2C in an interrupt.
     * The attribute belongs to the definition only; on both, the linker complains
     * about conflicting sections. */
    void onIrq();

    /* Returns the pending gesture and clears it, so each press is acted on once. */
    Event takeEvent();

private:
    bool readRegisters(uint8_t reg, uint8_t *buffer, size_t len);
    bool writeRegister(uint8_t reg, uint8_t value);
#if defined(TRAINER_TOUCH_CST9217)
    bool readCst9217Frame(uint8_t *buffer, size_t len);
    void pollCst9217(uint32_t now);
#endif
    bool probe();   /* reset the controller, then read its chip id and configure it */
    void configure(); /* the registers that make the controller usable by polling */
    void reset();
    void noteSleep();
    void applyBlock(uint32_t now, const uint8_t *block);

    TwoWire *_wire = nullptr;
    uint8_t _address = TRAINER_TOUCH_ADDR;
    bool _present = false;
    bool _asleep = false;
    bool _sleepLogged = false;
    bool _pressed = false;
    int16_t _x = 0;
    int16_t _y = 0;
    int16_t _pressX = 0;
    int16_t _pressY = 0;
    uint32_t _pressStartMs = 0;
    uint32_t _presses = 0;
    uint32_t _lastReadMs = 0;
    uint32_t _nextProbeMs = 0;
    uint32_t _wakeups = 0;
    uint8_t _chipId = 0;
    uint8_t _autoSleepDisabled = 0;
    uint8_t _failStreak = 0;
    uint32_t _reads = 0;
    uint32_t _readFailures = 0;
    uint8_t _irqLevel = 0;
    uint8_t _lastBlock[6] = {0};
    uint8_t _dump[16] = {0};        /* registers 0x00..0x0F, every poll */
    uint8_t _dumpChanged[16] = {0}; /* the window in which the registers last changed */
    uint32_t _dumpChanges = 0;
    volatile uint32_t _irqPulses = 0;
    volatile bool _irqSeen = false;
    uint8_t _touchFrame[13] = {0};
    uint32_t _touchFrames = 0;
    Event _pending = Event::none;
};
