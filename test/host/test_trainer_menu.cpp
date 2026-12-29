/*
 *   Host test for src/TrainerMenu.h.
 *
 *   Covers the panel menu layout: every target inside the safe circle, target floors,
 *   gaps, hit testing per page, allowed actions, the swipe classifier and the Wi-Fi
 *   quality labels.
 */

#include "../../src/TrainerMenu.h"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace trainer;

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

static void expectStr(const char *what, const char *got, const char *want)
{
    checks++;
    if (std::strcmp(got, want) != 0)
    {
        std::printf("FAIL %-58s got '%s' want '%s'\n", what, got, want);
        failures++;
    }
}

static void expectRectInside(const char *what, const MenuRect &rect)
{
    checks++;
    const float maxX = std::fabs(rect.cx) + rect.halfW;
    const float maxY = std::fabs(rect.cy) + rect.halfH;
    /* Actually check the furthest corner from the centre. */
    const float x = std::fabs(rect.cx) + rect.halfW;
    const float y = std::fabs(rect.cy) + rect.halfH;
    const float radius = std::sqrt(x * x + y * y);
    if (radius > kPanelSafeRadius)
    {
        std::printf("FAIL %-58s corner radius %.1f > %.1f (max %.0f,%.0f)\n",
                    what, radius, kPanelSafeRadius, maxX, maxY);
        failures++;
    }
}

static void expectStadiumInside(const char *what, float cx, float cy, float halfW, float halfH)
{
    /* The furthest point of a stadium is on a cap: origin distance to the cap centre plus
     * the cap radius. */
    checks++;
    const float straight = halfW - halfH;
    const float capX = std::fabs(cx) + straight;
    const float radius = std::sqrt(capX * capX + cy * cy) + halfH;
    if (radius > kPanelSafeRadius + 0.01f)
    {
        std::printf("FAIL %-58s stadium radius %.1f > %.1f\n", what, radius, kPanelSafeRadius);
        failures++;
    }
}

static void expectRectSize(const char *what, const MenuRect &rect, float minW, float minH)
{
    checks++;
    if (rect.halfW * 2.0f < minW || rect.halfH * 2.0f < minH)
    {
        std::printf("FAIL %-58s %.0fx%.0f below %.0fx%.0f\n", what, rect.halfW * 2.0f,
                    rect.halfH * 2.0f, minW, minH);
        failures++;
    }
}

static void expectCenterHit(uint8_t page, const MenuRect &rect, int action, const char *what)
{
    expectInt(what, menuHitAction(page, rect.cx, rect.cy), action);
}

