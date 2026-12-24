#include "phases/BrightnessSettingsPhase.h"
#include "Game.h"
#include <cstdio>

#define BRIGHTNESS_SETTINGS_TITLE "Brightness"
#define BRIGHTNESS_VALUE_BUFFER_SIZE 4

void BrightnessSettingsPhase::applyPendingBrightness(Game& game, const GameState& state) const {
    Settings previewSettings = state.settings;
    previewSettings.brightness = _pendingBrightness;
    game.applyBrightnessScale(previewSettings.getBrightnessScale());
}

void BrightnessSettingsPhase::onEnter(Game& game, GameState& state) {
    _pendingBrightness = Settings::clampBrightness(state.settings.brightness);
    applyPendingBrightness(game, state);
}

GamePhase* BrightnessSettingsPhase::update(Game& game, GameState& state, GameInput input, unsigned long deltaTime) {
    if (input.action == ButtonAction::SELECT) {
        state.settings.brightness = _pendingBrightness;
        game.applySettings(state.settings);
        game.getMemoryCard().saveSettings(state.settings);
        return game.getPhase<SettingsMenuPhase>();
    }

    if (input.action == ButtonAction::CLEAR) {
        game.applySettings(state.settings);
        return game.getPhase<SettingsMenuPhase>();
    }

    if (input.action == ButtonAction::NONE && input.rotationDelta != 0) {
        uint8_t nextBrightness = Settings::clampBrightness(static_cast<int>(_pendingBrightness) + input.rotationDelta);
        if (nextBrightness != _pendingBrightness) {
            _pendingBrightness = nextBrightness;
            applyPendingBrightness(game, state);
        }
    }

    return this;
}

void BrightnessSettingsPhase::updateProgressGrid(const GameState& state, const Displays& displays) {
    displays.grid.displayBrightnessPreview();
}

void BrightnessSettingsPhase::updateTextDisplay(const GameState& state, const Displays& displays) {
    char valueStr[BRIGHTNESS_VALUE_BUFFER_SIZE];
    snprintf(valueStr, sizeof(valueStr), "%u", _pendingBrightness);
    displays.textDisplay.printSelectionScreen(BRIGHTNESS_SETTINGS_TITLE, valueStr);
}
