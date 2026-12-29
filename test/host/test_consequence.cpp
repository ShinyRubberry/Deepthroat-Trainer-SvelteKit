/*
 *   Host test for src/TrainerConsequence.h.
 *
 *   Covers the consequence domain: name mapping, central caps, role fan-out across
 *   outputs, the rate limit, stop-all, refusals and listener phases.
 *
 *       test/host/run.sh
 */

#include "../../src/TrainerConsequence.h"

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

struct FakeOutput : consequence::Output
{
    const char *name_ = "fake";
    consequence::Role role = consequence::Role::Pain;
    uint32_t targets[4] = {11, 12, 0, 0};
    size_t targetCount = 2;
    int status = 0;
    int delivered = 0;
    int stopped = 0;
    uint8_t lastIntensity = 0;
    uint16_t lastDuration = 0;
    consequence::Kind lastKind = consequence::Kind::Punish;
    size_t lastTargets = 0;

    const char *name() const override { return name_; }

    size_t collectTargets(consequence::Role wanted, uint32_t *ids, size_t max) const override
    {
        if (wanted != role)
        {
            return 0;
        }
        size_t count = targetCount < max ? targetCount : max;
        for (size_t i = 0; i < count; ++i)
        {
            ids[i] = targets[i];
        }
        return count;
    }

    int deliver(const uint32_t *ids, size_t count, const consequence::Request &request,
                char *why, size_t whySize) override
    {
        lastTargets = count;
        if (status != 0)
        {
            std::snprintf(why, whySize, "refused by %s", name_);
            return status;
        }
        delivered++;
        lastIntensity = request.intensity;
        lastDuration = request.durationMs;
        lastKind = request.kind;
        (void)ids;
        return 0;
    }

    void stop() override { stopped++; }
};

struct FakeListener : consequence::Listener
{
    int requested = 0;
    int delivered = 0;
    int rejected = 0;
    const char *lastOutput = "";
    int lastStatus = 0;
    consequence::Kind lastKind = consequence::Kind::Punish;

    void onConsequence(const char *phase, const char *output, const consequence::Request &request,
                       int status, const char *reason) override
    {
        (void)reason;
        lastOutput = output != nullptr ? output : "";
        lastStatus = status;
        lastKind = request.kind;
        if (std::strcmp(phase, "requested") == 0)
        {
            requested++;
        }
        else if (std::strcmp(phase, "delivered") == 0)
        {
            delivered++;
        }
        else if (std::strcmp(phase, "rejected") == 0)
        {
            rejected++;
        }
    }
};

