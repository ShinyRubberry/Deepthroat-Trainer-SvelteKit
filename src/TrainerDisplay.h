#pragma once

/*
 *   Round trainer display on the Waveshare AMOLED-1.32 (CO5300, 466x466, QSPI).
 *
 *   The panel's GRAM is behind QSPI and cannot be read back, so every frame is
 *   composed into a PSRAM canvas (Arduino_Canvas, 466x466x2 = 435 kB) and flushed
 *   to the CO5300 as one blit. That single blit is also what makes /rest/frame
 *   possible: the canvas is the only readable copy of what the panel shows.
 *
 *   Because the canvas is wiped and rebuilt on every render(), a crop request that
 *   reads it mid-compose sees a half erased frame. crop() and render() take the same
 *   internal compose lock, so callers never see the lock or the framebuffer.
 *
 *   The reset line is a plain GPIO (8) and there is no backlight pin - an AMOLED
 *   sets its brightness through the panel's own register.
 *
 *   A view of what to draw is passed in, so the display never reads the state
 *   service itself and never blocks on the network.
 */

#include <Arduino.h>

#include <Arduino_GFX_Library.h>

#include "TrainerConfig.h"
#include "TrainerCrop.h"
#include "TrainerScreen.h"
#include "TrainerMenu.h"
#include "trainer_math.h"

class TrainerDisplay
{
public:
    /* Builds the panel. Returns false when the panel did not answer; the
     * firmware then runs headless. */
    bool begin();

    /* Clamps the request to the panel, takes the compose lock and copies the
     * requested pixels. The caller frees pixels. On failure pixels is null and
     * error says why. */
    PanelCrop crop(const CropRequest &request);

    bool present() const { return _present; }

    void setBrightness(uint8_t percent);
    uint8_t brightness() const { return _brightness; }

    /* The palette, from the settings. A change wipes the panel and repaints it in the new
     * colours on the next render(). */
    void setColours(const TrainerColours &colours);

    /* Draws the frame. The canvas is composed from scratch and blitted once. */
    void render(const TrainerScreen &screen);

    /* Repaints everything on the next render() call. Needed after a unit change
     * or a session reset, when the whole layout shifts. */
    void invalidate() { _valid = false; }

    /* Where the centre of the visible round window sits inside the framebuffer.
     * It is not always (240, 240): the window is glued on by hand, and a window 15 px off
     * is obvious on a ring this close to the edge. A change repaints the whole panel. */
    static void setCentre(int16_t x, int16_t y);

    uint32_t frames() const { return _frames; }

private:
    /* The compose lock and the raw framebuffer stay inside the display: crop() and
     * render() are the only callers. */
    uint16_t *frameBuffer();
    bool lockFrame(uint32_t waitMs = 400);
    void unlockFrame();

    void renderLocked(const TrainerScreen &screen);

    /* fillArc() in this library draws the sector on the other side of the line once
     * the span passes 180 degrees, so a long sweep is drawn in pieces. */
    void fillArcSafe(float start, float end, uint16_t color);

    void drawStatic();
    void drawGauge(float gauge, bool inZone);
    void drawTicks(float goalGauge, float limitGauge, float peakGauge);
    void drawReadout(const TrainerScreen &screen);
    void drawUnit(const TrainerScreen &screen);
    void drawLevelLine(const TrainerScreen &screen);
    void drawSessionLine(const TrainerScreen &screen);
    void drawHoldBar(const TrainerScreen &screen);
    void drawBattery(bool known, float volts);
    void drawSensorMissing(const TrainerScreen &screen);

    /* A full-panel animation: a rep counted, or a finished set. The trainer task starts
     * it and it ends by itself after its duration, so the normal layout always returns. */
    void drawEffect(const TrainerScreen &screen, uint32_t nowMs, float progress);

