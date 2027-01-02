#include "TrainerDisplay.h"
#include "TrainerDirector.h"

#include <math.h>

/* Vendored Adafruit GFX fonts (BSD, see src/fonts/FONT-LICENSE.txt). Arduino_GFX
 * has no fonts of its own except the classic 5x7 one, and a 5x7 readout is not
 * readable from where the trainer is used. */
#include "fonts/FreeSans9pt7b.h"
#include "fonts/FreeSansBold12pt7b.h"
#include "fonts/FreeSansBold24pt7b.h"

/* The library's CO5300 init table turns the panel on before anything has been
 * written, so its uninitialised (green) GRAM flashes during boot. This subclass
 * runs the same init but leaves display-on to begin(), after the GRAM strips are
 * cleared and one black frame has been pushed. */
class TrainerCO5300 : public Arduino_CO5300
{
public:
    using Arduino_CO5300::Arduino_CO5300;

protected:
    void tftInit() override
    {
        if (_rst != GFX_NOT_DEFINED)
        {
            pinMode(_rst, OUTPUT);
            digitalWrite(_rst, HIGH);
            delay(10);
            digitalWrite(_rst, LOW);
            delay(CO5300_RST_DELAY);
            digitalWrite(_rst, HIGH);
            delay(CO5300_RST_DELAY);
        }
        else
        {
            _bus->sendCommand(CO5300_C_SWRESET);
            delay(CO5300_RST_DELAY);
        }

        _bus->sendCommand(CO5300_C_SLPOUT);
        delay(CO5300_SLPOUT_DELAY);
        _bus->beginWrite();
        _bus->writeC8D8(0xFE, 0x00);
        _bus->writeC8D8(CO5300_W_SPIMODECTL, 0x80);
        _bus->writeC8D8(CO5300_W_PIXFMT, 0x55);
        _bus->writeC8D8(CO5300_W_WCTRLD1, 0x20);
        _bus->writeC8D8(CO5300_W_WDBRIGHTNESSVALHBM, 0xFF);
        _bus->writeC8D8(CO5300_W_WCE, 0x00);
        _bus->endWrite();
        invertDisplay(false);
    }
};

/* ------------------------------------------------------------------ layout -- */

/* The centre of the visible round window inside the framebuffer. It is a variable and not a
 * constant, because the window is not always glued on straight: see setCentre(). Every
 * drawing call in this file goes through CX and CY, so one pair of values moves the whole
 * layout. */
static int16_t g_centreX = TRAINER_PANEL_CENTRE_X;
static int16_t g_centreY = TRAINER_PANEL_CENTRE_Y;
static bool g_centreChanged = false;

#define CX g_centreX
#define CY g_centreY
#define R_OUT 206
#define R_IN 178

#define GAUGE_START 135.0f
#define GAUGE_SWEEP 270.0f
/* fillArc() treats an exact 0 degree span as a full circle and draws a half
 * ring instead, so every span keeps a hair of width. */
#define ANGLE_EPSILON 0.08f

#define TICK_GOAL_R_OUT 218
#define TICK_GOAL_R_IN 210
#define TICK_PEAK_R_OUT 226
#define TICK_PEAK_R_IN 219

/* Gauge content sits above the 240x110 menu button (top edge dy +96). */
#define READOUT_CY (CY - 70)
#define READOUT_SCALE 2
#define UNIT_CY (CY + 2)
#define LEVEL_CY (CY + 34)
#define SESSION_CY (CY + 62)
#define HOLD_BAR_W 150
#define HOLD_BAR_X (CX - HOLD_BAR_W / 2)
#define HOLD_BAR_Y (CY + 74)
#define HOLD_BAR_H 15
#define HEADER_CY (CY - 143)
/* Banner notice: top band on the gauge and row pages, bottom gap on pages whose
 * primary action is at the top (Play, calibration guide). */
#define NOTICE_CY_GAUGE (CY - 175)
#define NOTICE_CY_PAGE (CY - 180)
#define NOTICE_CY_BOTTOM (CY + 84)

/* The clear disc the animation's words live in, drawn instead of a rectangle. The rings and the
 * words share a centre, so a disc means every ring at or above this radius lies wholly outside the
 * cleared area and cannot be sliced - which is what a rectangular box did, once per frame: a
 * straight chord of black across each crossing ring, flickering as the rings grew. The radius is
 * the gauge's own inner radius, so the disc exactly fills the hole the gauge leaves and the words
 * still fit (their old 150x100 box reached only 180 at the corners). */
#define FX_CLEAR_RADIUS 176

/* Battery symbol: top row inside the ring, left of the PEAK header. */
#define BATTERY_X (CX - 90)
#define BATTERY_CY (CY - 143)
#define BATTERY_W 30

/* fillArc works in whole degrees, so the join between the ring's old segment and the new one
 * lands a pixel either side of where the value says - visible as a thin radial stripe at the
 * leading edge while the depth moves. Every segment starts this much early and every erase
 * runs this much past its end, which covers the join. */
#define GAUGE_SEAM 1.2f

/* ------------------------------------------------------------------ colours -- */

/* The palette, from the settings. A variable rather than ten constants, because the operator
 * chooses these now; the names stay macros so every draw call in this file reads the same. */
static TrainerColours g_colours;

#define COL_BG g_colours.bg
#define COL_TRACK g_colours.track
#define COL_ACCENT g_colours.accent
#define COL_ZONE g_colours.zone
#define COL_DONE g_colours.done
#define COL_GOAL g_colours.goal
#define COL_PEAK g_colours.peak
#define COL_TEXT g_colours.text
#define COL_DIM g_colours.dim
#define COL_WARN g_colours.warn

void TrainerDisplay::setColours(const TrainerColours &colours)
{
    /* Settings updates arrive on the network task; render() runs on the display task.
     * The frame lock keeps the palette swap out of the middle of a compose. */
    if (!lockFrame())
    {
        return;
    }
    g_colours = colours;
    _valid = false; /* the next render() repaints the whole frame in the new palette */
    unlockFrame();
}

/* ------------------------------------------------------------------- panel -- */


/* The readable copy is the canvas the frame is composed in. Without it (allocation
 * failed) the panel's GRAM cannot be read back at all, and the crop endpoint says so. */
uint16_t *TrainerDisplay::frameBuffer()
{
    return (_canvas != nullptr) ? _canvas->getFramebuffer() : nullptr;
}

bool TrainerDisplay::begin()
{
    /* This board has no expander and no backlight pin. The panel's reset is a plain
     * GPIO (TRAINER_TFT_RST) and the driver pulses it itself; brightness goes to the
     * panel register, not to a PWM line. */
    _qspi = new Arduino_ESP32QSPI(TRAINER_QSPI_CS, TRAINER_QSPI_SCK,
                                  TRAINER_QSPI_D0, TRAINER_QSPI_D1,
                                  TRAINER_QSPI_D2, TRAINER_QSPI_D3);

    /* 466x466 window inside a 480x480 GRAM: the vendor demo adds 0x06 to every x
     * coordinate, which is what the column offset expresses here. The init sequence
     * is the library's CO5300 table (sleep out, SPIMODECTL 0x80, 16 bit/pixel,
     * brightness, display on) and needs no vendor translation: the vendor demo runs
     * a SH8601 driver against the same panel and the register set lines up. */
    _panel = new TrainerCO5300(_qspi, TRAINER_TFT_RST, 0 /* rotation */,
                               TRAINER_TFT_WIDTH, TRAINER_TFT_HEIGHT,
                               TRAINER_TFT_COL_OFFSET, 0 /* row_offset1 */,
                               0 /* col_offset2 */, 0 /* row_offset2 */);
    _display = _panel;
    _gfx = _display;
    _present = _display->begin(TRAINER_QSPI_HZ);
    if (!_present)
    {
        Serial.println("[display] panel did not start");
        return false;
    }

    /* Clear the GRAM columns outside the 466-wide window: 0..5 and 472..479.
     * Uninitialised they power up green and show as an edge line on the rim once
     * the panel is lit. The driver's cached window is invalidated afterwards, or
     * the next flush would skip its CASET/PASET/RAMWR and write into a strip window. */
    {
        auto clearStrip = [&](int16_t first, int16_t last)
        {
            _qspi->beginWrite();
            _qspi->writeC8D16D16(0x2A, first, last);                          /* CASET */
            _qspi->writeC8D16D16(0x2B, 0, TRAINER_TFT_GRAM_SIZE - 1);          /* PASET */
            _qspi->writeCommand(0x2C);                                        /* RAMWR */
            for (int i = 0; i < (last - first + 1) * TRAINER_TFT_GRAM_SIZE; i++)
            {
                _qspi->write16(0);
            }
            _qspi->endWrite();
        };
        if (TRAINER_TFT_COL_OFFSET > 0)
        {
            clearStrip(0, TRAINER_TFT_COL_OFFSET - 1);
        }
        clearStrip(TRAINER_TFT_COL_OFFSET + TRAINER_TFT_WIDTH, TRAINER_TFT_GRAM_SIZE - 1);
        /* setRotation(0) resets the cached window so the next flush re-sends it
         * (setAddrWindow with the same box would be a no-op). */
        _display->setRotation(0);
    }

    /* The frame is composed in a PSRAM canvas first and blitted to the panel by the
     * flush() calls in render(). Two reasons: the panel never shows a half drawn frame,
     * and a canvas is the only picture that can be read back, which is what /rest/frame
     * dumps to settle a drawing question without eyes on the glass. 466*466*2 is 425 kB
     * of the 8 MB PSRAM. GFX_SKIP_OUTPUT_BEGIN stops Canvas::begin() from running the
     * panel init a second time. */
    _canvas = new Arduino_Canvas(TRAINER_TFT_WIDTH, TRAINER_TFT_HEIGHT, _display);
    if (_canvas != nullptr && _canvas->begin(GFX_SKIP_OUTPUT_BEGIN))
    {
        _gfx = _canvas;
        _gfx->setRotation(TRAINER_PANEL_ROTATION);
        Serial.printf("[display] canvas %dx%d in PSRAM, %u kB, blitted to the panel\n",
                      (int)_canvas->width(), (int)_canvas->height(),
                      (unsigned)(TRAINER_TFT_WIDTH * TRAINER_TFT_HEIGHT * 2 / 1024));
    }
    else
    {
        delete _canvas;
        _canvas = nullptr;
        _gfx = _display;
        Serial.println("[display] no PSRAM canvas: drawing straight to the panel, /rest/frame is off");
    }

    if (_frameMux == nullptr)
    {
        _frameMux = xSemaphoreCreateMutex();
    }

    _gfx->fillScreen(COL_BG);
    _gfx->setTextWrap(false);
    /* Push one black frame while the panel is still off: the visible window's GRAM
     * is uninitialised (green) until the first render, which would flash green
     * during setup. Then turn the panel on and apply its brightness. */
    if (_canvas != nullptr)
    {
        _gfx->flush();
    }
    _qspi->sendCommand(CO5300_C_DISPON);
    delay(10);
    setBrightness(_brightness);

    Serial.printf("[display] %dx%d ready\n", (int)_gfx->width(), (int)_gfx->height());
    _valid = false;
    return true;
}

