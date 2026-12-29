#pragma once

/*
 *   The panel menu's geometry, hit testing, gestures and Wi-Fi labels.
 *
 *   Pure C++ (no Arduino headers), so the host tests can drive every target and
 *   the swipe classifier without a board. The display draws from the same
 *   rectangles the touch handler hit-tests, so a control cannot be painted in one
 *   place and picked in another.
 *
 *   Coordinates are offsets from the panel centre in pixels, positive down.
 *   Every tappable control sits inside kPanelSafeRadius; primary controls are at
 *   least 110 px in both directions, secondary controls at least 90 px, and the
 *   gap between controls is at least 16 px.
 */

#include <cmath>
#include <cstdint>

#include "trainer_math.h"

namespace trainer
{

constexpr float kPanelSafeRadius = 220.0f;
constexpr float kMenuTargetPrimary = 110.0f;
constexpr float kMenuTargetSecondary = 90.0f;
constexpr float kMenuTargetGap = 16.0f;

/* Menu pages. The values are published as `menu_page`; 0 is the gauge (menu closed). */
constexpr uint8_t kPageGauge = 0;
constexpr uint8_t kPageHome = 1;
constexpr uint8_t kPagePlay = 2;
constexpr uint8_t kPageLevel = 3;
constexpr uint8_t kPageSettings = 4;
constexpr uint8_t kPageWifi = 5;
constexpr uint8_t kPageCalibrate = 6;
constexpr uint8_t kPageCalGuide = 7;
constexpr uint8_t kPageCount = 8;

/* Named action ids for the REST/console menu hook. 9 (capture) and 10 (menu
 * button) keep their old numbers so existing scripts stay meaningful. */
constexpr int kMenuPressHomePlay = 0;
constexpr int kMenuPressHomeSettings = 1;
constexpr int kMenuPressHomeClose = 2;
constexpr int kMenuPressPlayMode = 3;
constexpr int kMenuPressPlayLevel = 4;
constexpr int kMenuPressPlayStart = 5;
constexpr int kMenuPressBack = 6;
constexpr int kMenuPressLevelMinus = 7;
constexpr int kMenuPressLevelPlus = 8;
constexpr int kMenuPressCalCapture = 9;
constexpr int kMenuPressMenuButton = 10;
constexpr int kMenuPressSettingsWifi = 11;
constexpr int kMenuPressSettingsCalibration = 12;
constexpr int kMenuPressCalSetZero = 13;
constexpr int kMenuPressCalFull = 14;
constexpr int kMenuPressWifiSetup = 15;
constexpr int kMenuPressCount = 16;

struct MenuRect
{
    float cx;
    float cy;
    float halfW;
    float halfH;
};

inline bool menuRectHit(const MenuRect &rect, float dx, float dy)
{
    return (dx >= rect.cx - rect.halfW) && (dx <= rect.cx + rect.halfW) &&
           (dy >= rect.cy - rect.halfH) && (dy <= rect.cy + rect.halfH);
}

/* A stadium: straight middle with semicircular caps of radius halfH. Primary
 * buttons use it so their corners pull inside the round glass. */
inline bool menuStadiumHit(float cx, float cy, float halfW, float halfH, float dx, float dy)
{
    if (fabsf(dy - cy) > halfH)
    {
        return false;
    }
    const float straight = (halfW > halfH) ? (halfW - halfH) : 0.0f;
    const float px = dx - cx;
    if (fabsf(px) <= straight)
    {
        return true;
    }
    const float capX = (px > 0.0f) ? straight : -straight;
    const float ox = px - capX;
    const float oy = dy - cy;
    return (ox * ox + oy * oy) <= (halfH * halfH);
}

/* ------------------------------------------------------------------ layouts ---- */

/* The circular button at bottom centre is the same control on every page: 84x84 drawn,
 * 110x110 touch target. It is the burger menu button on the gauge, the X close button
 * on Home and the left-arrow back button on subpages. */
constexpr float kMenuNavCx = 0.0f;
constexpr float kMenuNavCy = 152.0f;
constexpr float kMenuNavHalfW = 42.0f;
constexpr float kMenuNavHalfH = 42.0f;
constexpr float kMenuNavTouchHalfW = 55.0f;
constexpr float kMenuNavTouchHalfH = 55.0f;

inline bool menuNavHit(float dx, float dy)
{
    return menuStadiumHit(kMenuNavCx, kMenuNavCy, kMenuNavTouchHalfW, kMenuNavTouchHalfH, dx, dy);
}

constexpr float kMenuButtonCx = kMenuNavCx;
constexpr float kMenuButtonCy = kMenuNavCy;
constexpr float kMenuButtonHalfW = kMenuNavHalfW;
constexpr float kMenuButtonHalfH = kMenuNavHalfH;
constexpr float kMenuButtonTouchHalfW = kMenuNavTouchHalfW;
constexpr float kMenuButtonTouchHalfH = kMenuNavTouchHalfH;

inline bool menuButtonHit(float dx, float dy)
{
    return menuNavHit(dx, dy);
}

/* Primary action button: 300x110 stadium at the top, the same width as a row. It sits
 * at the top so the circular nav button keeps the same bottom-centre spot everywhere. */
constexpr float kMenuPrimaryCx = 0.0f;
constexpr float kMenuPrimaryCy = -131.0f;
constexpr float kMenuPrimaryHalfW = 150.0f;
constexpr float kMenuPrimaryHalfH = 55.0f;

inline bool menuPrimaryHit(float dx, float dy)
{
    return menuStadiumHit(kMenuPrimaryCx, kMenuPrimaryCy, kMenuPrimaryHalfW, kMenuPrimaryHalfH, dx, dy);
}

/* Home, settings and calibration choice share one skeleton: two 300x110 rows at
 * centres -100 and +26 (gap 16) above the bottom navigation button. */
constexpr MenuRect kHomePlayRect = {0.0f, 26.0f, 150.0f, 55.0f};
constexpr MenuRect kHomeSettingsRect = {0.0f, -100.0f, 150.0f, 55.0f};

/* Play page: shared primary START button at top, MODE and LEVEL as 176x110 tiles side
 * by side in the middle, bottom navigation button below. */
constexpr MenuRect kPlayModeRect = {-96.0f, 10.0f, 88.0f, 55.0f};
constexpr MenuRect kPlayLevelRect = {96.0f, 10.0f, 88.0f, 55.0f};

/* Level page: two equal 130x110 stepper zones left and right of the value. */
constexpr MenuRect kLevelMinusRect = {-143.0f, 0.0f, 65.0f, 55.0f};
constexpr MenuRect kLevelPlusRect = {143.0f, 0.0f, 65.0f, 55.0f};

/* Settings and calibration choice rows. */
constexpr MenuRect kSettingsWifiRect = {0.0f, -100.0f, 150.0f, 55.0f};
constexpr MenuRect kSettingsCalibrationRect = {0.0f, 26.0f, 150.0f, 55.0f};
constexpr MenuRect kCalibrateSetZeroRect = {0.0f, -100.0f, 150.0f, 55.0f};
constexpr MenuRect kCalibrateFullRect = {0.0f, 26.0f, 150.0f, 55.0f};

/* Wi-Fi page setup-mode toggle: compact secondary pill above the back nav button. */
constexpr MenuRect kWifiSetupRect = {0.0f, 36.0f, 120.0f, 45.0f};

/* Which control a finger at (dx, dy) is on, for the given page, or -1 for a miss.
 * Gaps and the rest of the glass are misses on purpose. */
inline int menuHitAction(uint8_t page, float dx, float dy)
{
    switch (page)
    {
    case kPageGauge:
        return menuButtonHit(dx, dy) ? kMenuPressMenuButton : -1;
    case kPageHome:
        if (menuNavHit(dx, dy)) return kMenuPressHomeClose;
        if (menuRectHit(kHomePlayRect, dx, dy)) return kMenuPressHomePlay;
        if (menuRectHit(kHomeSettingsRect, dx, dy)) return kMenuPressHomeSettings;
        return -1;
    case kPagePlay:
        if (menuNavHit(dx, dy)) return kMenuPressBack;
        if (menuRectHit(kPlayModeRect, dx, dy)) return kMenuPressPlayMode;
        if (menuRectHit(kPlayLevelRect, dx, dy)) return kMenuPressPlayLevel;
        if (menuPrimaryHit(dx, dy)) return kMenuPressPlayStart;
        return -1;
    case kPageLevel:
        if (menuRectHit(kLevelMinusRect, dx, dy)) return kMenuPressLevelMinus;
        if (menuRectHit(kLevelPlusRect, dx, dy)) return kMenuPressLevelPlus;
        if (menuNavHit(dx, dy)) return kMenuPressBack;
        return -1;
    case kPageSettings:
        if (menuRectHit(kSettingsWifiRect, dx, dy)) return kMenuPressSettingsWifi;
        if (menuRectHit(kSettingsCalibrationRect, dx, dy)) return kMenuPressSettingsCalibration;
        if (menuNavHit(dx, dy)) return kMenuPressBack;
        return -1;
    case kPageWifi:
        if (menuNavHit(dx, dy)) return kMenuPressBack;
        if (menuStadiumHit(kWifiSetupRect.cx, kWifiSetupRect.cy, kWifiSetupRect.halfW,
                           kWifiSetupRect.halfH, dx, dy))
            return kMenuPressWifiSetup;
        return -1;
    case kPageCalibrate:
        if (menuRectHit(kCalibrateSetZeroRect, dx, dy)) return kMenuPressCalSetZero;
        if (menuRectHit(kCalibrateFullRect, dx, dy)) return kMenuPressCalFull;
        if (menuNavHit(dx, dy)) return kMenuPressBack;
        return -1;
    case kPageCalGuide:
        if (menuNavHit(dx, dy)) return kMenuPressBack;
        if (menuPrimaryHit(dx, dy)) return kMenuPressCalCapture;
        return -1;
    default:
        return -1;
    }
}

/* Whether an action belongs to the page it is sent to. MENU_BUTTON is handled
 * separately (it toggles the menu from anywhere, as the old chip did). */
inline bool menuActionAllowed(uint8_t page, int action)
{
    switch (page)
    {
    case kPageGauge:
        return action == kMenuPressMenuButton;
    case kPageHome:
        return action == kMenuPressHomePlay || action == kMenuPressHomeSettings ||
               action == kMenuPressHomeClose;
    case kPagePlay:
        return action == kMenuPressPlayMode || action == kMenuPressPlayLevel ||
               action == kMenuPressPlayStart || action == kMenuPressBack;
    case kPageLevel:
        return action == kMenuPressLevelMinus || action == kMenuPressLevelPlus ||
               action == kMenuPressBack;
    case kPageSettings:
        return action == kMenuPressSettingsWifi || action == kMenuPressSettingsCalibration ||
               action == kMenuPressBack;
    case kPageWifi:
        return action == kMenuPressBack || action == kMenuPressWifiSetup;
    case kPageCalibrate:
        return action == kMenuPressCalSetZero || action == kMenuPressCalFull ||
               action == kMenuPressBack;
    case kPageCalGuide:
        return action == kMenuPressCalCapture || action == kMenuPressBack;
    default:
        return false;
    }
}

/* ---------------------------------------------------------------- rotation ---- */

/* Map a physical panel point back into the logical UI coordinate system for a
 * canvas software rotation in quarter turns clockwise (Arduino_GFX Canvas
 * convention: 0 none, 1 = 90 CW, 2 = 180, 3 = 90 CCW). */
inline void menuRotateTouch(uint8_t rotation, int16_t panelX, int16_t panelY, int16_t span,
                            float *uiX, float *uiY)
{
    switch (rotation & 3u)
    {
    case 1:
        *uiX = (float)panelY;
        *uiY = (float)(span - 1 - panelX);
        break;
    case 2:
        *uiX = (float)(span - 1 - panelX);
        *uiY = (float)(span - 1 - panelY);
        break;
    case 3:
        *uiX = (float)(span - 1 - panelY);
        *uiY = (float)panelX;
        break;
    default:
        *uiX = (float)panelX;
        *uiY = (float)panelY;
        break;
    }
}

/* ---------------------------------------------------------------- gestures ---- */

enum class SwipeDirection : int8_t
{
    none = 0,
    left = -1,
    right = 1,
};

constexpr float kSwipeMinDistance = 40.0f;
constexpr uint32_t kSwipeMaxMs = 800;

/* Classify a released press from its down/up delta and duration. Horizontal
 * travel of at least 40 px, clearly dominant over vertical travel, within
 * 800 ms is a swipe; everything else is a tap. */
inline SwipeDirection classifySwipe(float dx, float dy, uint32_t durationMs)
{
    if (durationMs > kSwipeMaxMs)
    {
        return SwipeDirection::none;
    }
    if (fabsf(dx) < kSwipeMinDistance)
    {
        return SwipeDirection::none;
    }
    if (fabsf(dx) <= 1.5f * fabsf(dy))
    {
        return SwipeDirection::none;
    }
    return (dx > 0.0f) ? SwipeDirection::right : SwipeDirection::left;
}

/* ------------------------------------------------------------- Wi-Fi labels ---- */

/* Signal quality thresholds for the Wi-Fi page: GOOD >= -60 dBm, FAIR down to
 * -75 dBm, WEAK below that. */
inline const char *wifiQualityName(int rssiDbm)
{
    if (rssiDbm >= -60)
    {
        return "GOOD";
    }
    if (rssiDbm >= -75)
    {
        return "FAIR";
    }
    return "WEAK";
}

inline int wifiQualityLevel(int rssiDbm)
{
    if (rssiDbm >= -60)
    {
        return 0; /* zone */
    }
    if (rssiDbm >= -75)
    {
        return 1; /* goal */
    }
    return 2; /* warn */
}

} // namespace trainer
