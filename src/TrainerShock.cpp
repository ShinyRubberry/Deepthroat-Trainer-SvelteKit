/*
 *   TrainerShock -- the RMT transmitter half. The frame builders live in
 *   TrainerShockFrames.h so they can be tested on a PC.
 */

#include "TrainerShock.h"

#include <ArduinoJson.h>
#include <soc/soc_caps.h>

namespace shock
{

    void TrainerShock::begin(int pin)
    {
        _pin = pin;
        if (_queue == nullptr)
        {
            _queue = xQueueCreate(8, sizeof(Command));
        }

#if SOC_RMT_SUPPORTED
        rmt_tx_channel_config_t channelConfig = {};
        channelConfig.gpio_num = (gpio_num_t)pin;
        channelConfig.clk_src = RMT_CLK_SRC_DEFAULT;
        channelConfig.resolution_hz = 1000000; /* one tick is one microsecond */
        channelConfig.mem_block_symbols = SOC_RMT_MEM_WORDS_PER_CHANNEL;
        channelConfig.trans_queue_depth = 2;

        esp_err_t err = rmt_new_tx_channel(&channelConfig, &_channel);
        if (err != ESP_OK)
        {
            noteReason("rmt channel failed");
            Serial.printf("[shock] rmt_new_tx_channel(%d) failed: %s\n", pin, esp_err_to_name(err));
            return;
        }

        rmt_copy_encoder_config_t encoderConfig = {};
        err = rmt_new_copy_encoder(&encoderConfig, &_encoder);
        if (err != ESP_OK)
        {
            noteReason("rmt encoder failed");
            Serial.printf("[shock] rmt_new_copy_encoder failed: %s\n", esp_err_to_name(err));
            return;
        }

        err = rmt_enable(_channel);
        if (err != ESP_OK)
        {
            noteReason("rmt enable failed");
            Serial.printf("[shock] rmt_enable failed: %s\n", esp_err_to_name(err));
            return;
        }

        _txConfig.loop_count = 0;
        _txConfig.flags.eot_level = 0; /* the line rests low: no carrier, no output */
        _txConfig.flags.queue_nonblocking = 0;

        _ready = true;
        Serial.printf("[shock] 433 MHz output on GPIO%d, %u symbols per frame max\n", pin,
                      (unsigned)kMaxSymbols);
#else
        noteReason("no rmt on this chip");
        Serial.println("[shock] this chip has no RMT transmitter");
#endif

        if (_task == nullptr)
        {
            xTaskCreatePinnedToCore(taskEntry, "shock", 3072, this, 4, &_task, 0);
        }
    }

    void TrainerShock::applyConfig(const Config &cfg)
    {
        const bool wasEnabled = _cfg.enabled;
        _cfg = cfg;
        if (wasEnabled && !cfg.enabled && _ready)
        {
            Command stop;
            stop.cmd = Cmd::Stop;
            xQueueSend(_queue, &stop, 0);
        }
    }

    int TrainerShock::fire(Cmd cmd, uint8_t intensity, uint16_t durationMs, String &why)
    {
        if (!_ready)
        {
            why = "radio not ready";
            ++_rejects;
            return 503;
        }

        if (cmd == Cmd::Stop)
        {
            stopAll();
            return 0;
        }

        if (!_cfg.enabled)
        {
            why = "shock output is off";
            ++_rejects;
            noteReason("disabled");
            return 409;
        }

        if (cmd == Cmd::Sound)
        {
            intensity = 0;
        }
        if (intensity > _cfg.max_intensity)
        {
            intensity = _cfg.max_intensity;
        }

        if (durationMs < 50)
        {
            durationMs = 50;
        }
        if (durationMs > _cfg.max_duration_ms)
        {
            durationMs = _cfg.max_duration_ms;
        }
        if (durationMs > kHardMaxDurationMs)
        {
            durationMs = kHardMaxDurationMs;
        }

        const uint32_t now = millis();
        if (_lastAcceptMs != 0 && (now - _lastAcceptMs) < _cfg.min_gap_ms)
        {
            why = "too soon after the last command";
            ++_rejects;
            noteReason("rate limited");
            return 429;
        }

        Command command;
        command.cmd = cmd;
        command.intensity = intensity;
        command.durationMs = durationMs;

        if (xQueueSend(_queue, &command, pdMS_TO_TICKS(20)) != pdTRUE)
        {
            why = "radio busy";
            ++_rejects;
            noteReason("queue full");
            return 503;
        }

        _lastAcceptMs = millis();
        return 0;
    }

