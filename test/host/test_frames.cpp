/*
 *   Host test for the frame builders. It compiles on a PC with no ESP32 headers, and it
 *   repeats the assertions from OpenShock's own host tests
 *   (components/protocols/host_test/main/test_encoders.cpp and test_caixianlin.cpp), so a
 *   change that alters what goes on air fails here before it reaches the radio.
 *
 *   Build and run:  g++ -std=c++17 -Wall -Wextra -I ../../src test_frames.cpp -o test_frames
 */

#include "TrainerShockDecode.h"
#include "TrainerShockFrames.h"

#include <cstdio>
#include <vector>

using namespace shock;

static int failures = 0;
static int checks = 0;

#define CHECK(cond, fmt, ...)                                                                      \
    do                                                                                             \
    {                                                                                              \
        ++checks;                                                                                  \
        if (!(cond))                                                                               \
        {                                                                                          \
            ++failures;                                                                            \
            std::printf("FAIL %s:%d  " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__);               \
        }                                                                                          \
    } while (0)

/* Decode n symbols back into an integer. Some families differ in the leading pulse, others
 * (Petrainer, T330) hold the leading pulse equal and differ in the gap, so the comparison
 * follows the family's own timing table rather than a guessed threshold. */
static uint64_t decode(const Symbol *symbols, size_t n, const frames::Timing &timing)
{
    uint64_t value = 0;
    for (size_t i = 0; i < n; ++i)
    {
        bool one;
        if (timing.oneHigh != timing.zeroHigh)
        {
            one = symbols[i].high == timing.oneHigh;
        }
        else
        {
            one = symbols[i].low == timing.oneLow;
        }
        value = (value << 1) | (one ? 1u : 0u);
    }
    return value;
}

static void testPetrainer()
{
    const auto timing = frames::timingFor(Model::Petrainer);
    Symbol seq[kMaxSymbols];

    size_t n = frames::build(Model::Petrainer, 0x5A5A, 0, Cmd::Shock, 42, seq, kMaxSymbols);
    CHECK(n == 42, "petrainer symbol count %zu", n);
    CHECK(seq[0].high == 750 && seq[0].low == 750, "petrainer preamble %u/%u", seq[0].high, seq[0].low);
    CHECK(seq[41].high == 200 && seq[41].low == 7000, "petrainer postamble %u/%u", seq[41].high,
          seq[41].low);

    uint64_t tx = decode(seq + 1, 40, timing);
    CHECK(((tx >> 32) & 0xFF) == 0x81, "petrainer shock type 0x%02X", (unsigned)((tx >> 32) & 0xFF));
    CHECK(((tx >> 16) & 0xFFFF) == 0x5A5A, "petrainer id 0x%04X", (unsigned)((tx >> 16) & 0xFFFF));
    CHECK(((tx >> 8) & 0xFF) == 42, "petrainer intensity %u", (unsigned)((tx >> 8) & 0xFF));
    CHECK((tx & 0xFF) == 0x7E, "petrainer shock checksum 0x%02X", (unsigned)(tx & 0xFF));

    frames::build(Model::Petrainer, 0x5A5A, 0, Cmd::Vibrate, 10, seq, kMaxSymbols);
    tx = decode(seq + 1, 40, timing);
    CHECK(((tx >> 32) & 0xFF) == 0x82, "petrainer vibrate type 0x%02X", (unsigned)((tx >> 32) & 0xFF));
    CHECK((tx & 0xFF) == 0xBE, "petrainer vibrate checksum 0x%02X", (unsigned)(tx & 0xFF));

    frames::build(Model::Petrainer, 0x5A5A, 0, Cmd::Sound, 10, seq, kMaxSymbols);
    tx = decode(seq + 1, 40, timing);
    CHECK(((tx >> 32) & 0xFF) == 0x84, "petrainer sound type 0x%02X", (unsigned)((tx >> 32) & 0xFF));
    CHECK((tx & 0xFF) == 0xDE, "petrainer sound checksum 0x%02X", (unsigned)(tx & 0xFF));
    CHECK(((tx >> 8) & 0xFF) == 0, "petrainer sound intensity %u", (unsigned)((tx >> 8) & 0xFF));
}

