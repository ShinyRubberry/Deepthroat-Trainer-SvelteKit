#pragma once

/*
 *   The AI director: the on-device heuristic that owns the goal, deadline, warnings
 *   and consequences while AI mode is active.
 *
 *   It reads only the current session's timings and outcomes, resets on every Start,
 *   and adds bounded randomness so goals do not repeat. No Arduino, no JSON, no
 *   network: the host tests drive it directly (test/host/test_trainer_director.cpp).
 *
 *   The session's own rules (holds, bands, start/stop) stay in TrainerSession. This
 *   module only chooses what the next hold is and what a hit or a miss is worth.
 *
 *   Shape of a run: the player climbs one level per hit while clean. A fault does not
 *   step the level back; it enters the push phase at that level, repeating the failed
 *   goal type until the player hits it. At the top level the director rotates the four
 *   goal types with seeded randomness and never repeats one twice in a row.
 */

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "trainer_math.h"

namespace trainer
{

constexpr float kDirectorMinHoldS = 2.0f;
constexpr float kDirectorMinReactionS = 4.0f; /* deadline is never less than hold + this */
constexpr float kDirectorLeaveGraceS = 2.0f;
constexpr float kDirectorIdleGraceS = 8.0f;
constexpr float kDirectorFaultBeepLeadS = 1.5f; /* beep lead before a non-timeout shock */
constexpr int kDirectorMaxActions = 4;
constexpr int kDirectorHistoryEntries = 4;
constexpr int kDirectorMaxHeat = 5;
constexpr int kDirectorPushSoftenAfter = 3; /* misses before the pushed hold eases 20 % */

enum class DirectorGoalKind : uint8_t
{
    Climb = 0, /* hold in the next deeper band */
    Hold = 1,  /* sustained hold in the current band */
    Quick = 2, /* short hold, tight deadline */
    Deep = 3,  /* deepest band reached this session */
};

enum class DirectorPhase : uint8_t
{
    Climb = 0, /* clean run: one level per hit */
    Push = 1,  /* a fault happened: repeat the failed goal until it is hit */
    Top = 2,   /* top level: rotate the four goal types */
};

inline const char *directorGoalKindName(DirectorGoalKind kind)
{
    switch (kind)
    {
    case DirectorGoalKind::Climb:
        return "Climb";
    case DirectorGoalKind::Hold:
        return "Hold";
    case DirectorGoalKind::Quick:
        return "Quick";
    default:
        return "Deep";
    }
}

inline const char *directorPhaseName(DirectorPhase phase)
{
    switch (phase)
    {
    case DirectorPhase::Climb:
        return "Climb";
    case DirectorPhase::Push:
        return "Push";
    default:
        return "Top";
    }
}

inline const char *directorGoalKindKey(uint8_t kind)
{
    switch ((DirectorGoalKind)kind)
    {
    case DirectorGoalKind::Climb:
        return "climb";
    case DirectorGoalKind::Hold:
        return "hold";
    case DirectorGoalKind::Quick:
        return "quick";
    default:
        return "deep";
    }
}

inline const char *directorPhaseKey(uint8_t phase)
{
    switch ((DirectorPhase)phase)
    {
    case DirectorPhase::Climb:
        return "climb";
    case DirectorPhase::Push:
        return "push";
    default:
        return "top";
    }
}

struct DirectorConfig
{
    int cruelty = 2;                 /* 1..5 */
    float holdMaxS = 8.0f;           /* top of the hold range, clamped to 2..12 */
    int levelCount = 5;
    bool countDown = false;
    uint8_t shockMaxIntensity = 30;  /* stored caps stay the ceiling */
    uint16_t shockMaxDurationMs = 2000;
};

enum class DirectorActionKind : uint8_t
{
    None = 0,
    Goal,
    Warning,
    Shock,
    Reward,
};

struct DirectorAction
{
    DirectorActionKind kind = DirectorActionKind::None;
    int level = 0;
    float holdSeconds = 0.0f;
    float deadlineSeconds = 0.0f;
    uint8_t intensity = 0;
    uint16_t durationMs = 0;
    uint8_t goalKind = 0; /* DirectorGoalKind on a Goal action */
    uint8_t phase = 0;    /* DirectorPhase on a Goal action */
    char text[96] = "";
};

struct DirectorInput
{
    uint32_t nowMs = 0;
    bool sampleValid = false;
    bool inZone = false;
    float holdSecondsHeld = 0.0f;
    bool goalCompleted = false;
    int currentLevel = 0; /* the level the depth is at now, to start near it */
};

struct DirectorView
{
    bool active = false;
    int goalLevel = 0;
    float holdSeconds = 0.0f;
    float deadlineRemainingS = -1.0f;
    int cruelty = 2;
    int heat = 0;
    int mistakes = 0;
    bool warning = false;          /* inside the warning window of the current deadline */
    uint8_t pendingIntensity = 0;  /* the shock a miss right now would send */
    uint16_t pendingDurationMs = 0;
    int successStreak = 0;         /* consecutive hits */
    int faultStreak = 0;           /* consecutive misses */
    float graceRemainingS = -1.0f; /* before a fault beep, or during its 1.5 s lead */
    uint8_t graceKind = 0;         /* 0 none, 1 return to green, 2 start hold */
    float lastMarginS = 0.0f;
    uint8_t goalKind = 0; /* DirectorGoalKind of the current goal */
    uint8_t phase = 0;    /* DirectorPhase */
    char lastOutcome[64] = "";
    char history[160] = "";
};

class TrainerDirector
{
public:
    void reset(uint32_t nowMs, uint32_t seed = 0)
    {
        _rng = (seed != 0) ? seed : ((nowMs != 0) ? nowMs : 1u);
        if (_rng == 0)
        {
            _rng = 1;
        }
        _active = true;
        _hasGoal = false;
        _goalLevel = 0;
        _goalHoldS = 0.0f;
        _goalDeadlineS = 0.0f;
        _goalStartMs = nowMs;
        _goalKind = DirectorGoalKind::Hold;
        _phase = DirectorPhase::Climb;
        _difficulty = 0.35f; /* neutral start every session */
        _performance = 0.5f;
        _heat = 0;
        _mistakes = 0;
        _warned = false;
        _everInZone = false;
        _outTracking = false;
        _outStartMs = 0;
        _leftEvaluated = false;
        _idleTracking = false;
        _idleStartMs = 0;
        _idleEvaluated = false;
        _faultPending = false;
        _faultPendingLeft = false;
        _faultPendingUntilMs = 0;
        _bandRank = -1;
        _deepestRank = 0;
        _successStreak = 0;
        _faultStreak = 0;
        _pushing = false;
        _pushKind = DirectorGoalKind::Hold;
        _pushHoldS = 0.0f;
        _pushFails = 0;
        _lastTopKind = 0xFF;
        _historyCount = 0;
        for (int i = 0; i < kMaxLevels; i++)
        {
            _demonstratedS[i] = 0.0f;
        }
        _view = DirectorView();
        _view.active = true;
    }

