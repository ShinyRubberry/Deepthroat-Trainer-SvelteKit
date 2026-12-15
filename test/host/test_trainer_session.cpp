/*
 *   Host test for src/TrainerSession.h.
 *
 *   The maths is covered by test_trainer_math.cpp. This covers the ordering and
 *   the latches around it: when a hold counts, when a rep arms, when a set ends,
 *   when a break expires, when a session ends by itself.
 *
 *       test/host/run.sh
 */

#include "../../src/TrainerSession.h"

#include <cmath>
#include <cstdio>
#include <cstring>

static int failures = 0;
static int checks = 0;

static void expectInt(const char *what, int got, int want)
{
    checks++;
    if (got != want)
    {
        std::printf("FAIL %-52s got %d want %d\n", what, got, want);
        failures++;
    }
}

static void expectNear(const char *what, float got, float want, float tolerance = 0.001f)
{
    checks++;
    if (!(std::fabs(got - want) <= tolerance))
    {
        std::printf("FAIL %-52s got %.4f want %.4f\n", what, got, want);
        failures++;
    }
}

static void expectTrue(const char *what, bool got)
{
    checks++;
    if (!got)
    {
        std::printf("FAIL %-52s expected true\n", what);
        failures++;
    }
}

static void expectStr(const char *what, const char *got, const char *want)
{
    checks++;
    if (std::strcmp(got, want) != 0)
    {
        std::printf("FAIL %-52s got \"%s\" want \"%s\"\n", what, got, want);
        failures++;
    }
}

struct Collected
{
    trainer::SessionEvent events[64];
    int count = 0;

    void add(const trainer::SessionEvent *batch, int n)
    {
        for (int i = 0; i < n && count < 64; ++i)
        {
            events[count++] = batch[i];
        }
    }

    int countOf(trainer::SessionEventKind kind) const
    {
        int n = 0;
        for (int i = 0; i < count; ++i)
        {
            if (events[i].kind == kind)
            {
                n++;
            }
        }
        return n;
    }

    const trainer::SessionEvent *first(trainer::SessionEventKind kind) const
    {
        for (int i = 0; i < count; ++i)
        {
            if (events[i].kind == kind)
            {
                return &events[i];
            }
        }
        return nullptr;
    }
};

static void step(trainer::TrainerSession &session, const trainer::TrainingConfig &config,
                 Collected &collected, float depthMm, uint32_t &nowMs, float dt = 0.1f,
                 bool valid = true)
{
    trainer::Sample sample;
    sample.depthMm = depthMm;
    sample.dtSeconds = dt;
    sample.nowMs = nowMs;
    sample.valid = valid;
    trainer::SessionEvent batch[trainer::kSessionEventsPerTick];
    const int n = session.tick(sample, config, batch);
    collected.add(batch, n);
    nowMs += (uint32_t)(dt * 1000.0f);
}

static void start(trainer::TrainerSession &session, const trainer::TrainingConfig &config,
                  Collected &collected, uint32_t nowMs)
{
    trainer::Command command;
    command.kind = trainer::CommandKind::Start;
    command.nowMs = nowMs;
    session.apply(command, config);
    step(session, config, collected, 0.0f, nowMs, 0.1f, false);
}

static trainer::TrainingConfig defaultConfig()
{
    trainer::TrainingConfig config;
    config.levelCount = 3;
    config.holdSeconds = 3.0f;
    return config;
}

