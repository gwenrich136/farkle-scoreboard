#include "phases/BrightnessSettingsPhase.h"
#include "Game.h"

#define BRIGHTNESS_SETTINGS_TITLE "Brightness"

void BrightnessSettingsPhase::applyPendingBrightness(Game& game, const GameState& state) const {
    (void)state;
    game.applyBrightnessScale(Settings::brightnessScaleFor(_pendingBrightness));
}

void BrightnessSettingsPhase::onEnter(Game& game, GameState& state) {
    _pendingBrightness = Settings::clampBrightness(state.settings.brightness);
    applyPendingBrightness(game, state);
}

GamePhase* BrightnessSettingsPhase::onUpdate(Game& game, GameState& state, GameInput input, unsigned long deltaTime) {
    if (input.action == ButtonAction::SELECT) {
        if (_pendingBrightness != state.settings.brightness) {
            state.settings.brightness = _pendingBrightness;
            game.getMemoryCard().saveSettings(state.settings);
        }
        game.applyBrightnessScale(state.settings.getBrightnessScale());
        return game.getPhase<SettingsMenuPhase>();
    }

    if (input.action == ButtonAction::CLEAR) {
        game.applyBrightnessScale(state.settings.getBrightnessScale());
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
    printUintSelection(displays, BRIGHTNESS_SETTINGS_TITLE, _pendingBrightness);
}
