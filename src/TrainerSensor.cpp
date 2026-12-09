#include "TrainerSensor.h"

/* A measurement that has not arrived in this long means the ranging sequence
 * stopped: restart it instead of waiting forever. */
#define CONTINUOUS_STALL_MS 1500
/* How often a missing sensor is looked for again. */
#define DETECT_RETRY_MS 5000
/* The ranging timing budget and the gap between measurements, in milliseconds.
 * 20 ms is ST's default and a budget the part supports. */
#define TIMING_BUDGET_MS 20

#define VL53L4CD_MODEL_ID 0xEBAA

/* ------------------------------------------------------------------ public -- */

bool TrainerSensor::begin(TwoWire &wire, uint8_t address)
{
    _wire = &wire;
    _address = address;
    _started = true;
    return detect();
}

void TrainerSensor::setSamplePeriodMs(uint16_t periodMs)
{
    _periodMs = (periodMs < TIMING_BUDGET_MS + 5) ? TIMING_BUDGET_MS + 5 : periodMs;
    if (_present)
    {
        _chip.setRangeTiming(TIMING_BUDGET_MS, _periodMs);
        _chip.startContinuous();
    }
}

void TrainerSensor::accountHostGap(uint32_t gapMs)
{
    if (gapMs == 0)
    {
        return;
    }
    /* The stall check compares against the sample time; a blocked host must not
     * look like a stopped sensor. */
    _lastSampleMs += gapMs;
}

bool TrainerSensor::poll()
{
    if (_suspended)
    {
        return false;
    }

    /* A sensor that is not there yet: look again now and then. The header is hot
     * pluggable, and a unit flashed with the sensor unplugged should start to work
     * when it is connected. */
    if (!_present)
    {
        if (_started && (millis() - _lastDetectMs) >= DETECT_RETRY_MS)
        {
            detect();
        }
        return false;
    }

    if (!_chip.dataReady())
    {
        /* No sample for a long time: the ranging sequence stopped, which happens
         * after a bus glitch. Restart it rather than sit idle. */
        if (_lastSampleMs != 0 && (millis() - _lastSampleMs) > CONTINUOUS_STALL_MS)
        {
            _chip.stopContinuous();
            _chip.startContinuous();
            _lastSampleMs = millis();
            Serial.println("[sensor] no sample for 1.5 s, ranging restarted");
        }
        return false;
    }

    return sample();
}

uint32_t TrainerSensor::sampleAgeMs() const
{
    if (_lastSampleMs == 0)
    {
        return 0xFFFFFFFFu;
    }
    return millis() - _lastSampleMs;
}

const char *TrainerSensor::statusText() const
{
    /* Codes as decoded by the library from ST's Ultra Lite Driver table. */
    switch (_status)
    {
    case 0:
        return "ok";
    case 1:
        return "sigma too high";
    case 2:
        return "signal too weak";
    case 3:
        return "target too close";
    case 4:
        return "beyond the 1.3 m limit";
    case 5:
        return "hardware fault";
    case 6:
        return "target wrap";
    case 7:
        return "processing fault";
    case 9:
        return "crosstalk signal fail";
    case 10:
        return "unexpected interrupt";
    case 11:
        return "range ignored";
    case 12:
        return "target sharpener fail";
    case 13:
        return "range invalid";
    case 0xFF:
        return "no sample yet";
    default:
        return "unusable sample";
    }
}

const char *TrainerSensor::modeName() const
{
    switch (_mode)
    {
    case Mode::continuous:
        return "continuous";
    case Mode::singleShot:
        return "single shot";
    default:
        return "absent";
    }
}

const char *TrainerSensor::modelName() const
{
    return (_modelId == VL53L4CD_MODEL_ID) ? "VL53L4CD" : "unknown";
}

void TrainerSensor::suspend()
{
    if (!_present || _suspended)
    {
        return;
    }
    _chip.stopContinuous();
    _suspended = true;
    /* No reading rather than a stale one: the panel then shows -- instead of a
     * number that is no longer measured, and the depth falls back to 0 on its own
     * timeout. */
    _rangeMm = NAN;
    _status = 0xFF;
    Serial.println("[sensor] suspended: nothing is running");
}

void TrainerSensor::resume()
{
    if (!_present || !_suspended)
    {
        return;
    }
    _suspended = false;
    _lastSampleMs = 0;
    _chip.startContinuous();
    Serial.println("[sensor] resumed");
}

/* ----------------------------------------------------------------- private -- */

bool TrainerSensor::detect()
{
    _lastDetectMs = millis();

    if (!_wire)
    {
        return false;
    }

    _chip.setBus(_wire);
    /* The library starts at the part's default address; only a moved part needs a
     * write, and that write must not happen on every retry. */
    if (_address != 0x29)
    {
        _chip.setAddress(_address);
    }
    /* The boot wait and the configuration write are the only blocking parts, and
     * both are bounded: 1 s is many times the part's boot time. */
    _chip.setTimeout(1000);

    _modelId = _chip.readReg16Bit(VL53L4CD::IDENTIFICATION__MODEL_ID);

    if (_modelId == VL53L4CD_MODEL_ID && _chip.init(true))
    {
        _chip.setTimeout(100);
        _chip.setRangeTiming(TIMING_BUDGET_MS, _periodMs);
        _chip.startContinuous();
        _present = true;
        _mode = Mode::continuous;
        _suspended = false;
        _lastSampleMs = 0;
        Serial.printf("[sensor] found %s (model 0x%04X), %s, %u ms between samples\n",
                      modelName(), _modelId, modeName(), _periodMs);
        return true;
    }

    _present = false;
    _mode = Mode::absent;
    Serial.printf("[sensor] nothing usable at 0x%02X (model id 0x%04X, init %s)\n", _address,
                  _modelId, (_modelId == VL53L4CD_MODEL_ID) ? "failed" : "not wanted");
    return false;
}

bool TrainerSensor::sample()
{
    /* read(false) does not wait for a sample: dataReady() already said one is
     * there. It also clears the interrupt. */
    const uint16_t range = _chip.read(false);
    const uint8_t status = _chip.ranging_data.range_status;

    _status = status;
    _rawRangeMm = (float)range;
    if (status == 0 && range > 0)
    {
        _rangeMm = (float)range;
        _goodSamples++;
    }
    else
    {
        /* A sample the chip rejects is not a distance: declare it invalid so the
         * maths skips it, and let the state service report the reason. */
        _rangeMm = NAN;
        _badSamples++;
    }
    _lastSampleMs = millis();

    return true;
}
