#include "LedProgressGrid.h"
#include "BrightnessScale.h"
#include "NeoPixelShow.h"
#include <cstring>

#define DEFAULT_TARGET_SCORE 10000
#define BLINK_HALF_PERIOD 500
#define FULL_SATURATION 255
#define DEFAULT_BRIGHTNESS 128
#define COLOR_WHEEL_DIM_BRIGHTNESS 38
#define HUE_WHEEL_SIZE 65536
#define SWATCH_ROW_START 1
#define SWATCH_ROW_END 6
#define SWATCH_COL_START 1
#define SWATCH_COL_END 8
#define FINE_ARCH_SIDE_MAX_ROW 3

static_assert(GRID_ROWS <= MAX_PLAYERS, "GRID_ROWS must fit within State::scores");

// Constructor: initializes the NeoPixel object for the 8x10 (80-LED) grid
LedProgressGrid::LedProgressGrid(uint8_t pin)
  : _pixels(GRID_NUM_PIXELS, pin, NEO_GRB + NEO_KHZ800),
    _targetScore(DEFAULT_TARGET_SCORE),
    _brightnessScale(BRIGHTNESS_SCALE_MAX)
{
    memset(_playerHues, 0, sizeof(_playerHues));
    _lastState.isDirty = true;
}

void LedProgressGrid::begin() {
  _pixels.begin();           // Initialize NeoPixel strip object
  reset(); // Call reset to initialize all state and clear display
}

void LedProgressGrid::setTargetScore(int target) {
    _targetScore = target;
    _maxScore = target;
    _lastState.isDirty = true;
}

void LedProgressGrid::illuminate_row(int row, uint16_t hue, float ratio, uint8_t brightness) {
  int num_pixels = (int) (ratio * GRID_COLS);
  float remainder = (ratio * GRID_COLS) - num_pixels;
  // Rows snake in serpentine order: even rows flow Right-to-Left, odd rows Left-to-Right
    uint32_t color = _pixels.ColorHSV(hue, FULL_SATURATION, brightness);
    for (int col = 0; col < num_pixels; ++col) {
      _pixels.setPixelColor(
        get_pixel_index(row, col),
        color);
    }
    // Only draw partial pixel if we haven't filled the row
    if (num_pixels < GRID_COLS) {
      _pixels.setPixelColor(
        get_pixel_index(row, num_pixels),
        _pixels.ColorHSV(hue, FULL_SATURATION, getRemainderBrightness(remainder, brightness))
      );
    }
}

int LedProgressGrid::get_pixel_index(int row, int col) {
  return (row * GRID_COLS) + (row % 2 != 0 ? col : (GRID_COLS - 1) - col);
}

int LedProgressGrid::getRemainderBrightness(float remainder, int fullBrightness) {
  // We use a 4th degree polynomial to map the linear remainder (0..1) to a
  // brightness scale (0..1) that is more perceptually distinct.
  //
  // The polynomial was chosen with the following properties:
  //   - y(0) = 0
  //   - y(1) = 1
  //   - y'(0) = 0.25 (Slope at start)
  //   - y'(1) = 4.0  (Slope at end)
  //
  // This gives us a curve that increases slowly at first (allowing distinguishing
  // low values) and ramps up significantly at the end.
  //
  // The polynomial is:
  // y(x) = 2.7x^4 - 3.15x^3 + 1.2x^2 + 0.25x

  float x = remainder;
  float x2 = x * x;
  float x3 = x2 * x;
  float x4 = x3 * x;

  float y = (2.7f * x4) - (3.15f * x3) + (1.2f * x2) + (0.25f * x);

  return (int) (fullBrightness * y);
}

int LedProgressGrid::addPlayer(uint16_t hue) {
    if (isMaxPlayersReached()) {
        return -1;
    }

    _playerHues[_playerCount] = hue;
    
    int playerIndex = _playerCount;
    _playerCount++;
    _lastState.isDirty = true;
    
    return playerIndex;
}

bool LedProgressGrid::isMaxPlayersReached() {
    return _playerCount >= MAX_PLAYERS;
}

void LedProgressGrid::clear() {
  _pixels.clear();
  showNeoPixels(_pixels);
  _lastState = State();
  _lastState.isDirty = true;
}

