/*
 *   Host test for src/TrainerDirector.h.
 *
 *   Covers the AI director's guarantees: goals only from the ladder with the fixed
 *   feasibility floors, a warning before a miss, escalating but capped shocks,
 *   softer reissue after a fault, cooling according to cruelty, and reset on Start.
 *
 *       test/host/run.sh
 */

#include "../../src/TrainerDirector.h"

#include <cmath>
#include <cstdio>
#include <cstring>

static int failures = 0;
static int checks = 0;

static void expectTrue(const char *what, bool got)
{
    checks++;
    if (!got)
    {
        std::printf("FAIL %-58s expected true\n", what);
        failures++;
    }
}

static void expectInt(const char *what, int got, int want)
{
    checks++;
    if (got != want)
    {
        std::printf("FAIL %-58s got %d want %d\n", what, got, want);
        failures++;
    }
}

static trainer::DirectorConfig config(int cruelty = 2)
{
    trainer::DirectorConfig cfg;
    cfg.cruelty = cruelty;
    cfg.holdMaxS = 8.0f;
    cfg.levelCount = 5;
    cfg.shockMaxIntensity = 30;
    cfg.shockMaxDurationMs = 2000;
    return cfg;
}

static trainer::DirectorInput input(uint32_t nowMs)
{
    trainer::DirectorInput in;
    in.nowMs = nowMs;
    in.sampleValid = true;
    return in;
}

static int findKind(const trainer::DirectorAction *out, int n, trainer::DirectorActionKind kind)
{
    for (int i = 0; i < n; i++)
    {
        if (out[i].kind == kind)
        {
            return i;
        }
    }
    return -1;
}

