#include "phases/ColorSelectionPhase.h"
#include "Game.h"
#include <Arduino.h>

ColorSelectionPhase::ColorSelectionPhase()
    : _stage(Stage::COARSE),
      _coarseIndex(0),
      _fineIndex(COLOR_WHEEL_FINE_MIDPOINT) {}

void ColorSelectionPhase::onEnter(Game& game, GameState& state) {
    _stage = Stage::COARSE;
    _coarseIndex = static_cast<int>(random(0, COLOR_WHEEL_COARSE_STEPS));
    _fineIndex = COLOR_WHEEL_FINE_MIDPOINT;
}

uint16_t ColorSelectionPhase::getCoarseHue() const {
    return static_cast<uint16_t>((static_cast<uint32_t>(_coarseIndex) * COLOR_WHEEL_COARSE_HUE_STEP) % HUE_MAX_16BIT);
}

uint16_t ColorSelectionPhase::getCurrentHue() const {
    uint16_t coarseHue = getCoarseHue();
    if (_stage == Stage::COARSE) {
        return coarseHue;
    }
    int32_t offset = static_cast<int32_t>(_fineIndex - COLOR_WHEEL_FINE_MIDPOINT) * COLOR_WHEEL_FINE_HUE_STEP;
    return static_cast<uint16_t>((static_cast<int32_t>(coarseHue) + offset + HUE_MAX_16BIT) % HUE_MAX_16BIT);
}

GamePhase* ColorSelectionPhase::update(Game& game, GameState& state, GameInput input, unsigned long deltaTime) {
    if (_stage == Stage::COARSE) {
        return updateCoarse(game, state, input);
    }
    return updateFine(game, state, input);
}

GamePhase* ColorSelectionPhase::updateCoarse(Game& game, GameState& state, GameInput input) {
    if (input.action == ButtonAction::SELECT) {
        _stage = Stage::FINE;
        _fineIndex = COLOR_WHEEL_FINE_MIDPOINT;
        return this;
    }
    if (input.action == ButtonAction::FARKLE) {
        state.prospectiveFirstHue = getCoarseHue();
        return game.getPhase<PlayerSelectionPhase>();
    }
    if (input.action == ButtonAction::CLEAR) {
        return game.getPhase<TargetScoreSelectionPhase>();
    }
    if (input.action == ButtonAction::NONE && input.rotationDelta != 0) {
        _coarseIndex = PreGamePhase::wrapIndex(_coarseIndex, input.rotationDelta, COLOR_WHEEL_COARSE_STEPS);
    }
    return this;
}

GamePhase* ColorSelectionPhase::updateFine(Game& game, GameState& state, GameInput input) {
    if (input.action == ButtonAction::SELECT) {
        state.prospectiveFirstHue = getCurrentHue();
        return game.getPhase<PlayerSelectionPhase>();
    }
    if (input.action == ButtonAction::CLEAR) {
        _stage = Stage::COARSE;
        return this;
    }
    if (input.action == ButtonAction::NONE && input.rotationDelta != 0) {
        _fineIndex += input.rotationDelta;
        if (_fineIndex < 0) _fineIndex = 0;
        if (_fineIndex >= COLOR_WHEEL_FINE_STEPS) _fineIndex = COLOR_WHEEL_FINE_STEPS - 1;
    }
    return this;
}

void ColorSelectionPhase::updateProgressGrid(const GameState& state, const Displays& displays) {
    if (_stage == Stage::COARSE) {
        displays.grid.displayColorWheelCoarse(_coarseIndex);
    } else {
        displays.grid.displayColorWheelFine(getCoarseHue(), _fineIndex);
    }
}

void ColorSelectionPhase::updateTextDisplay(const GameState& state, const Displays& displays) {
    const char* title = (_stage == Stage::COARSE) ? "Starting Color" : "Fine Tune Color";
    displays.textDisplay.printColorSelectionScreen(title, getCurrentHue());
}
