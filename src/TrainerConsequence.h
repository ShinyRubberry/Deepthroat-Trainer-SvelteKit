/*
 *   The consequence domain: the semantic actions the trainer can request (warn,
 *   punish, reward, stop), the safety envelope around them, and the seam to the
 *   outputs that deliver them (today the 433 MHz shock collars, later other
 *   hardware). Pure C++ so it can be driven by the host tests.
 *
 *   The domain keeps the levels: an output receives the requested intensity and
 *   duration after the central caps, and decides what that looks like on its
 *   device. A surface (REST, MQTT, panel) triggers and observes the service; it
 *   never talks to an output directly.
 */

#ifndef TrainerConsequence_h
#define TrainerConsequence_h

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace consequence
{

constexpr size_t kMaxOutputs = 4;
constexpr size_t kMaxListeners = 4;
constexpr size_t kMaxTargets = 16;
constexpr uint16_t kHardMaxDurationMs = 5000;

enum class Kind : uint8_t
{
    Warn = 0,
    Punish = 1,
    Reward = 2,
    Stop = 3,
};

enum class Role : uint8_t
{
    Off = 0,
    Pain = 1,
    Pleasure = 2,
    Both = 3,
};

struct Config
{
    bool enabled = true;
    uint8_t maxIntensity = 30;
    uint16_t maxDurationMs = 2000;
    uint16_t minGapMs = 500;
};

struct Request
{
    Kind kind = Kind::Punish;
    Role role = Role::Off;
    uint8_t intensity = 0;
    uint16_t durationMs = 0;
};

struct Outcome
{
    int status = 0; /* 0 accepted, or an HTTP-like refusal */
    char reason[64] = "";
    int targets = 0; /* targets accepted by the output(s) */
};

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

inline const char *kindName(Kind kind)
{
    switch (kind)
    {
    case Kind::Warn:
        return "warn";
    case Kind::Reward:
        return "reward";
    case Kind::Stop:
        return "stop";
    case Kind::Punish:
    default:
        return "punish";
    }
}

inline bool kindFromName(const char *name, Kind &out)
{
    if (name == nullptr)
    {
        return false;
    }
    if (iequals(name, "warn") || iequals(name, "warning") || iequals(name, "sound") ||
        iequals(name, "beep"))
    {
        out = Kind::Warn;
    }
    else if (iequals(name, "punish") || iequals(name, "shock"))
    {
        out = Kind::Punish;
    }
    else if (iequals(name, "reward") || iequals(name, "vibrate") ||
             iequals(name, "pleasure"))
    {
        out = Kind::Reward;
    }
    else if (iequals(name, "stop"))
    {
        out = Kind::Stop;
    }
    else
    {
        return false;
    }
    return true;
}

inline const char *roleName(Role role)
{
    switch (role)
    {
    case Role::Pain:
        return "pain";
    case Role::Pleasure:
        return "pleasure";
    case Role::Both:
        return "both";
    case Role::Off:
    default:
        return "off";
    }
}

inline bool roleFromName(const char *name, Role &out)
{
    if (name == nullptr)
    {
        return false;
    }
    if (iequals(name, "pain"))
    {
        out = Role::Pain;
    }
    else if (iequals(name, "pleasure"))
    {
        out = Role::Pleasure;
    }
    else if (iequals(name, "both"))
    {
        out = Role::Both;
    }
    else if (iequals(name, "off"))
    {
        out = Role::Off;
    }
    else
    {
        return false;
    }
    return true;
}

/* Implemented by a software surface that wants to publish what happened. */
class Listener
{
public:
    virtual ~Listener() = default;
    virtual void onConsequence(const char *phase, const char *output, const Request &request,
                               int status, const char *reason) = 0;
};

/* A delivery backend: the shock collars today, another device later. */
class Output
{
public:
    virtual ~Output() = default;
    virtual const char *name() const = 0;

    /* IDs of the targets in this output assigned to a role. */
    virtual size_t collectTargets(Role role, uint32_t *ids, size_t max) const = 0;

    /* Deliver the already-clamped request to explicit target IDs. Returns 0 when
     * accepted, or an HTTP-like status with the reason in `why`. */
    virtual int deliver(const uint32_t *ids, size_t count, const Request &request, char *why,
                        size_t whySize) = 0;

    virtual void stop() = 0;
};

class Service
{
public:
    void addOutput(Output *output)
    {
        if (output != nullptr && _outputCount < kMaxOutputs)
        {
            _outputs[_outputCount++] = output;
        }
    }

    void addListener(Listener *listener)
    {
        if (listener != nullptr && _listenerCount < kMaxListeners)
        {
            _listeners[_listenerCount++] = listener;
        }
    }

    void setConfig(const Config &config) { _config = config; }
    const Config &config() const { return _config; }
    size_t outputCount() const { return _outputCount; }
    const Output *outputAt(size_t index) const
    {
        return index < _outputCount ? _outputs[index] : nullptr;
    }

    Outcome fireRole(Role role, Kind kind, uint8_t intensity, uint16_t durationMs, uint32_t nowMs)
    {
        Request request;
        request.kind = kind;
        request.role = role;
        request.intensity = intensity;
        request.durationMs = durationMs;
        normalize(request);

        Outcome outcome;
        if (kind == Kind::Stop)
        {
            stopAll(nowMs);
            return outcome;
        }
        if (!_config.enabled)
        {
            return reject(outcome, nullptr, request, 409, "consequence output is off");
        }
        if (role != Role::Pain && role != Role::Pleasure)
        {
            return reject(outcome, nullptr, request, 400, "role is pain or pleasure");
        }
        const int rateStatus = checkRate(request, nowMs, outcome);
        if (rateStatus != 0)
        {
            return outcome;
        }

        bool anyTargets = false;
        bool anyAccepted = false;
        int firstStatus = 0;
        char firstReason[sizeof(outcome.reason)] = "";
        for (size_t i = 0; i < _outputCount; ++i)
        {
            uint32_t ids[kMaxTargets];
            const size_t count = _outputs[i]->collectTargets(role, ids, kMaxTargets);
            if (count == 0)
            {
                continue;
            }
            anyTargets = true;
            notify("requested", _outputs[i]->name(), request, 0, "");
            char why[sizeof(outcome.reason)] = "";
            const int status = _outputs[i]->deliver(ids, count, request, why, sizeof(why));
            if (status == 0)
            {
                anyAccepted = true;
                outcome.targets += (int)count;
                notify("delivered", _outputs[i]->name(), request, 0, "");
            }
            else
            {
                notify("rejected", _outputs[i]->name(), request, status, why);
                if (firstStatus == 0)
                {
                    firstStatus = status;
                    snprintf(firstReason, sizeof(firstReason), "%s", why);
                }
            }
        }

        if (!anyTargets)
        {
            return reject(outcome, nullptr, request, 400, "no target with that role");
        }
        if (!anyAccepted)
        {
            return reject(outcome, nullptr, request, firstStatus != 0 ? firstStatus : 400,
                          firstReason);
        }
        _lastAcceptMs = nowMs;
        _hasAccepted = true;
        return outcome;
    }

    Outcome fireTargets(const char *outputName, const uint32_t *ids, size_t count, Kind kind,
                        uint8_t intensity, uint16_t durationMs, uint32_t nowMs)
    {
        Request request;
        request.kind = kind;
        request.role = Role::Off;
        request.intensity = intensity;
        request.durationMs = durationMs;
        normalize(request);

        Outcome outcome;
        if (kind == Kind::Stop)
        {
            stopAll(nowMs);
            return outcome;
        }
        if (!_config.enabled)
        {
            return reject(outcome, outputName, request, 409, "consequence output is off");
        }
        const int rateStatus = checkRate(request, nowMs, outcome);
        if (rateStatus != 0)
        {
            return outcome;
        }
        Output *output = findOutput(outputName);
        if (output == nullptr)
        {
            return reject(outcome, outputName, request, 404, "unknown output");
        }
        if (ids == nullptr || count == 0)
        {
            return reject(outcome, output->name(), request, 400, "no target");
        }
        if (count > kMaxTargets)
        {
            return reject(outcome, output->name(), request, 400, "too many targets");
        }

        notify("requested", output->name(), request, 0, "");
        char why[sizeof(outcome.reason)] = "";
        const int status = output->deliver(ids, count, request, why, sizeof(why));
        if (status != 0)
        {
            return reject(outcome, output->name(), request, status, why);
        }
        outcome.targets = (int)count;
        _lastAcceptMs = nowMs;
        _hasAccepted = true;
        notify("delivered", output->name(), request, 0, "");
        return outcome;
    }

    void stopAll(uint32_t nowMs)
    {
        (void)nowMs;
        Request request;
        request.kind = Kind::Stop;
        for (size_t i = 0; i < _outputCount; ++i)
        {
            notify("requested", _outputs[i]->name(), request, 0, "");
            _outputs[i]->stop();
            notify("delivered", _outputs[i]->name(), request, 0, "");
        }
    }

private:
    void normalize(Request &request) const
    {
        if (request.kind == Kind::Warn)
        {
            request.intensity = 0;
        }
        else if (request.intensity > _config.maxIntensity)
        {
            request.intensity = _config.maxIntensity;
        }
        if (request.kind == Kind::Stop)
        {
            return;
        }
        if (request.durationMs < 50)
        {
            request.durationMs = 50;
        }
        if (request.durationMs > _config.maxDurationMs)
        {
            request.durationMs = _config.maxDurationMs;
        }
        if (request.durationMs > kHardMaxDurationMs)
        {
            request.durationMs = kHardMaxDurationMs;
        }
    }

    int checkRate(const Request &request, uint32_t nowMs, Outcome &outcome)
    {
        if (_hasAccepted && (uint32_t)(nowMs - _lastAcceptMs) < _config.minGapMs)
        {
            reject(outcome, nullptr, request, 429, "too soon after the last command");
            return 429;
        }
        return 0;
    }

    Outcome &reject(Outcome &outcome, const char *output, const Request &request, int status,
                    const char *reason)
    {
        outcome.status = status;
        outcome.targets = 0;
        snprintf(outcome.reason, sizeof(outcome.reason), "%s", reason != nullptr ? reason : "");
        notify("rejected", output, request, status, outcome.reason);
        return outcome;
    }

    Output *findOutput(const char *name) const
    {
        if (name == nullptr || name[0] == '\0')
        {
            return nullptr;
        }
        for (size_t i = 0; i < _outputCount; ++i)
        {
            if (iequals(_outputs[i]->name(), name))
            {
                return _outputs[i];
            }
        }
        return nullptr;
    }

    void notify(const char *phase, const char *output, const Request &request, int status,
                const char *reason)
    {
        for (size_t i = 0; i < _listenerCount; ++i)
        {
            _listeners[i]->onConsequence(phase, output, request, status, reason);
        }
    }

    Config _config;
    Output *_outputs[kMaxOutputs] = {};
    size_t _outputCount = 0;
    Listener *_listeners[kMaxListeners] = {};
    size_t _listenerCount = 0;
    uint32_t _lastAcceptMs = 0;
    bool _hasAccepted = false;
};

} // namespace consequence

#endif /* TrainerConsequence_h */