static void testPetrainer998DR()
{
    const auto timing = frames::timingFor(Model::Petrainer998DR);
    Symbol seq[kMaxSymbols];

    size_t n = frames::build(Model::Petrainer998DR, 0x5A5A, 0, Cmd::Shock, 10, seq, kMaxSymbols);
    CHECK(n == 42, "998dr symbol count %zu", n);
    CHECK(seq[0].high == 1500 && seq[0].low == 750, "998dr preamble %u/%u", seq[0].high, seq[0].low);
    CHECK(seq[41].high == 250 && seq[41].low == 3750, "998dr postamble %u/%u", seq[41].high,
          seq[41].low);

    uint64_t tx = decode(seq + 1, 40, timing);
    CHECK(((tx >> 36) & 0xF) == 0x8, "998dr channel 0x%X", (unsigned)((tx >> 36) & 0xF));
    CHECK(((tx >> 32) & 0xF) == 0x1, "998dr shock type 0x%X", (unsigned)((tx >> 32) & 0xF));
    CHECK(((tx >> 4) & 0xF) == 0x7, "998dr shock type inverted 0x%X", (unsigned)((tx >> 4) & 0xF));
    CHECK((tx & 0xF) == 0xE, "998dr channel inverted 0x%X", (unsigned)(tx & 0xF));

    frames::build(Model::Petrainer998DR, 0x5A5A, 0, Cmd::Vibrate, 10, seq, kMaxSymbols);
    tx = decode(seq + 1, 40, timing);
    CHECK(((tx >> 32) & 0xF) == 0x2, "998dr vibrate type 0x%X", (unsigned)((tx >> 32) & 0xF));
    CHECK(((tx >> 4) & 0xF) == 0xB, "998dr vibrate inverted 0x%X", (unsigned)((tx >> 4) & 0xF));

    frames::build(Model::Petrainer998DR, 0x5A5A, 0, Cmd::Sound, 10, seq, kMaxSymbols);
    tx = decode(seq + 1, 40, timing);
    CHECK(((tx >> 32) & 0xF) == 0x4, "998dr sound type 0x%X", (unsigned)((tx >> 32) & 0xF));
    CHECK(((tx >> 4) & 0xF) == 0xD, "998dr sound inverted 0x%X", (unsigned)((tx >> 4) & 0xF));
}

static void testCaiXianlin()
{
    const auto timing = frames::timingFor(Model::CaiXianlin);
    Symbol seq[kMaxSymbols];

    size_t n = frames::build(Model::CaiXianlin, 0x1234, 5, Cmd::Shock, 42, seq, kMaxSymbols);
    CHECK(n == 44, "caixianlin symbol count %zu", n);
    CHECK(seq[0].high == 1400 && seq[0].low == 750, "caixianlin preamble %u/%u", seq[0].high,
          seq[0].low);

    const uint64_t tx = decode(seq + 1, 43, timing);
    CHECK((tx & 0x7) == 0, "caixianlin three zero bits 0x%llX", (unsigned long long)(tx & 0x7));

    const uint64_t frame = tx >> 3;
    const uint8_t checksum = (uint8_t)(frame & 0xFF);
    const uint32_t payload = (uint32_t)(frame >> 8);
    CHECK(((payload >> 16) & 0xFFFF) == 0x1234, "caixianlin id 0x%04X",
          (unsigned)((payload >> 16) & 0xFFFF));
    CHECK(((payload >> 12) & 0xF) == 5, "caixianlin channel %u", (unsigned)((payload >> 12) & 0xF));
    CHECK(((payload >> 8) & 0xF) == 0x01, "caixianlin shock type 0x%X",
          (unsigned)((payload >> 8) & 0xF));
    CHECK((payload & 0xFF) == 42, "caixianlin intensity %u", (unsigned)(payload & 0xFF));
    CHECK(checksum == frames::sum8(payload), "caixianlin checksum 0x%02X", checksum);

    frames::build(Model::CaiXianlin, 1, 0, Cmd::Vibrate, 200, seq, kMaxSymbols);
    uint64_t vtx = decode(seq + 1, 43, timing);
    uint32_t vpayload = (uint32_t)((vtx >> 3) >> 8);
    CHECK((vpayload & 0xFF) == 99, "caixianlin intensity clamp %u", (unsigned)(vpayload & 0xFF));
    CHECK(((vpayload >> 8) & 0xF) == 0x02, "caixianlin vibrate type 0x%X",
          (unsigned)((vpayload >> 8) & 0xF));

    frames::build(Model::CaiXianlin, 1, 0, Cmd::Sound, 55, seq, kMaxSymbols);
    uint64_t stx = decode(seq + 1, 43, timing);
    uint32_t spayload = (uint32_t)((stx >> 3) >> 8);
    CHECK(((spayload >> 8) & 0xF) == 0x03, "caixianlin sound type 0x%X",
          (unsigned)((spayload >> 8) & 0xF));
    CHECK((spayload & 0xFF) == 0, "caixianlin sound intensity %u", (unsigned)(spayload & 0xFF));
}

