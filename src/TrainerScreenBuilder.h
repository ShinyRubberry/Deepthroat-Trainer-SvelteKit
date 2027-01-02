#pragma once

/*
 *   Assemble a TrainerScreen from the session's view and the panel inputs.
 *
 *   Presentation stays out of the trainer task: main.cpp gathers the current
 *   values and settings, this maps them to the snapshot the display draws, and
 *   the display owns the labels and drawing. Pure C++, so the host tests cover
 *   the mapping without a board.
 */

#include <cstdio>
#include <cstring>

#include "TrainerScreen.h"
#include "TrainerSession.h"

namespace trainer
{

struct ScreenInputs
{
    float depthMm = 0.0f;
    float maxDepthMm = 120.0f;
    int unit = 0;
    int playMode = 0;
    int levelCount = 5;
    bool sensorOk = false;
    bool batteryKnown = false;
    float batteryV = 0.0f;

    bool menuOpen = false;
    uint8_t menuPage = 0;
    const char *menuNotice = "";
    uint32_t menuNoticeMs = 0;

    bool touchPressed = false;
    int16_t touchX = 0;
    int16_t touchY = 0;

    bool wifiConnected = false;
    bool wifiAp = false;
    const char *wifiSsid = "";
    const char *wifiIp = "";
    int16_t wifiRssi = 0;

    bool wifiSetup = false;
    bool apSetupMode = false;
    const char *apSsid = "";
    const char *apPassword = "";
    const char *apIp = "";

    uint8_t calStep = 0;
    float calRangeMm = -1.0f;
    float calZeroMm = -1.0f;
    float calFullMm = -1.0f;
    bool calStable = false;

    uint8_t fx = 0;
    uint32_t fxStartMs = 0;
    uint16_t fxCount = 0;
    const char *fxText = "";

    bool aiActive = false;
    bool aiWarning = false;
    float aiDeadlineS = -1.0f;
    float aiHoldS = 0.0f;
    int aiHeat = 0;
    int aiMistakes = 0;
    int aiSuccessStreak = 0;
    int aiFaultStreak = 0;
    float aiGraceS = -1.0f;
    uint8_t aiGraceKind = 0;
    uint8_t aiNextIntensity = 0;
    uint16_t aiNextDurationMs = 0;
    uint8_t aiGoalKind = 0;
    uint8_t aiPhase = 0;
};

inline TrainerScreen buildScreen(const ScreenInputs &in, const SessionView &view)
{
    TrainerScreen screen;
    screen.depthMm = in.depthMm;
    screen.peakMm = view.peakMm;
    screen.maxDepthMm = in.maxDepthMm;
    screen.gauge = gaugeFraction(in.depthMm, in.maxDepthMm);
    screen.peakGauge = gaugeFraction(view.peakMm, in.maxDepthMm);
    screen.level = view.level;
    screen.goalLevel = view.goalLevel;
    screen.goalMm = view.goalMm;
    screen.goalLimitMm = view.goalLimitMm;
    screen.holdProgress = view.holdProgress;
    screen.holdSeconds = view.holdSecondsHeld;
    screen.holdNeeded = view.holdSecondsNeeded;
    screen.inZone = view.inZone;
    screen.holdComplete = view.holdComplete;
    screen.sessionActive = view.active;
    screen.sessionSeconds = view.seconds;
    screen.sessionAvgMm = view.avgMm;
    screen.sessionHolds = view.holds;
    screen.sensorOk = in.sensorOk;
    screen.batteryKnown = in.batteryKnown;
    screen.batteryV = in.batteryV;
    screen.unit = (uint8_t)in.unit;

    /* Rep mode: the count replaces the level name on the panel. */
    screen.repMode = (in.playMode == kPlayModeReps);
    screen.repCount = view.repCount;
    screen.repBreakS = view.breakS;
    screen.repTarget = view.repTarget;

    /* The panel menu. Its own flag and notice come from the trainer task; the mode and
     * the level it shows are the ones already in use, so the menu never displays a second truth. */
    screen.menuOpen = in.menuOpen;
    screen.menuPage = in.menuPage;
    screen.menuMode = (uint8_t)clampPlayMode(in.playMode);
    screen.menuLevel = view.goalLevel;
    screen.levelCount = (uint8_t)levelCountInUse(in.levelCount);
    snprintf(screen.menuNotice, sizeof(screen.menuNotice), "%s", in.menuNotice != nullptr ? in.menuNotice : "");
    screen.menuNoticeMs = in.menuNoticeMs;
    screen.touchPressed = in.touchPressed;
    screen.touchX = in.touchX;
    screen.touchY = in.touchY;
    screen.wifiConnected = in.wifiConnected;
    screen.wifiAp = in.wifiAp;
    snprintf(screen.wifiSsid, sizeof(screen.wifiSsid), "%s", in.wifiSsid != nullptr ? in.wifiSsid : "");
    snprintf(screen.wifiIp, sizeof(screen.wifiIp), "%s", in.wifiIp != nullptr ? in.wifiIp : "");
    screen.wifiRssi = in.wifiRssi;
    screen.wifiSetup = in.wifiSetup;
    screen.apSetupMode = in.apSetupMode;
    snprintf(screen.apSsid, sizeof(screen.apSsid), "%s", in.apSsid != nullptr ? in.apSsid : "");
    snprintf(screen.apPassword, sizeof(screen.apPassword), "%s", in.apPassword != nullptr ? in.apPassword : "");
    snprintf(screen.apIp, sizeof(screen.apIp), "%s", in.apIp != nullptr ? in.apIp : "");

    /* The calibration guide, when it runs. It needs the same snapshot the other screens do. */
    screen.calStep = in.calStep;
    screen.calRangeMm = in.calRangeMm;
    screen.calZeroMm = in.calZeroMm;
    screen.calFullMm = in.calFullMm;
    screen.calStable = in.calStable;

    /* A panel animation in flight. Its start time lives in the state, so it survives
     * this snapshot being rebuilt ten times a second and ends on its own clock. */
    screen.fx = in.fx;
    screen.fxStartMs = in.fxStartMs;
    screen.fxCount = in.fxCount;
    snprintf(screen.fxText, sizeof(screen.fxText), "%s", in.fxText != nullptr ? in.fxText : "");
    screen.aiActive = in.aiActive;
    screen.aiWarning = in.aiWarning;
    screen.aiDeadlineS = in.aiDeadlineS;
    screen.aiHoldS = in.aiHoldS;
    screen.aiHeat = in.aiHeat;
    screen.aiMistakes = in.aiMistakes;
    screen.aiSuccessStreak = in.aiSuccessStreak;
    screen.aiFaultStreak = in.aiFaultStreak;
    screen.aiGraceS = in.aiGraceS;
    screen.aiGraceKind = in.aiGraceKind;
    screen.aiNextIntensity = in.aiNextIntensity;
    screen.aiNextDurationMs = in.aiNextDurationMs;
    screen.aiGoalKind = in.aiGoalKind;
    screen.aiPhase = in.aiPhase;
    return screen;
}

} // namespace trainer
