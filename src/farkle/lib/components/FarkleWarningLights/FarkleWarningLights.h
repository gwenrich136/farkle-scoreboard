#ifndef FarkleWarningLights_h
#define FarkleWarningLights_h

#include "Arduino.h"
#include <FastLED.h>
#include "PlayerLayout.h"
#include "GameConstants.h"

#define FARKLE_STRIP_NUM_LEDS 8
#define FARKLE_LIGHTS_DATA_PIN A1

/**
 * FarkleWarningLights
 *
 * Stateful UI component that drives the 1x8 WS2812B FastLED status strip
 * acting as both the active-turn indicator and per-player farkle danger map.
 *
 * Responsibilities:
 * - Map 1-8 players across the 8 status LEDs using PlayerLayout.
 * - Render active-player blinking turn cues (White/Yellow/Red) and idle warning levels.
 * - Drive the full-brightness alternating Red/Yellow penalty farkle alarm animation.
 * - Cache rendered state to skip redundant FastLED bus refreshes.
 */
class FarkleWarningLights
{
  public:
    FarkleWarningLights(int pin);
    void begin();
    void update(const int* farkleCounts, int playerCount, int blinkingPlayerIndex, bool isBlinking);

    // For compatibility with existing calls (e.g. resetGame)
    void farkle_state(int state);

    // Updated alternate signature
    void alternate(int currentPlayerIndex, int playerCount);

  private:
    int _pin;
    CRGB _leds[FARKLE_STRIP_NUM_LEDS];
    CLEDController* _controller;

    struct State {
        int farkleCounts[MAX_PLAYERS] = {0};
        int playerCount = 0;
        int blinkingPlayerIndex = -1;
        bool isBlinking = false;
        bool isDirty = true;

        bool operator==(const State& other) const {
            if (isDirty || other.isDirty ||
                playerCount != other.playerCount ||
                blinkingPlayerIndex != other.blinkingPlayerIndex ||
                isBlinking != other.isBlinking) {
                return false;
            }
            for (int i = 0; i < playerCount; ++i) {
                if (farkleCounts[i] != other.farkleCounts[i]) {
                    return false;
                }
            }
            return true;
        }
        bool operator!=(const State& other) const { return !(*this == other); }
    };

    State _lastState;

    CRGB hsv16ToRgb(uint16_t hue, uint8_t saturation, uint8_t value) const;
    void setPlayerPixels(int startRow, int numRows, CRGB color);
    void showPixels();
};

#endif