static void testT330()
{
    const auto timing = frames::timingFor(Model::T330);
    Symbol seq[kMaxSymbols];

    size_t n = frames::build(Model::T330, 0x5A5A, 0, Cmd::Shock, 10, seq, kMaxSymbols);
    CHECK(n == 43, "t330 symbol count %zu", n);
    CHECK(seq[0].high == 960 && seq[0].low == 790, "t330 preamble %u/%u", seq[0].high, seq[0].low);
    CHECK(seq[42].high == 220 && seq[42].low == 135, "t330 postamble %u/%u", seq[42].high,
          seq[42].low);

    uint64_t tx = decode(seq + 1, 41, timing);
    CHECK((tx & 0x1) == 0, "t330 trailing zero bit");
    uint64_t data = tx >> 1;
    CHECK(((data >> 32) & 0xF) == 0x6, "t330 shock type high 0x%llX", (unsigned long long)((data >> 32) & 0xF));
    CHECK(((data >> 4) & 0xF) == 0x1, "t330 shock type low 0x%llX", (unsigned long long)((data >> 4) & 0xF));
    CHECK(((data >> 16) & 0xFFFF) == 0x5A5A, "t330 id 0x%04X", (unsigned)((data >> 16) & 0xFFFF));
    CHECK(((data >> 8) & 0xFF) == 10, "t330 intensity %u", (unsigned)((data >> 8) & 0xFF));
    CHECK((data & 0xF) == 0, "t330 channel low nibble 0x%llX", (unsigned long long)(data & 0xF));
    CHECK(((data >> 36) & 0xF) == 0, "t330 channel 0x%llX", (unsigned long long)((data >> 36) & 0xF));

    frames::build(Model::T330, 0x5A5A, 0, Cmd::Vibrate, 10, seq, kMaxSymbols);
    tx = decode(seq + 1, 41, timing);
    CHECK((((tx >> 1) >> 32) & 0xF) == 0x7 && (((tx >> 1) >> 4) & 0xF) == 0x2,
          "t330 vibrate type 0x%llX%llX", (unsigned long long)(((tx >> 1) >> 32) & 0xF),
          (unsigned long long)(((tx >> 1) >> 4) & 0xF));

    frames::build(Model::T330, 0x5A5A, 0, Cmd::Sound, 10, seq, kMaxSymbols);
    tx = decode(seq + 1, 41, timing);
    CHECK((((tx >> 1) >> 32) & 0xF) == 0x8 && (((tx >> 1) >> 4) & 0xF) == 0x4,
          "t330 sound type 0x%llX%llX", (unsigned long long)(((tx >> 1) >> 32) & 0xF),
          (unsigned long long)(((tx >> 1) >> 4) & 0xF));
}

static void testD80()
{
    const auto timing = frames::timingFor(Model::D80);
    Symbol seq[kMaxSymbols];

    size_t n = frames::build(Model::D80, 0x5A5A, 0, Cmd::Shock, 100, seq, kMaxSymbols);
    CHECK(n == 42, "d80 symbol count %zu", n);
    CHECK(seq[0].high == 1900 && seq[0].low == 4000, "d80 preamble %u/%u", seq[0].high, seq[0].low);
    CHECK(seq[41].high == 200 && seq[41].low == 2200, "d80 postamble %u/%u", seq[41].high,
          seq[41].low);

    uint64_t tx = decode(seq + 1, 40, timing);
    const uint8_t checksum = (uint8_t)(tx & 0xFF);
    const uint32_t payload = (uint32_t)(tx >> 8);
    CHECK(((payload >> 24) & 0xFF) == 0x04, "d80 leading byte 0x%02X",
          (unsigned)((payload >> 24) & 0xFF));
    CHECK(((payload >> 8) & 0xFFFF) == 0x5A5A, "d80 id 0x%04X", (unsigned)((payload >> 8) & 0xFFFF));
    CHECK(((payload >> 6) & 0x3) == 0x1, "d80 shock type 0x%X", (unsigned)((payload >> 6) & 0x3));
    CHECK(((payload >> 4) & 0x3) == 0x1, "d80 channel 0x%X", (unsigned)((payload >> 4) & 0x3));
    CHECK((payload & 0xF) == 15, "d80 level %u", (unsigned)(payload & 0xF));
    CHECK(checksum == frames::sum8(payload), "d80 checksum 0x%02X", checksum);

    const struct
    {
        uint8_t in;
        uint8_t out;
    } cases[] = {{0, 0}, {1, 1}, {50, 7}, {100, 15}, {107, 15}, {255, 15}};
    for (const auto &c : cases)
    {
        frames::build(Model::D80, 1, 0, Cmd::Vibrate, c.in, seq, kMaxSymbols);
        uint64_t vtx = decode(seq + 1, 40, timing);
        const uint32_t vpayload = (uint32_t)(vtx >> 8);
        CHECK((vpayload & 0xF) == c.out, "d80 intensity %u -> %u (got %u)", c.in, c.out,
              (unsigned)(vpayload & 0xF));
        CHECK(((vpayload >> 6) & 0x3) == 0x2, "d80 vibrate type");
    }

    frames::build(Model::D80, 1, 0, Cmd::Sound, 80, seq, kMaxSymbols);
    uint64_t stx = decode(seq + 1, 40, timing);
    const uint32_t spayload = (uint32_t)(stx >> 8);
    CHECK(((spayload >> 6) & 0x3) == 0x3, "d80 sound type");
    CHECK((spayload & 0xF) == 0, "d80 sound level %u", (unsigned)(spayload & 0xF));
}