    void TrainerShock::stopAll()
    {
        if (!_ready)
        {
            return;
        }
        /* Drop what is pending, then queue the stop. Only the task touches the channel,
         * so a stop can never collide with a frame that is being shifted out. */
        xQueueReset(_queue);
        Command stop;
        stop.cmd = Cmd::Stop;
        xQueueSend(_queue, &stop, pdMS_TO_TICKS(50));
    }

    void TrainerShock::taskEntry(void *arg)
    {
        static_cast<TrainerShock *>(arg)->taskMain();
    }

    void TrainerShock::taskMain()
    {
        for (;;)
        {
            Command current;
            if (xQueueReceive(_queue, &current, portMAX_DELAY) != pdTRUE)
            {
                continue;
            }

            bool again = true;
            while (again)
            {
                again = false;

                if (!_ready)
                {
                    break;
                }

                if (current.cmd == Cmd::Stop || !_cfg.enabled)
                {
                    _active = false;
                    sendTerminator();
                    break;
                }

                Symbol frame[kMaxSymbols];
                const size_t count =
                    frames::build(_cfg.model, _cfg.id, _cfg.channel, current.cmd, current.intensity,
                                  frame, kMaxSymbols);
                if (count == 0)
                {
                    noteReason("unknown command");
                    break;
                }

                const uint32_t end = millis() + current.durationMs;
                Command next;
                bool haveNext = false;

                _active = true;
                while (transmit(frame, count) && (int32_t)(millis() - end) < 0)
                {
                    if (xQueueReceive(_queue, &next, 0) == pdTRUE)
                    {
                        haveNext = true;
                        break;
                    }
                }
                _active = false;

                /* Every command ends with a zero intensity frame, so a finished command and
                 * an interrupted one both leave the receiver silent. */
                sendTerminator();

                if (haveNext)
                {
                    current = next;
                    again = true;
                }
            }
        }
    }

    bool TrainerShock::transmit(const Symbol *symbols, size_t count)
    {
        if (!_ready || symbols == nullptr || count == 0 || count > kMaxSymbols)
        {
            return false;
        }

        rmt_symbol_word_t words[kMaxSymbols];
        for (size_t i = 0; i < count; ++i)
        {
            words[i].duration0 = symbols[i].high;
            words[i].level0 = 1;
            words[i].duration1 = symbols[i].low;
            words[i].level1 = 0;
        }

        esp_err_t err =
            rmt_transmit(_channel, _encoder, words, count * sizeof(rmt_symbol_word_t), &_txConfig);
        if (err != ESP_OK)
        {
            noteReason("transmit failed");
            return false;
        }

        err = rmt_tx_wait_all_done(_channel, 200);
        if (err != ESP_OK)
        {
            noteReason("transmit timeout");
            /* A stalled channel is recovered by a disable/enable cycle; a torn frame is
             * not worth repeating, so the command ends here. */
            rmt_disable(_channel);
            rmt_enable(_channel);
            return false;
        }

        ++_frames;
        return true;
    }

    void TrainerShock::sendTerminator()
    {
        if (!_ready)
        {
            return;
        }
        Symbol frame[kMaxSymbols];
        const size_t count =
            frames::build(_cfg.model, _cfg.id, _cfg.channel, Cmd::Vibrate, 0, frame, kMaxSymbols);
        if (count == 0)
        {
            return;
        }
        /* 300 ms of zero intensity, the window OpenShock uses. The loop bound keeps a
         * broken transmitter from spinning here. */
        const uint32_t end = millis() + 300;
        for (int i = 0; i < 12 && (int32_t)(millis() - end) < 0; ++i)
        {
            if (!transmit(frame, count))
            {
                return;
            }
        }
    }

    void TrainerShock::noteReason(const char *why)
    {
        snprintf(_lastReason, sizeof(_lastReason), "%s", (why != nullptr) ? why : "");
    }

    String TrainerShock::statusJson()
    {
        JsonDocument doc;
        doc["enabled"] = _cfg.enabled;
        doc["model"] = modelName(_cfg.model);
        doc["id"] = _cfg.id;
        doc["channel"] = _cfg.channel;
        doc["max_intensity"] = _cfg.max_intensity;
        doc["max_duration_ms"] = _cfg.max_duration_ms;
        doc["min_gap_ms"] = _cfg.min_gap_ms;
        doc["pin"] = _pin;
        doc["ready"] = _ready;
        doc["active"] = _active;
        doc["frames"] = _frames;
        doc["rejects"] = _rejects;
        doc["last_reason"] = _lastReason;

        String out;
        serializeJson(doc, out);
        return out;
    }

} // namespace shock