void LedProgressGrid::setBrightnessScale(float scale) {
  float clamped = clampBrightnessScale(scale);
  if (clamped == _brightnessScale) {
    return;
  }
  _brightnessScale = clamped;
  _lastState.isDirty = true;
}

uint8_t LedProgressGrid::getScaledBrightness(uint8_t baseBrightness) const {
  return scaleBrightnessByte(baseBrightness, _brightnessScale);
}

void LedProgressGrid::displayBrightnessPreview() {
  State previewState;
  previewState.mode = DisplayMode::BRIGHTNESS_PREVIEW;
  previewState.playerCount = GRID_ROWS;
  previewState.maxScore = _maxScore;
  previewState.isDirty = false;

  if (!shouldRefresh(previewState)) {
    return;
  }

  _pixels.clear();
  uint8_t brightness = getScaledBrightness(DEFAULT_BRIGHTNESS);
  uint16_t hueStep = HUE_WHEEL_SIZE / GRID_ROWS;

  // Use saturated hues rather than all-white to stay well below the PCB eFuse limit.
  for (int row = 0; row < GRID_ROWS; ++row) {
    uint16_t hue = static_cast<uint16_t>(row * hueStep);
    uint32_t color = _pixels.ColorHSV(hue, FULL_SATURATION, brightness);
    for (int col = 0; col < GRID_COLS; ++col) {
      _pixels.setPixelColor(get_pixel_index(row, col), color);
    }
  }

  showNeoPixels(_pixels);
}

void LedProgressGrid::setColorWheelPixel(int row, int col, uint16_t hue, bool isCursor, uint8_t dimBrightness, uint8_t fullBrightness) {
  if (isCursor) {
    if (_isBlinkOn) {
      _pixels.setPixelColor(get_pixel_index(row, col), _pixels.ColorHSV(hue, FULL_SATURATION, fullBrightness));
    }
    return;
  }
  _pixels.setPixelColor(get_pixel_index(row, col), _pixels.ColorHSV(hue, FULL_SATURATION, dimBrightness));
}

void LedProgressGrid::fillColorWheelSwatch(uint16_t hue, uint8_t brightness) {
  uint32_t swatchColor = _pixels.ColorHSV(hue, FULL_SATURATION, brightness);
  for (int row = SWATCH_ROW_START; row <= SWATCH_ROW_END; ++row) {
    for (int col = SWATCH_COL_START; col <= SWATCH_COL_END; ++col) {
      _pixels.setPixelColor(get_pixel_index(row, col), swatchColor);
    }
  }
}

void LedProgressGrid::displayColorWheelCoarse(int cursorIndex) {
  if (cursorIndex < 0) cursorIndex = 0;
  if (cursorIndex >= COLOR_WHEEL_COARSE_STEPS) cursorIndex = COLOR_WHEEL_COARSE_STEPS - 1;

  _isBlinkOn = millis() % (2 * BLINK_HALF_PERIOD) > BLINK_HALF_PERIOD;

  State wheelState;
  wheelState.mode = DisplayMode::COLOR_WHEEL_COARSE;
  wheelState.cursorIndex = cursorIndex;
  wheelState.isBlinkOn = _isBlinkOn;
  wheelState.isDirty = false;

  if (!shouldRefresh(wheelState)) {
    return;
  }

  _pixels.clear();

  uint8_t fullBrightness = getScaledBrightness(DEFAULT_BRIGHTNESS);
  uint8_t dimBrightness = getScaledBrightness(COLOR_WHEEL_DIM_BRIGHTNESS);

  int idx = 0;
  // Top edge: (0, 0..9)
  for (int col = 0; col < GRID_COLS; ++col, ++idx) {
    uint16_t hue = static_cast<uint16_t>(static_cast<uint32_t>(idx) * COLOR_WHEEL_COARSE_HUE_STEP);
    setColorWheelPixel(0, col, hue, idx == cursorIndex, dimBrightness, fullBrightness);
  }
  // Right edge: (1..7, 9)
  for (int row = 1; row < GRID_ROWS; ++row, ++idx) {
    uint16_t hue = static_cast<uint16_t>(static_cast<uint32_t>(idx) * COLOR_WHEEL_COARSE_HUE_STEP);
    setColorWheelPixel(row, GRID_COLS - 1, hue, idx == cursorIndex, dimBrightness, fullBrightness);
  }
  // Bottom edge: (7, 8..0)
  for (int col = GRID_COLS - 2; col >= 0; --col, ++idx) {
    uint16_t hue = static_cast<uint16_t>(static_cast<uint32_t>(idx) * COLOR_WHEEL_COARSE_HUE_STEP);
    setColorWheelPixel(GRID_ROWS - 1, col, hue, idx == cursorIndex, dimBrightness, fullBrightness);
  }
  // Left edge: (6..1, 0)
  for (int row = GRID_ROWS - 2; row >= 1; --row, ++idx) {
    uint16_t hue = static_cast<uint16_t>(static_cast<uint32_t>(idx) * COLOR_WHEEL_COARSE_HUE_STEP);
    setColorWheelPixel(row, 0, hue, idx == cursorIndex, dimBrightness, fullBrightness);
  }

  uint16_t selectedHue = static_cast<uint16_t>(static_cast<uint32_t>(cursorIndex) * COLOR_WHEEL_COARSE_HUE_STEP);
  fillColorWheelSwatch(selectedHue, fullBrightness);

  showNeoPixels(_pixels);
}