void TrainerDisplay::setBrightness(uint8_t percent)
{
    _brightness = (percent > 100) ? 100 : percent;
    if (!_present || !lockFrame())
    {
        return;
    }
    /* An AMOLED has no backlight to dim: 0x51 scales the emitted brightness. The
     * panel takes 0..255; percent maps onto the top of that range, because a lower
     * ceiling makes the lowest setting grey instead of off. The frame lock serialises
     * the QSPI command against a display task flush. */
    _panel->setBrightness((uint8_t)((uint32_t)_brightness * 255u / 100u));
    unlockFrame();
}

/* ------------------------------------------------------------------ drawing -- */

int16_t TrainerDisplay::textWidth(const GFXfont *font, const char *text, uint8_t scale)
{
    int16_t width = 0;
    const uint16_t first = pgm_read_word(&font->first);
    const uint16_t last = pgm_read_word(&font->last);
    for (const char *p = text; *p; p++)
    {
        const uint8_t c = (uint8_t)*p;
        if (c < first || c > last)
        {
            width += (int16_t)(6 * scale);
            continue;
        }
        GFXglyph *glyph = pgm_read_glyph_ptr(font, c - first);
        width += (int16_t)pgm_read_byte(&glyph->xAdvance) * scale;
    }
    return width;
}

void TrainerDisplay::eraseBox(int16_t cx, int16_t cy, int16_t halfWidth, int16_t halfHeight)
{
    _gfx->fillRect(cx - halfWidth, cy - halfHeight, halfWidth * 2, halfHeight * 2, COL_BG);
}

/* Arduino_GFX places a custom-font string with y as the BASELINE. Centre the actual ink
 * of this string vertically on cy: look at the glyph boxes in the text and put the middle
 * of their top/bottom bounds on cy, so a label is centred in its button regardless of
 * ascenders, descenders or a font's yAdvance split. */
void TrainerDisplay::drawCentered(const GFXfont *font, uint8_t scale, int16_t cx, int16_t cy, const char *text, uint16_t color)
{
    const int16_t width = textWidth(font, text, scale);
    const uint16_t first = pgm_read_word(&font->first);
    const uint16_t last = pgm_read_word(&font->last);
    int16_t top = 0;
    int16_t bottom = 0;
    bool any = false;
    for (const char *p = text; *p; p++)
    {
        const uint8_t c = (uint8_t)*p;
        if (c < first || c > last)
        {
            continue;
        }
        GFXglyph *glyph = pgm_read_glyph_ptr(font, c - first);
        const int16_t height = (int16_t)pgm_read_byte(&glyph->height);
        if (height == 0)
        {
            continue;
        }
        const int16_t yOffset = (int16_t)(int8_t)pgm_read_byte(&glyph->yOffset);
        if (!any)
        {
            top = yOffset;
            bottom = yOffset + height;
            any = true;
        }
        else
        {
            if (yOffset < top) top = yOffset;
            if (yOffset + height > bottom) bottom = yOffset + height;
        }
    }
    const int16_t baseline = any ? (int16_t)(cy - (top + bottom) * (int16_t)scale / 2) : cy;
    _gfx->setFont(font);
    _gfx->setTextSize(scale);
    _gfx->setTextColor(color, color);
    _gfx->setCursor(cx - width / 2, baseline);
    _gfx->print(text);
}

void TrainerDisplay::drawStatic()
{
    _gfx->fillScreen(COL_BG);

    /* The ring track: 270 degrees from the lower left, clockwise over the top. */
    fillArcSafe(GAUGE_START, GAUGE_START + GAUGE_SWEEP - ANGLE_EPSILON, COL_TRACK);

    _gfx->fillRoundRect(HOLD_BAR_X, HOLD_BAR_Y, HOLD_BAR_W, HOLD_BAR_H, HOLD_BAR_H / 2, COL_TRACK);

    _lastReadout = "";
    _lastUnit = "";
    _lastLevelLine = "";
    _lastSessionLine = "";
    _lastReadoutWidth = 0;
    _lastUnitWidth = 0;
    _lastLevelWidth = 0;
    _lastSessionWidth = 0;
    _lastHoldProgress = -1.0f;
    _drawnGauge = 0.0f;
    _drawnGoalGauge = -1.0f;
    _drawnLimitGauge = -1.0f;
    _drawnPeakGauge = -1.0f;
    _drawnInZone = false;
    _lastSessionActive = false;
    _batteryBucket = -2; /* the screen is black again: the symbol has to be redrawn */
    _lastPeakLine = "";
    _lastPeakWidth = 0;
}

/* Arduino_GFX::fillArc() folds both angles into 0..360 with fmodf and then asks
 * writeFillArcHelper(), whose "reversed" test (start + 180 < end, or end < start with
 * start < end + 180) flips the sector it fills. A 135 -> 405 degree sweep therefore came
 * out as the 90 degree wedge between 45 and 135 instead of the 270 degree ring, which is
 * why the ring track was invisible: it was drawn in COL_TRACK, a near black, in the one
 * place nobody looks. Pieces shorter than 180 degrees never trip that test, and they
 * overlap by a tenth of a degree so no seam is left between them. */
void TrainerDisplay::fillArcSafe(float start, float end, uint16_t color)
{
    const float kMaxSpan = 170.0f;
    while (end - start > kMaxSpan)
    {
        _gfx->fillArc(CX, CY, R_OUT, R_IN, start, start + kMaxSpan, color);
        start += kMaxSpan - 0.1f;
    }
    if (end - start > 0.05f)
    {
        _gfx->fillArc(CX, CY, R_OUT, R_IN, start, end, color);
    }
}

void TrainerDisplay::drawGauge(float gauge, bool inZone)
{
    const uint16_t color = inZone ? COL_ZONE : COL_ACCENT;

    if (inZone != _drawnInZone)
    {
        /* The colour changed, so the whole arc has to be repainted. */
        fillArcSafe(GAUGE_START, GAUGE_START + GAUGE_SWEEP - ANGLE_EPSILON, COL_TRACK);
        _drawnGauge = 0.0f;
        _drawnInZone = inZone;
    }

    const float target = (gauge < 0.0f) ? 0.0f : ((gauge > 1.0f) ? 1.0f : gauge);
    const float targetAngle = GAUGE_START + GAUGE_SWEEP * target;

    if (target > _drawnGauge + 0.0005f)
    {
        const float fromAngle = GAUGE_START + GAUGE_SWEEP * _drawnGauge - GAUGE_SEAM;
        const float span = targetAngle - fromAngle;
        if (span > ANGLE_EPSILON)
        {
            fillArcSafe(fromAngle, targetAngle, color);
        }
    }
    else if (target < _drawnGauge - 0.0005f)
    {
        /* The erase is a whole degree wide at each end, so the arc's own leading edge is
         * painted back afterwards: without that, shrinking would nibble a stripe out of the
         * value it is supposed to keep. */
        const float newAngle = GAUGE_START + GAUGE_SWEEP * target;
        const float oldAngle = GAUGE_START + GAUGE_SWEEP * _drawnGauge;
        if ((oldAngle - newAngle) > ANGLE_EPSILON)
        {
            fillArcSafe(newAngle - GAUGE_SEAM, oldAngle + GAUGE_SEAM, COL_TRACK);
            if ((newAngle - GAUGE_START) > ANGLE_EPSILON)
            {
                fillArcSafe(newAngle - GAUGE_SEAM, newAngle, color);
            }
        }
    }
    _drawnGauge = target;
}

/* Outer arc of the ring for the AI goal band: a thick coloured bracket between the
 * band's low and high edges, so "where to hold" is read off the ring at a glance. */