    void stop()
    {
        _active = false;
        _hasGoal = false;
        _view.active = false;
        _view.deadlineRemainingS = -1.0f;
        _view.warning = false;
        _view.pendingIntensity = 0;
        _view.pendingDurationMs = 0;
    }

    bool active() const { return _active; }
    bool hasGoal() const { return _hasGoal; }
    int goalLevel() const { return _goalLevel; }
    float holdSeconds() const { return _hasGoal ? _goalHoldS : 0.0f; }
    const DirectorView &view() const { return _view; }

    /* One pass. Returns up to kDirectorMaxActions actions in the order they should be
     * carried out: Goal before its Reward/Shock so the consequence is what the last
     * notice says. Call every trainer pass, not only when a new sample arrived, so
     * deadlines and warnings run on the real clock. */
    int tick(const DirectorInput &in, const DirectorConfig &cfg,
             DirectorAction out[kDirectorMaxActions])
    {
        int count = 0;
        const int cruelty = clampInt(cfg.cruelty, 1, 5);
        const float holdMax = clampFloat(cfg.holdMaxS, kDirectorMinHoldS, 12.0f);
        const int levelCount = clampInt(cfg.levelCount, 1, kMaxLevels);

        _view.active = _active;
        _view.cruelty = cruelty;
        if (!_active)
        {
            _view.deadlineRemainingS = -1.0f;
            return 0;
        }

        if (!_hasGoal)
        {
            if (!in.sampleValid)
            {
                _view.deadlineRemainingS = -1.0f;
                return 0;
            }
            _difficulty = clampFloat(_difficulty, 0.0f, 1.0f);
            if (_bandRank < 0)
            {
                int levelNow = clampInt(in.currentLevel, 0, levelCount);
                if (levelNow < 1)
                {
                    _bandRank = 0;
                }
                else
                {
                    _bandRank = cfg.countDown ? (levelCount - levelNow) : (levelNow - 1);
                }
                _bandRank = clampInt(_bandRank, 0, levelCount - 1);
                _deepestRank = _bandRank;
            }
            planGoal(in.nowMs, cfg, cruelty, holdMax, levelCount, out, count);
            syncView(in.nowMs, cfg);
            return count;
        }

        float elapsed = (float)(in.nowMs - _goalStartMs) / 1000.0f;
        if (elapsed < 0.0f)
        {
            elapsed = 0.0f;
        }
        float remaining = _goalDeadlineS - elapsed;

        if (in.goalCompleted)
        {
            handleSuccess(in, cfg, cruelty, holdMax, levelCount, elapsed, remaining, out, count);
            syncView(in.nowMs, cfg);
            return count;
        }

        const char *fault = nullptr;
        bool startFaultWarning = false;
        bool faultWarningLeft = false;
        if (remaining <= 0.0f)
        {
            _faultPending = false;
            fault = "timeout";
        }
        else if (!in.sampleValid)
        {
            /* No reading: the clock still runs for the deadline, but a gap in the sensor
             * is not the player leaving the band. */
        }
        else if (_faultPending)
        {
            if (in.inZone || in.holdSecondsHeld > 0.0f)
            {
                /* Back in time: the beep gave a chance to correct, no shock, no reset. */
                _faultPending = false;
                _outTracking = false;
                _leftEvaluated = false;
            }
            else if ((int32_t)(in.nowMs - _faultPendingUntilMs) >= 0)
            {
                _faultPending = false;
                fault = _faultPendingLeft ? "left band" : "not started";
            }
        }
        else if (in.inZone || in.holdSecondsHeld > 0.0f)
        {
            _everInZone = true;
            _outTracking = false;
            _leftEvaluated = false;
        }
        else if (_everInZone)
        {
            if (!_outTracking)
            {
                _outTracking = true;
                _outStartMs = in.nowMs;
            }
            if (!_leftEvaluated &&
                (in.nowMs - _outStartMs) >= (uint32_t)(kDirectorLeaveGraceS * 1000.0f))
            {
                _leftEvaluated = true;
                if (cruelty >= 2)
                {
                    startFaultWarning = true;
                    faultWarningLeft = true;
                }
            }
        }
        else if (!_everInZone)
        {
            if (!_idleTracking)
            {
                _idleTracking = true;
                _idleStartMs = _goalStartMs;
            }
            if (!_idleEvaluated &&
                (in.nowMs - _idleStartMs) >= (uint32_t)(kDirectorIdleGraceS * 1000.0f))
            {
                _idleEvaluated = true;
                if (cruelty >= 4)
                {
                    startFaultWarning = true;
                    faultWarningLeft = false;
                }
            }
        }

        if (fault != nullptr)
        {
            handleFault(in, cfg, cruelty, holdMax, levelCount, elapsed, fault, out, count);
            syncView(in.nowMs, cfg);
            return count;
        }

        if (startFaultWarning)
        {
            _faultPending = true;
            _faultPendingLeft = faultWarningLeft;
            _faultPendingUntilMs = in.nowMs + (uint32_t)(kDirectorFaultBeepLeadS * 1000.0f);
            uint8_t intensity = 0;
            uint16_t duration = 0;
            shockFor(cruelty, _heat + 1, cfg, intensity, duration);
            DirectorAction &action = append(out, count);
            action.kind = DirectorActionKind::Warning;
            snprintf(action.text, sizeof(action.text), "WARN: %s - shock %u%% %uMS in %.1fS",
                     faultWarningLeft ? "left band" : "not started", (unsigned)intensity,
                     (unsigned)duration, (double)kDirectorFaultBeepLeadS);
            syncView(in.nowMs, cfg);
            return count;
        }

        if (!_warned && remaining > 0.0f)
        {
            const float lead = warningLeadSeconds(cruelty);
            float threshold = fminf(lead, fmaxf(1.0f, _goalDeadlineS * 0.5f));
            if (remaining <= threshold)
            {
                _warned = true;
                uint8_t intensity = 0;
                uint16_t duration = 0;
                shockFor(cruelty, _heat + 1, cfg, intensity, duration);
                DirectorAction &action = append(out, count);
                action.kind = DirectorActionKind::Warning;
                snprintf(action.text, sizeof(action.text),
                         "WARNING %.1f s left - miss = shock %u%% %u ms (mistake %d)",
                         (double)remaining, (unsigned)intensity, (unsigned)duration,
                         _mistakes + 1);
            }
        }

        syncView(in.nowMs, cfg);
        return count;
    }

private:
    static int clampInt(int value, int low, int high)
    {
        return (value < low) ? low : ((value > high) ? high : value);
    }

