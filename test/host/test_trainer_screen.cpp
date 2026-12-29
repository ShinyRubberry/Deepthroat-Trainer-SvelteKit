/*
 *   Host test for src/TrainerScreenBuilder.h.
 *
 *   Covers the mapping from the session view and panel inputs to the snapshot the
 *   display draws, including the menu lock, rep mode and text truncation.
 */

#include "../../src/TrainerScreenBuilder.h"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace trainer;

static int failures = 0;
static int checks = 0;

static void expectNear(const char *what, float got, float want, float tolerance = 0.001f)
{
    checks++;
    if (!(std::fabs(got - want) <= tolerance))
    {
        std::printf("FAIL %-52s got %.4f want %.4f\n", what, got, want);
        failures++;
    }
}

static void expectInt(const char *what, int got, int want)
{
    checks++;
    if (got != want)
    {
        std::printf("FAIL %-52s got %d want %d\n", what, got, want);
        failures++;
    }
}

static void expectText(const char *what, const char *got, const char *want)
{
    checks++;
    if (std::strcmp(got, want) != 0)
    {
        std::printf("FAIL %-52s got '%s' want '%s'\n", what, got, want);
        failures++;
    }
}

int main()
{
    SessionView view;
    view.active = true;
    view.peakMm = 80.0f;
    view.level = 2;
    view.goalLevel = 3;
    view.goalMm = 70.0f;
    view.goalLimitMm = 90.0f;
    view.holdProgress = 0.5f;
    view.holdSecondsHeld = 1.5f;
    view.holdSecondsNeeded = 3.0f;
    view.inZone = true;
    view.holdComplete = true;
    view.seconds = 42.0f;
    view.avgMm = 55.0f;
    view.holds = 4;
    view.repCount = 2;
    view.repTarget = 5;
    view.breakS = 3;

    ScreenInputs in;
    in.depthMm = 60.0f;
    in.maxDepthMm = 120.0f;
    in.unit = 1;
    in.playMode = kPlayModeReps;
    in.levelCount = 7;
    in.sensorOk = true;
    in.batteryKnown = true;
    in.batteryV = 3.9f;
    in.menuOpen = true;
    in.menuPage = 2;
    in.menuNotice = "PLAYING - MENU LOCKED";
    in.menuNoticeMs = 1234;
    in.touchPressed = true;
    in.touchX = 300;
    in.touchY = 250;
    in.wifiConnected = true;
    in.wifiAp = false;
    in.wifiSsid = "TestNet";
    in.wifiIp = "10.0.0.2";
    in.wifiRssi = -60;
    in.wifiSetup = true;
    in.apSetupMode = true;
    in.apSsid = "DTT-Trainer-1174";
    in.apPassword = "dtt-trainer";
    in.apIp = "192.168.4.1";
    in.calStep = kCalStepFull;
    in.calRangeMm = 30.0f;
    in.calZeroMm = 50.0f;
    in.calFullMm = 20.0f;
    in.calStable = true;
    in.fx = 2;
    in.fxStartMs = 999;
    in.fxCount = 7;
    in.fxText = "GREAT JOB";

    const TrainerScreen screen = buildScreen(in, view);
    expectNear("depth copied", screen.depthMm, 60.0f);
    expectNear("peak copied", screen.peakMm, 80.0f);
    expectNear("max depth copied", screen.maxDepthMm, 120.0f);
    expectNear("gauge fraction", screen.gauge, 0.5f);
    expectNear("peak gauge fraction", screen.peakGauge, 80.0f / 120.0f);
    expectInt("level copied", screen.level, 2);
    expectInt("goal level copied", screen.goalLevel, 3);
    expectNear("goal mm copied", screen.goalMm, 70.0f);
    expectNear("goal limit copied", screen.goalLimitMm, 90.0f);
    expectNear("hold progress copied", screen.holdProgress, 0.5f);
    expectNear("hold seconds copied", screen.holdSeconds, 1.5f);
    expectNear("hold needed copied", screen.holdNeeded, 3.0f);
    expectInt("in zone copied", screen.inZone, 1);
    expectInt("hold complete copied", screen.holdComplete, 1);
    expectInt("session active copied", screen.sessionActive, 1);
    expectNear("session seconds copied", screen.sessionSeconds, 42.0f);
    expectNear("session avg copied", screen.sessionAvgMm, 55.0f);
    expectInt("session holds copied", (int)screen.sessionHolds, 4);
    expectInt("rep mode from play mode", screen.repMode, 1);
    expectInt("rep count copied", screen.repCount, 2);
    expectInt("rep target copied", screen.repTarget, 5);
    expectInt("rep break copied", screen.repBreakS, 3);
    expectInt("sensor ok copied", screen.sensorOk, 1);
    expectInt("battery known copied", screen.batteryKnown, 1);
    expectNear("battery volts copied", screen.batteryV, 3.9f);
    expectInt("unit copied", screen.unit, 1);
    expectInt("menu open copied", screen.menuOpen, 1);
    expectInt("menu page copied", screen.menuPage, 2);
    expectInt("menu mode clamped from play mode", screen.menuMode, kPlayModeReps);
    expectInt("menu level mirrors goal", screen.menuLevel, 3);
    expectInt("menu level count in use", screen.levelCount, 7);
    expectText("menu notice copied", screen.menuNotice, "PLAYING - MENU LOCKED");
    expectInt("menu notice time copied", (int)screen.menuNoticeMs, 1234);
    expectInt("touch pressed copied", screen.touchPressed, 1);
    expectInt("touch x copied", screen.touchX, 300);
    expectInt("touch y copied", screen.touchY, 250);
    expectInt("wifi connected copied", screen.wifiConnected, 1);
    expectInt("wifi ap copied", screen.wifiAp, 0);
    expectText("wifi ssid copied", screen.wifiSsid, "TestNet");
    expectText("wifi ip copied", screen.wifiIp, "10.0.0.2");
    expectInt("wifi rssi copied", screen.wifiRssi, -60);
    expectInt("wifi setup copied", screen.wifiSetup, 1);
    expectInt("ap setup mode copied", screen.apSetupMode, 1);
    expectText("ap ssid copied", screen.apSsid, "DTT-Trainer-1174");
    expectText("ap password copied", screen.apPassword, "dtt-trainer");
    expectText("ap ip copied", screen.apIp, "192.168.4.1");
    expectInt("calibration step copied", screen.calStep, kCalStepFull);
    expectNear("cal range copied", screen.calRangeMm, 30.0f);
    expectNear("cal zero copied", screen.calZeroMm, 50.0f);
    expectNear("cal full copied", screen.calFullMm, 20.0f);
    expectInt("cal stable copied", screen.calStable, 1);
    expectInt("fx copied", screen.fx, 2);
    expectInt("fx start copied", (int)screen.fxStartMs, 999);
    expectInt("fx count copied", screen.fxCount, 7);
    expectText("fx text copied", screen.fxText, "GREAT JOB");

    /* Session inactive unlocks the menu; hold mode is not rep mode. */
    SessionView idle;
    ScreenInputs freePlay;
    freePlay.maxDepthMm = 100.0f;
    freePlay.playMode = kPlayModeHold;
    freePlay.levelCount = 0;
    freePlay.menuOpen = false;
    freePlay.wifiSsid = "this ssid is far too long for the snapshot buffer";
    freePlay.wifiIp = "this ip is far too long for the snapshot buffer";
    freePlay.fxText = "this praise text is too long";
    freePlay.apSsid = "this hotspot name is far too long for the snapshot buffer";
    freePlay.apPassword = "this hotspot password is far too long for the snapshot buffer padding";
    freePlay.apIp = "this ap ip is far too long";
    const TrainerScreen idleScreen = buildScreen(freePlay, idle);
    expectInt("hold mode is not rep mode", idleScreen.repMode, 0);
    expectInt("level count falls back to one", idleScreen.levelCount, 1);
    expectInt("ssid truncated to buffer", (int)std::strlen(idleScreen.wifiSsid), 32);
    expectInt("ip truncated to buffer", (int)std::strlen(idleScreen.wifiIp), 15);
    expectInt("fx text truncated to buffer", (int)std::strlen(idleScreen.fxText), 23);
    expectInt("ap ssid truncated to buffer", (int)std::strlen(idleScreen.apSsid), 32);
    expectInt("ap password truncated to buffer", (int)std::strlen(idleScreen.apPassword), 64);
    expectInt("ap ip truncated to buffer", (int)std::strlen(idleScreen.apIp), 15);

    if (failures != 0)
    {
        std::printf("%d of %d checks failed\n", failures, checks);
        return 1;
    }
    std::printf("%d screen builder checks passed\n", checks);
    return 0;
}