void LedProgressGrid::displayColorWheelFine(uint16_t centerHue, int cursorIndex) {
  if (cursorIndex < 0) cursorIndex = 0;
  if (cursorIndex >= COLOR_WHEEL_FINE_STEPS) cursorIndex = COLOR_WHEEL_FINE_STEPS - 1;

  _isBlinkOn = millis() % (2 * BLINK_HALF_PERIOD) > BLINK_HALF_PERIOD;

  State wheelState;
  wheelState.mode = DisplayMode::COLOR_WHEEL_FINE;
  wheelState.centerHue = centerHue;
  wheelState.cursorIndex = cursorIndex;
  wheelState.isBlinkOn = _isBlinkOn;
  wheelState.isDirty = false;

  if (!shouldRefresh(wheelState)) {
    return;
  }

  _pixels.clear();

  uint8_t fullBrightness = getScaledBrightness(DEFAULT_BRIGHTNESS);
  uint8_t dimBrightness = getScaledBrightness(COLOR_WHEEL_DIM_BRIGHTNESS);

  auto fineHueAt = [centerHue](int archIdx) -> uint16_t {
    int32_t offset = static_cast<int32_t>(archIdx - COLOR_WHEEL_FINE_MIDPOINT) * COLOR_WHEEL_FINE_HUE_STEP;
    return static_cast<uint16_t>((static_cast<int32_t>(centerHue) + offset + HUE_WHEEL_SIZE) % HUE_WHEEL_SIZE);
  };

  int idx = 0;
  // Left climb: (3,0), (2,0), (1,0)
  for (int row = FINE_ARCH_SIDE_MAX_ROW; row >= 1; --row, ++idx) {
    setColorWheelPixel(row, 0, fineHueAt(idx), idx == cursorIndex, dimBrightness, fullBrightness);
  }
  // Top edge: (0, 0..9)
  for (int col = 0; col < GRID_COLS; ++col, ++idx) {
    setColorWheelPixel(0, col, fineHueAt(idx), idx == cursorIndex, dimBrightness, fullBrightness);
  }
  // Right descent: (1,9), (2,9), (3,9)
  for (int row = 1; row <= FINE_ARCH_SIDE_MAX_ROW; ++row, ++idx) {
    setColorWheelPixel(row, GRID_COLS - 1, fineHueAt(idx), idx == cursorIndex, dimBrightness, fullBrightness);
  }

  fillColorWheelSwatch(fineHueAt(cursorIndex), fullBrightness);

  showNeoPixels(_pixels);
}

void LedProgressGrid::reset() {
  _playerCount = 0;

  _maxScore = _targetScore;
  _isBlinkOn = false;

  clear();
}

bool LedProgressGrid::shouldRefresh(const State& newState) {
    if (newState != _lastState) {
        _lastState = newState;
        _lastState.isDirty = false;
        return true;
    }
    return false;
}

