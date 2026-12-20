/*
 *   TrainerShock -- the RMT transmitter and receiver halves. The frame builders and the
 *   learn decoder live in headers with no ESP32 dependency so they can be tested on a PC.
 */

#include "TrainerShock.h"

#include <ArduinoJson.h>
#include <soc/soc_caps.h>

#include <cstring>

namespace shock
{

    void TrainerShock::begin(int pin)
    {
        _pin = pin;
        if (_queue == nullptr)
        {
            _queue = xQueueCreate(8, sizeof(Command));
        }
        if (_queue == nullptr)
        {
            noteReason("queue allocation failed");
            return;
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
            if (xTaskCreatePinnedToCore(taskEntry, "shock", 3072, this, 4, &_task, 0) != pdPASS)
            {
                _ready = false;
                noteReason("task creation failed");
            }
        }
        if (_rxTask == nullptr)
        {
            if (xTaskCreatePinnedToCore(rxTaskEntry, "shock_rx", 3072, this, 3, &_rxTask, 0) != pdPASS)
            {
                _rxTask = nullptr;
                noteReason("rx task creation failed");
            }
        }
    }

    void TrainerShock::applyConfig(const Config &cfg)
    {
        portENTER_CRITICAL(&_configLock);
        const Config previous = _cfg;
        _cfg = cfg;
        portEXIT_CRITICAL(&_configLock);
        if (_ready && previous.enabled &&
            (!cfg.enabled || cfg.model != previous.model ||
             cfg.max_intensity < previous.max_intensity ||
             cfg.max_duration_ms < previous.max_duration_ms))
        {
            stopAll();
        }
    }

    int TrainerShock::fire(const Target *targets, size_t count, Cmd cmd, uint8_t intensity,
                           uint16_t durationMs, String &why)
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

        if (targets == nullptr || count == 0)
        {
            why = "no collar";
            ++_rejects;
            return 400;
        }
        if (count > kMaxTargets)
        {
            why = "too many collars";
            ++_rejects;
            return 400;
        }

        portENTER_CRITICAL(&_configLock);
        const Config config = _cfg;
        portEXIT_CRITICAL(&_configLock);
        if (!config.enabled)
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
        if (intensity > config.max_intensity)
        {
            intensity = config.max_intensity;
        }

        if (durationMs < 50)
        {
            durationMs = 50;
        }
        if (durationMs > config.max_duration_ms)
        {
            durationMs = config.max_duration_ms;
        }
        if (durationMs > kHardMaxDurationMs)
        {
            durationMs = kHardMaxDurationMs;
        }

        const uint32_t now = millis();
        if (_lastAcceptMs != 0 && (now - _lastAcceptMs) < config.min_gap_ms)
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
        command.count = (uint8_t)count;
        for (size_t i = 0; i < count; ++i)
        {
            command.targets[i] = targets[i];
        }

        if (xQueueSend(_queue, &command, pdMS_TO_TICKS(20)) != pdTRUE)
        {
            why = "radio busy";
            ++_rejects;
            noteReason("queue full");
            return 503;
        }