static void fillArcRadii(Arduino_GFX *gfx, int16_t cx, int16_t cy, int16_t rOut, int16_t rIn,
                         float start, float end, uint16_t color)
{
    const float kMaxSpan = 170.0f;
    while (end - start > kMaxSpan)
    {
        gfx->fillArc(cx, cy, rOut, rIn, start, start + kMaxSpan, color);
        start += kMaxSpan - 0.1f;
    }
    if (end - start > 0.05f)
    {
        gfx->fillArc(cx, cy, rOut, rIn, start, end, color);
    }
}

void TrainerDisplay::drawTicks(float goalGauge, float limitGauge, float peakGauge)
{
    const bool goalValid = goalGauge > 0.0f && goalGauge <= 1.0f;
    if (goalValid != (_drawnGoalGauge > 0.0f) || (goalValid && fabsf(goalGauge - _drawnGoalGauge) > 0.001f))
    {
        if (_drawnGoalGauge > 0.0f)
        {
            const float oldAngle = GAUGE_START + GAUGE_SWEEP * _drawnGoalGauge;
            _gfx->fillArc(CX, CY, TICK_GOAL_R_OUT, TICK_GOAL_R_IN, oldAngle - 1.4f, oldAngle + 1.4f, COL_BG);
        }
        if (goalValid)
        {
            const float angle = GAUGE_START + GAUGE_SWEEP * goalGauge;
            _gfx->fillArc(CX, CY, TICK_GOAL_R_OUT, TICK_GOAL_R_IN, angle - 1.4f, angle + 1.4f, COL_GOAL);
        }
        _drawnGoalGauge = goalValid ? goalGauge : -1.0f;
    }

    /* The top of the goal's band. It is dimmer and thinner than the goal mark: it says where
     * the target stops, so a depth past it is visibly past the target and not a better hold. */
    const bool limitValid = limitGauge > 0.0f && limitGauge <= 1.0f;
    if (limitValid != (_drawnLimitGauge > 0.0f) || (limitValid && fabsf(limitGauge - _drawnLimitGauge) > 0.001f))
    {
        if (_drawnLimitGauge > 0.0f)
        {
            const float oldAngle = GAUGE_START + GAUGE_SWEEP * _drawnLimitGauge;
            _gfx->fillArc(CX, CY, TICK_GOAL_R_OUT, TICK_GOAL_R_IN, oldAngle - 0.8f, oldAngle + 0.8f, COL_BG);
        }
        if (limitValid)
        {
            const float angle = GAUGE_START + GAUGE_SWEEP * limitGauge;
            _gfx->fillArc(CX, CY, TICK_GOAL_R_OUT, TICK_GOAL_R_IN, angle - 0.8f, angle + 0.8f, COL_DIM);
        }
        _drawnLimitGauge = limitValid ? limitGauge : -1.0f;
    }

    const bool peakValid = peakGauge > 0.0f && peakGauge <= 1.0f;
    if (peakValid != (_drawnPeakGauge > 0.0f) || (peakValid && fabsf(peakGauge - _drawnPeakGauge) > 0.001f))
    {
        if (_drawnPeakGauge > 0.0f)
        {
            const float oldAngle = GAUGE_START + GAUGE_SWEEP * _drawnPeakGauge;
            _gfx->fillArc(CX, CY, TICK_PEAK_R_OUT, TICK_PEAK_R_IN, oldAngle - 0.9f, oldAngle + 0.9f, COL_BG);
        }
        if (peakValid)
        {
            const float angle = GAUGE_START + GAUGE_SWEEP * peakGauge;
            _gfx->fillArc(CX, CY, TICK_PEAK_R_OUT, TICK_PEAK_R_IN, angle - 0.9f, angle + 0.9f, COL_PEAK);
        }
        _drawnPeakGauge = peakValid ? peakGauge : -1.0f;
    }
}

void TrainerDisplay::drawReadout(const TrainerScreen &screen)
{
    char buffer[24];
    const float value = (screen.unit == 1) ? (screen.depthMm / 10.0f)
                                           : ((screen.unit == 2) ? (screen.depthMm / 25.4f) : screen.depthMm);
    if (screen.aiActive)
    {
        /* In AI mode the big number is always the deadline, never something else that
         * silently changes meaning between samples. */
        if (screen.aiDeadlineS >= 0.0f)
        {
            snprintf(buffer, sizeof(buffer), "%d", (int)ceilf(screen.aiDeadlineS));
        }
        else
        {
            snprintf(buffer, sizeof(buffer), "--");
        }
    }
    else if (screen.repBreakS > 0)
    {
        /* Counting down where the depth number normally sits. During a rest the thing being
         * watched is the clock, and the depth is not moving anyway - so the big number changes
         * job and the depth drops to the line below. */
        snprintf(buffer, sizeof(buffer), "%u", (unsigned)screen.repBreakS);
    }
    else if (screen.holdNeeded > 0.0f && screen.holdProgress > 0.0f && !screen.holdComplete)
    {
        /* Holding for a rep: the big number becomes the seconds left to finish it. Basti asked
         * for exactly this - the middle of the panel is where the eye is, and while a goal is
         * being held the clock is what the operator is watching. The depth has not stopped
         * mattering; the session line below still carries the target and how far the depth has
         * got. Rounded up, so it reads 1 until the hold is actually done. */
        const float left = screen.holdNeeded * (1.0f - screen.holdProgress);
        snprintf(buffer, sizeof(buffer), "%d", (int)ceilf(left));
    }
    else if (screen.unit == 0)
    {
        snprintf(buffer, sizeof(buffer), "%d", (int)lroundf(value));
    }
    else
    {
        snprintf(buffer, sizeof(buffer), "%.1f", value);
    }

    if (_lastReadout != buffer)
    {
        const int16_t halfHeight = (int16_t)pgm_read_byte(&FreeSansBold24pt7b.yAdvance) * READOUT_SCALE / 2 + 4;
        eraseBox(CX, READOUT_CY, _lastReadoutWidth / 2 + 6, halfHeight);
        _lastReadout = buffer;
        _lastReadoutWidth = textWidth(&FreeSansBold24pt7b, buffer, READOUT_SCALE);
        const uint16_t readoutColor = (screen.aiActive && screen.aiWarning) ? COL_WARN : COL_TEXT;
        drawCentered(&FreeSansBold24pt7b, READOUT_SCALE, CX, READOUT_CY, buffer, readoutColor);
    }

    char peak[32];
    if (screen.aiActive)
    {
        /* The header names the goal: kind and band. No mood word or streak pips; the
         * panel answers what the goal is, what to do, and what a miss costs. */
        const char *kind = "HOLD";
        switch ((trainer::DirectorGoalKind)screen.aiGoalKind)
        {
        case trainer::DirectorGoalKind::Climb:
            kind = "CLIMB";
            break;
        case trainer::DirectorGoalKind::Hold:
            kind = "HOLD";
            break;
        case trainer::DirectorGoalKind::Quick:
            kind = "QUICK";
            break;
        case trainer::DirectorGoalKind::Deep:
            kind = "DEEP";
            break;
        }
        if (screen.goalLevel > 0)
        {
            if (screen.goalMm > 0.0f && screen.goalLimitMm > screen.goalMm)
            {
                snprintf(peak, sizeof(peak), "%s L%d %d-%dMM", kind, screen.goalLevel,
                         (int)lroundf(screen.goalMm), (int)lroundf(screen.goalLimitMm));
            }
            else
            {
                snprintf(peak, sizeof(peak), "%s L%d", kind, screen.goalLevel);
            }
        }
        else
        {
            snprintf(peak, sizeof(peak), "AI CHOOSING");
        }
    }
    else if (screen.unit == 0)
    {
        snprintf(peak, sizeof(peak), "PEAK %d", (int)lroundf(screen.peakMm));
    }
    else
    {
        snprintf(peak, sizeof(peak), "PEAK %.1f", (screen.unit == 1) ? screen.peakMm / 10.0f : screen.peakMm / 25.4f);
    }
    if (_lastPeakLine != peak)
    {
        const int16_t halfHeight = (int16_t)pgm_read_byte(&FreeSans9pt7b.yAdvance) / 2 + 3;
        eraseBox(CX, HEADER_CY, _lastPeakWidth / 2 + 6, halfHeight);
        _lastPeakLine = peak;
        _lastPeakWidth = textWidth(&FreeSans9pt7b, peak, 1);
        drawCentered(&FreeSans9pt7b, 1, CX, HEADER_CY, peak,
                     screen.aiActive ? COL_GOAL : COL_DIM);
    }
}

void TrainerDisplay::drawUnit(const TrainerScreen &screen)
{
    /* During a rest the unit is the least useful thing that line could carry, so the break
     * counter takes it: it counts the pause between reps, which is the number the operator is
     * actually watching. */
    char breakText[16];
    const char *text;
    uint16_t ink = COL_DIM;
    if (screen.aiActive)
    {
        text = "S LEFT";
        ink = screen.aiWarning ? COL_WARN : COL_DIM;
    }
    else if (screen.repBreakS > 0)
    {
        snprintf(breakText, sizeof(breakText), "BREAK %u", (unsigned)screen.repBreakS);
        text = breakText;
        ink = COL_TEXT;
    }
    else if (screen.holdNeeded > 0.0f && screen.holdProgress > 0.0f && !screen.holdComplete)
    {
        /* The big number is the seconds left in this hold, so name it rather than leaving "mm"
         * under a number that is not a distance. */
        snprintf(breakText, sizeof(breakText), "HOLD");
        text = breakText;
        ink = COL_TEXT;
    }
    else
    {
        text = (screen.unit == 1) ? "cm" : ((screen.unit == 2) ? "in" : "mm");
    }

    if (_lastUnit != text)
    {
        const int16_t halfHeight = (int16_t)pgm_read_byte(&FreeSansBold12pt7b.yAdvance) / 2 + 3;
        eraseBox(CX, UNIT_CY, _lastUnitWidth / 2 + 6, halfHeight);
        _lastUnit = text;
        _lastUnitWidth = textWidth(&FreeSansBold12pt7b, text, 1);
        drawCentered(&FreeSansBold12pt7b, 1, CX, UNIT_CY, text, ink);
    }
}

