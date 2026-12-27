#include "LedProgressGrid.h"

LedProgressGrid::LedProgressGrid(uint8_t pin)
  : player_count(0),
    was_cleared(false),
    was_reset(false),
    captured_targetScore(0),
    captured_brightnessScale(1.0f),
    setBrightnessScale_called(false),
    brightnessPreview_called(false),
    brightnessPreview_callCount(0),
    is_showing_brightness_preview(false),
    colorWheelCoarse_called(false),
    colorWheelCoarse_callCount(0),
    captured_coarseBaseHue(0),
    captured_coarseCursorIndex(-1),
    colorWheelFine_called(false),
    colorWheelFine_callCount(0),
    captured_fineCenterHue(0),
    captured_fineCursorIndex(-1) {
    // Constructor can be empty for the mock
}

void LedProgressGrid::begin() {
    // Begin can be empty for the mock
}

void LedProgressGrid::setTargetScore(int target) {
    captured_targetScore = target;
}

int LedProgressGrid::addPlayer(uint16_t hue) {
    if (isMaxPlayersReached()) {
        return -1;
    }
    return player_count++;
}

bool LedProgressGrid::removeLastPlayer() {
    if (player_count <= 0) {
        return false;
    }
    player_count--;
    return true;
}

bool LedProgressGrid::isMaxPlayersReached() {
    return player_count >= MAX_PLAYERS;
}

void LedProgressGrid::reset() {
    was_reset = true;
    player_count = 0;
}

void LedProgressGrid::clear() {
    was_cleared = true;
    is_showing_brightness_preview = false;
}

void LedProgressGrid::setBrightnessScale(float scale) {
    captured_brightnessScale = scale;
    setBrightnessScale_called = true;
}

void LedProgressGrid::displayBrightnessPreview() {
    brightnessPreview_called = true;
    brightnessPreview_callCount++;
    is_showing_brightness_preview = true;
}

void LedProgressGrid::displayColorWheelCoarse(uint16_t baseHue, int cursorIndex) {
    colorWheelCoarse_called = true;
    colorWheelCoarse_callCount++;
    captured_coarseBaseHue = baseHue;
    captured_coarseCursorIndex = cursorIndex;
    is_showing_brightness_preview = false;
}

void LedProgressGrid::displayColorWheelFine(uint16_t centerHue, int cursorIndex) {
    colorWheelFine_called = true;
    colorWheelFine_callCount++;
    captured_fineCenterHue = centerHue;
    captured_fineCursorIndex = cursorIndex;
    is_showing_brightness_preview = false;
}

void LedProgressGrid::update(const int* scores, int playerCount, int currentPlayerIndex, int blinkingScore) {
    is_showing_brightness_preview = false;
    captured_scores.clear();
    for (int i = 0; i < playerCount; ++i) {
        captured_scores.push_back(scores[i]);
    }
    captured_currentPlayerIndex = currentPlayerIndex;
    captured_blinkingScore = blinkingScore;
}

void LedProgressGrid::displayPlayersPregame(std::optional<uint16_t> pendingPlayerHue) {
    is_showing_brightness_preview = false;
}