    static float clampFloat(float value, float low, float high)
    {
        return (value < low) ? low : ((value > high) ? high : value);
    }

    uint32_t randomU32()
    {
        uint32_t x = _rng;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        _rng = (x != 0) ? x : 1u;
        return _rng;
    }

    float roll()
    {
        return (float)(randomU32() & 0xFFFFFFu) / (float)0x1000000u;
    }

    float targetSuccess(int cruelty) const
    {
        return 0.85f - 0.1125f * (float)(cruelty - 1); /* 85% gentle, 40% cruel */
    }

    float warningLeadSeconds(int cruelty) const
    {
        return 10.0f - 2.0f * (float)(cruelty - 1); /* 10 s down to 2 s */
    }

    /* The shock size. Low and short on purpose: base 6..10 % over cruelty 1..5 at heat 1,
     * every heat tier adds 2 % and 30 ms, so the ceiling at cruelty 5 heat 5 is 18 % and
     * 350 ms - well under the default 30 % / 2000 ms caps, so players do not feel they
     * have to clamp the global cap to 10 % to stay comfortable. The stored caps still
     * clamp everything. */
    void shockFor(int cruelty, int heat, const DirectorConfig &cfg, uint8_t &intensity,
                  uint16_t &duration) const
    {
        const int c = clampInt(cruelty, 1, 5);
        const int h = clampInt(heat, 1, kDirectorMaxHeat);
        const int maxI = clampInt((int)cfg.shockMaxIntensity, 0, 100);
        const int maxD = clampInt((int)cfg.shockMaxDurationMs, 50, 5000);
        int i = 4 + (c - 1) + 2 * h;
        if (i > maxI)
        {
            i = maxI;
        }
        int d = 80 + 30 * (c - 1) + 30 * h;
        if (d > maxD)
        {
            d = maxD;
        }
        if (d < 50)
        {
            d = 50;
        }
        intensity = (uint8_t)clampInt(i, 0, 100);
        duration = (uint16_t)clampInt(d, 50, 5000);
    }

