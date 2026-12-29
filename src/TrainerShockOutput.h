/*
 *   The shock-collar output. This is the only place that turns a semantic
 *   consequence into the 433 MHz commands TrainerShock understands, and the only
 *   place that knows a role is a verified collar assigned pain, pleasure or both.
 */

#ifndef TrainerShockOutput_h
#define TrainerShockOutput_h

#include <Arduino.h>

#include "TrainerConsequence.h"
#include "TrainerSettingsService.h"
#include "TrainerShock.h"

namespace consequence
{

class ShockOutput : public Output
{
public:
    explicit ShockOutput(shock::TrainerShock &shock) : _shock(shock) {}

    const char *name() const override { return "shock"; }

    void applySettings(const TrainerSettings &settings)
    {
        _collarCount = settings.shock_collar_count;
        if (_collarCount > kMaxShockCollars)
        {
            _collarCount = kMaxShockCollars;
        }
        for (int i = 0; i < _collarCount; ++i)
        {
            _remoteId[i] = settings.shock_collar_remote_id[i];
            _channel[i] = settings.shock_collar_channel[i];
            _verified[i] = settings.shock_collar_verified[i];
        }
        _roleCount = settings.game_shock_role_count;
        if (_roleCount > kMaxGameRoles)
        {
            _roleCount = kMaxGameRoles;
        }
        for (int i = 0; i < _roleCount; ++i)
        {
            _roleKey[i] = settings.game_shock_role_key[i];
            _roleValue[i] = settings.game_shock_role_role[i];
        }
    }

    size_t collectTargets(Role role, uint32_t *ids, size_t max) const override
    {
        if (role != Role::Pain && role != Role::Pleasure)
        {
            return 0;
        }
        const uint8_t wanted = (uint8_t)role;
        size_t count = 0;
        for (int i = 0; i < _collarCount && count < max; ++i)
        {
            if (!_verified[i])
            {
                continue;
            }
            const uint32_t key = keyFor(i);
            uint8_t assigned = 0;
            for (int r = 0; r < _roleCount; ++r)
            {
                if (_roleKey[r] == key)
                {
                    assigned = _roleValue[r];
                    break;
                }
            }
            if (assigned != wanted && assigned != (uint8_t)Role::Both)
            {
                continue;
            }
            ids[count++] = key;
        }
        return count;
    }

    int deliver(const uint32_t *ids, size_t count, const Request &request, char *why,
                size_t whySize) override
    {
        if (request.kind == Kind::Stop)
        {
            _shock.stopAll();
            return 0;
        }

        shock::Cmd cmd = shock::Cmd::Shock;
        switch (request.kind)
        {
        case Kind::Warn:
            cmd = shock::Cmd::Sound;
            break;
        case Kind::Reward:
            cmd = shock::Cmd::Vibrate;
            break;
        case Kind::Punish:
        default:
            cmd = shock::Cmd::Shock;
            break;
        }

        shock::Target targets[shock::kMaxTargets];
        size_t targetCount = 0;
        for (size_t i = 0; i < count; ++i)
        {
            shock::Target target;
            if (!targetFor(ids[i], target))
            {
                if (why != nullptr && whySize > 0)
                {
                    snprintf(why, whySize, "unknown collar");
                }
                return 404;
            }
            if (targetCount >= shock::kMaxTargets)
            {
                if (why != nullptr && whySize > 0)
                {
                    snprintf(why, whySize, "too many collars");
                }
                return 400;
            }
            targets[targetCount++] = target;
        }

        String whyString;
        const int status =
            _shock.fire(targets, targetCount, cmd, request.intensity, request.durationMs,
                        whyString);
        if (why != nullptr && whySize > 0)
        {
            snprintf(why, whySize, "%s", whyString.c_str());
        }
        return status;
    }

    void stop() override { _shock.stopAll(); }

    /* Pairing is a shock-specific setup operation, not a consequence. */
    int pairSignal(uint32_t targetId, char *why, size_t whySize)
    {
        shock::Target target;
        if (!targetFor(targetId, target))
        {
            if (why != nullptr && whySize > 0)
            {
                snprintf(why, whySize, "unknown collar");
            }
            return 404;
        }
        String whyString;
        const int status =
            _shock.fire(&target, 1, shock::Cmd::Vibrate, 1, 1000, whyString);
        if (why != nullptr && whySize > 0)
        {
            snprintf(why, whySize, "%s", whyString.c_str());
        }
        return status;
    }

    uint32_t targetKeyForCollar(int collarIndex) const
    {
        if (collarIndex < 1 || collarIndex > _collarCount)
        {
            return 0;
        }
        return keyFor(collarIndex - 1);
    }

private:
    uint32_t keyFor(int index) const
    {
        return ((uint32_t)_remoteId[index] << 2) | (uint32_t)_channel[index];
    }

    bool targetFor(uint32_t key, shock::Target &target) const
    {
        for (int i = 0; i < _collarCount; ++i)
        {
            if (keyFor(i) == key)
            {
                target.id = _remoteId[i];
                target.channel = _channel[i];
                return true;
            }
        }
        return false;
    }

    shock::TrainerShock &_shock;
    uint8_t _collarCount = 0;
    uint16_t _remoteId[kMaxShockCollars] = {};
    uint8_t _channel[kMaxShockCollars] = {};
    bool _verified[kMaxShockCollars] = {};
    uint8_t _roleCount = 0;
    uint32_t _roleKey[kMaxGameRoles] = {};
    uint8_t _roleValue[kMaxGameRoles] = {};
};

} // namespace consequence

#endif /* TrainerShockOutput_h */
