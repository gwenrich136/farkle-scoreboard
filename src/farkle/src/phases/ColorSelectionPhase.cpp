#include "phases/ColorSelectionPhase.h"
#include "Game.h"
#include <Arduino.h>

ColorSelectionPhase::ColorSelectionPhase()
    : _stage(Stage::COARSE),
      _baseHue(0),
      _coarseIndex(0),
      _fineIndex(COLOR_WHEEL_FINE_MIDPOINT) {}

void ColorSelectionPhase::onEnter(Game& game, GameState& state) {
    _stage = Stage::COARSE;
    _baseHue = sanitizePlayerHue(static_cast<uint16_t>(random(0, HUE_MAX_16BIT)));
    _coarseIndex = 0;
    _fineIndex = COLOR_WHEEL_FINE_MIDPOINT;
}

uint16_t ColorSelectionPhase::getCoarseHue() const {
    return sanitizePlayerHue(colorWheelCoarseHue(_baseHue, _coarseIndex));
}

uint16_t ColorSelectionPhase::getCurrentHue() const {
    uint16_t coarseHue = getCoarseHue();
    return sanitizePlayerHue((_stage == Stage::COARSE) ? coarseHue : colorWheelFineHue(coarseHue, _fineIndex));
}

GamePhase* ColorSelectionPhase::onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) {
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
        displays.grid.displayColorWheelCoarse(_baseHue, _coarseIndex);
    } else {
        displays.grid.displayColorWheelFine(getCoarseHue(), _fineIndex);
    }
}

void ColorSelectionPhase::updateTextDisplay(const GameState& state, const Displays& displays) {
    const char* title = (_stage == Stage::COARSE) ? "Starting Color" : "Fine Tune Color";
    displays.textDisplay.printColorSelectionScreen(title, getCurrentHue());
}