    void rewardFor(int cruelty, float margin, const DirectorConfig &cfg, uint8_t &intensity,
                   uint16_t &duration) const
    {
        const float m = clampFloat(margin, 0.0f, 1.0f);
        const int maxI = clampInt((int)cfg.shockMaxIntensity, 0, 100);
        const int maxD = clampInt((int)cfg.shockMaxDurationMs, 50, 5000);
        int i = 5 + cruelty + (int)lroundf(m * 8.0f);
        if (i > maxI)
        {
            i = maxI;
        }
        int d = 150 + 30 * cruelty + (int)lroundf(m * 150.0f);
        if (d > maxD)
        {
            d = maxD;
        }
        if (d < 50)
        {
            d = 50;
        }
        intensity = (uint8_t)clampInt(i, 0, 100);
        duration = (uint16_t)clampInt(d, 50, 5000);
    }

    DirectorAction &append(DirectorAction out[kDirectorMaxActions], int &count)
    {
        if (count >= kDirectorMaxActions)
        {
            count = kDirectorMaxActions;
            return out[kDirectorMaxActions - 1];
        }
        DirectorAction &action = out[count++];
        action = DirectorAction();
        return action;
    }

    /* Hold length by goal type: Hold runs longer, Quick short, Deep a little longer than
     * Climb. All within the 2 s floor and the configured holdMax. */
    float computeHold(DirectorGoalKind kind, float holdMax, float crueltyJitter) const
    {
        const float span = holdMax - kDirectorMinHoldS;
        float hold = kDirectorMinHoldS + _difficulty * span;
        switch (kind)
        {
        case DirectorGoalKind::Hold:
            hold += 0.25f * span;
            break;
        case DirectorGoalKind::Quick:
            hold = fminf(hold, kDirectorMinHoldS + 0.4f * span);
            break;
        case DirectorGoalKind::Deep:
            hold += 0.15f * span;
            break;
        case DirectorGoalKind::Climb:
        default:
            break;
        }
        hold += crueltyJitter;
        return clampFloat(hold, kDirectorMinHoldS, holdMax);
    }