static void testHoldCountsOnce()
{
    trainer::TrainerSession session;
    trainer::TrainingConfig config = defaultConfig();
    Collected collected;
    uint32_t now = 1000;
    start(session, config, collected, now);
    session.apply({trainer::CommandKind::SetGoal, 1, now}, config);

    expectTrue("hold: session starts active", session.active());
    expectInt("hold: event for start", collected.countOf(trainer::SessionEventKind::Started), 1);

    /* 3 s at 50 mm, inside level 1 (40..60). */
    for (int i = 0; i < 31; ++i)
    {
        step(session, config, collected, 50.0f, now);
    }

    expectInt("hold: counted once", collected.countOf(trainer::SessionEventKind::HoldCounted), 1);
    expectInt("hold: session holds", (int)session.view().holds, 1);
    expectNear("hold: peak", session.view().peakMm, 50.0f);
    expectNear("hold: average", session.view().avgMm, 50.0f, 0.01f);

    /* Staying in the band counts a second hold after another 3 s: the acknowledged
     * hold starts again, which is today's rule. */
    for (int i = 0; i < 31; ++i)
    {
        step(session, config, collected, 50.0f, now);
    }
    expectInt("hold: a long stay counts again", (int)session.view().holds, 2);
}

static void testHoldAutoAdvance()
{
    trainer::TrainerSession session;
    trainer::TrainingConfig config = defaultConfig();
    config.autoAdvance = true;
    Collected collected;
    uint32_t now = 0;
    start(session, config, collected, now);
    session.apply({trainer::CommandKind::SetGoal, 1, now}, config);

    for (int i = 0; i < 31; ++i)
    {
        step(session, config, collected, 50.0f, now);
    }

    expectInt("advance: goal moved to 2", session.goalLevel(), 2);
    expectInt("advance: event", collected.countOf(trainer::SessionEventKind::LevelAdvanced), 1);
    expectStr("advance: next band", session.view().goalMm > 59.0f ? "yes" : "no", "yes");
}

static void testRepsNeedReleaseAndEndTheSet()
{
    trainer::TrainerSession session;
    trainer::TrainingConfig config = defaultConfig();
    config.playMode = trainer::kPlayModeReps;
    config.repTarget = 2;
    Collected collected;
    uint32_t now = 0;
    start(session, config, collected, now);

    /* Rep mode with free play takes the first level. */
    step(session, config, collected, 50.0f, now);
    expectInt("reps: first level taken", session.goalLevel(), 1);
    expectInt("reps: notice", collected.countOf(trainer::SessionEventKind::Notice) >= 1 ? 1 : 0, 1);

    for (int i = 0; i < 31; ++i)
    {
        step(session, config, collected, 50.0f, now);
    }
    expectInt("reps: first rep", (int)session.view().repCount, 1);
    expectInt("reps: rep event", collected.countOf(trainer::SessionEventKind::RepCounted), 1);

    /* Staying deep does not count a second rep: the depth has to come back out. */
    for (int i = 0; i < 30; ++i)
    {
        step(session, config, collected, 50.0f, now);
    }
    expectInt("reps: an unreleased rep does not count", (int)session.view().repCount, 1);

    /* Back out, then in again. */
    step(session, config, collected, 0.0f, now);
    expectTrue("reps: armed after release", session.view().repArmed);
    for (int i = 0; i < 31; ++i)
    {
        step(session, config, collected, 50.0f, now);
    }
    expectInt("reps: second rep", (int)session.view().repCount, 2);
    expectInt("reps: set done", collected.countOf(trainer::SessionEventKind::SetDone), 1);
    expectInt("reps: session ended", collected.countOf(trainer::SessionEventKind::Ended), 1);
    expectTrue("reps: inactive after the set", !session.active());
    expectInt("reps: last session holds", (int)session.lastSession().holds, 3);

    const trainer::SessionEvent *done = collected.first(trainer::SessionEventKind::SetDone);
    expectTrue("reps: set done text", done != nullptr && std::strstr(done->text, "set done - 2 reps") != nullptr);
    expectInt("reps: no next level", done != nullptr ? (int)done->level : -1, 0);
}