void TrainerDisplay::drawLevelLine(const TrainerScreen &screen)
{
    char buffer[40];
    if (screen.aiActive)
    {
        const bool holding = screen.holdNeeded > 0.0f && screen.holdProgress > 0.0f && !screen.holdComplete;
        if (screen.aiGraceKind == 1 && screen.aiGraceS >= 0.0f)
        {
            snprintf(buffer, sizeof(buffer), "RETURN TO GREEN %.1fS", (double)screen.aiGraceS);
        }
        else if (screen.aiGraceKind == 2 && screen.aiGraceS >= 0.0f)
        {
            snprintf(buffer, sizeof(buffer), "START HOLD IN %.1fS", (double)screen.aiGraceS);
        }
        else if (holding)
        {
            const float left = screen.holdNeeded * (1.0f - screen.holdProgress);
            snprintf(buffer, sizeof(buffer), "HOLDING %.1fS LEFT", (double)left);
        }
        else if (screen.goalMm > 0.0f && screen.depthMm < screen.goalMm)
        {
            snprintf(buffer, sizeof(buffer), "TOO SHALLOW");
        }
        else if (screen.goalLimitMm > screen.goalMm && screen.depthMm > screen.goalLimitMm)
        {
            snprintf(buffer, sizeof(buffer), "TOO DEEP");
        }
        else
        {
            snprintf(buffer, sizeof(buffer), "HOLD %.1fS IN BAND", (double)screen.aiHoldS);
        }
    }
    else if (screen.repMode)
    {
        /* Rep mode: the count takes the line, because the count is the game. The level goes
         * on the line as well, or a climb through the levels after each set would be
         * invisible on the panel. */
        if (screen.repTarget > 0)
        {
            snprintf(buffer, sizeof(buffer), "REP %u/%u  L%d", (unsigned)screen.repCount,
                     (unsigned)screen.repTarget, screen.goalLevel);
        }
        else
        {
            snprintf(buffer, sizeof(buffer), "REP %u  L%d", (unsigned)screen.repCount, screen.goalLevel);
        }
    }
    else if (screen.goalLevel <= 0)
    {
        snprintf(buffer, sizeof(buffer), "free play - %s", trainer::levelName(screen.level));
    }
    else
    {
        snprintf(buffer, sizeof(buffer), "%s: %d-%d mm", trainer::levelName(screen.goalLevel),
                 (int)lroundf(screen.goalMm), (int)lroundf(screen.goalLimitMm));
    }

    if (_lastLevelLine != buffer)
    {
        uint16_t color = COL_TEXT;
        if (screen.aiActive)
        {
            color = screen.aiGraceKind != 0 ? COL_WARN : COL_ZONE;
        }
        else if (screen.repMode && screen.repTarget > 0 && screen.repCount >= screen.repTarget)
        {
            color = COL_DONE; /* the set is done */
        }
        else if (screen.goalLevel > 0 && screen.level >= screen.goalLevel)
        {
            color = COL_DONE;
        }
        const int16_t halfHeight = (int16_t)pgm_read_byte(&FreeSansBold12pt7b.yAdvance) / 2 + 3;
        eraseBox(CX, LEVEL_CY, _lastLevelWidth / 2 + 6, halfHeight);
        _lastLevelLine = buffer;
        _lastLevelWidth = textWidth(&FreeSansBold12pt7b, buffer, 1);
        drawCentered(&FreeSansBold12pt7b, 1, CX, LEVEL_CY, buffer, color);
    }
}

/* A battery symbol in the top row inside the ring, left of PEAK: a body with a nub,
 * filled by the cell voltage. 3.30 V is the empty mark and 4.20 V the full one, the usual
 * range of the single cell this board carries. */
void TrainerDisplay::drawBattery(bool known, float volts)
{
    int percent = -1;
    if (known)
    {
        percent = (int)lroundf((volts - 3.30f) / (4.20f - 3.30f) * 100.0f);
        percent = (percent < 0) ? 0 : ((percent > 100) ? 100 : percent);
    }

    const int8_t bucket = known ? (int8_t)(percent / 5) : -1;
    if (bucket == _batteryBucket)
    {
        return;
    }
    _batteryBucket = bucket;

    const uint16_t color = !known ? COL_DIM
                                  : ((percent <= 15) ? COL_WARN : ((percent <= 40) ? COL_GOAL : COL_ZONE));
    /* Clear the body's area plus the nub (kept inside the ring's inner radius), then draw
     * the outline and the fill. */
    _gfx->fillRect(BATTERY_X - 1, BATTERY_CY - 9, BATTERY_W + 10, 18, COL_BG);
    _gfx->drawRoundRect(BATTERY_X, BATTERY_CY - 8, BATTERY_W, 16, 3, color);
    _gfx->fillRect(BATTERY_X + BATTERY_W, BATTERY_CY - 3, 4, 6, color);
    if (known && percent > 0)
    {
        const int16_t inner = (int16_t)((BATTERY_W - 6) * percent / 100);
        if (inner > 0)
        {
            _gfx->fillRect(BATTERY_X + 3, BATTERY_CY - 5, inner, 10, color);
        }
    }
}

void TrainerDisplay::drawSessionLine(const TrainerScreen &screen)
{
    /* This line is the depth line. The middle of the panel carries the clock while a clock runs
     * (the hold countdown, the rest countdown), so the live depth has its home here, and the
     * session clock it used to carry has given it up: Basti asked for exactly that swap. */
    char buffer[56];
    if (!screen.sessionActive)
    {
        snprintf(buffer, sizeof(buffer), "open menu to start");
    }
    else if (screen.aiActive)
    {
        if (screen.aiDeadlineS >= 0.0f)
        {
            snprintf(buffer, sizeof(buffer), "%sMISS = SHOCK %u%% %.2fS",
                     screen.aiWarning ? "WARN: " : "", (unsigned)screen.aiNextIntensity,
                     (double)screen.aiNextDurationMs / 1000.0);
        }
        else
        {
            snprintf(buffer, sizeof(buffer), "AI choosing the next goal");
        }
    }
    else if (screen.repBreakS > 0)
    {
        /* A rest is counting down above, so the depth comes first here, with the rep it belongs
         * to. The rest counter itself is on the unit line, so it is not repeated. */
        snprintf(buffer, sizeof(buffer), "%d mm  rep %u/%u", (int)lroundf(screen.depthMm),
                 (unsigned)screen.repCount, (unsigned)screen.repTarget);
    }
    else if (screen.holdComplete)
    {
        snprintf(buffer, sizeof(buffer), "%d mm  hold complete (%u)", (int)lroundf(screen.depthMm),
                 (unsigned)screen.sessionHolds);
    }
    else if (screen.goalLevel > 0)
    {
        /* The three things this line has to say: where the depth is, what the target is, and how
         * far the hold has got. The middle number above is the seconds left, so the hold time is
         * named here, where it tells the operator what to do before the hold starts. */
        snprintf(buffer, sizeof(buffer), "%d mm  hold %d mm for %.1fs: %.0f%%", (int)lroundf(screen.depthMm),
                 (int)lroundf(screen.goalMm), (double)screen.holdNeeded, (double)(screen.holdProgress * 100.0f));
    }
    else
    {
        /* Free play: no target and nothing counting, so the depth stands alone in the spot the
         * session clock used to take. */
        snprintf(buffer, sizeof(buffer), "%d mm", (int)lroundf(screen.depthMm));
    }

    if (_lastSessionLine != buffer)
    {
        uint16_t color = COL_DIM;
        const GFXfont *font = &FreeSans9pt7b;
        if (screen.aiActive)
        {
            color = screen.aiWarning ? COL_WARN : COL_GOAL;
            font = &FreeSansBold12pt7b;
        }
        else if (screen.repBreakS > 0)
        {
            color = COL_GOAL;
        }
        else if (screen.holdComplete)
        {
            color = COL_ZONE;
        }
        const int16_t halfHeight = (int16_t)pgm_read_byte(&font->yAdvance) / 2 + 3;
        eraseBox(CX, SESSION_CY, _lastSessionWidth / 2 + 6, halfHeight);
        _lastSessionLine = buffer;
        _lastSessionWidth = textWidth(font, buffer, 1);
        drawCentered(font, 1, CX, SESSION_CY, buffer, color);
    }
}