int main()
{
    /* No goal before the first usable sample; the first goal respects the floors. */
    trainer::TrainerDirector director;
    director.reset(1000, 12345);
    trainer::DirectorConfig cfg = config(5);
    trainer::DirectorAction out[trainer::kDirectorMaxActions];

    trainer::DirectorInput noSample = input(1000);
    noSample.sampleValid = false;
    expectInt("no goal before a usable sample", director.tick(noSample, cfg, out), 0);

    int first = director.tick(input(1000), cfg, out);
    expectInt("first goal is issued once", first, 1);
    expectInt("first action is a goal", (int)out[0].kind, (int)trainer::DirectorActionKind::Goal);
    expectTrue("goal has a level", out[0].level >= 1 && out[0].level <= 5);
    expectTrue("hold floor is 2 s", out[0].holdSeconds >= 2.0f);
    expectTrue("deadline keeps 4 s reaction", out[0].deadlineSeconds >= out[0].holdSeconds + 4.0f);
    expectInt("director holds the goal's level", director.goalLevel(), out[0].level);

    /* The first goal starts near the current depth, and the band stays steady for a hit. */
    trainer::TrainerDirector band;
    band.reset(0, 321);
    trainer::DirectorInput near = input(0);
    near.currentLevel = 3;
    int bandN = band.tick(near, config(2), out);
    expectInt("first goal starts at the level the depth is at", out[0].level, 3);
    uint32_t bandNow = (uint32_t)(out[0].deadlineSeconds * 500.0f);
    trainer::DirectorInput hit = input(bandNow);
    hit.goalCompleted = true;
    bandN = band.tick(hit, config(2), out);
    expectTrue("the hit carries a goal", bandN >= 1);
    expectInt("one hit climbs one level", out[0].level, 4);
    expectInt("the climbed goal is a Climb", out[0].goalKind, (int)trainer::DirectorGoalKind::Climb);
    expectInt("the climbed goal is in the Climb phase", out[0].phase, (int)trainer::DirectorPhase::Climb);
    expectInt("one hit shows one pip", band.view().successStreak, 1);
    expectInt("no fault streak after a hit", band.view().faultStreak, 0);

    /* Faults are deterministic: leaving the band at cruelty 2 always warns after the grace. */
    {
        trainer::TrainerDirector det;
        det.reset(0, 12);
        det.tick(input(0), config(2), out);
        bool warnedLeave = false;
        for (uint32_t t = 100; t < 6000 && !warnedLeave; t += 100)
        {
            trainer::DirectorInput in = input(t);
            in.inZone = t < 1000;
            in.holdSecondsHeld = (t < 1000) ? 0.5f : 0.0f;
            int detN = det.tick(in, config(2), out);
            if (t == 1500)
            {
                expectInt("out of band shows the return grace", det.view().graceKind, 1);
                expectTrue("the return grace counts down", det.view().graceRemainingS > 0.0f);
            }
            int w = findKind(out, detN, trainer::DirectorActionKind::Warning);
            if (w >= 0 && std::strstr(out[w].text, "left band") != nullptr)
            {
                warnedLeave = true;
            }
        }
        expectTrue("leaving the band is always charged at cruelty 2", warnedLeave);
    }

    /* Cruelty 5 across many successes never breaks the floors. */
    uint32_t now = 1000;
    bool floorsHold = true;
    for (int i = 0; i < 20; i++)
    {
        now += (uint32_t)(out[0].deadlineSeconds * 500.0f);
        trainer::DirectorInput done = input(now);
        done.goalCompleted = true;
        int n = director.tick(done, cfg, out);
        if (n < 1 || out[0].kind != trainer::DirectorActionKind::Goal)
        {
            floorsHold = false;
            break;
        }
        if (out[0].holdSeconds < 2.0f || out[0].holdSeconds > 8.0f ||
            out[0].deadlineSeconds < out[0].holdSeconds + 4.0f)
        {
            floorsHold = false;
            break;
        }
        expectTrue("success carries a reward", findKind(out, n, trainer::DirectorActionKind::Reward) >= 0);
    }
    expectTrue("floors hold for cruelty 5 over 20 goals", floorsHold);

    /* Timeout: warning first, then shock on expiry, softer reissue, capped escalation. */
    trainer::TrainerDirector timeout;
    timeout.reset(0, 777);
    cfg = config(2);
    int n = timeout.tick(input(0), cfg, out);
    int level = out[0].level;
    float hold = out[0].holdSeconds;
    float deadline = out[0].deadlineSeconds;
    int intensity1 = 0;
    int intensity2 = 0;
    bool warned = false;
    for (uint32_t t = 100; t <= (uint32_t)((deadline + 1.0f) * 1000.0f); t += 100)
    {
        n = timeout.tick(input(t), cfg, out);
        int warning = findKind(out, n, trainer::DirectorActionKind::Warning);
        if (warning >= 0)
        {
            warned = true;
            expectTrue("warning says the pending shock and mistake", std::strstr(out[warning].text, "shock") != nullptr && std::strstr(out[warning].text, "mistake") != nullptr);
            expectTrue("view marks the warning window", timeout.view().warning);
            expectTrue("view exposes the pending shock", timeout.view().pendingIntensity > 0 && timeout.view().pendingDurationMs > 0);
        }
        int shock = findKind(out, n, trainer::DirectorActionKind::Shock);
        if (shock >= 0)
        {
            expectTrue("timeout reissues the same level", findKind(out, n, trainer::DirectorActionKind::Goal) >= 0 && out[0].level == level);
            expectTrue("push repeats the failed hold", fabsf(out[0].holdSeconds - hold) < 0.001f);
            expectInt("push repeats the failed goal type", out[0].goalKind, (int)trainer::DirectorGoalKind::Climb);
            expectInt("a fault enters the Push phase", out[0].phase, (int)trainer::DirectorPhase::Push);
            expectTrue("reissued deadline is fresh", out[0].deadlineSeconds >= out[0].holdSeconds + 4.0f);
            intensity1 = out[shock].intensity;
            expectInt("timeout records one mistake", timeout.view().mistakes, 1);
            expectInt("timeout raises heat", timeout.view().heat, 1);
            break;
        }
    }
    expectTrue("a warning arrives before the deadline", warned);
    expectTrue("timeout shock has an intensity", intensity1 > 0);
    expectTrue("timeout shock honours the cap", intensity1 <= 30);

    /* One more timeout raises the shock by 5 % unless the cap bites. */
    deadline = out[0].deadlineSeconds;
    for (uint32_t t = 100; t <= 30000; t += 100)
    {
        trainer::DirectorInput in = input(t);
        n = timeout.tick(in, cfg, out);
        int shock = findKind(out, n, trainer::DirectorActionKind::Shock);
        if (shock >= 0)
        {
            intensity2 = out[shock].intensity;
            break;
        }
    }
    expectTrue("second timeout shock is larger or capped", intensity2 >= intensity1);
    expectInt("a 2 % step when not capped", intensity2, intensity1 + 2 <= 30 ? intensity1 + 2 : 30);

    /* Cruelty 1 resets heat after a hit; cruelty 5 keeps it. Same seed so no blame on luck. */
    trainer::TrainerDirector gentle;
    gentle.reset(0, 99);
    cfg = config(1);
    n = gentle.tick(input(0), cfg, out);
    // force one timeout to build heat
    uint32_t endMs = (uint32_t)(out[0].deadlineSeconds * 1000.0f) + 1000;
    gentle.tick(input(endMs), cfg, out);
    expectTrue("gentle has heat after a miss", gentle.view().heat >= 1);
    now = endMs + 100000;
    trainer::DirectorInput done = input(now);
    done.goalCompleted = true;
    gentle.tick(done, cfg, out);
    expectInt("gentle resets heat on a hit", gentle.view().heat, 0);

    trainer::TrainerDirector cruel;
    cruel.reset(0, 99);
    cfg = config(5);
    n = cruel.tick(input(0), cfg, out);
    endMs = (uint32_t)(out[0].deadlineSeconds * 1000.0f) + 1000;
    cruel.tick(input(endMs), cfg, out);
    int cruelHeat = cruel.view().heat;
    now = endMs + 100000;
    done = input(now);
    done.goalCompleted = true;
    cruel.tick(done, cfg, out);
    expectTrue("cruel keeps heat or only drops on a big margin", cruel.view().heat <= cruelHeat);
    expectTrue("cruel does not magically reset to zero every time", cruel.view().heat == cruelHeat || cruel.view().heat == cruelHeat - 1);

    /* Reset on a new Start forgets the session's goals and mistakes. */
    cruel.reset(500000, 5);
    expectInt("reset clears mistakes", cruel.view().mistakes, 0);
    expectInt("reset clears heat", cruel.view().heat, 0);
    expectInt("reset forgets the old goal", cruel.view().goalLevel, 0);

    /* Leaving the band mid-hold: grace passes, then a high-cruelty director can charge. */
    trainer::TrainerDirector leave;
    leave.reset(0, 4242);
    cfg = config(5);
    leave.tick(input(0), cfg, out);
    float leaveDeadline = out[0].deadlineSeconds;
    bool chargedLeave = false;
    for (uint32_t t = 100; t < (uint32_t)(leaveDeadline * 1000.0f) - 200; t += 100)
    {
        trainer::DirectorInput in = input(t);
        in.inZone = t < 1000; /* in the band, then leaves */
        in.holdSecondsHeld = (t < 1000) ? 0.5f : 0.0f;
        n = leave.tick(in, cfg, out);
        if (findKind(out, n, trainer::DirectorActionKind::Shock) >= 0 &&
            std::strstr(out[findKind(out, n, trainer::DirectorActionKind::Shock)].text, "left band") != nullptr)
        {
            chargedLeave = true;
            break;
        }
    }
    expectTrue("leaving the band beyond the grace can be charged", chargedLeave);

    /* Idle start is only chargeable from cruelty 4, so a gentle run never charges it. */
    trainer::TrainerDirector soft;
    soft.reset(0, 4242);
    cfg = config(1);
    soft.tick(input(0), cfg, out);
    bool softIdleCharged = false;
    for (uint32_t t = 100; t < 9000; t += 100)
    {
        n = soft.tick(input(t), cfg, out);
        int shock = findKind(out, n, trainer::DirectorActionKind::Shock);
        if (shock >= 0 && std::strstr(out[shock].text, "not started") != nullptr)
        {
            softIdleCharged = true;
            break;
        }
    }
    expectTrue("gentle never charges an idle start", !softIdleCharged);

    /* A fault beep comes before its shock, and correcting after the beep cancels it. */
    bool sawWarning = false;
    bool shockAfterBeep = false;
    bool cancelWorks = false;
    for (uint32_t seed = 1; seed <= 40 && !(shockAfterBeep && cancelWorks); seed++)
    {
        trainer::TrainerDirector beeped;
        beeped.reset(0, seed);
        cfg = config(5);
        beeped.tick(input(0), cfg, out);
        const uint32_t stopAt = (uint32_t)(out[0].deadlineSeconds * 1000.0f) - 2500;
        uint32_t warnAt = 0;
        for (uint32_t t = 100; t < stopAt; t += 100)
        {
            trainer::DirectorInput in = input(t);
            in.inZone = t < 1000;
            in.holdSecondsHeld = (t < 1000) ? 0.5f : 0.0f;
            n = beeped.tick(in, cfg, out);
            const int warning = findKind(out, n, trainer::DirectorActionKind::Warning);
            if (warning >= 0 && std::strstr(out[warning].text, "left band") != nullptr)
            {
                sawWarning = true;
                warnAt = t;
                expectTrue("no shock on the beep tick", findKind(out, n, trainer::DirectorActionKind::Shock) < 0);
                expectTrue("fault warning carries the pending shock", std::strstr(out[warning].text, "shock") != nullptr);
                break;
            }
            if (findKind(out, n, trainer::DirectorActionKind::Shock) >= 0)
            {
                break;
            }
        }
        if (warnAt == 0)
        {
            continue;
        }

        if (!shockAfterBeep)
        {
            trainer::DirectorInput stillOut = input(warnAt + 500);
            n = beeped.tick(stillOut, cfg, out);
            expectTrue("still inside the beep lead: no shock yet", findKind(out, n, trainer::DirectorActionKind::Shock) < 0);
            n = beeped.tick(input(warnAt + 1600), cfg, out);
            expectTrue("shock arrives after the beep lead", findKind(out, n, trainer::DirectorActionKind::Shock) >= 0);
            expectInt("the charged fault counts one mistake", beeped.view().mistakes, 1);
            shockAfterBeep = true;
        }

        if (!cancelWorks)
        {
            trainer::TrainerDirector saved;
            saved.reset(0, seed);
            cfg = config(5);
            saved.tick(input(0), cfg, out);
            for (uint32_t t = 100; t <= warnAt + 100; t += 100)
            {
                trainer::DirectorInput in = input(t);
                in.inZone = t < 1000 || t >= warnAt + 100;
                in.holdSecondsHeld = in.inZone ? 0.5f : 0.0f;
                n = saved.tick(in, cfg, out);
                if (t == warnAt)
                {
                    expectTrue("warning fires while out of band", findKind(out, n, trainer::DirectorActionKind::Warning) >= 0);
                }
            }
            trainer::DirectorInput back = input(warnAt + 300);
            back.inZone = true;
            back.holdSecondsHeld = 0.5f;
            n = saved.tick(back, cfg, out);
            expectTrue("returning inside the beep lead cancels the shock", findKind(out, n, trainer::DirectorActionKind::Shock) < 0);
            n = saved.tick(input(warnAt + 1700), cfg, out);
            expectTrue("cancelled fault does not shock later", findKind(out, n, trainer::DirectorActionKind::Shock) < 0);
            expectInt("cancelled fault counts no mistake", saved.view().mistakes, 0);
            cancelWorks = true;
        }
    }
    expectTrue("a non-timeout fault warns with a beep action first", sawWarning);
    expectTrue("the shock follows the beep lead", shockAfterBeep);
    expectTrue("returning after the beep cancels the fault", cancelWorks);

    /* Three misses in push keep the level and ease the hold by 20 % on the third. */
    {
        trainer::TrainerDirector push;
        push.reset(0, 2024);
        trainer::DirectorConfig pc = config(3);
        pc.levelCount = 5;
        uint32_t t = 0;
        trainer::DirectorInput first = input(0);
        first.currentLevel = 2;
        push.tick(first, pc, out);
        expectInt("push test starts at level 2", out[0].level, 2);
        const float hold0 = out[0].holdSeconds;
        for (int miss = 1; miss <= 3; miss++)
        {
            t += (uint32_t)(out[0].deadlineSeconds * 1000.0f) + 100;
            n = push.tick(input(t), pc, out);
            const int shock = findKind(out, n, trainer::DirectorActionKind::Shock);
            expectTrue("push miss shocks", shock >= 0);
            expectInt("push never steps the level back", out[0].level, 2);
            expectInt("push stays in the Push phase", out[0].phase, (int)trainer::DirectorPhase::Push);
            if (miss < 3)
            {
                expectTrue("push keeps the hold for the first two misses", fabsf(out[0].holdSeconds - hold0) < 0.001f);
            }
            else
            {
                expectTrue("third push miss eases the hold by 20 %", fabsf(out[0].holdSeconds - hold0 * 0.8f) < 0.01f);
            }
        }
        trainer::DirectorInput done = input(t + 500);
        done.goalCompleted = true;
        n = push.tick(done, pc, out);
        expectInt("a push hit resumes climbing", out[0].level, 3);
        expectInt("the resumed goal is Climb", out[0].goalKind, (int)trainer::DirectorGoalKind::Climb);
        expectInt("the resumed phase is Climb", out[0].phase, (int)trainer::DirectorPhase::Climb);
    }

    /* Shock ceiling at cruelty 5 heat 5: 18 % and 350 ms under default caps. */
    {
        trainer::TrainerDirector maxed;
        maxed.reset(0, 555);
        trainer::DirectorConfig mc = config(5);
        mc.levelCount = 5;
        uint32_t t = 0;
        trainer::DirectorInput start = input(0);
        start.currentLevel = 1;
        maxed.tick(start, mc, out);
        int lastI = 0;
        int lastD = 0;
        for (int miss = 0; miss < 5; miss++)
        {
            t += (uint32_t)(out[0].deadlineSeconds * 1000.0f) + 100;
            n = maxed.tick(input(t), mc, out);
            const int shock = findKind(out, n, trainer::DirectorActionKind::Shock);
            if (shock >= 0)
            {
                lastI = out[shock].intensity;
                lastD = out[shock].durationMs;
            }
        }
        expectInt("heat tops out at 5", maxed.view().heat, 5);
        expectInt("max AI shock is 18 %", lastI, 18);
        expectInt("max AI shock is 350 ms", lastD, 350);
    }

    /* Top level rotates the four goal types and never repeats one twice in a row. */
    {
        trainer::TrainerDirector top;
        top.reset(0, 8080);
        trainer::DirectorConfig tc = config(2);
        tc.levelCount = 3;
        uint32_t t = 0;
        trainer::DirectorInput first = input(0);
        first.currentLevel = 3;
        top.tick(first, tc, out);
        expectInt("starting at the top starts in the Top phase", out[0].phase, (int)trainer::DirectorPhase::Top);
        bool seen[4] = {false, false, false, false};
        int lastKind = -1;
        bool noRepeat = true;
        for (int i = 0; i < 24; i++)
        {
            const int kind = out[0].goalKind;
            if (kind == lastKind)
            {
                noRepeat = false;
            }
            seen[kind] = true;
            lastKind = kind;
            t += (uint32_t)(out[0].deadlineSeconds * 500.0f);
            trainer::DirectorInput done = input(t);
            done.goalCompleted = true;
            n = top.tick(done, tc, out);
            if (n < 1 || out[0].kind != trainer::DirectorActionKind::Goal)
            {
                noRepeat = false;
                break;
            }
            expectInt("top goals stay at the top level", out[0].level, 3);
            expectInt("top stays in the Top phase", out[0].phase, (int)trainer::DirectorPhase::Top);
        }
        expectTrue("top never repeats a goal type twice in a row", noRepeat);
        expectTrue("top uses all four goal types", seen[0] && seen[1] && seen[2] && seen[3]);
    }

    /* A one-band ladder has no Climb goal and stays in the Top phase. */
    {
        trainer::TrainerDirector one;
        one.reset(0, 42);
        trainer::DirectorConfig oc = config(2);
        oc.levelCount = 1;
        one.tick(input(0), oc, out);
        expectInt("one-band ladder starts at the Top phase", out[0].phase, (int)trainer::DirectorPhase::Top);
        expectTrue("one-band ladder never issues Climb", out[0].goalKind != (int)trainer::DirectorGoalKind::Climb);
        expectInt("one-band ladder uses level 1", out[0].level, 1);
    }

    /* Countdown orientation: climbing moves the level number down. */
    {
        trainer::TrainerDirector down;
        down.reset(0, 77);
        trainer::DirectorConfig dc = config(2);
        dc.levelCount = 5;
        dc.countDown = true;
        trainer::DirectorInput first = input(0);
        first.currentLevel = 2;
        down.tick(first, dc, out);
        expectInt("countdown starts at the current level", out[0].level, 2);
        trainer::DirectorInput done = input(5000);
        done.goalCompleted = true;
        down.tick(done, dc, out);
        expectInt("countdown climbs towards level 1", out[0].level, 1);
    }

    std::printf("trainer director: %d checks", checks);
    if (failures == 0)
    {
        std::printf(" passed\n");
        return 0;
    }
    std::printf(", %d failures\n", failures);
    return 1;
}