static void testBreakDoesNotEndTheRun()
{
    trainer::TrainerSession session;
    trainer::TrainingConfig config = defaultConfig();
    config.playMode = trainer::kPlayModeReps;
    config.breakSeconds = 2.0f;
    config.breakDepthMm = 8.0f;
    Collected collected;
    uint32_t now = 0;
    start(session, config, collected, now);

    for (int i = 0; i < 31; ++i)
    {
        step(session, config, collected, 50.0f, now);
    }
    expectInt("break: one rep", (int)session.view().repCount, 1);

    /* Settle at the start and let the rest run out. */
    for (int i = 0; i < 25; ++i)
    {
        step(session, config, collected, 0.0f, now);
    }

    expectTrue("break: run continues", session.active());
    expectInt("break: session holds stay", (int)session.view().holds, 1);
    expectTrue("break: expiry notice",
               collected.countOf(trainer::SessionEventKind::Notice) >= 2);

    /* A second rest needs the depth to leave the zone and come back: the used-up
     * latch is cleared by movement. */
    step(session, config, collected, 20.0f, now);
    for (int i = 0; i < 10; ++i)
    {
        step(session, config, collected, 0.0f, now);
    }
    expectTrue("break: still running", session.active());
}

static void testAutoEnd()
{
    trainer::TrainerSession session;
    trainer::TrainingConfig config = defaultConfig();
    Collected collected;
    uint32_t now = 1000;
    start(session, config, collected, now);

    step(session, config, collected, 20.0f, now);
    expectTrue("autoend: active", session.active());

    /* No usable sample for longer than session_stop_s (8 s). */
    for (int i = 0; i < 90; ++i)
    {
        step(session, config, collected, 0.0f, now, 0.1f, false);
    }

    expectTrue("autoend: inactive", !session.active());
    expectInt("autoend: ended event", collected.countOf(trainer::SessionEventKind::Ended), 1);
}

static void testSetGoalResetsTheHold()
{
    trainer::TrainerSession session;
    trainer::TrainingConfig config = defaultConfig();
    Collected collected;
    uint32_t now = 0;
    start(session, config, collected, now);
    session.apply({trainer::CommandKind::SetGoal, 1, now}, config);

    for (int i = 0; i < 20; ++i)
    {
        step(session, config, collected, 50.0f, now);
    }
    session.apply({trainer::CommandKind::SetGoal, 2, now}, config);
    expectInt("goal: changed", session.goalLevel(), 2);

    /* The next hold needs the full time again; 10 more samples must not count it. */
    for (int i = 0; i < 10; ++i)
    {
        step(session, config, collected, 70.0f, now);
    }
    expectInt("goal: no hold from the old timer", (int)session.view().holds, 0);
}

static void testPeakAndStop()
{
    trainer::TrainerSession session;
    trainer::TrainingConfig config = defaultConfig();
    Collected collected;
    uint32_t now = 0;
    start(session, config, collected, now);

    step(session, config, collected, 30.0f, now);
    step(session, config, collected, 55.0f, now);
    expectNear("peak: deepest", session.view().peakMm, 55.0f);

    session.apply({trainer::CommandKind::ResetPeak, 0, now}, config);
    expectNear("peak: cleared", session.view().peakMm, 0.0f);

    session.apply({trainer::CommandKind::Stop, 0, now}, config);
    step(session, config, collected, 0.0f, now, 0.1f, false);
    expectTrue("stop: inactive", !session.active());
    expectInt("stop: ended event", collected.countOf(trainer::SessionEventKind::Ended), 1);
    expectNear("stop: last session peak", session.lastSession().peakMm, 55.0f);

    /* Stopping twice does nothing. */
    session.apply({trainer::CommandKind::Stop, 0, now}, config);
    expectInt("stop: one ended event", collected.countOf(trainer::SessionEventKind::Ended), 1);
}

int main()
{
    testHoldCountsOnce();
    testHoldAutoAdvance();
    testRepsNeedReleaseAndEndTheSet();
    testBreakDoesNotEndTheRun();
    testAutoEnd();
    testSetGoalResetsTheHold();
    testPeakAndStop();

    if (failures != 0)
    {
        std::printf("%d of %d checks failed\n", failures, checks);
        return 1;
    }
    std::printf("trainer session: %d checks passed\n", checks);
    return 0;
}