void TrainerDisplay::drawHoldBar(const TrainerScreen &screen)
{
    if (fabsf(screen.holdProgress - _lastHoldProgress) < 0.005f && screen.sessionActive == _lastSessionActive)
    {
        return;
    }
    _lastHoldProgress = screen.holdProgress;
    _lastSessionActive = screen.sessionActive;

    _gfx->fillRoundRect(HOLD_BAR_X, HOLD_BAR_Y, HOLD_BAR_W, HOLD_BAR_H, HOLD_BAR_H / 2, COL_TRACK);
    const float fraction = screen.sessionActive ? screen.holdProgress : 0.0f;
    const int16_t width = (int16_t)(HOLD_BAR_W * fraction);
    if (width > 3)
    {
        /* A round rect cannot represent a bar narrower than its own corner radius.
         *
         * The library clamps the radius to half the width, and with r = w/2 the fill body is
         * h - 2r = 1 px tall and the corner span is w - 2r - 1 = -1. That is not a stadium, it is a
         * one-pixel slot with no corners - the striping Basti sees on the blue bar while it fills
         * from nothing. Below the bar's own height the corners are invisible anyway, so draw a
         * plain rect and keep the shape honest. */
        const uint16_t color = screen.holdComplete ? COL_DONE : COL_ACCENT;
        if (width < HOLD_BAR_H)
        {
            _gfx->fillRect(HOLD_BAR_X, HOLD_BAR_Y, width, HOLD_BAR_H, color);
        }
        else
        {
            _gfx->fillRoundRect(HOLD_BAR_X, HOLD_BAR_Y, width, HOLD_BAR_H, HOLD_BAR_H / 2, color);
        }
    }
}

/* Missing sensor: a prominent warning in the gauge centre instead of the old footer line. */
void TrainerDisplay::drawSensorMissing(const TrainerScreen &screen)
{
    (void)screen;
    drawCentered(&FreeSansBold24pt7b, 1, CX, CY - 20, "NO SENSOR", COL_WARN);
    drawCenteredFit(&FreeSansBold12pt7b, 1, CX, CY + 34, "CHECK THE I2C SENSOR", 300, COL_DIM);
}

/* ------------------------------------------------------------ panel centre ---- */

/* Move the whole layout, because the round window is not always centred on the panel. The
 * next frame repaints everything, so a nudge in the web interface is visible at once. */
void TrainerDisplay::setCentre(int16_t x, int16_t y)
{
    if (x == g_centreX && y == g_centreY)
    {
        return;
    }
    g_centreX = x;
    g_centreY = y;
    g_centreChanged = true;
}

/* ---------------------------------------------------------------- effects ---- */
void TrainerDisplay::drawEffect(const TrainerScreen &screen, uint32_t nowMs, float progress)
{
    const bool praise = (screen.fx == 2);
    const uint16_t accent = praise ? COL_DONE : COL_ACCENT;

    /* Once, when the animation starts: clear the panel. Nothing clears the whole screen
     * again after this, because this panel scans its framebuffer out while it is written
     * and a full clear every frame is exactly what made the panel flash. */
    if (!_fxCleared)
    {
        _gfx->fillScreen(COL_BG);
        for (uint8_t i = 0; i < TRAINER_FX_RINGS; i++)
        {
            _fxRingDrawn[i] = -1;
        }
        _fxCleared = true;
    }

    /* The rings, growing out of the middle, drawn the way the rest of this file draws:
     * only what moved is written, so a frame costs a few thousand pixels and not a screen.
     * Everything old is rubbed out before anything new is drawn, or two rings that meet
     * would erase each other. */
    int16_t radius[TRAINER_FX_RINGS];
    for (uint8_t i = 0; i < TRAINER_FX_RINGS; i++)
    {
        radius[i] = trainer::fxRingStarted(i, progress)
                        ? trainer::fxRingRadius(i, progress, TRAINER_FX_BURST_RADIUS)
                        : -1;
    }
    for (uint8_t i = 0; i < TRAINER_FX_RINGS; i++)
    {
        const int16_t old = _fxRingDrawn[i];
        if (old >= 2 && old != radius[i])
        {
            _gfx->drawCircle(CX, CY, old, COL_BG);
            _gfx->drawCircle(CX, CY, old - 1, COL_BG);
        }
    }
    for (uint8_t i = 0; i < TRAINER_FX_RINGS; i++)
    {
        if (radius[i] >= 2)
        {
            /* A ring inside the clear disc would be drawn and then cleared again on the same
             * frame: a flicker, and the thing that used to look like a stripe. Skip it. */
            if (radius[i] <= FX_CLEAR_RADIUS)
            {
                _fxRingDrawn[i] = radius[i];
                continue;
            }
            /* The alternate rings must not be the track colour: that is the setting that made the
             * animation look striped when the operator set the track to the background. A dimmed
             * accent stands on its own at any track colour. */
            const uint16_t color = ((i & 1u) == 0u) ? accent : trainer::dimColour(accent, 35);
            _gfx->drawCircle(CX, CY, radius[i], color);
            _gfx->drawCircle(CX, CY, radius[i] - 1, color);
        }
        _fxRingDrawn[i] = radius[i];
    }

    /* The words sit on top of the rings. Their box is cleared again on every frame, which
     * costs nothing to look at: the background is this same black, so the only thing the
     * clear changes is the ring line that ran through the words. The rings pass behind the
     * words, which is how the first version looked. */
    char big[24];
    char line[32];
    char tail[32];
    if (praise)
    {
        snprintf(big, sizeof(big), "%s", (screen.fxText[0] != '\0') ? screen.fxText : "GOOD");
        snprintf(line, sizeof(line), "%u reps done", (unsigned)screen.fxCount);
        snprintf(tail, sizeof(tail), "tap to start again");
    }
    else
    {
        snprintf(big, sizeof(big), "REP %u", (unsigned)screen.fxCount);
        snprintf(line, sizeof(line), "back out fully");
        snprintf(tail, sizeof(tail), "then go again");
    }

    /* The words sit on top of the rings, inside a disc that no ring enters. Clearing a disc
     * instead of the old 300x200 rectangle is the whole fix: a rectangle crossed rings that ran
     * outside it and cut a straight black chord out of each one, every frame. */
    _gfx->fillCircle(CX, CY, FX_CLEAR_RADIUS, COL_BG);

    /* At twice the size a long line would run over the words' box, so the size steps down
     * for anything wide. */
    const uint8_t scale = (textWidth(&FreeSansBold24pt7b, big, 2) <= TRAINER_FX_TEXT_WIDTH) ? 2 : 1;
    const uint16_t bigColor = trainer::fxPulseOn(nowMs, 480) ? accent : COL_TEXT;
    drawCentered(&FreeSansBold24pt7b, scale, CX, CY - 60, big, bigColor);
    drawCentered(&FreeSansBold12pt7b, 1, CX, CY + 30, line, COL_TEXT);
    drawCentered(&FreeSans9pt7b, 1, CX, CY + 70, tail, COL_DIM);
}

/* ------------------------------------------------------------------- menu ---- */

/* ------------------------------------------------------------- new menu ---- */

void TrainerDisplay::drawCenteredFit(const GFXfont *font, uint8_t scale, int16_t cx, int16_t cy,
                                     const char *text, int16_t maxWidth, uint16_t color)
{
    if (text == nullptr)
    {
        return;
    }
    char buffer[48];
    snprintf(buffer, sizeof(buffer), "%s", text);
    if (textWidth(font, buffer, scale) > maxWidth)
    {
        const size_t len = strlen(buffer);
        size_t keep = (len > 3) ? (len - 3) : 0;
        buffer[keep] = '\0';
        while (keep > 0 && textWidth(font, buffer, scale) + textWidth(font, "...", scale) > maxWidth)
        {
            buffer[--keep] = '\0';
        }
        strncat(buffer, "...", sizeof(buffer) - strlen(buffer) - 1);
    }
    drawCentered(font, scale, cx, cy, buffer, color);
}

float TrainerDisplay::touchDx(const TrainerScreen &screen) const
{
    float uiX = 0.0f;
    float uiY = 0.0f;
    trainer::menuRotateTouch(TRAINER_TOUCH_ROTATION, screen.touchX, screen.touchY, TRAINER_TFT_WIDTH,
                             &uiX, &uiY);
    return uiX - (float)CX;
}

float TrainerDisplay::touchDy(const TrainerScreen &screen) const
{
    float uiX = 0.0f;
    float uiY = 0.0f;
    trainer::menuRotateTouch(TRAINER_TOUCH_ROTATION, screen.touchX, screen.touchY, TRAINER_TFT_WIDTH,
                             &uiX, &uiY);
    return uiY - (float)CY;
}

bool TrainerDisplay::touchOn(const TrainerScreen &screen, int action) const
{
    return screen.touchPressed &&
           trainer::menuHitAction(screen.menuPage, touchDx(screen), touchDy(screen)) == action;
}

/* One rounded card with a big label and an optional second value line. */
void TrainerDisplay::drawCard(const trainer::MenuRect &rect, const char *label, uint16_t labelColor,
                              const char *value, uint16_t valueColor, bool pressed, bool twoLine,
                              bool filled, bool danger)
{
    const int16_t x = CX + (int16_t)(rect.cx - rect.halfW);
    const int16_t y = CY + (int16_t)(rect.cy - rect.halfH);
    const int16_t w = (int16_t)(rect.halfW * 2.0f);
    const int16_t h = (int16_t)(rect.halfH * 2.0f);
    const int16_t radius = (h <= w) ? (h / 4) : 22;
    uint16_t fill = COL_TRACK;
    uint16_t ink = labelColor;
    uint16_t valueInk = valueColor;
    if (filled)
    {
        fill = pressed ? COL_TEXT : (danger ? COL_WARN : COL_ACCENT);
        ink = COL_BG;
        valueInk = COL_BG;
    }
    else if (pressed)
    {
        fill = trainer::dimColour(COL_ACCENT, 30);
    }
    _gfx->fillRoundRect(x, y, w, h, radius, fill);
    if (pressed && !filled)
    {
        _gfx->drawRoundRect(x, y, w, h, radius, COL_ACCENT);
    }
    if (twoLine)
    {
        drawCentered(&FreeSansBold24pt7b, 1, CX + (int16_t)rect.cx, CY + (int16_t)rect.cy - 14, label, ink);
        if (value != nullptr && value[0] != '\0')
        {
            drawCenteredFit(&FreeSansBold12pt7b, 1, CX + (int16_t)rect.cx, CY + (int16_t)rect.cy + 22,
                            value, w - 12, valueInk);
        }
    }
    else
    {
        drawCentered(&FreeSansBold24pt7b, 1, CX + (int16_t)rect.cx, CY + (int16_t)rect.cy, label, ink);
    }
}