void LedProgressGrid::renderPlayerRows(PlayerRows rows, uint16_t hue, float ratio, uint8_t brightness) {
    for (int r = 0; r < rows.numRows; ++r) {
        illuminate_row(rows.startRow + r, hue, ratio, brightness);
    }
}

void LedProgressGrid::update(const int* scores, int playerCount, int currentPlayerIndex, int blinkingScore) {
  if (playerCount < _playerCount) {
    return;
  }

  _isBlinkOn = millis() % (2 * BLINK_HALF_PERIOD) > BLINK_HALF_PERIOD;

  // 1. Calculate new max score
  int highestScore = 0;
  for (int i = 0; i < _playerCount; ++i) {
    int potentialScore = scores[i];
    if (i == currentPlayerIndex) {
        potentialScore += blinkingScore;
    }
    if (potentialScore > highestScore) {
      highestScore = potentialScore;
    }
  }
  _maxScore = max(_targetScore, highestScore);

  // 2. Prepare state for refresh check
  State currentState;
  currentState.mode = DisplayMode::IN_GAME;

  // Assume _playerCount <= MAX_PLAYERS because addPlayer checks this.
  for (int i = 0; i < _playerCount; ++i) {
    currentState.scores[i] = scores[i];
  }
  // Zero out the rest of the array just to be safe/clean, though initialization did this.
  for (int i = _playerCount; i < MAX_PLAYERS; ++i) {
    currentState.scores[i] = 0;
  }

  currentState.currentPlayerIndex = currentPlayerIndex;
  currentState.blinkingScore = blinkingScore;
  currentState.isBlinkOn = _isBlinkOn;
  currentState.playerCount = _playerCount;
  currentState.maxScore = _maxScore;
  currentState.isDirty = false;

  if (!shouldRefresh(currentState)) {
    return;
  }

  _pixels.clear();

  uint8_t brightness = getScaledBrightness(DEFAULT_BRIGHTNESS);

  for (int playerIdx = 0; playerIdx < _playerCount; ++playerIdx) {
    PlayerRows rows = PlayerLayout::getMapping(_playerCount, playerIdx);
    
    int scoreToDraw = scores[playerIdx];
    bool showingBlink = (playerIdx == currentPlayerIndex && blinkingScore > 0 && _isBlinkOn);
    if (showingBlink) {
      scoreToDraw += blinkingScore;
    }

    float ratioToDraw = (float)scoreToDraw / _maxScore;
    if (ratioToDraw > 1.0f) ratioToDraw = 1.0f;

    renderPlayerRows(rows, _playerHues[playerIdx], ratioToDraw, brightness);
  }

  showNeoPixels(_pixels);
}

void LedProgressGrid::displayPlayersPregame(std::optional<uint16_t> pendingPlayerHue) {
  bool isPlayerPending = pendingPlayerHue.has_value();
  if (isMaxPlayersReached()) {
    isPlayerPending = false;
  }

  _isBlinkOn = millis() % (2 * BLINK_HALF_PERIOD) > BLINK_HALF_PERIOD;

  State currentState;
  currentState.mode = DisplayMode::PRE_GAME;
  currentState.isPlayerPending = isPlayerPending;
  currentState.isBlinkOn = _isBlinkOn;
  currentState.playerCount = _playerCount;
  currentState.maxScore = _maxScore;
  currentState.isDirty = false;

  if (!shouldRefresh(currentState)) {
    return;
  }

  _pixels.clear();

  int effectivePlayerCount = _playerCount + (isPlayerPending ? 1 : 0);

  uint8_t brightness = getScaledBrightness(DEFAULT_BRIGHTNESS);

  // Draw existing players
  for (int playerIdx = 0; playerIdx < _playerCount; ++playerIdx) {
      PlayerRows rows = PlayerLayout::getMapping(effectivePlayerCount, playerIdx);
      renderPlayerRows(rows, _playerHues[playerIdx], 1.0f, brightness);
  }

  // Draw pending player
  if (isPlayerPending && _isBlinkOn) {
      int pendingIdx = _playerCount;
      PlayerRows rows = PlayerLayout::getMapping(effectivePlayerCount, pendingIdx);
      renderPlayerRows(rows, *pendingPlayerHue, 1.0f, brightness);
  }

  showNeoPixels(_pixels);
}