    void eraseBox(int16_t cx, int16_t cy, int16_t halfWidth, int16_t halfHeight);
    void drawCentered(const GFXfont *font, uint8_t scale, int16_t cx, int16_t cy, const char *text, uint16_t color);
    /* Centred, truncated with an ellipsis when wider than maxWidth. */
    void drawCenteredFit(const GFXfont *font, uint8_t scale, int16_t cx, int16_t cy, const char *text,
                         int16_t maxWidth, uint16_t color);
    static int16_t textWidth(const GFXfont *font, const char *text, uint8_t scale);
    bool touchOn(const TrainerScreen &screen, int action) const;
    float touchDx(const TrainerScreen &screen) const;
    float touchDy(const TrainerScreen &screen) const;

    /* The menu: a 240x110 button in the gauge's bottom gap opens a tile home and shallow
     * subpages. Swipes are optional shortcuts; every action has a visible target. */
    void drawMenuButton(const TrainerScreen &screen);
    void drawMenuPage(const TrainerScreen &screen, uint32_t nowMs);
    void drawCard(const trainer::MenuRect &rect, const char *label, uint16_t labelColor,
                  const char *value, uint16_t valueColor, bool pressed, bool twoLine,
                  bool filled = false, bool danger = false);
    void drawPrimaryButton(const char *label, bool enabled, bool pressed);
    void drawNavIcon(bool closeIcon, bool pressed);
    void drawLevelGlyph(const trainer::MenuRect &rect, bool plus, bool pressed);
    void drawWifiPage(const TrainerScreen &screen, int pressedAction);
    void drawWifiSetupButton(const char *label, bool pressed);
    void drawWifiSetup(const TrainerScreen &screen);
    void drawNoticeBanner(const TrainerScreen &screen, uint32_t nowMs, int16_t cy);

    /* The calibration guide: BACK top, one instruction at a time, live reading, and a
     * CAPTURE/FINISH button that only enables when the reading is stable. */
    void drawCalibration(const TrainerScreen &screen, uint32_t nowMs);

    /* One data bus into the panel's own GRAM. No RGB panel object, and no PSRAM
     * canvas either: the panel holds the frame and the drawing writes straight into it. */
    Arduino_DataBus *_qspi = nullptr;
    Arduino_CO5300 *_panel = nullptr;
    /* The canvas when there is one, which is the normal case, otherwise the panel itself: every
     * draw call goes through _gfx. _display is the panel underneath, which only the framebuffer
     * dump needs. */
    Arduino_GFX *_gfx = nullptr;
    Arduino_CO5300 *_display = nullptr;
    /* The frame is composed in this PSRAM canvas and then blitted to the panel. It is
     * also the only readable copy of the picture: the panel holds its frame in GRAM
     * behind QSPI and cannot be read back, so /rest/frame dumps this buffer. Null when
     * the allocation failed, in which case drawing goes straight to the panel and the
     * crop endpoint answers 503. */
    Arduino_Canvas *_canvas = nullptr;
    SemaphoreHandle_t _frameMux = nullptr; /* render() vs /rest/frame */

    bool _present = false;
    bool _valid = false;
    uint8_t _brightness = 70;

    float _drawnGauge = 0.0f;
    float _drawnGoalGauge = -1.0f;
    float _drawnLimitGauge = -1.0f;
    float _drawnPeakGauge = -1.0f;
    bool _drawnInZone = false;
    uint32_t _frames = 0;

    /* Text caches: only a real change repaints a text box. */
    String _lastReadout;
    String _lastUnit;
    String _lastLevelLine;
    String _lastSessionLine;
    String _lastPeakLine;
    int16_t _lastReadoutWidth = 0;
    int16_t _lastUnitWidth = 0;
    int16_t _lastLevelWidth = 0;
    int16_t _lastSessionWidth = 0;
    int16_t _lastPeakWidth = 0;
    float _lastHoldProgress = -1.0f;
    bool _lastSessionActive = false;
    int8_t _batteryBucket = -2; /* -2 = nothing drawn, -1 = battery unknown */
    bool _fxDrawn = false;      /* an animation took the panel: it has to be repainted */

    /* The animation is drawn incrementally, like everything else on this panel: it clears
     * once at its start, and afterwards only the arc band and the words are written. A
     * full clear per frame makes the panel flash, because the framebuffer is scanned out
     * while it is written. */
    bool _fxCleared = false;
    int16_t _fxRingDrawn[TRAINER_FX_RINGS] = {-1, -1, -1};

};