/* Icon-only nav button at bottom centre: left arrow for BACK, X for CLOSE. Same
 * position, size and touch target as the gauge burger button. */
void TrainerDisplay::drawNavIcon(bool closeIcon, bool pressed)
{
    const int16_t cx = CX + (int16_t)trainer::kMenuNavCx;
    const int16_t cy = CY + (int16_t)trainer::kMenuNavCy;
    const int16_t halfW = (int16_t)trainer::kMenuNavHalfW;
    const int16_t halfH = (int16_t)trainer::kMenuNavHalfH;
    const uint16_t fill = pressed ? trainer::dimColour(COL_ACCENT, 30) : COL_TRACK;
    const uint16_t ink = pressed ? COL_ACCENT : COL_TEXT;
    _gfx->fillRoundRect(cx - halfW, cy - halfH, halfW * 2, halfH * 2, halfH, fill);
    if (pressed)
    {
        _gfx->drawRoundRect(cx - halfW, cy - halfH, halfW * 2, halfH * 2, halfH, COL_ACCENT);
    }
    if (closeIcon)
    {
        /* X: two diagonals, 5 px thick, 26x26 in the middle. */
        for (int16_t k = -2; k <= 2; k++)
        {
            _gfx->drawLine(cx - 13 + k, cy - 13, cx + 13 + k, cy + 13, ink);
            _gfx->drawLine(cx - 13 + k, cy + 13, cx + 13 + k, cy - 13, ink);
        }
    }
    else
    {
        /* Left arrow: shaft + filled head. */
        _gfx->fillRoundRect(cx - 6, cy - 3, 22, 6, 3, ink);
        _gfx->fillTriangle(cx - 17, cy, cx - 3, cy - 11, cx - 3, cy + 11, ink);
    }
}

/* 300x110 stadium primary action: the same width as a row, filled accent, dim when disabled. */
void TrainerDisplay::drawPrimaryButton(const char *label, bool enabled, bool pressed)
{
    const int16_t cx = CX + (int16_t)trainer::kMenuPrimaryCx;
    const int16_t cy = CY + (int16_t)trainer::kMenuPrimaryCy;
    const int16_t halfW = (int16_t)trainer::kMenuPrimaryHalfW;
    const int16_t halfH = (int16_t)trainer::kMenuPrimaryHalfH;
    uint16_t fill = COL_ACCENT;
    uint16_t ink = COL_BG;
    if (!enabled)
    {
        fill = COL_TRACK;
        ink = COL_DIM;
    }
    else if (pressed)
    {
        fill = COL_TEXT;
    }
    _gfx->fillRoundRect(cx - halfW, cy - halfH, halfW * 2, halfH * 2, halfH, fill);
    drawCentered(&FreeSansBold24pt7b, 1, cx, cy, label, ink);
}

void TrainerDisplay::drawLevelGlyph(const trainer::MenuRect &rect, bool plus, bool pressed)
{
    const int16_t cx = CX + (int16_t)rect.cx;
    const int16_t cy = CY + (int16_t)rect.cy;
    const int16_t w = (int16_t)(rect.halfW * 2.0f);
    const int16_t h = (int16_t)(rect.halfH * 2.0f);
    const int16_t radius = h / 4;
    _gfx->fillRoundRect(CX + (int16_t)rect.cx - (int16_t)rect.halfW, CY + (int16_t)rect.cy - (int16_t)rect.halfH,
                        w, h, radius, pressed ? trainer::dimColour(COL_ACCENT, 30) : COL_TRACK);
    if (pressed)
    {
        _gfx->drawRoundRect(CX + (int16_t)rect.cx - (int16_t)rect.halfW,
                            CY + (int16_t)rect.cy - (int16_t)rect.halfH, w, h, radius, COL_ACCENT);
    }
    const uint16_t ink = COL_TEXT;
    _gfx->fillRoundRect(cx - 30, cy - 6, 60, 12, 6, ink);
    if (plus)
    {
        _gfx->fillRoundRect(cx - 6, cy - 30, 12, 60, 6, ink);
    }
}

/* The small circular burger button in the gauge's bottom gap: quiet until pressed. */
void TrainerDisplay::drawMenuButton(const TrainerScreen &screen)
{
    const int16_t cx = CX + (int16_t)trainer::kMenuButtonCx;
    const int16_t cy = CY + (int16_t)trainer::kMenuButtonCy;
    const int16_t halfW = (int16_t)trainer::kMenuButtonHalfW;
    const int16_t halfH = (int16_t)trainer::kMenuButtonHalfH;
    const bool pressed = screen.touchPressed && trainer::menuButtonHit(touchDx(screen), touchDy(screen));
    const uint16_t fill = pressed ? trainer::dimColour(COL_ACCENT, 30) : COL_TRACK;
    const uint16_t ink = pressed ? COL_ACCENT : COL_DIM;
    _gfx->fillRoundRect(cx - halfW, cy - halfH, halfW * 2, halfH * 2, halfH, fill);
    if (pressed)
    {
        _gfx->drawRoundRect(cx - halfW, cy - halfH, halfW * 2, halfH * 2, halfH, COL_ACCENT);
    }
    /* Three burger lines, 36x5 each. */
    _gfx->fillRoundRect(cx - 18, cy - 15, 36, 5, 2, ink);
    _gfx->fillRoundRect(cx - 18, cy - 2, 36, 5, 2, ink);
    _gfx->fillRoundRect(cx - 18, cy + 11, 36, 5, 2, ink);
}

void TrainerDisplay::drawNoticeBanner(const TrainerScreen &screen, uint32_t nowMs, int16_t cy)
{
    const bool fresh = (screen.menuNoticeMs != 0) &&
                       ((nowMs - screen.menuNoticeMs) < TRAINER_MENU_NOTICE_MS);
    if (!fresh || screen.menuNotice[0] == '\0')
    {
        return;
    }
    const int16_t width = textWidth(&FreeSans9pt7b, screen.menuNotice, 1);
    const int16_t halfW = width / 2 + 10;
    _gfx->fillRoundRect(CX - halfW, cy - 12, halfW * 2, 24, 12, COL_TRACK);
    _gfx->drawRoundRect(CX - halfW, cy - 12, halfW * 2, 24, 12, COL_WARN);
    drawCentered(&FreeSans9pt7b, 1, CX, cy, screen.menuNotice, COL_WARN);
}

void TrainerDisplay::drawWifiSetupButton(const char *label, bool pressed)
{
    const int16_t cx = CX + (int16_t)trainer::kWifiSetupRect.cx;
    const int16_t cy = CY + (int16_t)trainer::kWifiSetupRect.cy;
    const int16_t halfW = (int16_t)trainer::kWifiSetupRect.halfW;
    const int16_t halfH = (int16_t)trainer::kWifiSetupRect.halfH;
    const uint16_t fill = pressed ? trainer::dimColour(COL_ACCENT, 30) : COL_TRACK;
    _gfx->fillRoundRect(cx - halfW, cy - halfH, halfW * 2, halfH * 2, halfH, fill);
    if (pressed)
    {
        _gfx->drawRoundRect(cx - halfW, cy - halfH, halfW * 2, halfH * 2, halfH, COL_ACCENT);
    }
    drawCentered(&FreeSansBold12pt7b, 1, cx, cy, label, pressed ? COL_TEXT : COL_ACCENT);
}

