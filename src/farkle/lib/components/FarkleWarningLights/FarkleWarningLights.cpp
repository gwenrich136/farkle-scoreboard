#include "FarkleWarningLights.h"

#define FASTLED_FULL_SCALE 255
#define HUE_16_TO_8_SHIFT 8
#define HUE_RED 0
#define HUE_YELLOW 10922
#define SATURATION_WHITE 0
#define SATURATION_FULL 255
#define BRIGHTNESS_NORMAL 128
#define BRIGHTNESS_ALARM 255
#define ALARM_CYCLE_MS 1000
#define ALARM_RED_END_MS 400
#define ALARM_RED_TO_YELLOW_END_MS 500
#define ALARM_YELLOW_END_MS 900

FarkleWarningLights::FarkleWarningLights(int pin)
  : _pin(pin),
    _controller(nullptr)
{
    fill_solid(_leds, FARKLE_STRIP_NUM_LEDS, CRGB::Black);
    _lastState.isDirty = true;
}

void FarkleWarningLights::begin() {
    if (_controller == nullptr) {
        // FastLED requires a compile-time pin template parameter; register the hardware strip pin (A1).
        _controller = &FastLED.addLeds<WS2812B, FARKLE_LIGHTS_DATA_PIN, GRB>(_leds, FARKLE_STRIP_NUM_LEDS);
    }
    fill_solid(_leds, FARKLE_STRIP_NUM_LEDS, CRGB::Black);
    showPixels(); // Clear
}

void FarkleWarningLights::farkle_state(int state) {
    if (state == 0) {
        fill_solid(_leds, FARKLE_STRIP_NUM_LEDS, CRGB::Black);
        showPixels();
        _lastState.playerCount = 0; // Reset state tracking
        _lastState.isDirty = true;
    }
}

CRGB FarkleWarningLights::hsv16ToRgb(uint16_t hue, uint8_t saturation, uint8_t value) const {
    CRGB color;
    hsv2rgb_spectrum(CHSV(hue >> HUE_16_TO_8_SHIFT, saturation, value), color);
    return color;
}

void FarkleWarningLights::showPixels() {
    if (_controller != nullptr) {
        _controller->showLeds(FASTLED_FULL_SCALE);
    }
}

void FarkleWarningLights::update(const int* farkleCounts, int playerCount, int blinkingPlayerIndex, bool isBlinking) {
    if (playerCount > MAX_PLAYERS) playerCount = MAX_PLAYERS;

    // Check if state changed
    State newState;
    newState.playerCount = playerCount;
    newState.blinkingPlayerIndex = blinkingPlayerIndex;
    newState.isBlinking = isBlinking;
    newState.isDirty = false;
    for (int i = 0; i < playerCount; ++i) {
        newState.farkleCounts[i] = farkleCounts[i];
    }

    if (newState == _lastState) {
        return;
    }

    _lastState = newState;
    _lastState.isDirty = false;

    fill_solid(_leds, FARKLE_STRIP_NUM_LEDS, CRGB::Black);

    for (int i = 0; i < playerCount; ++i) {
        PlayerRows rows = PlayerLayout::getMapping(playerCount, i);

        int farkles = farkleCounts[i];
        bool isActive = (i == blinkingPlayerIndex);

        CRGB color = CRGB::Black;
        bool hasColor = false;

        if (isActive) {
            // Active Player (Blinking Turn Indicator)
            // 0 Farkles: White
            // 1 Farkle: Yellow
            // 2+ Farkles: Red

            if (isBlinking) { // Blink ON phase
                hasColor = true;
                if (farkles == 0) {
                    color = hsv16ToRgb(HUE_RED, SATURATION_WHITE, BRIGHTNESS_NORMAL); // White
                } else if (farkles == 1) {
                    color = hsv16ToRgb(HUE_YELLOW, SATURATION_FULL, BRIGHTNESS_NORMAL); // Yellow
                } else {
                    color = hsv16ToRgb(HUE_RED, SATURATION_FULL, BRIGHTNESS_NORMAL); // Red
                }
            }
        } else {
            // Idle Player (Solid)
            // 0 Farkles: OFF
            // 1 Farkle: Yellow
            // 2+ Farkles: Red

            if (farkles == 1) {
                hasColor = true;
                color = hsv16ToRgb(HUE_YELLOW, SATURATION_FULL, BRIGHTNESS_NORMAL); // Yellow
            } else if (farkles >= 2) {
                hasColor = true;
                color = hsv16ToRgb(HUE_RED, SATURATION_FULL, BRIGHTNESS_NORMAL); // Red
            }
        }

        if (hasColor) {
            setPlayerPixels(rows.startRow, rows.numRows, color);
        }
    }

    showPixels();
}

void FarkleWarningLights::setPlayerPixels(int startRow, int numRows, CRGB color) {
    for (int r = 0; r < numRows; ++r) {
        int ledIndex = startRow + r;
        if (ledIndex < FARKLE_STRIP_NUM_LEDS) {
            _leds[ledIndex] = color;
        }
    }
}

void FarkleWarningLights::alternate(int currentPlayerIndex, int playerCount) {
    // Determine cycle time (1000ms loop)
    unsigned long time = millis() % ALARM_CYCLE_MS;

    uint16_t hue = HUE_RED;

    if (time < ALARM_RED_END_MS) {
        // Red
        hue = HUE_RED;
    } else if (time < ALARM_RED_TO_YELLOW_END_MS) {
        // Transition Red -> Yellow (0 -> 10922)
        hue = map(time, ALARM_RED_END_MS, ALARM_RED_TO_YELLOW_END_MS, HUE_RED, HUE_YELLOW);
    } else if (time < ALARM_YELLOW_END_MS) {
        // Yellow
        hue = HUE_YELLOW;
    } else {
        // Transition Yellow -> Red (10922 -> 0)
        hue = map(time, ALARM_YELLOW_END_MS, ALARM_CYCLE_MS, HUE_YELLOW, HUE_RED);
    }

    // Use Full brightness (255) for the "Pain" animation
    CRGB color = hsv16ToRgb(hue, SATURATION_FULL, BRIGHTNESS_ALARM);

    // Light up current player
    PlayerRows rows = PlayerLayout::getMapping(playerCount, currentPlayerIndex);

    // Clear all first to ensure clean state
    fill_solid(_leds, FARKLE_STRIP_NUM_LEDS, CRGB::Black);
    setPlayerPixels(rows.startRow, rows.numRows, color);
    showPixels();

    // Invalidate state so next regular update refreshes correctly
    _lastState.isDirty = true;
}