    /* At the top level the four types rotate with seeded randomness and no immediate
     * repeat. A one-band ladder has no deeper band, so Climb is skipped there. */
    DirectorGoalKind pickTopKind(int levelCount)
    {
        uint8_t candidates[4];
        int n = 0;
        for (int k = 0; k < 4; k++)
        {
            if (levelCount == 1 && k == (int)DirectorGoalKind::Climb)
            {
                continue;
            }
            if (k == (int)_lastTopKind)
            {
                continue;
            }
            candidates[n++] = (uint8_t)k;
        }
        if (n == 0)
        {
            return DirectorGoalKind::Hold;
        }
        int idx = (int)(roll() * (float)n);
        if (idx >= n)
        {
            idx = n - 1;
        }
        return (DirectorGoalKind)candidates[idx];
    }

    void planGoal(uint32_t nowMs, const DirectorConfig &cfg, int cruelty, float holdMax,
                  int levelCount, DirectorAction out[kDirectorMaxActions], int &count)
    {
        const int rank = clampInt(_bandRank, 0, levelCount - 1);
        const bool atTop = (rank >= levelCount - 1);
        DirectorGoalKind kind = DirectorGoalKind::Climb;
        float hold = kDirectorMinHoldS;

        if (_pushing)
        {
            kind = _pushKind;
            hold = _pushHoldS;
        }
        else
        {
            if (atTop)
            {
                kind = pickTopKind(levelCount);
                _lastTopKind = (uint8_t)kind;
            }
            else
            {
                kind = DirectorGoalKind::Climb;
            }
            hold = computeHold(kind, holdMax, (roll() * 2.0f - 1.0f) * 0.3f);
        }
        hold = clampFloat(hold, kDirectorMinHoldS, holdMax);

        const int level = cfg.countDown ? (levelCount - rank) : (rank + 1);
        const float slackBase = 4.0f - 0.5f * (float)(cruelty - 1) - 0.3f * (float)_heat;
        float slack = slackBase;
        if (kind == DirectorGoalKind::Quick)
        {
            slack -= 0.8f;
        }
        slack = clampFloat(slack, 1.5f, 4.0f);
        const float jitter = (roll() * 2.0f - 1.0f) * 0.4f;
        float deadline = hold + kDirectorMinReactionS + slack + jitter;

        const float demonstrated = _demonstratedS[clampInt(level - 1, 0, kMaxLevels - 1)];
        if (demonstrated > 0.0f)
        {
            const float floorS = demonstrated * 0.8f;
            if (deadline < floorS)
            {
                deadline = floorS;
            }
        }
        if (deadline < hold + kDirectorMinReactionS)
        {
            deadline = hold + kDirectorMinReactionS;
        }
        if (deadline > 120.0f)
        {
            deadline = 120.0f;
        }

        _hasGoal = true;
        _goalLevel = level;
        _goalKind = kind;
        _goalHoldS = hold;
        _goalDeadlineS = deadline;
        _goalStartMs = nowMs;
        _phase = _pushing ? DirectorPhase::Push : (atTop ? DirectorPhase::Top : DirectorPhase::Climb);
        if (rank > _deepestRank)
        {
            _deepestRank = rank;
        }
        _warned = false;
        _everInZone = false;
        _outTracking = false;
        _leftEvaluated = false;
        _idleTracking = false;
        _idleStartMs = nowMs;
        _idleEvaluated = false;
        _faultPending = false;
        _faultPendingLeft = false;
        _faultPendingUntilMs = 0;

        DirectorAction &action = append(out, count);
        action.kind = DirectorActionKind::Goal;
        action.level = level;
        action.holdSeconds = hold;
        action.deadlineSeconds = deadline;
        action.goalKind = (uint8_t)kind;
        action.phase = (uint8_t)_phase;
        snprintf(action.text, sizeof(action.text), "AI goal %s (%s): %s, hold %.1f s in %.1f s",
                 directorGoalKindName(kind), directorPhaseName(_phase), levelName(level),
                 (double)hold, (double)deadline);
    }

