/*
 *   TrainerShockDecode -- decode one OOK remote press into its transmitter identity.
 *
 *   The remote paired to a Type 1 collar sends the CaiXianlin-shaped frame: a long
 *   preamble, 40 bits (MSB first), and a byte-sum checksum. The bit is a 1 when the
 *   high pulse is longer than 500 us. The ID is stored in on-air byte order, the
 *   same order the CaiXianlin encoder in TrainerShockFrames.h writes, so a sniffed
 *   ID can be sent back without a conversion.
 *
 *   No hardware here: the RMT RX task feeds raw segments, a host test feeds the
 *   encoder's symbols.
 */

#pragma once

#include <cstdint>
#include <cstring>

namespace shock
{
    namespace sniff
    {
        struct Result
        {
            uint16_t id = 0; /* on-air byte order, high byte first */
            uint8_t channel = 0;
            uint8_t mode = 0; /* 1 shock, 2 vibrate, 3 beep */
            uint8_t power = 0;
        };

        class Type1Decoder
        {
        public:
            void reset()
            {
                _state = State::WaitHigh;
                _hasPending = false;
                _bit = 0;
                _highUs = 0;
                std::memset(_buf, 0, sizeof(_buf));
            }

            const Result &result() const { return _result; }

            /* Feed one level segment. Returns true when this segment completes a valid frame. */
            bool feed(bool level, uint32_t durationUs)
            {
                if (durationUs == 0)
                {
                    return false;
                }
                if (_hasPending && level == _pendingLevel)
                {
                    _pendingUs += durationUs;
                    return false;
                }
                bool done = false;
                if (_hasPending)
                {
                    done = process(_pendingLevel, _pendingUs);
                }
                _pendingLevel = level;
                _pendingUs = durationUs;
                _hasPending = true;
                return done;
            }

            /* Process the last buffered segment (the end of a burst arrives with no next edge). */
            bool flush()
            {
                if (!_hasPending)
                {
                    return false;
                }
                const bool done = process(_pendingLevel, _pendingUs);
                _hasPending = false;
                return done;
            }

        private:
            enum class State : uint8_t
            {
                WaitHigh,
                WaitLow,
                Bits,
            };

            bool process(bool level, uint32_t durationUs)
            {
                if (_state == State::WaitHigh)
                {
                    if (level && durationUs >= 1100 && durationUs <= 1900)
                    {
                        _state = State::WaitLow;
                    }
                    return false;
                }
                if (_state == State::WaitLow)
                {
                    if (!level && durationUs >= 400 && durationUs <= 1000)
                    {
                        _state = State::Bits;
                        _bit = 0;
                        _highUs = 0;
                        std::memset(_buf, 0, sizeof(_buf));
                    }
                    else if (level && durationUs >= 1100 && durationUs <= 1900)
                    {
                        _state = State::WaitLow;
                    }
                    else
                    {
                        _state = State::WaitHigh;
                    }
                    return false;
                }

                /* Bits: high pulse stores its width, the low pulse decides 0 or 1. */
                if (level)
                {
                    _highUs = durationUs;
                    return false;
                }
                if (_highUs == 0)
                {
                    _state = State::WaitHigh;
                    return false;
                }
                const uint32_t high = _highUs;
                _highUs = 0;
                if (high >= 500)
                {
                    _buf[_bit >> 3] |= (uint8_t)(1u << (7u - (_bit & 7u)));
                }
                ++_bit;
                if (_bit < 40)
                {
                    return false;
                }

                _state = State::WaitHigh;
                uint8_t sum = 0;
                for (uint8_t i = 0; i < 4; ++i)
                {
                    sum = (uint8_t)(sum + _buf[i]);
                }
                const uint8_t mode = (uint8_t)(_buf[2] & 0x0F);
                const uint8_t channel = (uint8_t)(_buf[2] >> 4);
                if (sum != _buf[4] || mode < 1 || mode > 3 || channel > 2 || _buf[3] > 99)
                {
                    return false;
                }
                _result.id = (uint16_t)(((uint16_t)_buf[0] << 8) | _buf[1]);
                _result.channel = channel;
                _result.mode = mode;
                _result.power = _buf[3];
                return true;
            }

            State _state = State::WaitHigh;
            bool _hasPending = false;
            bool _pendingLevel = false;
            uint32_t _pendingUs = 0;
            uint32_t _highUs = 0;
            uint8_t _buf[5] = {};
            uint8_t _bit = 0;
            Result _result;
        };
    } // namespace sniff
} // namespace shock