        armTargets(command.targets, command.count);
        _lastAcceptMs = millis();
        return 0;
    }

    void TrainerShock::armTargets(const Target *targets, size_t count)
    {
        portENTER_CRITICAL(&_configLock);
        for (size_t i = 0; i < count; ++i)
        {
            bool known = false;
            for (uint8_t j = 0; j < _armedCount; ++j)
            {
                if (_armed[j].id == targets[i].id && _armed[j].channel == targets[i].channel)
                {
                    known = true;
                    break;
                }
            }
            if (!known && _armedCount < kMaxTargets)
            {
                _armed[_armedCount++] = targets[i];
            }
        }
        portEXIT_CRITICAL(&_configLock);
    }

    void TrainerShock::disarmTargets(const Target *targets, size_t count)
    {
        portENTER_CRITICAL(&_configLock);
        for (size_t i = 0; i < count; ++i)
        {
            for (uint8_t j = 0; j < _armedCount; ++j)
            {
                if (_armed[j].id == targets[i].id && _armed[j].channel == targets[i].channel)
                {
                    for (uint8_t k = j; k + 1 < _armedCount; ++k)
                    {
                        _armed[k] = _armed[k + 1];
                    }
                    --_armedCount;
                    break;
                }
            }
        }
        portEXIT_CRITICAL(&_configLock);
    }

    void TrainerShock::startLearn(uint32_t windowMs)
    {
        portENTER_CRITICAL(&_learnLock);
        _learnActive = true;
        _learnUntilMs = millis() + windowMs;
        _heardValid = false;
        _heardId = 0;
        _heardChannel = 0;
        _heardMode = 0;
        _heardPower = 0;
        portEXIT_CRITICAL(&_learnLock);
    }

    void TrainerShock::cancelLearn()
    {
        portENTER_CRITICAL(&_learnLock);
        _learnActive = false;
        _heardValid = false;
        _heardId = 0;
        _heardChannel = 0;
        _heardMode = 0;
        _heardPower = 0;
        portEXIT_CRITICAL(&_learnLock);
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

                portENTER_CRITICAL(&_configLock);
                const Config config = _cfg;
                portEXIT_CRITICAL(&_configLock);

                if (current.cmd == Cmd::Stop)
                {
                    Target armed[kMaxTargets];
                    uint8_t armedCount = 0;
                    portENTER_CRITICAL(&_configLock);
                    armedCount = _armedCount;
                    for (uint8_t i = 0; i < armedCount; ++i)
                    {
                        armed[i] = _armed[i];
                    }
                    _armedCount = 0;
                    portEXIT_CRITICAL(&_configLock);
                    _active = false;
                    if (armedCount > 0)
                    {
                        sendTerminator(config, armed, armedCount);
                    }
                    break;
                }

                if (current.count == 0 || !config.enabled)
                {
                    _active = false;
                    sendTerminator(config, current.targets, current.count);
                    disarmTargets(current.targets, current.count);
                    break;
                }

                const uint32_t end =
                    millis() + min((uint32_t)current.durationMs, (uint32_t)config.max_duration_ms);
                Command next;
                bool haveNext = false;
                bool stopSending = false;

                _active = true;
                while (!stopSending && (int32_t)(millis() - end) < 0)
                {
                    for (uint8_t t = 0; t < current.count; ++t)
                    {
                        Symbol frame[kMaxSymbols];
                        const size_t count = frames::build(
                            config.model, current.targets[t].id, current.targets[t].channel,
                            current.cmd, min(current.intensity, config.max_intensity), frame,
                            kMaxSymbols);
                        if (count == 0)
                        {
                            noteReason("unknown command");
                            stopSending = true;
                            break;
                        }
                        if (!transmit(frame, count))
                        {
                            stopSending = true;
                            break;
                        }
                        if (xQueueReceive(_queue, &next, 0) == pdTRUE)
                        {
                            haveNext = true;
                            stopSending = true;
                            break;
                        }
                        if ((int32_t)(millis() - end) >= 0)
                        {
                            break;
                        }
                    }
                }
                _active = false;

                /* Every collar that was sent a frame gets a zero intensity frame, so both a
                 * finished command and an interrupted one leave the receiver silent. */
                sendTerminator(config, current.targets, current.count);
                disarmTargets(current.targets, current.count);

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

    void TrainerShock::sendTerminator(const Config &config, const Target *targets, size_t count)
    {
        if (!_ready || targets == nullptr || count == 0)
        {
            return;
        }
        /* 300 ms of zero intensity, the window OpenShock uses, shared by every target
         * that was armed. The round bound keeps a broken transmitter from spinning here. */
        const uint32_t end = millis() + 300;
        for (int round = 0; round < 12 && (int32_t)(millis() - end) < 0; ++round)
        {
            for (size_t t = 0; t < count; ++t)
            {
                Symbol frame[kMaxSymbols];
                const size_t symbols =
                    frames::build(config.model, targets[t].id, targets[t].channel, Cmd::Vibrate, 0,
                                  frame, kMaxSymbols);
                if (symbols == 0 || !transmit(frame, symbols))
                {
                    return;
                }
                if ((int32_t)(millis() - end) >= 0)
                {
                    return;
                }
            }
        }
    }

    void TrainerShock::rxTaskEntry(void *arg)
    {
        static_cast<TrainerShock *>(arg)->rxTaskMain();
    }

    bool TrainerShock::rxDoneCallback(rmt_channel_handle_t channel,
                                      const rmt_rx_done_event_data_t *edata, void *userData)
    {
        (void)channel;
        TrainerShock *self = static_cast<TrainerShock *>(userData);
        self->_rxCount = edata->num_symbols;
        BaseType_t woken = pdFALSE;
        if (self->_rxTask != nullptr)
        {
            vTaskNotifyGiveFromISR(self->_rxTask, &woken);
        }
        return woken == pdTRUE;
    }

    void TrainerShock::rxTaskMain()
    {
        bool wasLearning = false;
        bool rxArmed = false;
#if SOC_RMT_SUPPORTED
        static rmt_symbol_word_t words[192]; /* 4 x 48: three repeats of a frame fit */
#endif
        for (;;)
        {
            portENTER_CRITICAL(&_configLock);
            uint8_t wantedPin = _cfg.rx_pin;
            portEXIT_CRITICAL(&_configLock);
            if ((int)wantedPin == _pin)
            {
                wantedPin = 0xFF; /* never listen on the transmitter pin */
            }

            if ((int)wantedPin != _rxPinActive)
            {
#if SOC_RMT_SUPPORTED
                if (_rxChannel != nullptr)
                {
                    rmt_disable(_rxChannel);
                    rmt_del_channel(_rxChannel);
                    _rxChannel = nullptr;
                }
                _rxPinActive = (int)wantedPin;
                if (_rxPinActive >= 0)
                {
                    rmt_rx_channel_config_t rxChannelConfig = {};
                    rxChannelConfig.gpio_num = (gpio_num_t)_rxPinActive;
                    rxChannelConfig.clk_src = RMT_CLK_SRC_DEFAULT;
                    rxChannelConfig.resolution_hz = 1000000; /* one tick is one microsecond */
                    rxChannelConfig.mem_block_symbols = SOC_RMT_MEM_WORDS_PER_CHANNEL;
                    esp_err_t err = rmt_new_rx_channel(&rxChannelConfig, &_rxChannel);
                    if (err == ESP_OK)
                    {
                        rmt_rx_event_callbacks_t callbacks = {};
                        callbacks.on_recv_done = rxDoneCallback;
                        err = rmt_rx_register_event_callbacks(_rxChannel, &callbacks, this);
                    }
                    if (err == ESP_OK)
                    {
                        err = rmt_enable(_rxChannel);
                    }
                    if (err != ESP_OK)
                    {
                        Serial.printf("[shock] rx pin %d failed: %s\n", _rxPinActive,
                                      esp_err_to_name(err));
                        if (_rxChannel != nullptr)
                        {
                            rmt_del_channel(_rxChannel);
                            _rxChannel = nullptr;
                        }
                    }
                    else
                    {
                        Serial.printf("[shock] 433 MHz learn receiver on GPIO%d\n", _rxPinActive);
                    }
                }
#endif
                _decoder.reset();
                rxArmed = false;
            }

            bool learning = false;
            portENTER_CRITICAL(&_learnLock);
            if (_learnActive)
            {
                if ((int32_t)(millis() - _learnUntilMs) >= 0)
                {
                    _learnActive = false;
                }
                else
                {
                    learning = true;
                }
            }
            portEXIT_CRITICAL(&_learnLock);

            if (learning && !wasLearning)
            {
                _decoder.reset();
            }
            wasLearning = learning;

#if SOC_RMT_SUPPORTED
            if (_rxChannel == nullptr)
            {
                vTaskDelay(pdMS_TO_TICKS(100));
                continue;
            }

            /* Keep one receive job armed while the channel exists; rmt_receive() only starts
             * it, the done callback wakes this task with the symbol count. */
            if (!rxArmed)
            {
                rmt_receive_config_t rxConfig = {};
                rxConfig.signal_range_min_ns = 1000;
                rxConfig.signal_range_max_ns = 30 * 1000 * 1000; /* a burst ends after 30 ms idle */
                std::memset(words, 0, sizeof(words));
                esp_err_t err = rmt_receive(_rxChannel, words, sizeof(words), &rxConfig);
                if (err != ESP_OK)
                {
                    noteReason("rx failed");
                    vTaskDelay(pdMS_TO_TICKS(100));
                    continue;
                }
                rxArmed = true;
            }

            if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100)) == 0)
            {
                continue;
            }
            rxArmed = false;
            if (!learning)
            {
                continue;
            }

            size_t symbolCount = _rxCount;
            if (symbolCount > sizeof(words) / sizeof(words[0]))
            {
                symbolCount = sizeof(words) / sizeof(words[0]);
            }
            bool got = false;
            for (size_t i = 0; i < symbolCount && !got; ++i)
            {
                if (words[i].duration0 > 0 &&
                    _decoder.feed(words[i].level0 != 0, words[i].duration0))
                {
                    got = true;
                    break;
                }
                if (words[i].duration1 > 0 &&
                    _decoder.feed(words[i].level1 != 0, words[i].duration1))
                {
                    got = true;
                    break;
                }
            }
            if (!got && _decoder.flush())
            {
                got = true;
            }

            if (got)
            {
                const sniff::Result result = _decoder.result();
                portENTER_CRITICAL(&_learnLock);
                _learnActive = false;
                _heardValid = true;
                _heardId = result.id;
                _heardChannel = result.channel;
                _heardMode = result.mode;
                _heardPower = result.power;
                portEXIT_CRITICAL(&_learnLock);
                wasLearning = false;
            }