int main()
{
    /* ---- page ids are the published contract ------------------------------ */
    expectInt("gauge is page 0", kPageGauge, 0);
    expectInt("home is page 1", kPageHome, 1);
    expectInt("play is page 2", kPagePlay, 2);
    expectInt("level is page 3", kPageLevel, 3);
    expectInt("settings is page 4", kPageSettings, 4);
    expectInt("wifi is page 5", kPageWifi, 5);
    expectInt("calibrate is page 6", kPageCalibrate, 6);
    expectInt("calibration guide is page 7", kPageCalGuide, 7);

    /* ---- action ids ------------------------------------------------------- */
    expectInt("menu button keeps the old chip id", kMenuPressMenuButton, 10);
    expectInt("capture keeps the old capture id", kMenuPressCalCapture, 9);
    expectInt("there are sixteen actions", kMenuPressCount, 16);

    /* ---- inside the safe circle ------------------------------------------- */
    expectRectInside("home play", kHomePlayRect);
    expectRectInside("home settings", kHomeSettingsRect);
    expectStadiumInside("nav button drawn", kMenuNavCx, kMenuNavCy, kMenuNavHalfW, kMenuNavHalfH);
    expectStadiumInside("nav button touch target", kMenuNavCx, kMenuNavCy,
                        kMenuNavTouchHalfW, kMenuNavTouchHalfH);
    expectRectInside("play mode", kPlayModeRect);
    expectRectInside("play level", kPlayLevelRect);

    expectRectInside("level minus", kLevelMinusRect);
    expectRectInside("level plus", kLevelPlusRect);
    expectRectInside("settings wifi", kSettingsWifiRect);
    expectRectInside("settings calibrate", kSettingsCalibrationRect);
    expectRectInside("calibrate set zero", kCalibrateSetZeroRect);
    expectRectInside("calibrate full", kCalibrateFullRect);
    expectRectInside("wifi setup toggle", kWifiSetupRect);
    expectTrue("nav button drawn is 84x84",
               kMenuNavHalfW * 2.0f == 84.0f && kMenuNavHalfH * 2.0f == 84.0f);
    expectTrue("nav touch target is 110x110",
               kMenuNavTouchHalfW * 2.0f == 110.0f && kMenuNavTouchHalfH * 2.0f == 110.0f);
    expectTrue("gauge menu button and menu nav button share position and size",
               kMenuButtonCx == kMenuNavCx && kMenuButtonCy == kMenuNavCy &&
                   kMenuButtonHalfW == kMenuNavHalfW && kMenuButtonHalfH == kMenuNavHalfH &&
                   kMenuButtonTouchHalfW == kMenuNavTouchHalfW &&
                   kMenuButtonTouchHalfH == kMenuNavTouchHalfH);
    expectStadiumInside("gauge menu button drawn", kMenuButtonCx, kMenuButtonCy, kMenuButtonHalfW, kMenuButtonHalfH);
    expectStadiumInside("gauge menu button touch target", kMenuButtonCx, kMenuButtonCy,
                        kMenuButtonTouchHalfW, kMenuButtonTouchHalfH);
    expectStadiumInside("primary button", kMenuPrimaryCx, kMenuPrimaryCy, kMenuPrimaryHalfW, kMenuPrimaryHalfH);

    /* ---- target floors: primary >= 110, secondary (BACK) >= 90 ------------ */
    expectRectSize("home play", kHomePlayRect, kMenuTargetPrimary, kMenuTargetPrimary);
    expectRectSize("home settings", kHomeSettingsRect, kMenuTargetPrimary, kMenuTargetPrimary);

    expectRectSize("play mode", kPlayModeRect, kMenuTargetPrimary, kMenuTargetPrimary);
    expectRectSize("play level", kPlayLevelRect, kMenuTargetPrimary, kMenuTargetPrimary);

    expectRectSize("level minus", kLevelMinusRect, kMenuTargetPrimary, kMenuTargetPrimary);
    expectRectSize("level plus", kLevelPlusRect, kMenuTargetPrimary, kMenuTargetPrimary);
    expectRectSize("settings wifi", kSettingsWifiRect, kMenuTargetPrimary, kMenuTargetPrimary);
    expectRectSize("settings calibrate", kSettingsCalibrationRect, kMenuTargetPrimary, kMenuTargetPrimary);
    expectRectSize("calibrate set zero", kCalibrateSetZeroRect, kMenuTargetPrimary, kMenuTargetPrimary);
    expectRectSize("calibrate full", kCalibrateFullRect, kMenuTargetPrimary, kMenuTargetPrimary);
    expectRectSize("wifi setup toggle", kWifiSetupRect, kMenuTargetSecondary, kMenuTargetSecondary);

    expectTrue("gauge menu button drawn is 84x84",
               kMenuButtonHalfW * 2.0f == 84.0f && kMenuButtonHalfH * 2.0f == 84.0f);
    expectTrue("gauge menu touch target is 110x110 (the secondary floor)",
               kMenuButtonTouchHalfW * 2.0f >= kMenuTargetSecondary &&
                   kMenuButtonTouchHalfH * 2.0f >= kMenuTargetSecondary &&
                   kMenuButtonTouchHalfW * 2.0f == 110.0f && kMenuButtonTouchHalfH * 2.0f == 110.0f);
    expectTrue("primary button is 300x110, matching the rows",
               kMenuPrimaryHalfW * 2.0f == 300.0f && kMenuPrimaryHalfH * 2.0f == 110.0f);
    expectTrue("home rows and settings rows share one width",
               kHomePlayRect.halfW == kSettingsWifiRect.halfW &&
                   kHomePlayRect.halfW == kHomeSettingsRect.halfW);
    expectTrue("play option tiles are one size and aligned",
               kPlayModeRect.halfW == kPlayLevelRect.halfW &&
                   kPlayModeRect.halfH == kPlayLevelRect.halfH &&
                   kPlayModeRect.cy == kPlayLevelRect.cy);
    expectTrue("home order is SETTINGS above PLAY above the close icon",
               kHomeSettingsRect.cy < kHomePlayRect.cy &&
                   (kHomePlayRect.cy + kHomePlayRect.halfH) <
                       (kMenuNavCy - kMenuNavTouchHalfH));
    expectTrue("settings and home rows share the same positions and size",
               kSettingsWifiRect.cy == kHomeSettingsRect.cy &&
                   kSettingsCalibrationRect.cy == kHomePlayRect.cy &&
                   kSettingsWifiRect.halfW == kHomeSettingsRect.halfW);

    /* ---- gaps of at least 16 px -------------------------------------------- */
    expectTrue("home gap settings/play is 16",
               (kHomePlayRect.cy - kHomePlayRect.halfH) -
                       (kHomeSettingsRect.cy + kHomeSettingsRect.halfH) >= kMenuTargetGap - 0.01f);
    expectTrue("home play to close nav touch gap is 16",
               (kMenuNavCy - kMenuNavTouchHalfH) -
                       (kHomePlayRect.cy + kHomePlayRect.halfH) >= kMenuTargetGap - 0.01f);
    expectTrue("play tiles gap is 16",
               (kPlayLevelRect.cx - kPlayLevelRect.halfW) -
                       (kPlayModeRect.cx + kPlayModeRect.halfW) >= kMenuTargetGap - 0.01f);
    expectTrue("play start to tiles gap is at least 16",
               (kPlayModeRect.cy - kPlayModeRect.halfH) -
                       (kMenuPrimaryCy + kMenuPrimaryHalfH) >= kMenuTargetGap - 0.01f);
    expectTrue("play tiles to back nav touch gap is at least 16",
               (kMenuNavCy - kMenuNavTouchHalfH) -
                       (kPlayModeRect.cy + kPlayModeRect.halfH) >= kMenuTargetGap - 0.01f);
    expectTrue("settings rows gap is 16",
               (kSettingsCalibrationRect.cy - kSettingsCalibrationRect.halfH) -
                       (kSettingsWifiRect.cy + kSettingsWifiRect.halfH) >= kMenuTargetGap - 0.01f);
    expectTrue("calibrate rows gap is 16",
               (kCalibrateFullRect.cy - kCalibrateFullRect.halfH) -
                       (kCalibrateSetZeroRect.cy + kCalibrateSetZeroRect.halfH) >= kMenuTargetGap - 0.01f);
    expectTrue("wifi setup toggle to back nav touch gap is 16",
               (kMenuNavCy - kMenuNavTouchHalfH) -
                       (kWifiSetupRect.cy + kWifiSetupRect.halfH) >= kMenuTargetGap - 0.01f);

    /* ---- hit testing per page ---------------------------------------------- */
    expectInt("gauge menu button is hit",
              menuHitAction(kPageGauge, kMenuButtonCx, kMenuButtonCy), kMenuPressMenuButton);
    expectTrue("a tap on the round touch target's edge is a hit",
               menuButtonHit(kMenuButtonTouchHalfW - 0.5f, kMenuButtonCy));
    expectInt("gauge beside the touch target is a miss", menuHitAction(kPageGauge, -60.0f, kMenuButtonCy), -1);
    expectInt("gauge above the button is a miss", menuHitAction(kPageGauge, 0.0f, 90.0f), -1);
    expectTrue("a square corner outside the round touch target is a miss",
               !menuStadiumHit(kMenuButtonCx, kMenuButtonCy, kMenuButtonTouchHalfW, kMenuButtonTouchHalfH,
                               kMenuButtonTouchHalfW, kMenuButtonCy + kMenuButtonTouchHalfH));

    expectCenterHit(kPageHome, kHomePlayRect, kMenuPressHomePlay, "home play hit");
    expectCenterHit(kPageHome, kHomeSettingsRect, kMenuPressHomeSettings, "home settings hit");
    expectInt("home close nav hit", menuHitAction(kPageHome, kMenuNavCx, kMenuNavCy),
              kMenuPressHomeClose);
    expectInt("home gap between settings and play is a miss", menuHitAction(kPageHome, 0.0f, -37.0f), -1);
    expectInt("home gap between play and close is a miss", menuHitAction(kPageHome, 0.0f, 89.0f), -1);
    expectInt("home outside the rows is a miss", menuHitAction(kPageHome, 200.0f, 0.0f), -1);

    expectInt("play back nav hit", menuHitAction(kPagePlay, kMenuNavCx, kMenuNavCy), kMenuPressBack);
    expectCenterHit(kPagePlay, kPlayModeRect, kMenuPressPlayMode, "play mode hit");
    expectCenterHit(kPagePlay, kPlayLevelRect, kMenuPressPlayLevel, "play level hit");
    expectInt("play start is the primary button", menuHitAction(kPagePlay, kMenuPrimaryCx, kMenuPrimaryCy),
              kMenuPressPlayStart);
    expectInt("gap between play columns is a miss", menuHitAction(kPagePlay, 0.0f, 10.0f), -1);
    expectInt("gap between play tiles and start is a miss", menuHitAction(kPagePlay, 0.0f, -60.0f), -1);

    expectCenterHit(kPageLevel, kLevelMinusRect, kMenuPressLevelMinus, "level minus hit");
    expectCenterHit(kPageLevel, kLevelPlusRect, kMenuPressLevelPlus, "level plus hit");
    expectInt("level back nav hit", menuHitAction(kPageLevel, kMenuNavCx, kMenuNavCy), kMenuPressBack);
    expectInt("the level value area is not a target", menuHitAction(kPageLevel, 0.0f, 0.0f), -1);

    expectCenterHit(kPageSettings, kSettingsWifiRect, kMenuPressSettingsWifi, "settings wifi hit");
    expectCenterHit(kPageSettings, kSettingsCalibrationRect, kMenuPressSettingsCalibration, "settings calibrate hit");
    expectInt("settings back nav hit", menuHitAction(kPageSettings, kMenuNavCx, kMenuNavCy), kMenuPressBack);
    expectInt("settings row gap is a miss", menuHitAction(kPageSettings, 0.0f, -37.0f), -1);

    expectInt("wifi back nav hit", menuHitAction(kPageWifi, kMenuNavCx, kMenuNavCy), kMenuPressBack);
    expectCenterHit(kPageWifi, kWifiSetupRect, kMenuPressWifiSetup, "wifi setup toggle hit");
    expectInt("wifi gap above toggle is a miss", menuHitAction(kPageWifi, 0.0f, -30.0f), -1);

    expectCenterHit(kPageCalibrate, kCalibrateSetZeroRect, kMenuPressCalSetZero, "calibrate set zero hit");
    expectCenterHit(kPageCalibrate, kCalibrateFullRect, kMenuPressCalFull, "calibrate full hit");
    expectInt("calibrate back nav hit", menuHitAction(kPageCalibrate, kMenuNavCx, kMenuNavCy), kMenuPressBack);

    expectInt("guide back nav hit", menuHitAction(kPageCalGuide, kMenuNavCx, kMenuNavCy), kMenuPressBack);
    expectTrue("guide capture/finish is hit",
               menuHitAction(kPageCalGuide, kMenuPrimaryCx, kMenuPrimaryCy) == kMenuPressCalCapture);
    expectInt("guide centre is not a target", menuHitAction(kPageCalGuide, 0.0f, 0.0f), -1);

    /* ---- action -> page validation ---------------------------------------- */
    expectTrue("home allows play", menuActionAllowed(kPageHome, kMenuPressHomePlay));
    expectTrue("home refuses settings wifi directly", !menuActionAllowed(kPageHome, kMenuPressSettingsWifi));
    expectTrue("play allows start", menuActionAllowed(kPagePlay, kMenuPressPlayStart));
    expectTrue("play refuses capture", !menuActionAllowed(kPagePlay, kMenuPressCalCapture));
    expectTrue("level allows minus", menuActionAllowed(kPageLevel, kMenuPressLevelMinus));
    expectTrue("level refuses plus on the wrong id", !menuActionAllowed(kPageLevel, kMenuPressPlayMode));
    expectTrue("wifi allows back and setup", menuActionAllowed(kPageWifi, kMenuPressBack) &&
                                                menuActionAllowed(kPageWifi, kMenuPressWifiSetup) &&
                                                !menuActionAllowed(kPageWifi, kMenuPressSettingsWifi));
    expectTrue("cal guide allows capture and back",
               menuActionAllowed(kPageCalGuide, kMenuPressCalCapture) &&
                   menuActionAllowed(kPageCalGuide, kMenuPressBack));
    expectTrue("cal guide refuses start", !menuActionAllowed(kPageCalGuide, kMenuPressPlayStart));

    /* ---- software rotation touch mapping ---------------------------------- */
    {
        float ux = 0.0f, uy = 0.0f;
        menuRotateTouch(0, 12, 34, 466, &ux, &uy);
        expectTrue("rotation 0 leaves the point unchanged", ux == 12.0f && uy == 34.0f);
        menuRotateTouch(3, 0, 0, 466, &ux, &uy);
        expectTrue("rotation 3 maps physical top-left to UI top-right", ux == 465.0f && uy == 0.0f);
        menuRotateTouch(3, 466 - 1, 0, 466, &ux, &uy);
        expectTrue("rotation 3 maps physical top-right to UI bottom-right", ux == 465.0f && uy == 465.0f);
        menuRotateTouch(3, 233, 232, 466, &ux, &uy);
        expectTrue("rotation 3 maps the physical centre to the UI centre", ux == 233.0f && uy == 233.0f);
        menuRotateTouch(1, 0, 0, 466, &ux, &uy);
        expectTrue("rotation 1 is the opposite quarter turn", ux == 0.0f && uy == 465.0f);
    }

    /* ---- swipe classifier -------------------------------------------------- */
    expectInt("a right swipe is recognised",
              (int)classifySwipe(50.0f, 0.0f, 300), (int)SwipeDirection::right);
    expectInt("a left swipe is recognised",
              (int)classifySwipe(-60.0f, 10.0f, 500), (int)SwipeDirection::left);
    expectInt("short travel is a tap, not a swipe",
              (int)classifySwipe(39.0f, 0.0f, 200), (int)SwipeDirection::none);
    expectInt("diagonal travel is not a horizontal swipe",
              (int)classifySwipe(50.0f, 40.0f, 300), (int)SwipeDirection::none);
    expectInt("a slow drag is not a swipe",
              (int)classifySwipe(60.0f, 0.0f, 900), (int)SwipeDirection::none);
    expectInt("exactly the minimum distance is a swipe",
              (int)classifySwipe(-40.0f, 0.0f, 800), (int)SwipeDirection::left);
    expectInt("no movement is not a swipe",
              (int)classifySwipe(0.0f, 0.0f, 100), (int)SwipeDirection::none);

    /* ---- Wi-Fi quality labels ---------------------------------------------- */
    expectStr("good at -60", wifiQualityName(-60), "GOOD");
    expectStr("fair at -61", wifiQualityName(-61), "FAIR");
    expectStr("fair at -75", wifiQualityName(-75), "FAIR");
    expectStr("weak at -76", wifiQualityName(-76), "WEAK");
    expectInt("good is zone level", wifiQualityLevel(-60), 0);
    expectInt("fair is goal level", wifiQualityLevel(-70), 1);
    expectInt("weak is warn level", wifiQualityLevel(-90), 2);

    if (failures != 0)
    {
        std::printf("%d of %d menu checks failed\n", failures, checks);
        return 1;
    }
    std::printf("%d menu checks passed\n", checks);
    return 0;
}
