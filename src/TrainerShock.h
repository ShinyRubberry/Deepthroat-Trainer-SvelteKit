/*
 *   TrainerShock -- the 433 MHz shock output and the learn receiver.
 *
 *   A raw OOK transmitter module (FS1000A or the like) on one header GPIO, and an
 *   OOK receiver module on another for reading a paired handheld remote. The frame
 *   format is the receiver's, not ours: the builders in TrainerShockFrames.h are a
 *   port of the ones in OpenShock's firmware (github.com/OpenShock/Firmware,
 *   components/protocols), which write the pulse train for each remote family by
 *   hand. The collars we drive are Type 1 (CrashOverride85/collar), sent with the
 *   CaiXianlin timing the builder already carries.
 *
 *   Nothing fires unless it is enabled in the settings. Every request is clamped to
 *   the intensity cap and the duration cap from the settings, and a command is never
 *   allowed to run longer than kHardMaxDurationMs even when the caps are wrong.
 *
 *   A command carries one or more targets (a collar is a remote id plus channel).
 *   Frames for the targets are interleaved over the one duration window, so a role
 *   with several collars reacts at the same time. Every target that was armed gets
 *   the zero-intensity terminator on finish or stop.
 */

#ifndef TrainerShock_h
#define TrainerShock_h

#include <Arduino.h>
#include <driver/rmt_rx.h>
#include <driver/rmt_tx.h>
#include <soc/soc_caps.h>

#include "TrainerShockDecode.h"
#include "TrainerShockFrames.h"

namespace shock
{

    /* No single command runs longer than this, whatever a caller or a setting says. */
    constexpr uint16_t kHardMaxDurationMs = 5000;

    /* One collar address. The channel is CH1..CH3 (0..2). */
    struct Target
    {
        uint16_t id = 1;
        uint8_t channel = 0;
    };

    /* The most collars one request may hit at once. */
    constexpr size_t kMaxTargets = 8;

    struct Config
    {
        bool enabled = false;            /* off until it is switched on by hand */
        Model model = Model::Petrainer;  /* the receiver family */
        uint8_t max_intensity = 30;      /* percent cap, 0..100 */
        uint16_t max_duration_ms = 2000; /* cap on one command */
        uint16_t min_gap_ms = 500;       /* quiet time between two accepted commands */
        uint8_t rx_pin = 2;              /* OOK receiver input, GP2 on the header */
    };

    class TrainerShock
    {
    public:
        void begin(int pin);
        void applyConfig(const Config &cfg);

        /* Queues a command for one or more collars. Returns 0 when it was accepted, or the
         * HTTP status that says why it was not, with the reason in `why`. It does not block
         * on the radio: the task sends it. */
        int fire(const Target *targets, size_t count, Cmd cmd, uint8_t intensity, uint16_t durationMs,
                 String &why);

        /* Listen for one press on a paired remote for up to windowMs. The decoded result is
         * in statusJson() as heard_*; a valid frame ends the listening window. */
        void startLearn(uint32_t windowMs = 15000);
        void cancelLearn();

        /* Drops everything queued and lets the task send the terminators. */
        void stopAll();

        String statusJson();

    private:
        struct Command
        {
            Cmd cmd = Cmd::Stop;
            uint8_t intensity = 0;
            uint16_t durationMs = 0;
            uint8_t count = 0;
            Target targets[kMaxTargets];
        };

        static void taskEntry(void *arg);
        void taskMain();
        static void rxTaskEntry(void *arg);
        void rxTaskMain();
        static bool rxDoneCallback(rmt_channel_handle_t channel,
                                   const rmt_rx_done_event_data_t *edata, void *userData);
        bool transmit(const Symbol *symbols, size_t count);
        void sendTerminator(const Config &config, const Target *targets, size_t count);
        void noteReason(const char *why);
        void armTargets(const Target *targets, size_t count);
        void disarmTargets(const Target *targets, size_t count);

        Config _cfg;
        portMUX_TYPE _configLock = portMUX_INITIALIZER_UNLOCKED;
        bool _ready = false;
        bool _active = false;
        int _pin = -1;

        rmt_channel_handle_t _channel = nullptr;
        rmt_encoder_handle_t _encoder = nullptr;
        rmt_transmit_config_t _txConfig{};

        /* Collars that have a command queued or transmitting, so a stop knows who to silence. */
        Target _armed[kMaxTargets];
        uint8_t _armedCount = 0;

        /* Listening state, shared between the HTTP task and the RX task. */
        portMUX_TYPE _learnLock = portMUX_INITIALIZER_UNLOCKED;
        bool _learnActive = false;
        uint32_t _learnUntilMs = 0;
        bool _heardValid = false;
        uint16_t _heardId = 0;
        uint8_t _heardChannel = 0;
        uint8_t _heardMode = 0;
        uint8_t _heardPower = 0;
        int _rxPinActive = -1;
        rmt_channel_handle_t _rxChannel = nullptr;
        TaskHandle_t _rxTask = nullptr;
        volatile size_t _rxCount = 0;
        sniff::Type1Decoder _decoder;

        uint32_t _frames = 0;
        uint32_t _rejects = 0;
        uint32_t _lastAcceptMs = 0;
        char _lastReason[48] = "";

        QueueHandle_t _queue = nullptr;
        TaskHandle_t _task = nullptr;
    };

} // namespace shock

#endif /* TrainerShock_h */