int main()
{
    consequence::Kind kind = consequence::Kind::Warn;
    expectTrue("kind parses warn", consequence::kindFromName("warning", kind) && kind == consequence::Kind::Warn);
    expectTrue("kind parses shock as punish", consequence::kindFromName("shock", kind) && kind == consequence::Kind::Punish);
    expectTrue("kind parses vibrate as reward", consequence::kindFromName("vibrate", kind) && kind == consequence::Kind::Reward);
    expectTrue("kind parses stop", consequence::kindFromName("stop", kind) && kind == consequence::Kind::Stop);
    expectTrue("unknown kind refused", !consequence::kindFromName("tickle", kind));

    consequence::Role role = consequence::Role::Off;
    expectTrue("role parses pain", consequence::roleFromName("pain", role) && role == consequence::Role::Pain);
    expectTrue("role parses pleasure", consequence::roleFromName("pleasure", role) && role == consequence::Role::Pleasure);
    expectTrue("role parses both", consequence::roleFromName("both", role) && role == consequence::Role::Both);
    expectTrue("unknown role refused", !consequence::roleFromName("tickle", role));

    consequence::Service service;
    consequence::Config config;
    config.enabled = true;
    config.maxIntensity = 30;
    config.maxDurationMs = 2000;
    config.minGapMs = 500;
    service.setConfig(config);

    FakeOutput pain;
    pain.name_ = "pain";
    pain.role = consequence::Role::Pain;
    FakeOutput pleasure;
    pleasure.name_ = "pleasure";
    pleasure.role = consequence::Role::Pleasure;
    pleasure.targets[0] = 21;
    pleasure.targetCount = 1;
    service.addOutput(&pain);
    service.addOutput(&pleasure);

    FakeListener listener;
    service.addListener(&listener);

    /* The central envelope clamps before the output sees the request. */
    consequence::Outcome out = service.fireRole(consequence::Role::Pain, consequence::Kind::Punish,
                                                99, 9999, 1000);
    expectInt("role fire is accepted", out.status, 0);
    expectInt("role fire counts targets", out.targets, 2);
    expectInt("intensity clamped to cap", pain.lastIntensity, 30);
    expectInt("duration clamped to cap", pain.lastDuration, 2000);
    expectInt("punish reaches the output as punish", (int)pain.lastKind, (int)consequence::Kind::Punish);
    expectInt("requested event sent", listener.requested, 1);
    expectInt("delivered event sent", listener.delivered, 1);

    /* Warning forces zero intensity and still clamps duration. */
    out = service.fireRole(consequence::Role::Pain, consequence::Kind::Warn, 80, 10, 2000);
    expectInt("warn accepted", out.status, 0);
    expectInt("warn intensity is zero", pain.lastIntensity, 0);
    expectInt("warn duration has a floor", pain.lastDuration, 50);
    expectInt("warn reaches the output as warn", (int)pain.lastKind, (int)consequence::Kind::Warn);

    /* The rate limit is owned by the service. */
    out = service.fireRole(consequence::Role::Pain, consequence::Kind::Punish, 10, 100, 2200);
    expectInt("inside the gap is refused", out.status, 429);
    expectTrue("rate refusal has a reason", std::strstr(out.reason, "too soon") != nullptr);
    out = service.fireRole(consequence::Role::Pain, consequence::Kind::Punish, 10, 100, 2500);
    expectInt("after the gap is accepted", out.status, 0);

    /* A role with no target on any output is refused, and pleasure only hits its output. */
    out = service.fireRole(consequence::Role::Pleasure, consequence::Kind::Reward, 12, 300, 3500);
    expectInt("pleasure is accepted", out.status, 0);
    expectInt("pleasure sends one target", out.targets, 1);
    expectInt("pleasure only reaches its output", pleasure.delivered, 1);
    expectInt("pain is not targeted by pleasure", pain.delivered, 3);

    /* Partial failure succeeds if at least one output accepted; all-fail reports the refusal. */
    FakeOutput broken;
    broken.name_ = "broken";
    broken.role = consequence::Role::Pain;
    broken.targets[0] = 31;
    broken.targetCount = 1;
    broken.status = 503;
    service.addOutput(&broken);
    out = service.fireRole(consequence::Role::Pain, consequence::Kind::Punish, 10, 100, 4500);
    expectInt("partial fan-out succeeds", out.status, 0);
    expectInt("partial fan-out counts accepted targets", out.targets, 2);
    pain.status = 409;
    broken.status = 409;
    out = service.fireRole(consequence::Role::Pain, consequence::Kind::Punish, 10, 100, 5500);
    expectInt("all outputs refused", out.status, 409);
    expectInt("all-output refusal counts no targets", out.targets, 0);
    expectTrue("all-output refusal carries the reason", std::strstr(out.reason, "refused") != nullptr);
    pain.status = 0;

    /* Explicit target routing names an output and target ID. */
    uint32_t id = 21;
    out = service.fireTargets("pleasure", &id, 1, consequence::Kind::Reward, 15, 400, 6500);
    expectInt("explicit target accepted", out.status, 0);
    expectInt("explicit target count", out.targets, 1);
    expectInt("explicit target reaches the named output", pleasure.lastTargets, 1);
    out = service.fireTargets("missing", &id, 1, consequence::Kind::Reward, 15, 400, 7500);
    expectInt("unknown output refused", out.status, 404);

    /* Stop reaches every output and is not rate limited. */
    const int stopsBefore = pain.stopped + pleasure.stopped + broken.stopped;
    service.stopAll(7600);
    expectInt("stop reaches all outputs", pain.stopped + pleasure.stopped + broken.stopped - stopsBefore, 3);

    /* Disabled service refuses without touching an output. */
    config.enabled = false;
    service.setConfig(config);
    const int deliveredBefore = pain.delivered;
    out = service.fireRole(consequence::Role::Pain, consequence::Kind::Punish, 10, 100, 8000);
    expectInt("disabled service refuses", out.status, 409);
    expectInt("disabled service does not deliver", pain.delivered, deliveredBefore);
    expectTrue("disabled refusal has a reason", std::strstr(out.reason, "off") != nullptr);

    if (failures == 0)
    {
        std::printf("test_consequence: %d checks passed\n", checks);
        return 0;
    }
    std::printf("test_consequence: %d of %d checks failed\n", failures, checks);
    return 1;
}