    void handleSuccess(const DirectorInput &in, const DirectorConfig &cfg, int cruelty, float holdMax,
                       int levelCount, float elapsed, float remaining, DirectorAction out[kDirectorMaxActions],
                       int &count)
    {
        const float safeDeadline = fmaxf(_goalDeadlineS, 0.01f);
        const float margin = clampFloat(remaining / safeDeadline, 0.0f, 1.0f);

        const int idx = clampInt(_goalLevel - 1, 0, kMaxLevels - 1);
        if (_demonstratedS[idx] > 0.0f)
        {
            _demonstratedS[idx] = 0.5f * _demonstratedS[idx] + 0.5f * elapsed;
        }
        else
        {
            _demonstratedS[idx] = elapsed;
        }

        char entry[40];
        snprintf(entry, sizeof(entry), "L%d %.1fs: hit %.1fs", _goalLevel, (double)_goalHoldS,
                 (double)elapsed);
        addHistory(entry);
        snprintf(_view.lastOutcome, sizeof(_view.lastOutcome), "hit in %.1f s, %.1f s early",
                 (double)elapsed, (double)fmaxf(remaining, 0.0f));
        _view.lastMarginS = fmaxf(remaining, 0.0f);

        _performance += 0.25f * (1.0f - _performance);
        const float target = targetSuccess(cruelty);
        if (_performance > target + 0.08f)
        {
            _difficulty = clampFloat(_difficulty + 0.08f, 0.0f, 1.0f);
        }
        else if (_performance < target - 0.08f)
        {
            _difficulty = clampFloat(_difficulty - 0.08f, 0.0f, 1.0f);
        }

        /* Clean climb: every hit moves one level up, capped at the top. A push hit ends
         * the push phase and the climb resumes at the next level. */
        _successStreak++;
        _faultStreak = 0;
        _pushing = false;
        _pushFails = 0;
        _pushHoldS = 0.0f;
        if (_bandRank < levelCount - 1)
        {
            _bandRank++;
        }

        /* Whether a completed goal cools the heat is the director's call: gentle resets,
         * mid drops a step, cruel keeps it unless the goal was beaten with a big margin.
         * A little randomness keeps it from feeling robotic. */
        const bool bigMargin = margin >= 0.45f;
        float resetChance = 0.0f;
        int drop = 0;
        switch (cruelty)
        {
        case 1:
            resetChance = 1.0f;
            break;
        case 2:
            resetChance = 0.85f;
            break;
        case 3:
            resetChance = bigMargin ? 0.45f : 0.15f;
            drop = 1;
            break;
        case 4:
            resetChance = bigMargin ? 0.35f : 0.0f;
            drop = bigMargin ? 1 : 0;
            break;
        default:
            resetChance = bigMargin ? 0.25f : 0.0f;
            drop = bigMargin ? 1 : 0;
            break;
        }
        if (roll() < resetChance)
        {
            _heat = 0;
        }
        else if (drop > 0 && _heat > 0)
        {
            _heat -= drop;
        }

        uint8_t intensity = 0;
        uint16_t duration = 0;
        rewardFor(cruelty, margin, cfg, intensity, duration);

        planGoal(in.nowMs, cfg, cruelty, holdMax, levelCount, out, count);

        DirectorAction &reward = append(out, count);
        reward.kind = DirectorActionKind::Reward;
        reward.intensity = intensity;
        reward.durationMs = duration;
        snprintf(reward.text, sizeof(reward.text),
                 "GOOD - %.1f s, %.1f s early: vibrate %u%% %u ms (heat %d)",
                 (double)elapsed, (double)fmaxf(remaining, 0.0f), (unsigned)intensity,
                 (unsigned)duration, _heat);
    }