#else
            vTaskDelay(pdMS_TO_TICKS(100));
#endif
        }
    }

    void TrainerShock::noteReason(const char *why)
    {
        snprintf(_lastReason, sizeof(_lastReason), "%s", (why != nullptr) ? why : "");
    }

    String TrainerShock::statusJson()
    {
        portENTER_CRITICAL(&_configLock);
        const Config config = _cfg;
        portEXIT_CRITICAL(&_configLock);
        portENTER_CRITICAL(&_learnLock);
        const bool learnActive = _learnActive;
        const bool heardValid = _heardValid;
        const uint16_t heardId = _heardId;
        const uint8_t heardChannel = _heardChannel;
        const uint8_t heardMode = _heardMode;
        const uint8_t heardPower = _heardPower;
        portEXIT_CRITICAL(&_learnLock);

        JsonDocument doc;
        doc["enabled"] = config.enabled;
        doc["model"] = modelName(config.model);
        doc["rx_pin"] = config.rx_pin;
        doc["max_intensity"] = config.max_intensity;
        doc["max_duration_ms"] = config.max_duration_ms;
        doc["min_gap_ms"] = config.min_gap_ms;
        doc["pin"] = _pin;
        doc["ready"] = _ready;
        doc["active"] = _active;
        doc["frames"] = _frames;
        doc["rejects"] = _rejects;
        doc["last_reason"] = _lastReason;
        doc["learn_active"] = learnActive;
        doc["heard_valid"] = heardValid;
        doc["heard_id"] = heardId;
        doc["heard_channel"] = heardChannel;
        doc["heard_mode"] = heardMode;
        doc["heard_power"] = heardPower;

        String out;
        serializeJson(doc, out);
        return out;
    }

} // namespace shock
