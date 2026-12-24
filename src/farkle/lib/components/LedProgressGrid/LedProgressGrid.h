#ifndef LedProgressGrid_h
#define LedProgressGrid_h

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <optional>
#include "PlayerLayout.h"
#include "GameConstants.h"

#define GRID_ROWS 8
#define GRID_COLS 10
#define GRID_NUM_PIXELS (GRID_ROWS * GRID_COLS)

/**
 * LedProgressGrid
 *
 * Stateful UI component that drives the 8x10 (80-LED) WS2812B serpentine
 * NeoPixel progress grid to visualize player scores as horizontal progress bars.
 *
 * Responsibilities:
 * - Manage player color (hue) assignments and map 1-8 players across 8 rows via PlayerLayout.
 * - Map logical (row, col) coordinates to physical serpentine pixel indices (0..79).
 * - Render banked and blinking at-risk scores across 10 columns with perceptual gamma correction.
 * - Dynamically scale the display ceiling to max(targetScore, highestPotentialScore).
 * - Scale grid brightness and render a saturated 8-row brightness preview.
 * - Render coarse (32-LED perimeter) and fine (16-LED top arch) color wheel pickers with 6x8 swatch.
 * - Cache rendered state to skip redundant NeoPixel bus updates.
 */
class LedProgressGrid {
public:
  enum class DisplayMode {
    NONE,
    IN_GAME,
    PRE_GAME,
    BRIGHTNESS_PREVIEW,
    COLOR_WHEEL_COARSE,
    COLOR_WHEEL_FINE
  };

  struct State {
    DisplayMode mode = DisplayMode::NONE;
    int scores[MAX_PLAYERS] = {0};
    int currentPlayerIndex = -1;
    int blinkingScore = -1;
    bool isBlinkOn = false;
    bool isPlayerPending = false;
    int playerCount = 0;
    int maxScore = 0;
    int cursorIndex = -1;
    uint16_t centerHue = 0;
    bool isDirty = true;

    bool operator==(const State& other) const {
      if (isDirty || other.isDirty ||
          mode != other.mode ||
          currentPlayerIndex != other.currentPlayerIndex ||
          blinkingScore != other.blinkingScore ||
          isBlinkOn != other.isBlinkOn ||
          isPlayerPending != other.isPlayerPending ||
          playerCount != other.playerCount ||
          maxScore != other.maxScore ||
          cursorIndex != other.cursorIndex ||
          centerHue != other.centerHue) {
        return false;
      }
      for (int i = 0; i < playerCount; ++i) {
        if (scores[i] != other.scores[i]) {
          return false;
        }
      }
      return true;
    }
    bool operator!=(const State& other) const { return !(*this == other); }
  };

  LedProgressGrid(uint8_t pin);
  void begin();
  void setTargetScore(int target);
  int addPlayer(uint16_t hue);
  bool isMaxPlayersReached();
  void reset();
  void clear();
  void setBrightnessScale(float scale);
  void displayBrightnessPreview();
  void displayColorWheelCoarse(int cursorIndex);
  void displayColorWheelFine(uint16_t centerHue, int cursorIndex);
  void update(const int* scores, int playerCount, int currentPlayerIndex, int blinkingScore);
  void displayPlayersPregame(std::optional<uint16_t> pendingPlayerHue);
  int getMaxScore() const { return _maxScore; }
  static int get_pixel_index(int row, int col);

private:
  Adafruit_NeoPixel _pixels;

  int _playerCount;
  uint16_t _playerHues[MAX_PLAYERS];
  int _maxScore;
  int _targetScore;
  bool _isBlinkOn;
  float _brightnessScale;

  State _lastState;

  struct WheelBrightness {
    uint8_t dim;
    uint8_t full;
  };

  void illuminate_row(int row, uint16_t hue, float ratio, uint8_t brightness = 255);
  int getRemainderBrightness(float remainder, int fullBrightness);
  uint8_t getScaledBrightness(uint8_t baseBrightness) const;
  WheelBrightness getColorWheelBrightness() const;
  void updateBlinkState();

  bool shouldRefresh(const State& newState);
  void renderPlayerRows(PlayerRows rows, uint16_t hue, float ratio, uint8_t brightness);
  static uint16_t coarseHueAt(int idx);
  static uint16_t fineHueAt(uint16_t centerHue, int idx);
  void setColorWheelPixel(int row, int col, uint16_t hue, bool isCursor, WheelBrightness brightness);
  void drawCoarsePerimeter(int cursorIndex, WheelBrightness brightness);
  void drawFineArch(uint16_t centerHue, int cursorIndex, WheelBrightness brightness);
  void fillColorWheelSwatch(uint16_t hue, uint8_t brightness);
};

#endif
