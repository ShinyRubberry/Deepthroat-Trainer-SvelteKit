/*
 *   TrainerShockFrames -- the 433 MHz frame builders, with no ESP32 dependency.
 *
 *   A receiver family decides the frame: the pulse lengths, the bit order, the fields
 *   and the checksums all come from the transmitter that ships with that family's
 *   shocker. These builders are a port of OpenShock's encoders, and OpenShock's own
 *   host tests are the reference: test/host/test_frames.cpp repeats their assertions
 *   bit for bit, so a change here that alters what goes on air fails a test.
 *
 *   A symbol carries the carrier-on time in `high` and the carrier-on time's following
 *   silence in `low`. Nothing here touches a pin, so this header builds on a PC.
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace shock
{

    /* The receiver family. It cannot be detected; it is what the shocker answers to. */
    enum class Model : uint8_t
    {
        CaiXianlin = 0,
        Petrainer = 1,
        Petrainer998DR = 2,
        T330 = 3,
        D80 = 4,
    };

    enum class Cmd : uint8_t
    {
        Shock = 0,
        Vibrate = 1,
        Sound = 2,
        Stop = 3,
    };

    /* The longest frame is CaiXianlin's 44 symbols; one spare keeps the bound simple. */
    constexpr size_t kMaxSymbols = 48;

    struct Symbol
    {
        uint16_t high;
        uint16_t low;
    };

    /* Case-blind compare, so the same text works from JSON, from a URL and from a shell. */
    inline bool iequals(const char *a, const char *b)
    {
        if (a == nullptr || b == nullptr)
        {
            return false;
        }
        while (*a != '\0' && *b != '\0')
        {
            char ca = *a;
            char cb = *b;
            if (ca >= 'A' && ca <= 'Z')
            {
                ca = (char)(ca + 32);
            }
            if (cb >= 'A' && cb <= 'Z')
            {
                cb = (char)(cb + 32);
            }
            if (ca != cb)
            {
                return false;
            }
            ++a;
            ++b;
        }
        return *a == '\0' && *b == '\0';
    }

    inline bool modelFromName(const char *name, Model &out)
    {
        if (name == nullptr)
        {
            return false;
        }
        if (iequals(name, "caixianlin"))
        {
            out = Model::CaiXianlin;
        }
        else if (iequals(name, "petrainer"))
        {
            out = Model::Petrainer;
        }
        else if (iequals(name, "petrainer998dr") || iequals(name, "998dr"))
        {
            out = Model::Petrainer998DR;
        }
        else if (iequals(name, "t330") || iequals(name, "wellturnt330"))
        {
            out = Model::T330;
        }
        else if (iequals(name, "d80"))
        {
            out = Model::D80;
        }
        else
        {
            return false;
        }
        return true;
    }

    inline const char *modelName(Model model)
    {
        switch (model)
        {
        case Model::CaiXianlin:
            return "caixianlin";
        case Model::Petrainer998DR:
            return "petrainer998dr";
        case Model::T330:
            return "t330";
        case Model::D80:
            return "d80";
        case Model::Petrainer:
        default:
            return "petrainer";
        }
    }

    inline bool cmdFromName(const char *name, Cmd &out)
    {
        if (name == nullptr)
        {
            return false;
        }
        if (iequals(name, "stop"))
        {
            out = Cmd::Stop;
        }
        else if (iequals(name, "shock"))
        {
            out = Cmd::Shock;
        }
        else if (iequals(name, "vibrate"))
        {
            out = Cmd::Vibrate;
        }
        else if (iequals(name, "sound") || iequals(name, "beep"))
        {
            out = Cmd::Sound;
        }
        else
        {
            return false;
        }
        return true;
    }

    inline const char *cmdName(Cmd cmd)
    {
        switch (cmd)
        {
        case Cmd::Stop:
            return "stop";
        case Cmd::Vibrate:
            return "vibrate";
        case Cmd::Sound:
            return "sound";
        case Cmd::Shock:
        default:
            return "shock";
        }
    }

    namespace frames
    {

        /* One bit of a family's frame: how long the carrier is on, how long it is off. */
        struct Timing
        {
            uint16_t preambleHigh;
            uint16_t preambleLow;
            uint16_t oneHigh;
            uint16_t oneLow;
            uint16_t zeroHigh;
            uint16_t zeroLow;
            uint16_t postambleHigh;
            uint16_t postambleLow;
            bool hasPostamble;
        };

        inline Timing timingFor(Model model)
        {
            switch (model)
            {
            case Model::CaiXianlin:
                /* This family has no postamble symbol: the frame ends in three zero bits. */
                return {1400, 750, 750, 250, 250, 750, 0, 0, false};
            case Model::Petrainer998DR:
                return {1500, 750, 750, 250, 250, 750, 250, 3750, true};
            case Model::T330:
                return {960, 790, 220, 980, 220, 580, 220, 135, true};
            case Model::D80:
                return {1900, 4000, 900, 300, 300, 900, 200, 2200, true};
            case Model::Petrainer:
            default:
                return {750, 750, 200, 1500, 200, 750, 200, 7000, true};
            }
        }

        /* MSB of the field first, one symbol per bit, as every one of these remotes does. */
        inline void encodeBits(Symbol *out, uint64_t data, unsigned bits, const Timing &timing)
        {
            for (unsigned i = 0; i < bits; ++i)
            {
                const bool one = ((data >> (bits - 1u - i)) & 1u) != 0;
                out[i].high = one ? timing.oneHigh : timing.zeroHigh;
                out[i].low = one ? timing.oneLow : timing.zeroLow;
            }
        }

        /* The low nibble with its bits reversed: 0b0001 becomes 0b1000. */
        inline uint8_t reverseNibble(uint8_t value)
        {
            static const uint8_t table[16] = {0x0, 0x8, 0x4, 0xC, 0x2, 0xA, 0x6, 0xE,
                                              0x1, 0x9, 0x5, 0xD, 0x3, 0xB, 0x7, 0xF};
            return table[value & 0x0F];
        }

        /* The nibble reversed and then inverted; the 998DR checks its fields this way. */
        inline uint8_t reverseInverseNibble(uint8_t value)
        {
            return (uint8_t)(~reverseNibble(value) & 0x0F);
        }

        /* A plain byte sum over four payload bytes. A sum does not care about byte order,
         * so summing the shifted value is the same as summing the memory image. */
        inline uint8_t sum8(uint32_t value)
        {
            return (uint8_t)((value >> 24) + (value >> 16) + (value >> 8) + value);
        }

        /* The 998DR's and the Petrainer's type number: 0 shock, 1 vibrate, 2 sound. */
        inline uint8_t typeIndex(Cmd cmd)
        {
            switch (cmd)
            {
            case Cmd::Vibrate:
                return 1;
            case Cmd::Sound:
                return 2;
            case Cmd::Shock:
            default:
                return 0;
            }
        }

        /* The T330 names its commands with whole bytes, split over two nibbles. */
        inline uint8_t typeForT330(Cmd cmd)
        {
            switch (cmd)
            {
            case Cmd::Vibrate:
                return 0x72;
            case Cmd::Sound:
                return 0x84;
            case Cmd::Shock:
            default:
                return 0x61;
            }
        }

        /* The CaiXianlin and the D80 use a small type number in a nibble. */
        inline uint8_t typeNumber(Cmd cmd)
        {
            switch (cmd)
            {
            case Cmd::Vibrate:
                return 0x02;
            case Cmd::Sound:
                return 0x03;
            case Cmd::Shock:
            default:
                return 0x01;
            }
        }

        /* Write one frame. Returns the symbol count, or 0 when the command cannot be sent
         * by this family or the buffer is too small. `Stop` is not a frame: a stop is a
         * command of zero intensity, which the caller builds with `Cmd::Vibrate`. */
        inline size_t build(Model model, uint16_t id, uint8_t channel, Cmd cmd, uint8_t intensity,
                           Symbol *out, size_t capacity)
        {
            if (out == nullptr || cmd == Cmd::Stop)
            {
                return 0;
            }

            const Timing timing = timingFor(model);
            uint64_t data = 0;
            unsigned bits = 0;

            /* Several receivers soft lock when a sound command carries an intensity, so
             * sound goes out at zero for every family. */
            if (cmd == Cmd::Sound)
            {
                intensity = 0;
            }
            if (intensity > 100)
            {
                intensity = 100;
            }

            switch (model)
            {
            case Model::Petrainer:
            {
                const uint8_t index = typeIndex(cmd);
                const uint8_t typeVal = (uint8_t)(0x80 | (0x01 << index));
                const uint8_t typeSum = (uint8_t)(~(0x01 | (0x80 >> index)));
                data = ((uint64_t)typeVal << 32) | ((uint64_t)id << 16) | ((uint64_t)intensity << 8) |
                       typeSum;
                bits = 40;
                break;
            }
            case Model::Petrainer998DR:
            {
                const uint8_t index = typeIndex(cmd);
                const uint8_t typeVal = (uint8_t)(1u << index);
                const uint8_t typeInvert = reverseInverseNibble(typeVal);
                const uint8_t channelBits = 0x8; /* CH1; CH2 is 0xF */
                const uint8_t channelInvert = reverseInverseNibble(channelBits);
                data = ((uint64_t)channelBits << 36) | ((uint64_t)typeVal << 32) |
                       ((uint64_t)id << 16) | ((uint64_t)intensity << 8) |
                       ((uint64_t)typeInvert << 4) | channelInvert;
                bits = 40;
                break;
            }
            case Model::CaiXianlin:
            {
                const uint8_t level = (intensity > 99) ? 99 : intensity;
                const uint32_t payload = ((uint32_t)id << 16) | ((uint32_t)(channel & 0x0F) << 12) |
                                         ((uint32_t)(typeNumber(cmd) & 0x0F) << 8) | level;
                const uint8_t checksum = sum8(payload);
                data = (((uint64_t)payload << 8) | checksum) << 3; /* three zero bits end it */
                bits = 43;
                break;
            }
            case Model::T330:
            {
                const uint8_t typeVal = typeForT330(cmd);
                const uint8_t channelBits = (channel == 0) ? 0x0 : 0xE; /* CH1, CH2 */
                data = ((uint64_t)(channelBits & 0x0F) << 36) | ((uint64_t)(typeVal & 0xF0) << 28) |
                       ((uint64_t)id << 16) | ((uint64_t)intensity << 8) |
                       ((uint64_t)(typeVal & 0x0F) << 4) | (uint64_t)(channelBits & 0x0F);
                data <<= 1; /* one zero bit ends the frame */
                bits = 41;
                break;
            }
            case Model::D80:
            default:
            {
                /* Four bits of level, scaled the way the remote scales its 1..99 setting;
                 * a non-zero request never rounds down to off. */
                uint8_t level = 0;
                if (intensity > 0)
                {
                    level = (uint8_t)((intensity * 15) / 100);
                    if (level < 1)
                    {
                        level = 1;
                    }
                }
                uint8_t channelBits = channel & 0x03;
                if (channelBits == 0)
                {
                    channelBits = 1; /* CH1 is 1, CH2 is 2, both is 3 */
                }
                const uint32_t payload = 0x04000000u | ((uint32_t)id << 8) |
                                         ((uint32_t)(typeNumber(cmd) & 0x03) << 6) |
                                         ((uint32_t)channelBits << 4) | (level & 0x0F);
                const uint8_t checksum = sum8(payload);
                data = ((uint64_t)payload << 8) | checksum;
                bits = 40;
                break;
            }
            }

            const size_t needed = 1u + bits + (timing.hasPostamble ? 1u : 0u);
            if (capacity < needed)
            {
                return 0;
            }

            out[0].high = timing.preambleHigh;
            out[0].low = timing.preambleLow;
            encodeBits(out + 1, data, bits, timing);
            if (timing.hasPostamble)
            {
                out[1 + bits].high = timing.postambleHigh;
                out[1 + bits].low = timing.postambleLow;
            }
            return needed;
        }

    } // namespace frames

} // namespace shock