void TrainerDisplay::drawWifiPage(const TrainerScreen &screen, int pressedAction)
{
    (void)pressedAction;
    drawNavIcon(false, touchOn(screen, trainer::kMenuPressBack));

    const bool setupAp = screen.apSetupMode;
    const bool fallbackSetup = !screen.wifiConnected && screen.wifiAp;
    /* The toggle is hidden only while the fallback setup hotspot is already showing;
     * when connected it turns the setup hotspot on and off alongside the station. */
    if (!fallbackSetup)
    {
        drawWifiSetupButton(setupAp ? "STOP SETUP" : "SETUP MODE",
                            touchOn(screen, trainer::kMenuPressWifiSetup));
    }

    if (fallbackSetup)
    {
        /* No station connection: this is the same setup help as the start screen, kept
         * reachable from the menu even after the start-screen notice was closed. */
        drawCentered(&FreeSansBold24pt7b, 1, CX, CY - 115, "SETUP AP", COL_GOAL);
        drawCentered(&FreeSans9pt7b, 1, CX, CY - 78, "HOTSPOT", COL_DIM);
        drawCenteredFit(&FreeSansBold12pt7b, 1, CX, CY - 52,
                        screen.apSsid[0] != '\0' ? screen.apSsid : "--", 320, COL_TEXT);
        drawCentered(&FreeSans9pt7b, 1, CX, CY - 18, "PASSWORD", COL_DIM);
        drawCenteredFit(&FreeSansBold12pt7b, 1, CX, CY + 8,
                        screen.apPassword[0] != '\0' ? screen.apPassword : "--", 320, COL_TEXT);
        char line[64];
        snprintf(line, sizeof(line), "OPEN %s TO SET UP WI-FI",
                 screen.apIp[0] != '\0' ? screen.apIp : "192.168.4.1");
        drawCenteredFit(&FreeSans9pt7b, 1, CX, CY + 48, line, 320, COL_ACCENT);
        return;
    }

    if (!screen.wifiConnected)
    {
        drawCentered(&FreeSansBold24pt7b, 1, CX, CY - 40, "NO WI-FI", COL_WARN);
        return;
    }

    if (setupAp)
    {
        /* Setup mode is on while the station stays connected: show the hotspot details
         * above the STOP SETUP button. */
        drawCentered(&FreeSansBold24pt7b, 1, CX, CY - 160, "SETUP AP", COL_GOAL);
        drawCentered(&FreeSans9pt7b, 1, CX, CY - 126, "HOTSPOT", COL_DIM);
        drawCenteredFit(&FreeSansBold12pt7b, 1, CX, CY - 102,
                        screen.apSsid[0] != '\0' ? screen.apSsid : "--", 320, COL_TEXT);
        drawCentered(&FreeSans9pt7b, 1, CX, CY - 72, "PASSWORD", COL_DIM);
        drawCenteredFit(&FreeSansBold12pt7b, 1, CX, CY - 49,
                        screen.apPassword[0] != '\0' ? screen.apPassword : "--", 320, COL_TEXT);
        char line[64];
        snprintf(line, sizeof(line), "OPEN %s TO SET UP WI-FI",
                 screen.apIp[0] != '\0' ? screen.apIp : "192.168.4.1");
        drawCenteredFit(&FreeSans9pt7b, 1, CX, CY - 25, line, 320, COL_ACCENT);
        return;
    }

    drawCentered(&FreeSansBold24pt7b, 1, CX, CY - 140, "CONNECTED", COL_ZONE);
    if (screen.wifiSsid[0] != '\0')
    {
        drawCenteredFit(&FreeSansBold12pt7b, 1, CX, CY - 104, screen.wifiSsid, 300, COL_TEXT);
    }
    if (screen.wifiIp[0] != '\0')
    {
        drawCentered(&FreeSansBold24pt7b, 1, CX, CY - 68, screen.wifiIp, COL_TEXT);
    }
    char line[40];
    snprintf(line, sizeof(line), "%d dBm  %s", (int)screen.wifiRssi,
             trainer::wifiQualityName((int)screen.wifiRssi));
    const uint16_t qualityColor = (trainer::wifiQualityLevel((int)screen.wifiRssi) == 0)
                                      ? COL_ZONE
                                      : ((trainer::wifiQualityLevel((int)screen.wifiRssi) == 1) ? COL_GOAL : COL_WARN);
    drawCentered(&FreeSansBold12pt7b, 1, CX, CY - 30, line, qualityColor);
}

/* The start screen's setup help: shown while the station is disconnected and the setup
 * hotspot is up, so the name and password needed to finish setup are on the glass. The
 * same bottom-centre X as the menu pages closes it back to the gauge. */
void TrainerDisplay::drawWifiSetup(const TrainerScreen &screen)
{
    _gfx->fillScreen(COL_BG);
    const bool pressed = screen.touchPressed && trainer::menuNavHit(touchDx(screen), touchDy(screen));
    drawCentered(&FreeSansBold24pt7b, 1, CX, CY - 125, "NO INTERNET", COL_WARN);
    drawCenteredFit(&FreeSans9pt7b, 1, CX, CY - 88, "JOIN HOTSPOT TO SET UP WI-FI", 320, COL_DIM);

    drawCentered(&FreeSans9pt7b, 1, CX, CY - 54, "HOTSPOT", COL_DIM);
    drawCenteredFit(&FreeSansBold12pt7b, 1, CX, CY - 28,
                    screen.apSsid[0] != '\0' ? screen.apSsid : "--", 320, COL_TEXT);

    drawCentered(&FreeSans9pt7b, 1, CX, CY + 8, "PASSWORD", COL_DIM);
    drawCenteredFit(&FreeSansBold12pt7b, 1, CX, CY + 34,
                    screen.apPassword[0] != '\0' ? screen.apPassword : "--", 320, COL_TEXT);

    char openLine[64];
    snprintf(openLine, sizeof(openLine), "OPEN %s TO SET UP WI-FI",
             screen.apIp[0] != '\0' ? screen.apIp : "192.168.4.1");
    drawCenteredFit(&FreeSans9pt7b, 1, CX, CY + 68, openLine, 320, COL_ACCENT);
    drawCentered(&FreeSans9pt7b, 1, CX, CY + 92, "CLOSE", COL_DIM);
    drawNavIcon(true, pressed);
}

void TrainerDisplay::drawMenuPage(const TrainerScreen &screen, uint32_t nowMs)
{
    _gfx->fillScreen(COL_BG);
    const int pressed = screen.touchPressed
                            ? trainer::menuHitAction(screen.menuPage, touchDx(screen), touchDy(screen))
                            : -1;
    char value[24];

    switch (screen.menuPage)
    {
    case trainer::kPageHome:
        drawCard(trainer::kHomeSettingsRect, "SETTINGS", COL_TEXT, "", COL_DIM,
                 pressed == trainer::kMenuPressHomeSettings, false);
        if (screen.sessionActive)
        {
            /* During a game the middle row cancels the session instead of starting one. */
            drawCard(trainer::kHomePlayRect, "CANCEL", COL_TEXT, "", COL_DIM,
                     pressed == trainer::kMenuPressHomePlay, false, true, true);
        }
        else
        {
            drawCard(trainer::kHomePlayRect, "PLAY", COL_TEXT, "", COL_DIM,
                     pressed == trainer::kMenuPressHomePlay, false);
        }
        drawNavIcon(true, pressed == trainer::kMenuPressHomeClose);
        break;

    case trainer::kPagePlay:
        drawNavIcon(false, pressed == trainer::kMenuPressBack);
        drawCard(trainer::kPlayModeRect, "MODE", COL_TEXT, trainer::playModeName(screen.menuMode),
                 COL_ACCENT, pressed == trainer::kMenuPressPlayMode, true);
        {
            const int level = screen.menuLevel;
            const int count = (int)screen.levelCount;
            if ((level >= 1) && (level <= count))
            {
                snprintf(value, sizeof(value), "LEVEL %d", level);
            }
            else
            {
                snprintf(value, sizeof(value), "FREE PLAY");
            }
            drawCard(trainer::kPlayLevelRect, "LEVEL", COL_TEXT, value, COL_ACCENT,
                     pressed == trainer::kMenuPressPlayLevel, true);
        }
        drawPrimaryButton("START", true, pressed == trainer::kMenuPressPlayStart);
        break;

    case trainer::kPageLevel:
        drawNavIcon(false, pressed == trainer::kMenuPressBack);
        drawLevelGlyph(trainer::kLevelMinusRect, false, pressed == trainer::kMenuPressLevelMinus);
        drawLevelGlyph(trainer::kLevelPlusRect, true, pressed == trainer::kMenuPressLevelPlus);
        drawCentered(&FreeSansBold12pt7b, 1, CX, CY - 30, "LEVEL", COL_DIM);
        {
            const int level = screen.menuLevel;
            const int count = (int)screen.levelCount;
            if ((level >= 1) && (level <= count))
            {
                char number[8];
                snprintf(number, sizeof(number), "%d", level);
                drawCentered(&FreeSansBold24pt7b, 2, CX, CY + 18, number, COL_ACCENT);
            }
            else
            {
                drawCentered(&FreeSansBold24pt7b, 1, CX, CY + 18, "FREE", COL_ACCENT);
            }
        }
        break;

    case trainer::kPageSettings:
        drawNavIcon(false, pressed == trainer::kMenuPressBack);
        drawCard(trainer::kSettingsWifiRect, "WI-FI", COL_TEXT, "", COL_DIM,
                 pressed == trainer::kMenuPressSettingsWifi, false);
        /* Calibration moves the depth scale, so it stays locked while a game runs. */
        drawCard(trainer::kSettingsCalibrationRect, "CALIBRATE", screen.sessionActive ? COL_DIM : COL_TEXT,
                 "", COL_DIM, pressed == trainer::kMenuPressSettingsCalibration, false);
        break;

    case trainer::kPageWifi:
        drawWifiPage(screen, pressed);
        break;

    case trainer::kPageCalibrate:
        drawNavIcon(false, pressed == trainer::kMenuPressBack);
        drawCard(trainer::kCalibrateSetZeroRect, "SET ZERO", COL_TEXT, "", COL_DIM,
                 pressed == trainer::kMenuPressCalSetZero, false);
        drawCard(trainer::kCalibrateFullRect, "CALIBRATE", COL_TEXT, "TWO POINTS", COL_ACCENT,
                 pressed == trainer::kMenuPressCalFull, true);
        break;

    default:
        break;
    }
    drawNoticeBanner(screen, nowMs, screen.menuPage == trainer::kPagePlay ? NOTICE_CY_BOTTOM : NOTICE_CY_PAGE);
}