    void handleFault(const DirectorInput &in, const DirectorConfig &cfg, int cruelty, float holdMax,
                     int levelCount, float elapsed, const char *reason, DirectorAction out[kDirectorMaxActions],
                     int &count)
    {
        _mistakes++;
        _heat++;
        if (_heat > kDirectorMaxHeat)
        {
            _heat = kDirectorMaxHeat;
        }

        _performance *= 0.75f;
        _difficulty = clampFloat(_difficulty - 0.08f, 0.0f, 1.0f);
        _successStreak = 0;
        _faultStreak++;

        /* Push, do not retreat: hold the level, repeat the failed goal type and its hold.
         * Only after three misses on the same pushed goal does the hold ease by 20 %. */
        _pushing = true;
        _pushKind = _goalKind;
        _pushFails++;
        if (_pushFails >= kDirectorPushSoftenAfter)
        {
            _pushHoldS = fmaxf(kDirectorMinHoldS, _goalHoldS * 0.8f);
            _pushFails = 0;
        }
        else
        {
            _pushHoldS = _goalHoldS;
        }

        char entry[40];
        snprintf(entry, sizeof(entry), "L%d %.1fs: miss %s", _goalLevel, (double)_goalHoldS, reason);
        addHistory(entry);
        snprintf(_view.lastOutcome, sizeof(_view.lastOutcome), "miss: %s at %.1f s", reason,
                 (double)elapsed);
        _view.lastMarginS = 0.0f;

        uint8_t intensity = 0;
        uint16_t duration = 0;
        shockFor(cruelty, _heat, cfg, intensity, duration);

        planGoal(in.nowMs, cfg, cruelty, holdMax, levelCount, out, count);

        DirectorAction &shock = append(out, count);
        shock.kind = DirectorActionKind::Shock;
        shock.intensity = intensity;
        shock.durationMs = duration;
        snprintf(shock.text, sizeof(shock.text),
                 "MISS - %s: shock %u%% %u ms (mistake %d, heat %d)", reason,
                 (unsigned)intensity, (unsigned)duration, _mistakes, _heat);
    }

    void addHistory(const char *entry)
    {
        if (_historyCount < kDirectorHistoryEntries)
        {
            _historyCount++;
        }
        else
        {
            for (int i = 1; i < kDirectorHistoryEntries; i++)
            {
                snprintf(_history[i - 1], sizeof(_history[i - 1]), "%s", _history[i]);
            }
        }
        snprintf(_history[_historyCount - 1], sizeof(_history[_historyCount - 1]), "%s", entry);
        _view.history[0] = '\0';
        for (int i = 0; i < _historyCount; i++)
        {
            if (i > 0)
            {
                strncat(_view.history, "; ", sizeof(_view.history) - strlen(_view.history) - 1);
            }
            strncat(_view.history, _history[i], sizeof(_view.history) - strlen(_view.history) - 1);
        }
    }

