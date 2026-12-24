#include "GamePhase.h"
#include <cstdio>

#define UINT_SELECTION_BUFFER_SIZE 4

void PreGamePhase::display(const GameState& state, const Displays& displays) {
    // Explicitly clear ScoreDisplay and FarkleWarningLights in PreGamePhase
    displays.scoreDisplay.clear(ScoreDisplay::DisplayType::AT_RISK_SCORE);
    displays.scoreDisplay.clear(ScoreDisplay::DisplayType::CURRENT_PLAYER_SCORE);
    displays.scoreDisplay.print_number(state.targetScore, ScoreDisplay::DisplayType::COMPETITION_SCORE);
    displays.farkleLights.farkle_state(0);

    // Call hooks for subclasses
    updateProgressGrid(state, displays);
    updateTextDisplay(state, displays);
}

int PreGamePhase::wrapIndex(int index, int delta, int count) {
    if (count <= 0) {
        return 0;
    }
    return ((index + delta) % count + count) % count;
}

void PreGamePhase::printUintSelection(const Displays& displays, const char* title, uint8_t value) {
    char valueStr[UINT_SELECTION_BUFFER_SIZE];
    snprintf(valueStr, sizeof(valueStr), "%u", value);
    displays.textDisplay.printSelectionScreen(title, valueStr);
}