void TrainerDisplay::drawCalibration(const TrainerScreen &screen, uint32_t nowMs)
{
    _gfx->fillScreen(COL_BG);
    const int pressed = screen.touchPressed
                            ? trainer::menuHitAction(trainer::kPageCalGuide, touchDx(screen), touchDy(screen))
                            : -1;
    drawNavIcon(false, pressed == trainer::kMenuPressBack);

    if (screen.calStep == trainer::kCalStepDone)
    {
        const float travel = screen.calFullMm > 0.0f
                                 ? (screen.calZeroMm - screen.calFullMm)
                                 : 0.0f;
        char line[40];
        drawCentered(&FreeSansBold24pt7b, 1, CX, CY - 40, "CALIBRATED", COL_ZONE);
        snprintf(line, sizeof(line), "0 at %d mm", (int)lroundf(screen.calZeroMm));
        drawCentered(&FreeSansBold12pt7b, 1, CX, CY + 6, line, COL_TEXT);
        snprintf(line, sizeof(line), "full at %d mm", (int)lroundf(screen.calFullMm));
        drawCentered(&FreeSansBold12pt7b, 1, CX, CY + 32, line, COL_TEXT);
        snprintf(line, sizeof(line), "travel %d mm", (int)lroundf(travel));
        drawCentered(&FreeSansBold12pt7b, 1, CX, CY + 58, line, COL_ZONE);
        drawPrimaryButton("FINISH", true, pressed == trainer::kMenuPressCalCapture);
    }
    else
    {
        const bool full = (screen.calStep == trainer::kCalStepFull);
        drawCentered(&FreeSansBold24pt7b, 1, CX, CY - 50, full ? "HEAD AT FULL" : "PUT HEAD AT 0", COL_TEXT);

        char small[32];
        if (full)
        {
            snprintf(small, sizeof(small), "0 AT %d MM", (int)lroundf(screen.calZeroMm));
        }
        else
        {
            snprintf(small, sizeof(small), "HOLD STILL THEN CAPTURE");
        }
        drawCenteredFit(&FreeSans9pt7b, 1, CX, CY - 15, small, 280, COL_DIM);

        char live[24];
        if (screen.calRangeMm > 0.0f)
        {
            snprintf(live, sizeof(live), "%d mm", (int)lroundf(screen.calRangeMm));
        }
        else
        {
            snprintf(live, sizeof(live), "--");
        }
        drawCentered(&FreeSansBold24pt7b, 1, CX, CY + 24, live, screen.calStable ? COL_ZONE : COL_TEXT);

        const char *note = screen.calStable ? "READY" : "MOVING...";
        drawCentered(&FreeSansBold12pt7b, 1, CX, CY + 52, note, screen.calStable ? COL_ZONE : COL_WARN);
        drawPrimaryButton("CAPTURE", screen.calStable, pressed == trainer::kMenuPressCalCapture);
    }
    drawNoticeBanner(screen, nowMs, NOTICE_CY_BOTTOM);
}

PanelCrop TrainerDisplay::crop(const CropRequest &request)
{
    PanelCrop crop;
    const uint16_t *frame = frameBuffer();
    const CropPlan plan = planCrop(request, TRAINER_TFT_WIDTH, TRAINER_TFT_HEIGHT, frame != nullptr);
    if (!plan.ok())
    {
        crop.status = plan.status;
        crop.error = plan.error;
        return crop;
    }

    const size_t bytes = (size_t)plan.w * (size_t)plan.h * 2u;
    uint8_t *copy = (uint8_t *)malloc(bytes);
    if (copy == nullptr)
    {
        crop.error = "no room for the crop";
        return crop;
    }

    /* Hold the compose lock for the copy: read without it, a crop lands between the
     * canvas clear and its redraw and returns a half erased frame. */
    if (!lockFrame())
    {
        free(copy);
        crop.error = "display busy";
        return crop;
    }
    for (int row = 0; row < plan.h; ++row)
    {
        memcpy(copy + (size_t)row * (size_t)plan.w * 2u,
               frame + (size_t)(plan.y + row) * (size_t)TRAINER_TFT_WIDTH + (size_t)plan.x,
               (size_t)plan.w * 2u);
    }
    unlockFrame();

    crop.pixels = copy;
    crop.x = plan.x;
    crop.y = plan.y;
    crop.width = plan.w;
    crop.height = plan.h;
    return crop;
}

bool TrainerDisplay::lockFrame(uint32_t waitMs)
{
    if (_frameMux == nullptr)
    {
        return false;
    }
    return xSemaphoreTake(_frameMux, pdMS_TO_TICKS(waitMs)) == pdTRUE;
}

void TrainerDisplay::unlockFrame()
{
    if (_frameMux != nullptr)
    {
        xSemaphoreGive(_frameMux);
    }
}

void TrainerDisplay::render(const TrainerScreen &screen)
{
    /* The compose is serialised against /rest/frame: a crop that read the canvas between
     * the fillScreen and the redraw came back with half the readout erased, which looked
     * like a clipping bug in the font. */
    if (!lockFrame())
    {
        return;
    }
    renderLocked(screen);
    unlockFrame();
}

void TrainerDisplay::renderLocked(const TrainerScreen &screen)
{
    if (!_present)
    {
        return;
    }

    /* A new panel centre moves everything, so the whole frame is painted again. */
    if (g_centreChanged)
    {
        g_centreChanged = false;
        _valid = false;
    }

    /* Every frame is composed from scratch in the canvas. The panel therefore never shows a half
     * drawn frame, and no erase can leave anything behind: the clear and the redraw both happen in
     * PSRAM, one after the other, before anything reaches the glass. */
    drawStatic();
    _valid = true;

    {
        static uint32_t markerFrames = 0;
        if (markerFrames < 3)
        {
            Serial.printf("[display] frame %u centre %d,%d gauge %.1f fx %d menu %d cal %d text %04X accent %04X dim %04X\n",
                          (unsigned)markerFrames, (int)CX, (int)CY, (double)screen.gauge,
                          (int)screen.fx, (int)screen.menuOpen, (int)screen.calStep,
                          (unsigned)COL_TEXT, (unsigned)COL_ACCENT, (unsigned)COL_DIM);
            markerFrames++;
        }
    }

    /* An animation owns the whole panel while it runs. It ends on its own clock, and
     * when it does, the static frame and every text box are drawn again from scratch:
     * the panel is full of the animation, so nothing may be left cached. */
    const uint32_t now = millis();
    const uint32_t duration = (screen.fx == 2) ? TRAINER_PRAISE_FX_MS : TRAINER_REP_FX_MS;
    if ((screen.fx == 1 || screen.fx == 2) && trainer::fxActive(now, screen.fxStartMs, duration))
    {
        drawEffect(screen, now, trainer::fxProgress(now, screen.fxStartMs, duration));
        _fxDrawn = true;
        _valid = false;
        _gfx->flush();
        _frames++;
        return;
    }

    if (_fxDrawn)
    {
        _fxDrawn = false;
        _fxCleared = false; /* the next animation clears the panel again by itself */
        _valid = false;
        drawStatic();
        _valid = true;
    }

    /* The calibration guide is the last menu page and owns the panel while it runs. */
    if (screen.calStep != trainer::kCalStepOff)
    {
        drawCalibration(screen, now);
        _gfx->flush();
        _frames++;
        return;
    }

    /* Any other menu page owns the panel while the menu is open. Starting a game closes
     * the menu, but the menu can still be opened during a play to reach CANCEL. */
    if (screen.menuOpen)
    {
        drawMenuPage(screen, now);
        _gfx->flush();
        _frames++;
        return;
    }

    /* The setup help owns the idle start screen while there is no station connection. */
    if (screen.wifiSetup && !screen.sessionActive)
    {
        drawWifiSetup(screen);
        _gfx->flush();
        _frames++;
        return;
    }

    if (!screen.sensorOk)
    {
        /* The ring track is already on the canvas from drawStatic; hide the hold bar track
         * and let the centre carry the warning instead of a stale readout. */
        _gfx->fillRoundRect(HOLD_BAR_X, HOLD_BAR_Y, HOLD_BAR_W, HOLD_BAR_H, HOLD_BAR_H / 2, COL_BG);
        drawSensorMissing(screen);
        drawBattery(screen.batteryKnown, screen.batteryV);
        drawMenuButton(screen);
        drawNoticeBanner(screen, now, NOTICE_CY_GAUGE);
        _gfx->flush();
        _frames++;
        return;
    }

    drawGauge(screen.gauge, screen.inZone && screen.sessionActive);
    const float goalGauge = trainer::gaugeFraction(screen.goalMm, screen.maxDepthMm);
    const float limitGauge = trainer::gaugeFraction(screen.goalLimitMm, screen.maxDepthMm);
    drawTicks(goalGauge, limitGauge, screen.peakGauge);
    if (screen.aiActive && goalGauge > 0.0f && limitGauge > goalGauge)
    {
        fillArcRadii(_gfx, CX, CY, 220, 212, GAUGE_START + GAUGE_SWEEP * goalGauge,
                     GAUGE_START + GAUGE_SWEEP * limitGauge, COL_ZONE);
    }
    drawReadout(screen);
    drawUnit(screen);
    drawLevelLine(screen);
    drawSessionLine(screen);
    drawHoldBar(screen);
    drawBattery(screen.batteryKnown, screen.batteryV);
    drawMenuButton(screen);
    drawNoticeBanner(screen, now, NOTICE_CY_GAUGE);

    _gfx->flush();
    _frames++;
}