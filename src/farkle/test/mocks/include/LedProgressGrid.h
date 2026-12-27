#ifndef MOCK_LED_PROGRESS_GRID_H
#define MOCK_LED_PROGRESS_GRID_H

#include <vector>
#include <cstdint>
#include <optional>
#include "GameConstants.h"

class LedProgressGrid {
public:
    // Captured state for inspection by tests
    std::vector<int> captured_scores;
    int captured_currentPlayerIndex;
    int captured_blinkingScore;
    int player_count;
    bool was_cleared;
    bool was_reset;
    int captured_targetScore;
    float captured_brightnessScale;
    bool setBrightnessScale_called;
    bool brightnessPreview_called;
    int brightnessPreview_callCount;
    bool is_showing_brightness_preview;
    bool colorWheelCoarse_called;
    int colorWheelCoarse_callCount;
    uint16_t captured_coarseBaseHue;
    int captured_coarseCursorIndex;
    bool colorWheelFine_called;
    int colorWheelFine_callCount;
    uint16_t captured_fineCenterHue;
    int captured_fineCursorIndex;

    LedProgressGrid(uint8_t pin);
    void begin();
    void setTargetScore(int target);
    int addPlayer(uint16_t hue);
    bool removeLastPlayer();
    bool isMaxPlayersReached();
    void reset();
    void clear();
    void setBrightnessScale(float scale);
    void displayBrightnessPreview();
    void displayColorWheelCoarse(uint16_t baseHue, int cursorIndex);
    void displayColorWheelFine(uint16_t centerHue, int cursorIndex);
    void update(const int* scores, int playerCount, int currentPlayerIndex, int blinkingScore);
    void displayPlayersPregame(std::optional<uint16_t> pendingPlayerHue);
};

#endif // MOCK_LED_PROGRESS_GRID_H
