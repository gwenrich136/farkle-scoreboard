#include "FarkleWarningLights.h"
#include "NeoPixelShow.h"
#include <cmath>

#define NUM_LEDS 8
#define STANDARD_BRIGHTNESS 128
#define PAIN_BRIGHTNESS 255
#define MIN_NONZERO_BRIGHTNESS 1
#define MAX_BRIGHTNESS 255
#define BRIGHTNESS_SCALE_MIN 0.0f
#define BRIGHTNESS_SCALE_MAX 1.0f

FarkleWarningLights::FarkleWarningLights(int pin)
  : _pixels(NUM_LEDS, pin, NEO_GRB + NEO_KHZ800),
    _brightnessScale(BRIGHTNESS_SCALE_MAX)
{
    _lastState.isDirty = true;
}

void FarkleWarningLights::setBrightnessScale(float scale) {
    if (scale < BRIGHTNESS_SCALE_MIN) scale = BRIGHTNESS_SCALE_MIN;
    if (scale > BRIGHTNESS_SCALE_MAX) scale = BRIGHTNESS_SCALE_MAX;
    _brightnessScale = scale;
    _lastState.isDirty = true;
}

uint8_t FarkleWarningLights::getScaledBrightness(uint8_t baseBrightness) const {
    if (baseBrightness == 0 || _brightnessScale <= BRIGHTNESS_SCALE_MIN) {
        return 0;
    }
    int scaled = static_cast<int>(roundf(baseBrightness * _brightnessScale));
    if (scaled < MIN_NONZERO_BRIGHTNESS) return MIN_NONZERO_BRIGHTNESS;
    if (scaled > MAX_BRIGHTNESS) return MAX_BRIGHTNESS;
    return static_cast<uint8_t>(scaled);
}

void FarkleWarningLights::begin() {
    _pixels.begin();
    showNeoPixels(_pixels); // Clear
}

void FarkleWarningLights::farkle_state(int state) {
    if (state == 0) {
        _pixels.clear();
        showNeoPixels(_pixels);
        _lastState.playerCount = 0; // Reset state tracking
        _lastState.isDirty = true;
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

    _pixels.clear();

    for (int i = 0; i < playerCount; ++i) {
        PlayerRows rows = PlayerLayout::getMapping(playerCount, i);

        int farkles = farkleCounts[i];
        bool isActive = (i == blinkingPlayerIndex);

        uint32_t color = 0;

        // Brightness for all active LEDs is 50% (128), scaled by global brightness setting.
        uint8_t brightness = getScaledBrightness(STANDARD_BRIGHTNESS);

        if (isActive) {
            // Active Player (Blinking Turn Indicator)
            // 0 Farkles: White
            // 1 Farkle: Yellow
            // 2+ Farkles: Red

            if (isBlinking) { // Blink ON phase
                if (farkles == 0) {
                    color = _pixels.ColorHSV(0, 0, brightness); // White
                } else if (farkles == 1) {
                    color = _pixels.ColorHSV(10922, 255, brightness); // Yellow
                } else {
                    color = _pixels.ColorHSV(0, 255, brightness); // Red
                }
            } else {
                // Blink OFF phase -> OFF
                color = 0;
            }
        } else {
            // Idle Player (Solid)
            // 0 Farkles: OFF
            // 1 Farkle: Yellow
            // 2+ Farkles: Red

            if (farkles == 0) {
                color = 0;
            } else if (farkles == 1) {
                color = _pixels.ColorHSV(10922, 255, brightness); // Yellow
            } else {
                color = _pixels.ColorHSV(0, 255, brightness); // Red
            }
        }

        if (color != 0) {
            setPlayerPixels(rows.startRow, rows.numRows, color);
        }
    }

    showNeoPixels(_pixels);
}

void FarkleWarningLights::setPlayerPixels(int startRow, int numRows, uint32_t color) {
    for (int r = 0; r < numRows; ++r) {
        int ledIndex = startRow + r;
        if (ledIndex < NUM_LEDS) {
            _pixels.setPixelColor(ledIndex, color);
        }
    }
}

void FarkleWarningLights::alternate(int currentPlayerIndex, int playerCount) {
    // Determine cycle time (1000ms loop)
    unsigned long time = millis() % 1000;

    uint16_t hue = 0; // Red

    if (time < 400) {
        // Red
        hue = 0;
    } else if (time < 500) {
        // Transition Red -> Yellow (0 -> 10922)
        hue = map(time, 400, 500, 0, 10922);
    } else if (time < 900) {
        // Yellow
        hue = 10922;
    } else {
        // Transition Yellow -> Red (10922 -> 0)
        hue = map(time, 900, 1000, 10922, 0);
    }

    // Use Full brightness (255) for the "Pain" animation, scaled by global brightness setting.
    uint8_t brightness = getScaledBrightness(PAIN_BRIGHTNESS);
    uint32_t color = _pixels.ColorHSV(hue, 255, brightness);

    // Light up current player
    PlayerRows rows = PlayerLayout::getMapping(playerCount, currentPlayerIndex);

    // Clear all first to ensure clean state
    _pixels.clear();
    setPlayerPixels(rows.startRow, rows.numRows, color);
    showNeoPixels(_pixels);

    // Invalidate state so next regular update refreshes correctly
    _lastState.isDirty = true;
}