static bool feedSymbols(sniff::Type1Decoder &decoder, const Symbol *symbols, size_t n)
{
    bool got = false;
    for (size_t i = 0; i < n; ++i)
    {
        if (decoder.feed(true, symbols[i].high))
        {
            got = true;
        }
        if (decoder.feed(false, symbols[i].low))
        {
            got = true;
        }
    }
    return decoder.flush() || got;
}

static void testType1Decode()
{
    Symbol seq[kMaxSymbols];
    const size_t n = frames::build(Model::CaiXianlin, 0xABCD, 2, Cmd::Shock, 42, seq, kMaxSymbols);
    CHECK(n == 44, "type1 decode frame count %zu", n);

    sniff::Type1Decoder decoder;
    decoder.reset();
    CHECK(feedSymbols(decoder, seq, n), "type1 decode finds a valid frame");
    CHECK(decoder.result().id == 0xABCD, "type1 on-air id 0x%04X", (unsigned)decoder.result().id);
    CHECK(decoder.result().channel == 2, "type1 channel %u", (unsigned)decoder.result().channel);
    CHECK(decoder.result().mode == 1, "type1 shock mode %u", (unsigned)decoder.result().mode);
    CHECK(decoder.result().power == 42, "type1 power %u", (unsigned)decoder.result().power);

    /* A flipped bit breaks the checksum and must not be reported. */
    Symbol broken[kMaxSymbols];
    for (size_t i = 0; i < n; ++i)
    {
        broken[i] = seq[i];
    }
    broken[3].high = (broken[3].high == 750) ? 250 : 750;
    decoder.reset();
    CHECK(!feedSymbols(decoder, broken, n), "type1 decode rejects a bad checksum");

    /* Noise with no preamble is not a frame. */
    decoder.reset();
    for (int i = 0; i < 20; ++i)
    {
        decoder.feed(true, 100);
        decoder.feed(false, 2000);
    }
    CHECK(!decoder.flush(), "type1 decode ignores noise");
}

static void testRejections()
{
    Symbol seq[kMaxSymbols];
    CHECK(frames::build(Model::Petrainer, 1, 0, Cmd::Stop, 10, seq, kMaxSymbols) == 0,
          "stop is not a frame");
    CHECK(frames::build(Model::Petrainer, 1, 0, Cmd::Shock, 10, seq, 8) == 0,
          "small buffer is refused");
    CHECK(frames::build(Model::Petrainer, 1, 0, Cmd::Shock, 10, nullptr, kMaxSymbols) == 0,
          "null buffer is refused");

    Model model = Model::Petrainer;
    CHECK(modelFromName("D80", model) && model == Model::D80, "model name is case blind");
    CHECK(!modelFromName("unknown", model), "unknown model name is refused");
    Cmd cmd = Cmd::Shock;
    CHECK(cmdFromName("vibrate", cmd) && cmd == Cmd::Vibrate, "command name parses");
    CHECK(!cmdFromName("shake", cmd), "unknown command name is refused");
}

int main()
{
    testPetrainer();
    testPetrainer998DR();
    testCaiXianlin();
    testT330();
    testD80();
    testType1Decode();
    testRejections();

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
