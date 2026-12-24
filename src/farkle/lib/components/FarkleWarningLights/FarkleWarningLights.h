#ifndef FarkleWarningLights_h
#define FarkleWarningLights_h

#include "Arduino.h"
#include <Adafruit_NeoPixel.h>
#include "PlayerLayout.h"
#include "GameConstants.h"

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

    void setBrightnessScale(float scale);

  private:
    Adafruit_NeoPixel _pixels;
    float _brightnessScale;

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

    void setPlayerPixels(int startRow, int numRows, uint32_t color);
    uint8_t getScaledBrightness(uint8_t baseBrightness) const;
};

#endif
