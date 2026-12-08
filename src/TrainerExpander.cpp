#include "TrainerExpander.h"

/* Vendor register addresses, kept by name so the demo's code can be compared
 * line by line. */
static const uint8_t TCA_INPUT_REG = 0x00;
static const uint8_t TCA_OUTPUT_REG = 0x01;
static const uint8_t TCA_POLARITY_REG = 0x02;
static const uint8_t TCA_CONFIG_REG = 0x03;

bool TrainerExpander::begin(TwoWire &wire, uint8_t address)
{
    _wire = &wire;
    _address = address;
    _present = false;

    /* TwoWire::beginTransmission returns a size_t count, not a success flag, so the
     * only meaningful probe is endTransmission's error code. */
    _wire->beginTransmission(_address);
    if (_wire->endTransmission() != 0)
    {
        Serial.printf("[expander] no answer at 0x%02X\n", _address);
        return false;
    }

    /* Polarity: no inversion. Configuration: all eight pins as outputs - the
     * vendor demo calls TCA9554PWR_Init(0x00) and that is exactly this. Output
     * register to zero first, so the panel, the touch controller and the card's
     * D3 line are all held low while the rest of the boot runs, the way the
     * vendor's boot order has it. */
    uint8_t value = 0;
    if (!writeReg(TCA_OUTPUT_REG, 0x00) ||
        !writeReg(TCA_POLARITY_REG, 0x00) ||
        !writeReg(TCA_CONFIG_REG, 0x00) ||
        !readReg(TCA_OUTPUT_REG, value))
    {
        Serial.printf("[expander] 0x%02X answered but did not take its configuration\n", _address);
        return false;
    }

    _out = value;
    _present = true;
    Serial.printf("[expander] TCA9554 at 0x%02X, outputs 0x%02X\n", _address, _out);
    return true;
}

bool TrainerExpander::readReg(uint8_t reg, uint8_t &value)
{
    if (_wire == nullptr)
    {
        return false;
    }
    _wire->beginTransmission(_address);
    _wire->write(reg);
    if (_wire->endTransmission(false) != 0)
    {
        _failures++;
        return false;
    }
    if (_wire->requestFrom((int)_address, 1) != 1)
    {
        _failures++;
        return false;
    }
    value = (uint8_t)_wire->read();
    return true;
}

bool TrainerExpander::writeReg(uint8_t reg, uint8_t value)
{
    if (_wire == nullptr)
    {
        return false;
    }
    _wire->beginTransmission(_address);
    _wire->write(reg);
    _wire->write(value);
    if (_wire->endTransmission() != 0)
    {
        _failures++;
        return false;
    }
    return true;
}

bool TrainerExpander::setPin(uint8_t pin, bool level)
{
    if (pin < 1 || pin > 8)
    {
        return false;
    }
    const uint8_t mask = (uint8_t)(1u << (pin - 1));
    uint8_t next = _out;
    if (level)
    {
        next |= mask;
    }
    else
    {
        next &= (uint8_t)~mask;
    }
    if (!writeReg(TCA_OUTPUT_REG, next))
    {
        return false;
    }
    _out = next;
    return true;
}

bool TrainerExpander::getPin(uint8_t pin, bool &level)
{
    if (pin < 1 || pin > 8)
    {
        return false;
    }
    /* The input register is the pin level whatever the pin's direction was set
     * to, which is what a read-back of an output must use. */
    uint8_t value = 0;
    if (!readReg(TCA_INPUT_REG, value))
    {
        return false;
    }
    level = (value & (uint8_t)(1u << (pin - 1))) != 0;
    return true;
}

bool TrainerExpander::setDirection(uint8_t pin, bool input)
{
    if (pin < 1 || pin > 8)
    {
        return false;
    }
    uint8_t config = 0;
    if (!readReg(TCA_CONFIG_REG, config))
    {
        return false;
    }
    const uint8_t mask = (uint8_t)(1u << (pin - 1));
    if (input)
    {
        config |= mask;
    }
    else
    {
        config &= (uint8_t)~mask;
    }
    return writeReg(TCA_CONFIG_REG, config);
}

bool TrainerExpander::pulse(uint8_t pin, uint16_t lowMs, uint16_t settleMs, bool idleLevel)
{
    if (!setPin(pin, !idleLevel))
    {
        return false;
    }
    delay(lowMs);
    if (!setPin(pin, idleLevel))
    {
        return false;
    }
    delay(settleMs);
    return true;
}