    void syncView(uint32_t nowMs, const DirectorConfig &cfg)
    {
        _view.active = _active;
        _view.goalLevel = _hasGoal ? _goalLevel : 0;
        _view.holdSeconds = _hasGoal ? _goalHoldS : 0.0f;
        _view.goalKind = _hasGoal ? (uint8_t)_goalKind : 0;
        _view.phase = _hasGoal ? (uint8_t)_phase : 0;
        _view.heat = _heat;
        _view.mistakes = _mistakes;
        _view.successStreak = _successStreak;
        _view.faultStreak = _faultStreak;
        _view.graceRemainingS = -1.0f;
        _view.graceKind = 0;
        _view.warning = _faultPending;
        shockFor(_view.cruelty, _heat + 1, cfg, _view.pendingIntensity, _view.pendingDurationMs);
        if (_hasGoal)
        {
            float elapsed = (float)(nowMs - _goalStartMs) / 1000.0f;
            if (elapsed < 0.0f)
            {
                elapsed = 0.0f;
            }
            _view.deadlineRemainingS = fmaxf(_goalDeadlineS - elapsed, 0.0f);
            const float threshold =
                fminf(warningLeadSeconds(_view.cruelty), fmaxf(1.0f, _goalDeadlineS * 0.5f));
            _view.warning = _view.warning ||
                            (_view.deadlineRemainingS > 0.0f && _view.deadlineRemainingS <= threshold);

            if (_faultPending)
            {
                _view.graceKind = _faultPendingLeft ? 1 : 2;
                _view.graceRemainingS =
                    fmaxf(0.0f, (float)(int32_t)(_faultPendingUntilMs - nowMs) / 1000.0f);
            }
            else if (_everInZone && _outTracking && !_leftEvaluated && _view.cruelty >= 2)
            {
                _view.graceKind = 1;
                _view.graceRemainingS = fmaxf(
                    0.0f, kDirectorLeaveGraceS - (float)(nowMs - _outStartMs) / 1000.0f);
            }
            else if (!_everInZone && _idleTracking && !_idleEvaluated && _view.cruelty >= 4)
            {
                _view.graceKind = 2;
                _view.graceRemainingS = fmaxf(
                    0.0f, kDirectorIdleGraceS - (float)(nowMs - _idleStartMs) / 1000.0f);
            }
        }
        else
        {
            _view.deadlineRemainingS = -1.0f;
        }
    }

    uint32_t _rng = 1;
    bool _active = false;
    bool _hasGoal = false;
    int _goalLevel = 0;
    float _goalHoldS = 0.0f;
    float _goalDeadlineS = 0.0f;
    uint32_t _goalStartMs = 0;
    DirectorGoalKind _goalKind = DirectorGoalKind::Hold;
    DirectorPhase _phase = DirectorPhase::Climb;
    float _difficulty = 0.35f;
    float _performance = 0.5f;
    int _heat = 0;
    int _mistakes = 0;
    float _demonstratedS[kMaxLevels] = {};
    bool _warned = false;
    bool _everInZone = false;
    bool _outTracking = false;
    uint32_t _outStartMs = 0;
    bool _leftEvaluated = false;
    bool _idleTracking = false;
    uint32_t _idleStartMs = 0;
    bool _idleEvaluated = false;
    bool _faultPending = false;
    bool _faultPendingLeft = false;
    uint32_t _faultPendingUntilMs = 0;
    int _bandRank = -1;
    int _deepestRank = 0;
    int _successStreak = 0;
    int _faultStreak = 0;
    bool _pushing = false;
    DirectorGoalKind _pushKind = DirectorGoalKind::Hold;
    float _pushHoldS = 0.0f;
    int _pushFails = 0;
    uint8_t _lastTopKind = 0xFF;
    char _history[kDirectorHistoryEntries][40] = {};
    int _historyCount = 0;
    DirectorView _view;
};

} /* namespace trainer */
